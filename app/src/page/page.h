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
    QByteArray metadata;
    QByteArray raster;
    QJsonObject paper;
    int reduction = 1;
    QSize documentSize() const { return background.size() * reduction; }
};
