#pragma once

#include "document/document.h"
#include "canvas/canvas.h"

#include <QLockFile>
#include <QVector3D>
#include <deque>
#include <memory>
#include <version>
#ifdef __cpp_lib_inplace_vector
#include <inplace_vector>
#else
#include <vector>
#endif

struct Change {
    static constexpr qsizetype limit = EditHistory::limit;
    qsizetype memoryCost() const;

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
#ifdef __cpp_lib_inplace_vector
    std::inplace_vector<std::unique_ptr<QLockFile>, 2> locks;
#else
    std::vector<std::unique_ptr<QLockFile>> locks;
#endif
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
