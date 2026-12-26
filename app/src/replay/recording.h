#pragma once

#include "ink/stroke.h"
#include <QHash>
#include <QMap>

struct Page;

struct Recording {
    struct Frame {
        int delay;
        QHash<int, Stroke> changed;
        QList<int> removed;
        void apply(QMap<int, Stroke> &strokes) const;
    };

    QMap<int, Stroke> initial;
    QList<Frame> frames;

    bool capture(const QHash<int, Stroke> &before, const QHash<int, Stroke> &after, qint64 elapsedMs);
    QByteArray encode(const Page &page) const;
};

QByteArray replayGif(QByteArrayView metadata, bool &stored);
