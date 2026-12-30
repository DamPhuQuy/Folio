#include "workspace/workspace.h"
#include "workspace/recovery/backup.h"
#include "workspace/recovery/migration.h"
#include "document/document.h"
#include "document/names.h"

#include <QCoreApplication>
#include <QDir>
#include <QStandardPaths>
#include <QLockFile>
#include <QUuid>
#include <QtConcurrentRun>

namespace {
QString preferencesLock()
{
    const auto root = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    return !root.isEmpty() && QDir().mkpath(root) ? root + "/backup-preferences.lock" : QString{};
}
}

Workspace::Workspace(QObject *parent) : QObject(parent), settings("Folio", QCoreApplication::applicationName())
{
    settings.beginGroup("workspace");
    readLists();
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

void Workspace::readLists()
{
    pins = settings.value("pins").toStringList();
    recent = settings.value("recent").toStringList();
    favorites = settings.value("favorites").toStringList();
}

void Workspace::remember(FunctionRef<void()> change)
{
    const auto path = preferencesLock();
    QLockFile lock(path);
    if (path.isEmpty() || !lock.tryLock(50))
        return emit backgroundError("Workspace lists are busy. Please retry.");
    settings.sync();
    readLists();
    change();
    settings.setValue("pins", pins);
    settings.setValue("recent", recent);
    settings.setValue("favorites", favorites);
    settings.sync();
    lock.unlock();
    if (settings.status() != QSettings::NoError)
        emit backgroundError("Could not save workspace lists. Please retry.");
    refresh();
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
    const auto path = preferencesLock();
    QLockFile lock(path);
    if (path.isEmpty() || !lock.tryLock(50)) {
        emit backgroundError("Backup settings are busy. Please retry.");
        return;
    }
    settings.sync();
    auto next = settings.value("preferences").toMap();
    const auto old = next.value("destination");
    next.insert(values);
    if (old != next.value("destination")) {
        settings.remove("lastAttempt");
        settings.remove("lastSuccess");
        settings.remove("backupRun");
        message.clear();
    }
    settings.setValue("preferences", next);
    settings.sync();
    lock.unlock();
    options = next;
    if (settings.status() != QSettings::NoError) {
        message = "Backup preferences could not be saved. Please retry.";
        emit backgroundError(message);
    }
    emit preferencesChanged();
    emit statusChanged();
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
    settings.sync();
    const auto latest = settings.value("preferences").toMap();
    if (latest != options) {
        options = latest;
        emit preferencesChanged();
    }
    const auto last = settings.value("lastAttempt").toDateTime();
    if (options.value("enabled").toBool() &&
        (!last.isValid() || last.addSecs(options.value("hours", 24).toInt() * 3600) <= now))
        backup();
}

void Workspace::backup()
{
    if (backingUp)
        return;
    const auto path = preferencesLock();
    QLockFile lock(path);
    if (path.isEmpty() || !lock.tryLock(50)) {
        emit backgroundError("Backup preferences are unavailable. Please retry.");
        return;
    }
    settings.sync();
    const auto latest = settings.value("preferences").toMap();
    const bool changed = latest != options;
    options = latest;
    const auto destination = options.value("destination").toString();
    const Backup::Policy policy{options.value("daily", 7).toInt(), options.value("weekly", 4).toInt(),
                                options.value("monthly", 3).toInt()};
    readLists();
    const Backup::Sources sources{pins, recent + favorites + drafts, history};
    const auto run = QUuid::createUuid().toString();
    settings.setValue("backupRun", run);
    settings.setValue("lastAttempt", QDateTime::currentDateTimeUtc());
    settings.sync();
    lock.unlock();
    backingUp = true;
    message = "Backing up…";
    if (changed)
        emit preferencesChanged();
    emit statusChanged();
    QtConcurrent::run(&jobs, [destination, policy, sources] {
        return Backup::save(destination, sources, policy, QDateTime::currentDateTimeUtc());
    }).then(this, [this, destination, path, run](const QString &error) {
        backingUp = false;
        QLockFile lock(path);
        const bool locked = lock.tryLock(50);
        settings.sync();
        const auto latest = settings.value("preferences").toMap();
        const bool currentRun = locked && settings.value("backupRun") == run &&
                                latest.value("destination").toString() == destination;
        if (currentRun && error.isEmpty()) {
            settings.setValue("lastSuccess", QDateTime::currentDateTimeUtc());
            settings.sync();
        }
        if (locked)
            lock.unlock();
        if (latest != options) {
            options = latest;
            emit preferencesChanged();
        }
        message = currentRun ? (error.isEmpty() ? QStringLiteral("Backup verified.") : error) : QString{};
        if (!locked || settings.status() != QSettings::NoError)
            message = "Cannot save backup verification. Please retry.";
        emit statusChanged();
        if (!error.isEmpty())
            emit backgroundError(error);
        else if (!message.isEmpty() && (!locked || settings.status() != QSettings::NoError))
            emit backgroundError(message);
    });
}

QVariantMap Workspace::details() const
{
    auto choices = [](const QStringList &list) {
        QVariantList result;
        for (const auto &path : list) {
            const auto time = QDateTime::fromMSecsSinceEpoch(QFileInfo(path).fileName().left(13).toLongLong());
            auto label = time.toString("yyyy-MM-dd hh:mm:ss");
            if (path.endsWith(".cut"))
                label += " · " + QFileInfo(path).completeBaseName().mid(14);
            result.append(QVariantMap{{"label", label}, {"path", path}});
        }
        return result;
    };
    const auto dest = options.value("destination").toString();
    const auto last = settings.value("lastSuccess").toDateTime();
    return {{"history", history}, {"used", QLocale().formattedDataSize(Backup::bytes(history) + Backup::bytes(history + "/Cuts"))},
            {"cuts", choices(Backup::cutPages(history))},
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
    QtConcurrent::run(&jobs, [point, entry, base, current = current, history = history] {
        QString error, path;
        const bool cut = point.endsWith(".cut");
        if (point.endsWith(".folio") || cut) {
            Document::File file;
            const auto title = cut ? QFileInfo(point).completeBaseName().mid(14) : QFileInfo(current).completeBaseName();
            const auto name = Files::safeName(title) + " restored.folio";
            const auto dest = Files::uniquePath(base, name);
            Page page;
            if (QFileInfo(base).isDir() && (!cut || Backup::cutPages(history).contains(point)) &&
                Document::open(file, point, error) && (!cut || Document::load(file, 0, page, error)) &&
                Document::copy(file, dest, error))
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
