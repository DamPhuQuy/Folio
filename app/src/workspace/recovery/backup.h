#pragma once

#include <QDateTime>
#include <QStringList>

struct Page;

namespace Backup {
struct Policy {
    int daily = 7;
    int weekly = 4;
    int monthly = 3;
};

struct Sources {
    QStringList pins;
    QStringList files;
    QString history;
};

QStringList history(const QString &root, const QString &path);
QStringList cutPages(const QString &root);
QString checkpointCut(const QString &root, const QString &title, const Page &page, qint64 budget, QDateTime now);
QString checkpoint(const QString &root, const QString &path, qint64 budget, QDateTime now);
QString prune(const QString &root, qint64 budget, QDateTime now);

QString save(const QString &destination, const Sources &sources, Policy policy, QDateTime now);
QStringList snapshots(const QString &destination);
QStringList contents(const QString &snapshot);
QString restore(const QString &snapshot, const QString &entry, const QString &parent, QString &error);
qint64 bytes(const QString &root);
}
