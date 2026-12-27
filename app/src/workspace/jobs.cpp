#include "workspace/workspace.h"
#include "workspace/backup.h"
#include "workspace/migration.h"
#include "document/document.h"
#include "document/names.h"

#include <QCoreApplication>
#include <QDir>
#include <QStandardPaths>
#include <QtConcurrentRun>

Workspace::Workspace(QObject *parent) : QObject(parent), settings("Folio", QCoreApplication::applicationName())
{
    settings.beginGroup("workspace");
    pins = settings.value("pins").toStringList();
    recent = settings.value("recent").toStringList();
    favorites = settings.value("favorites").toStringList();
    options = settings.value("preferences").toMap();
    history = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + "/History";
    jobs.setMaxThreadCount(1);
    jobs.setThreadPriority(QThread::LowPriority);
    connect(this, &Workspace::currentChanged, this, &Workspace::watchCurrent);
    connect(&currentWatcher, &QFileSystemWatcher::directoryChanged, this, &Workspace::checkCurrent);
    connect(&currentWatcher, &QFileSystemWatcher::fileChanged, this, &Workspace::checkCurrent);
    connect(this, &Workspace::draftsChanged, this, &Workspace::refresh);
    connect(&watcher, &QFileSystemWatcher::directoryChanged, this, &Workspace::refresh);
    connect(&timer, &QTimer::timeout, this, &Workspace::schedule);
    timer.start(60000);
}

Workspace::~Workspace()
{
    scanStop.request_stop();
    cancellation.request_stop();
    jobs.waitForDone();
}

QUrl Workspace::defaultFolder() const
{
    return settings.value("defaultFolder",
        QUrl::fromLocalFile(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation))).toUrl();
}

void Workspace::setDefaultFolder(const QUrl &url)
{
    if (url.isLocalFile() && QFileInfo(url.toLocalFile()).isDir()) {
        settings.setValue("defaultFolder", url);
        emit preferencesChanged();
    }
}

void Workspace::configure(const QVariantMap &values)
{
    if (values.value("destination") != options.value("destination")) {
        settings.remove("lastAttempt");
        settings.remove("lastSuccess");
        message.clear();
        emit statusChanged();
    }
    options = values;
    settings.setValue("preferences", options);
    emit preferencesChanged();
}

void Workspace::convert(const QUrl &source, const QUrl &parent)
{
    if (converting)
        return;
    converting = true;
    emit convertingChanged();
    cancellation = {};
    const auto token = cancellation.get_token();
    QtConcurrent::run(&jobs, [source, parent, token] {
        return Migration::convert(source.toLocalFile(), parent.toLocalFile(), token);
    }).then(this, [this](Migration::Result result) {
        converting = false;
        emit convertingChanged();
        if (!result.error.isEmpty())
            result.report.prepend(result.error);
        emit converted(result.report.join('\n'), result.folder, result.paths);
        refresh();
    });
}

void Workspace::checkpoint(const QString &path)
{
    const qint64 budget = qint64(options.value("historyMiB", 2048).toInt()) * 1024 * 1024;
    QtConcurrent::run(&jobs, [root = history, path, budget] {
        return Backup::checkpoint(root, path, budget, QDateTime::currentDateTimeUtc());
    }).then(this, [this](const QString &error) {
        if (!error.isEmpty()) {
            message = "Version history — " + error;
            emit statusChanged();
        }
    });
}

void Workspace::recordSave(const QString &path)
{
    if (path.isEmpty() || drafts.contains(path) || pending.contains(path))
        return;
    checkpoint(path);
    pending.insert(path, QDateTime::currentDateTimeUtc().addSecs(900));
}

void Workspace::schedule()
{
    checkCurrent();
    const auto now = QDateTime::currentDateTimeUtc();
    for (auto it = pending.begin(); it != pending.end();) {
        if (it.value() <= now) {
            checkpoint(it.key());
            it = pending.erase(it);
        } else {
            ++it;
        }
    }
    const auto last = settings.value("lastAttempt").toDateTime();
    if (options["enabled"].toBool() &&
        (!last.isValid() || last.addSecs(options.value("hours", 24).toInt() * 3600) <= now))
        backup();
}

void Workspace::backup()
{
    if (backingUp)
        return;
    backingUp = true;
    message = "Backing up…";
    emit statusChanged();
    const auto destination = options["destination"].toString();
    const Backup::Policy policy{options.value("daily", 7).toInt(), options.value("weekly", 4).toInt(),
                                options.value("monthly", 3).toInt()};
    const Backup::Sources sources{pins, recent + favorites + drafts, history};
    settings.setValue("lastAttempt", QDateTime::currentDateTimeUtc());
    QtConcurrent::run(&jobs, [destination, policy, sources] {
        return Backup::save(destination, sources, policy, QDateTime::currentDateTimeUtc());
    }).then(this, [this](const QString &error) {
        backingUp = false;
        if (error.isEmpty())
            settings.setValue("lastSuccess", QDateTime::currentDateTimeUtc());
        message = error.isEmpty() ? "Backup verified." : error;
        emit statusChanged();
        if (!error.isEmpty())
            emit failed(message);
    });
}

QVariantMap Workspace::details() const
{
    auto choices = [](const QStringList &list) {
        QVariantList result;
        for (const auto &path : list) {
            const auto time = QDateTime::fromMSecsSinceEpoch(QFileInfo(path).fileName().left(13).toLongLong());
            result.append(QVariantMap{{"label", time.toString("yyyy-MM-dd hh:mm:ss")}, {"path", path}});
        }
        return result;
    };
    const auto dest = options.value("destination").toString();
    const auto last = settings.value("lastSuccess").toDateTime();
    return {{"history", history}, {"used", QLocale().formattedDataSize(Backup::bytes(history))},
            {"versions", current.isEmpty() ? QVariantList{} : choices(Backup::history(history, current))},
            {"size", QLocale().formattedDataSize(dest.isEmpty() ? 0 : Backup::bytes(dest + "/.folio-backups"))},
            {"last", last.isValid() ? last.toLocalTime().toString("yyyy-MM-dd hh:mm") : "Never"},
            {"points", choices(Backup::snapshots(dest))}};
}

QStringList Workspace::contents(const QString &point) const
{
    return Backup::contents(point);
}

void Workspace::restore(const QString &point, const QString &entry, const QUrl &parent)
{
    const auto base = parent.toLocalFile();
    QtConcurrent::run(&jobs, [point, entry, base, current = current] {
        QString error, path;
        if (point.endsWith(".folio")) {
            Document::File file;
            const auto name = Files::safeName(QFileInfo(current).completeBaseName()) + " restored.folio";
            const auto dest = Files::uniquePath(base, name);
            if (QFileInfo(base).isDir() && Document::open(file, point, error) && Document::copy(file, dest, error))
                path = dest;
        } else {
            path = Backup::restore(point, entry, base, error);
        }
        return qMakePair(path, error);
    }).then(this, [this](QPair<QString, QString> result) {
        if (result.first.isEmpty())
            emit failed(result.second.isEmpty() ? "Cannot restore to this folder." : result.second);
        else
            emit restored(result.first);
    });
}
