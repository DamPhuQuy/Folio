#include "canvas/canvas.h"
#include "canvas/render/base_layer.h"
#include "page/editing/selection.h"

#include <algorithm>
#include <cmath>
#include <utility>

static QTransform turnAround(QPointF pivot, qreal degrees)
{
    QTransform turn;
    turn.translate(pivot.x(), pivot.y());
    turn.rotate(degrees);
    turn.translate(-pivot.x(), -pivot.y());
    return turn;
}

QTransform Canvas::selectionTransform() const
{
    return turnAround(box.center(), angle) * QTransform::fromTranslate(drag.x(), drag.y());
}

bool Canvas::canRotate() const
{
    return hasSelection() && std::ranges::all_of(selection, [this](int id) {
        const auto it = current.strokes.constFind(id);
        return it != current.strokes.cend() && it->layer() == 1;
    });
}

bool Canvas::beginRotation()
{
    if (writing() || !editable() || !canRotate())
        return false;
    baseLayer->cacheTimer.stop();
    moving = true;
    setInput(Rotation);
    return true;
}

void Canvas::previewRotation(qreal degrees, bool snap)
{
    if (!rotating() || !std::isfinite(degrees))
        return;
    degrees = std::remainder(degrees, 360.);
    if (snap)
        degrees = 15 * std::round(degrees / 15);
    if (degrees == angle)
        return;
    angle = degrees;
    drag = {};
    const auto turn = turnAround(box.center(), angle);
    fits = !angle || boundingRect().contains(turn.mapRect(box)) ||
           turnSelection(current, selection, turn, boundingRect(), drag).isEmpty();
    baseLayer->preview();
    update();
    emit selectionChanged();
}

QString Canvas::rotateSelection(qreal degrees)
{
    if (writing() && !rotating())
        return "Finish the current operation before rotating.";
    QString issue;
    QMap<int, Stroke> turned;
    if (!editable())
        issue = "This document is read-only.";
    else if (!std::isfinite(degrees))
        issue = "Choose a valid angle.";
    else if (const auto delta = std::remainder(degrees, 360.); !qFuzzyIsNull(delta)) {
        QPointF shift;
        issue = turnSelection(current, selection, turnAround(box.center(), delta), boundingRect(), shift, &turned);
    }
    if (turned.isEmpty()) {
        cancelTransform();
        return issue;
    }
    moving = false;
    drag = {};
    angle = 0;
    fits = true;
    issue = replaceSelection(std::move(turned));
    if (rotating())
        setInput(None);
    return issue;
}

void Canvas::cancelTransform()
{
    if (!moving)
        return;
    moving = false;
    drag = {};
    angle = 0;
    fits = true;
    for (int id : std::as_const(selection))
        invalidate(id);
    update();
    setInput(None);
    emit selectionChanged();
}

QString Canvas::resizeSelection(qreal factor)
{
    if (!editable())
        return "This document is read-only.";
    if (!hasSelection() || writing())
        return {};
    QMap<int, Stroke> scaled;
    const auto error = scaleSelection(current, selection, factor, scaled);
    if (!error.isEmpty() || scaled.isEmpty())
        return error;
    return replaceSelection(std::move(scaled));
}

QString Canvas::replaceSelection(QMap<int, Stroke> replacements)
{
    PageEdit edit;
    edit.after = std::move(replacements);
    if (std::ranges::any_of(std::as_const(edit.after), [](const Stroke &s) { return s.isText() || s.isImage(); })) {
        if (const auto error = objectIssue(edit); !error.isEmpty()) {
            for (int id : std::as_const(selection))
                invalidate(id);
            update();
            emit selectionChanged();
            return error;
        }
    }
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
    cancelTransform();
    if (tool() == Select && !erasing)
        setInput(None);
    selection.clear();
    lasso.clear();
    box = {};
    applyButton();
    emit selectionChanged();
}

void Canvas::dragSelection(QPointF point)
{
    if (moving) {
        drag = point - anchor;
        const auto area = boundingRect();
        drag.setX(std::clamp(drag.x(), std::min(0., area.left() - box.left()), std::max(0., area.right() - box.right())));
        drag.setY(std::clamp(drag.y(), std::min(0., area.top() - box.top()), std::max(0., area.bottom() - box.bottom())));
        baseLayer->preview();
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
        if (drag.isNull() || !editable()) {
            cancelTransform();
        } else {
            auto moved = selectedStrokes();
            for (auto &stroke : moved) {
                stroke.bounds.translate(drag);
                for (auto &sample : stroke.samples)
                    sample.point += drag;
            }
            moving = false;
            drag = {};
            replaceSelection(std::move(moved));
        }
        return;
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

QMap<int, Stroke> Canvas::selectedStrokes() const
{
    QMap<int, Stroke> result;
    for (int id : selection)
        result.insert(id, current.strokes.value(id));
    return result;
}

QString Canvas::insertSelection(const PageEdit &edit)
{
    // Allocate the whole group before changing the page or consuming Redo.
    auto merged = current.strokes;
    if (merged.isEmpty())
        merged = edit.after;
    else
        merged.insert(edit.after);
    QSet<int> ids;
    ids.reserve(edit.after.size());
    QRectF bounds;
    for (auto it = edit.after.cbegin(); it != edit.after.cend(); ++it) {
        ids.insert(it.key());
        const auto r = it->maxRadius + 3;
        bounds |= it->bounds.adjusted(-r, -r, r, r);
    }
    dirty.unite(ids);
    baseLayer->dirty.unite(ids);
    if (const auto error = record(edit); !error.isEmpty())
        return error;
    setTool(Select);
    clearSelection();
    current.strokes.swap(merged);
    nextId = edit.after.lastKey();
    selection = std::move(ids);
    box = bounds;
    // Keep a large paste above existing ink so its texture can move independently.
    if (!merged.isEmpty() && selection.size() >= cacheThreshold &&
        std::ranges::all_of(edit.after, [](const Stroke &s) { return s.layer() == 1; })) {
        baseLayer->groupStart = edit.after.firstKey();
        baseLayer->lastInkId = nextId;
        baseLayer->replaced = replaced = true;
        refreshLayer();
    }
    baseLayer->refreshInk();
    update();
    scheduleCache();
    emit selectionChanged();
    emit editApplied(edit.before, edit.after);
    emit historyChanged();
    emit edited();
    return {};
}

bool Canvas::deleteSelection()
{
    if (!editable() || !hasSelection() || writing())
        return false;
    PageEdit edit;
    edit.before = selectedStrokes();
    if (!record(edit).isEmpty())
        return false;
    applyHistoryEdit(edit, false);
    return true;
}
