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
    bool renumbered = false; // Stored IDs must be replaced on the next successful edit.
    QByteArray metadata;
    QByteArray raster;
    QJsonObject paper;
    int reduction = 1;
    QSize documentSize() const { return background.size() * reduction; }

    // Leave room for cuts without renumbering later strokes in undo and replay.
    static constexpr int idStride = 8;
    void spaceStrokeIds()
    {
        QMap<int, Stroke> spaced;
        for (auto it = strokes.cbegin(); it != strokes.cend(); ++it)
            spaced.insert(spaced.constEnd(), int(spaced.size() + 1) * idStride, *it);
        strokes.swap(spaced);
    }
};
