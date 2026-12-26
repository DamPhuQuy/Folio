#pragma once

#include "canvas/canvas.h"

class Canvas::BaseLayer : public QQuickItem {
public:
    explicit BaseLayer(Canvas *canvas);

    QSGNode *updatePaintNode(QSGNode *old, UpdatePaintNodeData *) override
    {
        return static_cast<Canvas *>(parentItem())->syncPage(old, true);
    }

    bool containsStroke(int id, const Stroke &stroke) const
    {
        // Pictures stay below all ink and text stays above even the newest stroke.
        return stroke.isImage() || (id <= lastInkId && !stroke.isText());
    }

    QTimer cacheTimer;
    int lastInkId = 0;
    int paperWidth = 0;
    bool replaced = false;
    QSet<int> dirty;
};
