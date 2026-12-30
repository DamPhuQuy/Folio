#pragma once

#include "canvas/canvas.h"

class Canvas::BaseLayer : public QQuickItem {
public:
    explicit BaseLayer(Canvas *canvas);
    void updatePolish() override;
    void preview();
    void refreshInk()
    {
        if (transformed) {
            transformed->setRotation(0);
            transformed->setPosition({});
            transformed = nullptr;
        }
        if (tileSide || groupStart)
            polish();
        update();
    }

    QSGNode *updatePaintNode(QSGNode *old, UpdatePaintNodeData *) override
    {
        auto *canvas = static_cast<Canvas *>(parentItem());
        return canvas->baseLayer == this ? canvas->syncPage(old, true) : old;
    }

    bool containsStroke(int id, const Stroke &stroke) const
    {
        // Pictures stay below all ink and text stays above even the newest stroke.
        return stroke.isImage() || (id <= lastInkId && !stroke.isText());
    }

    QTimer cacheTimer;
    QPointer<BaseLayer> retiring;
    QHash<QPoint, InkTile *> tiles;
    int tileSide = 0;
    bool firstCachedContact = false;
    int lastInkId = 0;
    int groupStart = 0;
    QPointer<QQuickItem> transformed;
    bool replaced = false;
    QSet<int> dirty;
};
