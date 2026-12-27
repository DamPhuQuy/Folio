#pragma once

#include "document/document.h"
#include "page/history.h"

#include <QLockFile>
#include <QVector3D>
#include <deque>

struct Change {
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
    std::unique_ptr<QLockFile> lock;
    std::deque<Change> past, future;
    int number = 0;
    int tool = 0;
    qreal width = 0.6;
    QColor color;
    QVector3D view;
    bool draft = true;
    bool readOnly = false;
    QString recovery;
};
