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
        return it != current.strokes.cend() && !it->links.locked && it->layer() == 1;
    });
}

bool Canvas::selectionLocked() const
{
    return std::ranges::any_of(selection, [this](int id) { return current.strokes.constFind(id)->links.locked; });
}

bool Canvas::canGroup() const
{
    if (selection.size() < 2)
        return false;
    const auto &first = current.strokes.constFind(*selection.cbegin())->links;
    return std::ranges::any_of(selection, [&](int id) {
        const auto &links = current.strokes.constFind(id)->links;
        return (!first.group || first.group != links.group) && (!first.node || first.node != links.node);
    });
}

bool Canvas::canUngroup() const
{
    return std::ranges::any_of(selection, [this](int id) { return current.strokes.constFind(id)->links.group != 0; });
}

QString Canvas::groupSelection(bool group)
{
    if (!editable())
        return "This document is read-only.";
    if (writing() || selectionLocked() || !(group ? canGroup() : canUngroup()))
        return "Select unlocked objects first.";
    auto objects = selectedStrokes();
    const int key = group ? LinkIds(current).take() : 0;
    for (auto &s : objects)
        s.links.group = key;
    return replaceSelection(std::move(objects));
}

QString Canvas::lockSelection(bool locked)
{
    if (!editable())
        return "This document is read-only.";
    if (writing() || !hasSelection())
        return "Finish selecting objects first.";
    if (locked == selectionLocked())
        return {};
    auto objects = selectedStrokes();
    for (auto &s : objects)
        s.links.locked = locked;
    return replaceSelection(std::move(objects));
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
    previewConnections();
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
    else if (selectionLocked())
        issue = "Unlock the selection first.";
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
    clearPreview();
    moving = false;
    drag = {};
    angle = 0;
    fits = true;
    updateConnections(turned);
    issue = replaceSelection(std::move(turned));
    if (rotating())
        setInput(None);
    return issue;
}

void Canvas::cancelTransform()
{
    if (!moving)
        return;
    clearPreview();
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
    if (selectionLocked())
        return "Unlock the selection first.";
    QMap<int, Stroke> scaled;
    const auto error = scaleSelection(current, selection, factor, scaled);
    if (!error.isEmpty() || scaled.isEmpty())
        return error;
    updateConnections(scaled);
    return replaceSelection(std::move(scaled));
}

QString Canvas::replaceSelection(QMap<int, Stroke> replacements)
{
    PageEdit edit;
    edit.after = std::move(replacements);
    if (std::ranges::any_of(std::as_const(edit.after), [](const Stroke &s) {
            return s.isText() || s.isImage() || s.links != Stroke::Links{};
        })) {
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
        if (!selection.contains(it.key()))
            continue;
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
        previewConnections();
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
            clearPreview();
            updateConnections(moved);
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
        int layer = -1;
        for (auto it = current.strokes.cend(); it != current.strokes.cbegin();) {
            --it;
            const auto &s = it.value();
            if (tap ? s.layer() <= layer || !s.hit(point, point, 4) : !enclosed(s))
                continue;
            if (tap) {
                selection.clear();
                layer = s.layer();
            }
            selection.insert(it.key());
            if (tap && layer == 2)
                break;
        }
        if (tap && selection.isEmpty())
            if (const int id = containerAt(point))
                selection.insert(id);
        lasso.clear();
        expandSelection();
    }
    emit selectionChanged();
}

void Canvas::expandSelection()
{
    QSet<int> groups, nodes;
    for (int id : std::as_const(selection)) {
        const auto &links = current.strokes.constFind(id)->links;
        if (links.group)
            groups.insert(links.group);
        if (links.node)
            nodes.insert(links.node);
    }
    if (!groups.isEmpty() || !nodes.isEmpty()) {
        for (const auto &[id, s] : std::as_const(current.strokes).asKeyValueRange())
            if (groups.contains(s.links.group) || nodes.contains(s.links.node))
                selection.insert(id);
    }
    box = {};
    for (int id : std::as_const(selection))
        box |= current.strokes.constFind(id)->footprint().adjusted(-3, -3, 3, 3);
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
    if (!editable() || !hasSelection() || writing() || selectionLocked())
        return false;
    PageEdit edit;
    edit.before = selectedStrokes();
    QSet<int> removed;
    for (const auto &s : std::as_const(edit.before))
        if (s.links.node && s.isContainer())
            removed.insert(s.links.node);
    disconnectNodes(edit, removed);
    if (!record(edit).isEmpty())
        return false;
    applyHistoryEdit(edit, false);
    return true;
}
