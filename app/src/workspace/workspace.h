#pragma once

#include "support/function_ref.h"
#include <QFileSystemWatcher>
#include <QQmlEngine>
#include <QSettings>
#include <QJsonObject>
#include <QThreadPool>
#include <QTimer>
#include <QUrl>
#include <stop_token>

class Workspace : public QObject {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QString current MEMBER current NOTIFY currentChanged)
    Q_PROPERTY(QStringList drafts MEMBER drafts NOTIFY draftsChanged)
    Q_PROPERTY(QUrl defaultFolder READ defaultFolder WRITE setDefaultFolder NOTIFY preferencesChanged)
    Q_PROPERTY(QVariantMap preferences READ preferences NOTIFY preferencesChanged)
    Q_PROPERTY(QVariantList entries READ entries NOTIFY entriesChanged)
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)
    Q_PROPERTY(bool converting MEMBER converting NOTIFY convertingChanged)
    Q_PROPERTY(bool backingUp MEMBER backingUp NOTIFY statusChanged)

public:
    explicit Workspace(QObject *parent = nullptr);
    ~Workspace() override;
    QUrl defaultFolder() const;
    void setDefaultFolder(const QUrl &url);
    Q_INVOKABLE void setDefaultPaper(const QJsonObject &paper) { defaultPaper = paper; }
    QVariantMap preferences() const { return options; }
    QVariantList entries() const { return rows; }
    QString status() const { return message; }

    Q_INVOKABLE void recordOpen(const QString &path);
    Q_INVOKABLE void recordSave(const QString &path);
    Q_INVOKABLE void browse(const QString &query);
    Q_INVOKABLE void stopBrowsing();
    Q_INVOKABLE void expand(const QString &path);
    Q_INVOKABLE void pin(const QUrl &url);
    Q_INVOKABLE void unpin(const QString &path);
    Q_INVOKABLE void favorite(const QString &path);
    Q_INVOKABLE QString nameError(const QString &folder, const QString &name, bool directory) const;
    Q_INVOKABLE QString create(const QString &folder, const QString &name, bool directory, bool paper = false);
    Q_INVOKABLE void rename(const QString &path, const QString &name);
    Q_INVOKABLE void transfer(const QString &path, const QUrl &folder, bool copy);
    Q_INVOKABLE void duplicate(const QString &path);
    Q_INVOKABLE QString confirmTrash(const QString &path) const;
    Q_INVOKABLE void trash(const QString &path, const QString &confirmation);
    Q_INVOKABLE QUrl location(const QString &path) const;
    Q_INVOKABLE QString localPath(const QUrl &url) const { return url.toLocalFile(); }
    Q_INVOKABLE void convert(const QUrl &source, const QUrl &parent);
    Q_INVOKABLE void cancel() { cancellation.request_stop(); }
    Q_INVOKABLE void configure(const QVariantMap &values);
    Q_INVOKABLE void backup();
    Q_INVOKABLE QVariantMap details() const;
    Q_INVOKABLE QStringList contents(const QString &point) const;
    Q_INVOKABLE void restore(const QString &point, const QString &entry, const QUrl &parent);

signals:
    void currentChanged();
    void draftsChanged();
    void preferencesChanged();
    void entriesChanged();
    void statusChanged();
    void moved(const QString &oldPath, const QString &newPath);
    void copied(const QString &path, bool directory);
    void unavailable(const QString &path);
    void trashed(const QString &path);
    void failed(const QString &reason);
    void backgroundError(const QString &reason);
    void convertingChanged();
    void converted(const QString &summary, const QString &folder, const QStringList &paths);
    void restored(const QString &path);

private:
    void refresh();
    void watchCurrent();
    void checkCurrent();
    void readLists();
    void remember(FunctionRef<void()> change);
    void relocate(const QString &from, const QString &to);
    void move(const QString &from, const QString &to, bool copy);
    void checkpoint(const QString &path);
    void schedule();
    QSettings settings;
    QThreadPool jobs;
    QFileSystemWatcher watcher, currentWatcher;
    QByteArray currentIdentity;
    QTimer timer;
    QString current, query, message, history;
    QStringList drafts, pins, recent, favorites, expanded;
    QVariantList rows;
    QJsonObject defaultPaper;
    QVariantMap options;
    QHash<QString, QByteArray> identities;
    QHash<QString, QDateTime> pending;
    bool converting = false, backingUp = false, browsing = false, scanning = false, rescan = false;
    std::stop_source scanStop{std::nostopstate};
    std::stop_source cancellation;
};
