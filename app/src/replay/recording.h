#pragma once

#include "ink/stroke.h"
#include <QMap>

struct Page;

struct Recording {
    struct Frame {
        int delay;
        QMap<int, Stroke> changed;
        QList<int> removed;
        bool apply(QMap<int, Stroke> &strokes, bool decode = true) const;
    };

    QMap<int, Stroke> initial;
    QList<Frame> frames;

    void reset(const QMap<int, Stroke> &strokes = {});
    bool begin(QMap<int, Stroke> &shown) const;
    bool capture(const QMap<int, Stroke> &before, const QMap<int, Stroke> &after, qint64 elapsedMs);
    QByteArray encode(const Page &page) const;
};

QByteArrayView replayGif(QByteArrayView metadata, bool &stored);
