#pragma once

#include "page/limits.h"
#include "ink/stroke.h"

struct ObjectBudget {
    int images = 40;
    qsizetype chars = 32 * 1024 * 1024;
    qint64 pixels = PageLimits::maxPixels;

    bool takeImage(qsizetype length)
    {
        --images;
        chars -= length;
        return images >= 0 && chars >= 0;
    }

    bool take(QSize size)
    {
        if (size.isEmpty() || size.width() > 16384 || size.height() > 16384)
            return false;
        pixels -= qint64(size.width()) * size.height();
        return pixels >= 0;
    }

    bool take(const Stroke &stroke)
    {
        if (stroke.isImage() && !takeImage(stroke.object["data"].toString().size()))
            return false;
        if (!stroke.picture.isNull())
            return take(stroke.picture.size());
        // The scene graph rasterises filled shapes at twice their logical size.
        return !stroke.object["fill"].toBool() || take((stroke.bounds.size() * 2).toSize().expandedTo({1, 1}));
    }
};

QImage textImage(const QJsonObject &entry, QColor color, ObjectBudget &budget);
bool readObject(Stroke &stroke, const QJsonObject &entry, ObjectBudget &budget);
