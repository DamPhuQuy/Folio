#include "canvas/canvas.h"
#include "canvas/base_layer.h"
#include "canvas/laser_trail.h"
#include "canvas/stencil.h"

#include <algorithm>
#include <optional>
#include <utility>

void Canvas::setInput(Input source)
{
    const auto before = std::exchange(active, source);
    if (source == None) {
        erasing = false;
        if (stencil)
            stencil->release();
    }
    if (source == Tablet || before == Tablet)
        updateCursor();
}

void Canvas::begin(Input source, QPointF point, qreal pressure, quint64 timestamp, bool eraserTip)
{
    if (!editable())
        return;
    baseLayer->cacheTimer.stop();
    if (eraserTip)
        clearSelection();
    previous = point;
    erasing = selected == Eraser || eraserTip;
    setInput(source);
    anchor = point;
    if (selected == Laser && !erasing) {
        if (!laser)
            laser = new LaserTrail(this);
        laser->begin(point);
        return;
    }
    if (selected == Text && !erasing)
        return;
    if (selected == Select && !erasing) {
        moving = hasSelection() && box.contains(point);
        if (!moving) {
            selection.clear();
            box = QRectF(point, point);
            if (lassoMode)
                lasso.append(point);
            emit selectionChanged();
        }
        return;
    }
    if (!erasing) {
        if (stencil && !shapeTool()) {
            stencil->press(point);
            if (stencil->dragging())
                return;
        }
        nextId += idStride;
        auto &stroke = current.strokes[nextId];
        stroke.color = inkColor();
        if (selected == Highlighter)
            stroke.color.setAlphaF(0.24);
    }
    move(point, pressure, timestamp);
}

void Canvas::eraseTo(QPointF point)
{
    PageEdit step;
    int dest = 0;
    for (auto it = current.strokes.cbegin(); it != current.strokes.cend(); ++it) {
        const int id = it.key();
        std::optional<QList<Stroke>> pieces;
        if (segmentEraser) {
            pieces = it->cut(previous, point, eraserRadius);
        } else if (it->picture.isNull() && it->hit(previous, point, eraserRadius)) {
            pieces.emplace();
        }

        // Ids set the paint order. Shift later strokes only until a free slot fits the split.
        if (!pieces && dest <= id)
            continue;
        step.before.insert(id, *it);
        dest = std::max(dest, id);
        if (pieces) {
            for (const auto &part : std::as_const(*pieces))
                step.after.insert(dest++, part);
        } else {
            step.after.insert(dest++, *it);
        }
    }
    if (step.before.isEmpty())
        return;
    // The gesture may cut a fragment it created in an earlier event.
    for (auto it = step.before.cbegin(); it != step.before.cend(); ++it)
        if (!pending.after.remove(it.key()))
            pending.before.insert(it.key(), *it);
    for (auto it = step.after.cbegin(); it != step.after.cend(); ++it)
        pending.after.insert(it.key(), it.value());
    nextId = std::max(nextId, dest - 1);
    apply(step, false);
}

void Canvas::move(QPointF point, qreal pressure, quint64 timestamp)
{
    if (erasing) {
        eraseTo(point);
    } else if (selected == Laser) {
        laser->add(point);
    } else if (stencil && stencil->dragging()) {
        stencil->drag(point);
    } else if (stencil && stencil->snapping()) {
        stencil->draw(current.strokes[nextId], point, widthMm(), selected == Calligraphy, pressure);
        dirty.insert(nextId);
    } else if (selected == Select) {
        dragSelection(point);
    } else if (shapeTool()) {
        drawShape(point);
    } else if (selected == Text) {
        return;
    } else {
        auto &stroke = current.strokes[nextId];
        // Pressure reports and tiny tablet jitter must not pin a corner or restart the settling timer.
        if (active == Tablet && selected == Calligraphy && !stroke.samples.isEmpty() &&
            (point - previous).manhattanLength() < 0.1) {
            if (pressure != previousPressure) {
                const auto tip = stroke.samples.constLast().point;
                stroke.follow(tip, tip, widthMm(), 0, true, pressure);
                previousPressure = pressure;
                dirty.insert(nextId);
                update();
            }
            return;
        }
        // Use a nominal 200 Hz interval for events without distinct timestamps.
        const auto elapsed = timestamp > previousTime ? timestamp - previousTime : 5;
        stroke.follow(previous, point, widthMm(), elapsed, selected == Calligraphy, pressure);
        previousPressure = pressure;
        if (stroke.samples.constLast().point != point)
            settleTimer.start(18);
        else
            settleTimer.stop();
        dirty.insert(nextId);
    }
    previous = point;
    previousTime = timestamp;
    if (!dirty.isEmpty())
        update();
}

void Canvas::settleTip(QPointF point)
{
    auto &stroke = current.strokes[nextId];
    if (stroke.samples.constLast().point != point) {
        stroke.append(point, stroke.samples.constLast().radius, previousPressure);
        dirty.insert(nextId);
        update();
    }
}

void Canvas::finish(QPointF point, qreal pressure, quint64 timestamp)
{
    if (selected == Laser && !erasing) {
        laser->finish(point);
        setInput(None);
        return;
    }
    if (stencil && stencil->dragging()) {
        if (point != previous)
            stencil->drag(point);
        setInput(None);
        return;
    }
    if (selected == Text && !erasing) {
        setInput(None);
        for (auto it = current.strokes.cend(); it != current.strokes.cbegin();) {
            --it;
            if (it->isText() && it->bounds.contains(anchor)) {
                emit textRequested(it.key(), it->bounds.topLeft(), it->object);
                return;
            }
        }
        emit textRequested(0, anchor, {});
        return;
    }
    if (selected == Select && !erasing) {
        setInput(None);
        finishSelection(point);
        return;
    }
    if (erasing) {
        if (point != previous)
            move(point, 0, previousTime);
    } else if (shapeTool()) {
        if ((point - anchor).manhattanLength() < 2) {
            const QPointF half(55, selected == Line || selected == Arrow ? 0 : 34);
            point = anchor + half;
            anchor -= half;
        }
        drawShape(point);
        update();
        pending.after.insert(nextId, current.strokes.value(nextId));
    } else {
        if (stencil && stencil->snapping()) {
            if (point != previous)
                move(point, pressure, timestamp);
        } else {
            if (selected == Calligraphy && point != previous)
                move(point, pressure, timestamp);
            settleTimer.stop();
            if (point != previous)
                settleTip(previous);
            settleTip(point);
        }
        pending.after.insert(nextId, current.strokes.value(nextId));
        // Retire the live pen batch or commit the last translucent tiles on lift.
        dirty.insert(nextId);
        update();
    }
    setInput(None);
    commit(std::exchange(pending, {}));
}

void Canvas::finishStroke()
{
    if (writing())
        finish(previous);
}

void Canvas::cancel()
{
    if (active == None)
        return;
    if (selected == Laser && !erasing)
        laser->clear();
    if (((selected == Text || selected == Laser) && !erasing) || (stencil && stencil->dragging())) {
        setInput(None);
        return;
    }
    if (selected == Select && !erasing) {
        clearSelection();
        return;
    }
    settleTimer.stop();
    if (!erasing)
        pending.after.insert(nextId, current.strokes.value(nextId));
    apply(pending, true);
    pending = {};
    setInput(None);
}
