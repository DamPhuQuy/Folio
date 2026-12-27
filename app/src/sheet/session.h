#pragma once

#include "document/document.h"
#include "canvas/canvas.h"

#include <QLockFile>
#include <QVector3D>
#include <deque>
#include <vector>

struct Change {
    static constexpr qsizetype limit = 256 * 1024 * 1024;
    qsizetype memoryCost() const;
    static qsizetype pageCost(const Page &page, QSet<qint64> &surfaces);

    quint64 serial = 0;
    qsizetype cost = 0;
    qint64 page = 0;
    qint64 focus = 0;
    PageEdit edit;
    QList<qint64> before, after;
    QMap<qint64, Page> removed, added;
};

struct Session {
    Document::File file;
    std::vector<std::unique_ptr<QLockFile>> locks;
    std::deque<Change> past, future;
    int number = 0;
    QVariantMap tools;
    QJsonObject blankPaper;
    qint64 deferredPage = 0;
    bool deferred = false;
    QVector3D view;
    bool draft = true;
    bool readOnly = false;
    Document::File recovery;
};
