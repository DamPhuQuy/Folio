#pragma once

#include "ink/stroke.h"
#include <QImage>
#include <QJsonObject>
#include <QMap>

// The canvas uses four units per millimetre. A Letter PNG is 2500 pixels wide.
constexpr qreal pageScale = 4.0 * 25.4 * 8.5 / 2500.0;
// Text and image origins are stored in document pixels, limited to ±1,000,000.
constexpr qreal canvasRadius = 1'000'000 * pageScale;
constexpr QRectF canvasArea(-canvasRadius, -canvasRadius, 2 * canvasRadius, 2 * canvasRadius);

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
    bool isCanvas() const { return paper[QLatin1StringView("size")] == QLatin1StringView("canvas"); }
    QRectF contentBounds() const
    {
        QRectF bounds;
        for (const auto &stroke : strokes)
            bounds |= stroke.footprint();
        return bounds;
    }
    QRectF outputBounds() const
    {
        if (!isCanvas())
            return QRectF({}, QSizeF(documentSize()) * pageScale);
        const auto bounds = contentBounds();
        // Five millimetres around all marks, independent of the current viewport.
        return bounds.isEmpty() ? QRectF(0, 0, 1000, 750) : bounds.adjusted(-20, -20, 20, 20);
    }

    // Leave room for cuts without renumbering later strokes in undo history.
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
};
