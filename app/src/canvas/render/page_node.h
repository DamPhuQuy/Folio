#pragma once

#include "canvas/render/stroke_node.h"
#include "page/page.h"
#include <QMap>
#include <QSGClipNode>
#include <QSGImageNode>
#include <utility>

struct PageNode final : QSGNode {
    struct Clip final : QSGClipNode {
        QSGGeometry quad{QSGGeometry::defaultAttributes_Point2D(), 4};

        explicit Clip(QRectF rect)
        {
            setGeometry(&quad);
            setIsRectangular(true);
            resize(rect);
        }

        void resize(QRectF rect)
        {
            QSGGeometry::updateRectGeometry(&quad, rect);
            setClipRect(rect);
            markDirty(DirtyGeometry);
        }
    };

    QSGImageNode *paper = nullptr;
    int paperWidth = 0;
    Clip *tip = nullptr;
    QRectF pageRect;
    QMap<int, Clip *> batches;
    QMap<QPair<int, int>, StrokeNode *> nodes;

    // Isolate the growing stroke and limit how much cached geometry Qt rebatches after a cut.
    static int batch(int id) { return (id - 1) / (64 * Page::idStride); }

    void setPageRect(QRectF rect, bool behind)
    {
        if (!behind && !tip) {
            tip = new Clip(rect);
            appendChildNode(tip);
        } else if (rect != pageRect) {
            if (tip)
                tip->resize(rect);
            for (auto *clip : std::as_const(batches))
                clip->resize(rect);
        }
        pageRect = rect;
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
        } else if (!node->parent() || node->parent() == tip) {
            if (node->parent())
                tip->removeChildNode(node);
            const auto next = nodes.upperBound(key);
            QSGNode *sibling = next == nodes.cend() ? nullptr : next.value();
            QSGNode *parent = this;
            if (!tip && layer == 1) {
                auto *&clip = batches[batch(id)];
                if (!clip) {
                    clip = new Clip(pageRect);
                    if (sibling)
                        insertChildNodeBefore(clip, sibling->parent());
                    else
                        appendChildNode(clip);
                }
                parent = clip;
            } else if (tip && layer == 1 && (!sibling || next.key().first == 2)) {
                sibling = tip;
            } else if (sibling && sibling->parent() != this) {
                sibling = sibling->parent();
            }
            if (sibling && sibling->parent() == parent)
                parent->insertChildNodeBefore(node, sibling);
            else
                parent->appendChildNode(node);
        }
        return node;
    }

    void remove(int id)
    {
        for (int layer = 0; layer < 3; ++layer)
            delete nodes.take({layer, id});
        if (auto *clip = batches.value(batch(id)); clip && !clip->firstChild())
            delete batches.take(batch(id));
    }
};
