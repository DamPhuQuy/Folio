#include "canvas/canvas.h"
#include "canvas/render/base_layer.h"
#include "page/editing/selection.h"

#include <algorithm>
#include <utility>

QString Canvas::resizeSelection(qreal factor)
{
    if (!editable())
        return "This document is read-only.";
    if (!hasSelection() || writing())
        return {};
    PageEdit edit;
    const auto error = scaleSelection(current, selection, factor, edit.after);
    if (!error.isEmpty() || edit.after.isEmpty())
        return error;
    box = {};
    for (auto it = edit.after.cbegin(); it != edit.after.cend(); ++it) {
        edit.before.insert(it.key(), current.strokes.value(it.key()));
        const auto r = it->maxRadius + 3;
        box |= it->bounds.adjusted(-r, -r, r, r);
    }
    apply(edit, false);
    if (const auto issue = commit(std::move(edit)); !issue.isEmpty())
        return issue;
    emit selectionChanged();
    return {};
}

void Canvas::clearSelection()
{
    if (selected == Select && !erasing)
        setInput(None);
    if (moving) {
        for (int id : std::as_const(selection))
            invalidate(id);
        update();
    }
    moving = false;
    drag = {};
    selection.clear();
    lasso.clear();
    box = {};
    emit selectionChanged();
}

void Canvas::dragSelection(QPointF point)
{
    if (moving) {
        drag = point - anchor;
        drag.setX(std::clamp(drag.x(), std::min(0., -box.left()), std::max(0., width() - box.right())));
        drag.setY(std::clamp(drag.y(), std::min(0., -box.top()), std::max(0., height() - box.bottom())));
        baseLayer->refreshInk();
        update();
    } else if (!lasso.isEmpty()) {
        if ((point - lasso.constLast()).manhattanLength() * scale() < 2)
            return;
        lasso.append(point);
    } else {
        box = QRectF(anchor, point).normalized();
    }
    emit selectionChanged();
}

void Canvas::finishSelection(QPointF point)
{
    dragSelection(point);
    if (moving) {
        moving = false;
        if (drag.isNull()) {
            for (int id : std::as_const(selection))
                invalidate(id);
            update();
        } else {
            PageEdit edit;
            for (int id : std::as_const(selection)) {
                auto stroke = current.strokes.value(id);
                edit.before.insert(id, stroke);
                stroke.bounds.translate(drag);
                for (auto &sample : stroke.samples)
                    sample.point += drag;
                edit.after.insert(id, std::move(stroke));
            }
            box.translate(drag);
            drag = {};
            apply(edit, false);
            commit(std::move(edit));
        }
    } else {
        // A loop can finish at the exact spot where the pen touched down.
        const auto extent = lasso.boundingRect();
        const bool tap = lasso.isEmpty() ? (point - anchor).manhattanLength() < 5
                                         : (extent.width() + extent.height()) * scale() < 5;
        const auto enclosed = [&](const Stroke &s) {
            if (lasso.isEmpty())
                return box.contains(s.bounds.topLeft()) && box.contains(s.bounds.bottomRight());
            if (lasso.size() < 3 || !extent.intersects(s.bounds.adjusted(-1, -1, 1, 1)))
                return false;
            if (!s.picture.isNull()) {
                const auto &b = s.bounds;
                for (auto x : {b.left(), b.center().x(), b.right()})
                    for (auto y : {b.top(), b.center().y(), b.bottom()})
                        if (lasso.containsPoint({x, y}, Qt::OddEvenFill))
                            return true;
                return false;
            }
            return std::any_of(s.samples.cbegin(), s.samples.cend(), [&](const Sample &sample) {
                return lasso.containsPoint(sample.point, Qt::OddEvenFill);
            });
        };
        QRectF selectedBounds;
        int layer = -1;
        for (auto it = current.strokes.cend(); it != current.strokes.cbegin();) {
            --it;
            const auto &s = it.value();
            if (tap ? s.layer() <= layer || !s.hit(point, point, 4) : !enclosed(s))
                continue;
            if (tap) {
                selection.clear();
                selectedBounds = {};
                layer = s.layer();
            }
            selection.insert(it.key());
            const qreal r = s.maxRadius + 3;
            selectedBounds |= s.bounds.adjusted(-r, -r, r, r);
            if (tap && layer == 2)
                break;
        }
        lasso.clear();
        box = selectedBounds;
    }
    emit selectionChanged();
}

void Canvas::deleteSelection()
{
    if (!editable())
        return;
    if (!hasSelection() || writing())
        return;
    PageEdit edit;
    for (int id : std::as_const(selection))
        edit.before.insert(id, current.strokes.value(id));
    clearSelection();
    apply(edit, false);
    commit(std::move(edit));
}
