#pragma once

#include "ink/stroke.h"
#include <QImage>
#include <QJsonObject>
#include <QMap>

// The canvas uses four units per millimetre. A Letter PNG is 2500 pixels wide.
constexpr qreal pageScale = 4.0 * 25.4 * 8.5 / 2500.0;

struct Page {
    QImage background;
    QMap<int, Stroke> strokes;
    bool flattened = false;
    int packedCount = 0; // The first N canvas IDs still map to 1..N in an older file.
    QByteArray metadata;
    QByteArray raster;
    QJsonObject paper;
    int reduction = 1;
    QSize documentSize() const { return background.size() * reduction; }

    // Leave room for cuts without renumbering later strokes in undo and replay.
    static constexpr int idStride = 8;
    void spaceStrokeIds(int count)
    {
        QMap<int, Stroke> spaced;
        for (auto it = strokes.cbegin(); it != strokes.cend(); ++it) {
            const int key = spaced.size() < count ? int(spaced.size() + 1) * idStride : it.key();
            spaced.insert(spaced.constEnd(), key, *it);
        }
        strokes.swap(spaced);
    }

    void restorePackedIds()
    {
        if (!packedCount)
            return;
        QMap<int, Stroke> stored;
        for (auto it = strokes.cbegin(); it != strokes.cend(); ++it) {
            const int key = it.key() <= packedCount * idStride ? it.key() / idStride : it.key();
            stored.insert(stored.constEnd(), key, *it);
        }
        strokes.swap(stored);
        packedCount = 0;
    }
};
