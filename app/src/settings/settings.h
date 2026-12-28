#pragma once

#include "support/function_ref.h"
#include "settings/profile/profile.h"
#include <QFileSystemWatcher>
#include <QTimer>
#include <QUrl>

class Settings : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantMap values READ values NOTIFY valuesChanged)
    Q_PROPERTY(QVariantMap defaults READ defaults CONSTANT)
    Q_PROPERTY(bool safeMode READ safeMode CONSTANT)
    Q_PROPERTY(bool writing READ writing WRITE setWriting NOTIFY writingChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    Q_PROPERTY(bool previewing READ previewing NOTIFY previewingChanged)
    Q_PROPERTY(QStringList themeNames READ themeNames NOTIFY themeNamesChanged)
    Q_PROPERTY(QStringList importGroups READ importGroups NOTIFY importChanged)
    Q_PROPERTY(QStringList importConflicts READ importConflicts NOTIFY importChanged)
    Q_PROPERTY(bool canUndoImport READ canUndoImport NOTIFY canUndoImportChanged)

public:
    explicit Settings(QObject *parent = nullptr);
    Settings(const QString &folder, bool safeMode, QObject *parent = nullptr);
    ~Settings() override;
    static void enablePersistence();

    QVariantMap values() const;
    QVariantMap defaults() const;
    bool safeMode() const { return safe; }
    bool writing() const { return contact; }
    void setWriting(bool writing);
    QString error() const { return problem; }
    bool previewing() const { return !trial.isEmpty(); }
    QStringList themeNames() const { return current.themes.keys(); }
    QStringList importGroups() const { return groups; }
    QStringList importConflicts() const { return conflicts; }
    bool canUndoImport() const { return !current.undo.isEmpty(); }

    Q_INVOKABLE QVariant value(const QString &key) const;
    Q_INVOKABLE bool setValue(const QString &key, const QVariant &value);
    Q_INVOKABLE bool setValues(const QVariantMap &changes);
    Q_INVOKABLE bool reset(const QString &group = {});
    Q_INVOKABLE bool preview(const QVariantMap &changes);
    Q_INVOKABLE bool keep();
    Q_INVOKABLE void revert();
    Q_INVOKABLE void reload();
    Q_INVOKABLE bool savePending();
    Q_INVOKABLE void discardPending();
    Q_INVOKABLE bool retry();
    Q_INVOKABLE bool restore();

    Q_INVOKABLE bool saveTheme(const QString &name);
    Q_INVOKABLE bool renameTheme(const QString &name, const QString &replacement);
    Q_INVOKABLE bool deleteTheme(const QString &name);
    Q_INVOKABLE bool exportTheme(const QUrl &file, const QString &name);
    Q_INVOKABLE bool exportSettings(const QUrl &file);
    Q_INVOKABLE bool previewImport(const QUrl &file);
    Q_INVOKABLE bool applyImport(const QStringList &groups, const QString &conflict = "copy");
    Q_INVOKABLE bool undoImport();

signals:
    void valuesChanged();
    void writingChanged();
    void errorChanged();
    void previewingChanged();
    void themeNamesChanged();
    void importChanged();
    void canUndoImportChanged();

private:
    using Profile = Preferences::Profile;
    bool hasPending() const { return !pending.isEmpty() || !pendingThemes.isEmpty(); }
    bool mergePending(Profile &next);
    bool transact(FunctionRef<bool(Profile &)> edit = [](Profile &) { return true; }, bool recovery = false);
    void publish(Profile next);
    bool report(const QString &message);
    bool writeExport(const QUrl &file, const QJsonObject &data);
    bool commitImport(const QStringList &selected, const QString &conflict);

    const QString folder;
    const bool safe;
    bool contact = false, deferredRead = false, deferredWrite = false;
    Profile current;
    QVariantMap pending, trial;
    QMap<QString, QJsonObject> pendingThemes;
    QJsonObject incoming;
    QStringList groups, conflicts, importTrial;
    QString trialPolicy;
    QString problem;
    QTimer flush;
    QFileSystemWatcher watcher;
};
