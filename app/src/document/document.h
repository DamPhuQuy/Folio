#pragma once

#include "page/page.h"
#include <QSet>

namespace Document {
struct File {
    QString path;
    QList<qint64> pages;
    QList<QSize> sizes;
    qint64 revision = 0;
    QString id;
    qint64 modified = 0;
    qint64 size = 0;
    QByteArray identity;
    QJsonObject metadata;
    bool salvageOnly = false;
    bool canvas = false;
};

QByteArray identity(const QString &path);
bool open(File &file, const QString &path, QString &error);
bool salvage(File &file, const QString &path, QString &error);
bool create(File &file, const QString &path, const Page &page, QString &error);
bool canStoreObjects(const Page &page, const QMap<int, Stroke> &changes);
bool checkVersion(const File &file, QString &error);
bool load(const File &file, int index, Page &page, QString &error);
bool paper(const File &file, int index, QJsonObject &settings, QString &error);
// Only pass changedInk for a tracked edit of this exact file revision. Copies and retries use a full snapshot.
bool save(File &file, int index, const Page &page, QString &error, const QSet<int> *changedInk = nullptr);
bool insert(File &file, int index, const Page &page, QString &error, qint64 restoreId = 0);
bool remove(File &file, int index, QString &error);
bool move(File &file, int from, int to, QString &error);
bool arrange(File &file, QList<qint64> order, const QMap<qint64, Page> &insertions, QString &error);
bool copy(const File &file, const QString &dest, QString &error);
}
