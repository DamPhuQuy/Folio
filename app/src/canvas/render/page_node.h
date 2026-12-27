#pragma once

#include "canvas/render/stroke_node.h"
#include <QMap>
#include <QSGClipNode>
#include <QSGImageNode>

struct PageNode final : QSGNode {
    QSGImageNode *paper = nullptr;
    QSGClipNode *tip = nullptr;
    QMap<QPair<int, int>, StrokeNode *> nodes;

    // A persistent clip keeps the growing stroke in its own Qt Quick batch.
    // Its position in the tree puts it above settled ink and below text.
    void setPageRect(QRectF rect)
    {
        if (!tip) {
            tip = new QSGClipNode;
            tip->setGeometry(new QSGGeometry(QSGGeometry::defaultAttributes_Point2D(), 4));
            tip->setFlag(OwnsGeometry);
            tip->setIsRectangular(true);
            appendChildNode(tip);
        }
        if (tip->clipRect() != rect) {
            QSGGeometry::updateRectGeometry(tip->geometry(), rect);
            tip->setClipRect(rect);
            tip->markDirty(DirtyGeometry);
        }
    }

    StrokeNode *stroke(int layer, int id, bool live)
    {
        const auto key = qMakePair(layer, id);
        auto *&node = nodes[key];
        if (!node)
            node = new StrokeNode;
        if (live) {
            if (!node->parent())
                tip->appendChildNode(node);
        } else if (node->parent() != this) {
            if (node->parent())
                tip->removeChildNode(node);
            const auto next = nodes.upperBound(key);
            QSGNode *sibling = next == nodes.cend() ? nullptr : next.value();
            if (tip && layer == 1 && (!sibling || next.key().first == 2 || sibling->parent() == tip))
                sibling = tip;
            if (sibling)
                insertChildNodeBefore(node, sibling);
            else
                appendChildNode(node);
        }
        return node;
    }

    void remove(int id)
    {
        for (int layer = 0; layer < 3; ++layer)
            delete nodes.take({layer, id});
    }
};
