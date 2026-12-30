#include "settings/settings.h"

#include <QDir>
#include <QGuiApplication>
#include <QLockFile>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QUuid>
#include <utility>

namespace {
bool persistent = false;

QString settingsFolder()
{
    if (!persistent) {
        static QTemporaryDir temporary;
        return temporary.isValid() ? temporary.filePath(QUuid::createUuid().toString(QUuid::Id128)) : QString{};
    }
    const auto root = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    return root.isEmpty() ? QString{} : root + "/Settings";
}

bool upgrading(const QString &folder)
{
    if (persistent && !QSettings().allKeys().isEmpty())
        return true;
    const auto root = QFileInfo(folder).absoluteDir();
    return QFileInfo(folder).fileName() == "Settings"
        && (!QDir(root.filePath("Drafts")).isEmpty() || !QDir(root.filePath("History")).isEmpty());
}
}

void Settings::enablePersistence()
{
    persistent = true;
}

Settings::Settings(QObject *parent)
    : Settings(settingsFolder(), QCoreApplication::arguments().contains("--safe-mode"), parent)
{
}

Settings::Settings(const QString &path, bool safeMode, QObject *parent)
    : QObject(parent), folder(path), safe(safeMode)
{
    current.values = defaults();
    if (safe)
        return;
    flush.setSingleShot(true);
    connect(&flush, &QTimer::timeout, this, [this] {
        if (contact)
            deferredWrite = true;
        else
            savePending();
    });
    connect(QCoreApplication::instance(), &QCoreApplication::aboutToQuit, this, &Settings::savePending);
    if (auto *app = qobject_cast<QGuiApplication *>(QCoreApplication::instance()))
        connect(app, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state) {
            if (state == Qt::ApplicationActive)
                reload();
        });

    if (folder.isEmpty() || !QDir().mkpath(folder)) {
        report("Settings could not be saved. Check permissions and retry.");
        return;
    }
    if (!QFileInfo::exists(folder + "/settings.json") && !QFileInfo::exists(folder + "/previous.json")) {
        if (upgrading(folder))
            current.values["theme"] = current.values["themeBase"] = "Light";
        transact();
    } else {
        reload();
    }
    connect(&watcher, &QFileSystemWatcher::fileChanged, this, &Settings::reload);
    if (watcher.files().isEmpty())
        watcher.addPath(folder + "/settings.json");
}

void Settings::setWriting(bool writing)
{
    if (contact == writing)
        return;
    contact = writing;
    emit writingChanged();
    if (!contact) {
        // A pending tool save can otherwise block the final frame or the next press.
        if (std::exchange(deferredWrite, false) || flush.isActive())
            flush.start(180);
        if (std::exchange(deferredRead, false))
            QMetaObject::invokeMethod(this, &Settings::reload, Qt::QueuedConnection);
    }
}

Settings::~Settings()
{
    if (hasPending()) {
        blockSignals(true);
        savePending();
    }
}

QVariantMap Settings::defaults() const
{
    return Preferences::defaults();
}

QVariantMap Settings::values() const
{
    auto result = current.values;
    if (!trial.isEmpty())
        result.insert(trial);
    return result;
}

QVariant Settings::value(const QString &key) const
{
    return trial.value(key, current.values.value(key));
}

bool Settings::report(const QString &message)
{
    if (problem != message) {
        problem = message;
        emit errorChanged();
    }
    return message.isEmpty();
}

bool Settings::mergePending(Profile &next)
{
    // A color edit belongs to the theme selected at edit time, even if the user
    // switches themes before the coalesced save runs.
    for (const auto &[name, changes] : std::as_const(pendingThemes).asKeyValueRange()) {
        if (!next.themes.contains(name))
            return report("An edited theme was removed in another window. Restore or discard your changes.");
        auto colors = next.themes.value(name).toObject();
        for (auto i = changes.begin(); i != changes.end(); ++i)
            colors.insert(i.key(), i.value());
        next.themes.insert(name, colors);
    }
    const auto selected = pending.value("theme", next.values.value("theme")).toString();
    if (pending.contains("theme") || pendingThemes.contains(selected))
        Preferences::selectTheme(next.values, selected, next.themes);
    next.values.insert(pending);
    return true;
}

void Settings::publish(Profile next)
{
    if (hasPending() && !mergePending(next))
        return;
    const bool changed = current.values != next.values;
    const bool themes = current.themes.keys() != next.themes.keys();
    const bool undo = current.undo.isEmpty() != next.undo.isEmpty();
    current = std::move(next);
    if (themes)
        emit themeNamesChanged();
    if (undo)
        emit canUndoImportChanged();
    if (changed)
        emit valuesChanged();
}

void Settings::reload()
{
    if (safe || folder.isEmpty())
        return;
    if (contact) {
        deferredRead = true;
        return;
    }
    // QSaveFile replaces the inode, dropping the watch on the old file.
    if (watcher.files().isEmpty())
        watcher.addPath(folder + "/settings.json");
    Profile next;
    const auto error = Preferences::load(folder, "settings.json", next);
    if (!error.isEmpty()) {
        if (current.original.isEmpty() && next.original["schemaVersion"].toInt() <= 1
            && Preferences::load(folder, "previous.json", next).isEmpty())
            publish(std::move(next));
        report(error);
        return;
    }
    publish(std::move(next));
}

bool Settings::setValue(const QString &key, const QVariant &value)
{
    return setValues({{key, value}});
}

bool Settings::setValues(const QVariantMap &changes)
{
    if (safe && changes.size() == 1 && changes.contains("settingsSection"))
        return true;
    if (safe)
        return report("Safe Mode keeps your settings unchanged. Restore or reset them, then restart Folio.");
    auto next = current.values;
    if (changes.contains("theme")) {
        const auto name = changes["theme"].toString();
        if (!Preferences::builtin(name) && !current.themes.contains(name))
            return report("This theme is no longer available.");
        Preferences::selectTheme(next, name, current.themes);
    }
    for (const auto &[key, value] : changes.asKeyValueRange()) {
        const auto json = QJsonValue::fromVariant(value);
        if (!Preferences::valid(key, json))
            return report("Invalid value for " + key + '.');
        next[key] = json.toVariant();
    }
    if (next == current.values)
        return true;
    const auto name = next.value("theme").toString();
    const auto colors = Preferences::palette(next);
    if (changes.contains("theme"))
        for (const auto &key : colors.keys())
            pending.remove(key);
    for (auto i = changes.begin(); i != changes.end(); ++i) {
        const auto key = i.key();
        if (!changes.contains("theme") && current.values.value(key) == next.value(key))
            continue;
        if (current.themes.contains(name) && colors.contains(key)) {
            pendingThemes[name].insert(key, colors.value(key));
            current.themes.insert(name, colors);
        } else {
            pending.insert(key, next.value(key));
        }
    }
    current.values = std::move(next);
    flush.start(180);
    emit valuesChanged();
    return true;
}

bool Settings::preview(const QVariantMap &changes)
{
    if (safe || changes.isEmpty())
        return false;
    for (const auto &[key, value] : changes.asKeyValueRange())
        if (Preferences::group(key) != "Layout" || !Preferences::valid(key, QJsonValue::fromVariant(value)))
            return report("Invalid layout.");
    const bool first = trial.isEmpty();
    trial.insert(changes);
    if (first)
        emit previewingChanged();
    emit valuesChanged();
    return true;
}

void Settings::revert()
{
    if (!trial.isEmpty()) {
        importTrial.clear();
        trial.clear();
        emit previewingChanged();
        emit valuesChanged();
    }
}

bool Settings::keep()
{
    if (trial.isEmpty())
        return false;
    const auto changes = std::exchange(trial, {});
    emit previewingChanged();
    if (!importTrial.isEmpty()) {
        const auto ok = commitImport(std::exchange(importTrial, {}), trialPolicy);
        if (!ok)
            emit valuesChanged();
        return ok;
    }
    return setValues(changes);
}

bool Settings::transact(FunctionRef<bool(Profile &)> edit, bool recovery)
{
    if (safe && !recovery)
        return report("Restore or reset your settings in Safe Mode, then restart Folio.");
    if (folder.isEmpty() || !QDir().mkpath(folder))
        return report("Settings not saved. Check permissions and retry.");
    QLockFile lock(folder + "/settings.lock");
    if (!lock.tryLock())
        return report("Settings not saved. Another window may be updating them. Retry.");
    const auto file = folder + "/settings.json";
    Profile next;
    if (QFileInfo::exists(file) || QFileInfo::exists(folder + "/previous.json")) {
        const auto error = Preferences::load(folder, "settings.json", next);
        if (!error.isEmpty()) {
            if (!recovery || next.original["schemaVersion"].toInt() > 1)
                return report(error);
            const auto backup = folder + "/damaged-" + QUuid::createUuid().toString(QUuid::Id128) + ".json";
            if (QFileInfo::exists(file) && !QFile::copy(file, backup))
                return report("Cannot preserve the damaged settings file. Check disk space.");
            next.original = {};
        }
    } else {
        next.values = current.values;
    }
    if (!recovery && !mergePending(next))
        return false;
    if (!edit(next))
        return false;
    const auto theme = next.values.value("theme").toString();
    if (!Preferences::builtin(theme) && !next.themes.contains(theme))
        return report("The selected theme was removed. Pick a different theme and retry.");
    if (!Preferences::save(folder, next))
        return report("Settings not saved. Check free space and permissions, then retry.");
    lock.unlock();
    discardPending();
    if (!safe)
        publish(std::move(next));
    return report({});
}

bool Settings::savePending()
{
    return !hasPending() || transact();
}

void Settings::discardPending()
{
    pending.clear();
    pendingThemes.clear();
    flush.stop();
    deferredWrite = false;
}

bool Settings::retry()
{
    if (hasPending())
        return savePending();
    if (safe)
        return false;
    report({});
    reload();
    return problem.isEmpty();
}

bool Settings::restore()
{
    return transact([this](Profile &next) {
        Profile backup;
        if (!Preferences::load(folder, "previous.json", backup).isEmpty())
            return report("No valid previous settings are available.");
        next.values = backup.values;
        next.themes = backup.themes;
        next.undo = backup.undo;
        return true;
    }, true);
}

bool Settings::reset(const QString &group)
{
    revert();
    return transact([&](Profile &next) {
        bool found = false;
        const auto base = defaults();
        const bool all = group.isEmpty();
        if (safe && !all && next.original.isEmpty())
            return report("Restore a valid profile before resetting individual groups.");
        for (const auto &[key, value] : base.asKeyValueRange()) {
            const auto section = Preferences::group(key);
            if (all || section == group || (group == "Writing" && (section == "Calibration" || key == "lastTools"))) {
                found = true;
                next.values[key] = value;
            }
        }
        if (all || group == "Themes") {
            found = true;
            next.themes = {};
            if (!Preferences::builtin(next.values.value("theme").toString()))
                Preferences::selectTheme(next.values, "System", {});
        }
        if (all)
            next.undo = {};
        return found || report("Unknown settings group.");
    }, safe || group.isEmpty());
}
