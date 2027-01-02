#include "canvas/canvas.h"
#include "ink/path.h"
#include "page/editing/selection.h"

#include <QLineF>
#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

static void arrowPath(Stroke &arrow, QPointF start, QPointF end, qreal radius)
{
    const auto delta = end - start;
    const auto length = std::hypot(delta.x(), delta.y());
    if (length <= 1e-6)
        return;
    const auto head = delta * std::min(0.3, 26.0 / length);
    const auto wing = QPointF(-head.y(), head.x()) * 0.5;
    arrow.samples.clear();
    for (auto p : {start, end, end - head + wing, end, end - head - wing})
        arrow.appendExact(p, radius);
}

void Canvas::drawShape(QPointF point)
{
    Stroke stroke;
    stroke.color = inkColor();
    const auto radius = penRadius(widthMm(), false, 1);
    const auto add = [&](QPointF p) { stroke.appendExact(p, radius); };
    const QRectF rect = QRectF(anchor, point).normalized();
    const auto delta = point - anchor;
    const qreal length = std::hypot(delta.x(), delta.y());
    QString kind;
    if (selected == Rectangle && !rect.isEmpty()) {
        kind = "rectangle";
        for (auto p : {rect.topLeft(), rect.topRight(), rect.bottomRight(), rect.bottomLeft(), rect.topLeft()})
            add(p);
    } else if (selected == Ellipse && !rect.isEmpty()) {
        kind = "ellipse";
        for (int i = 0; i <= 64; ++i) {
            const auto a = i * std::numbers::pi / 32;
            add(rect.center() + QPointF(rect.width() * std::cos(a), rect.height() * std::sin(a)) / 2);
        }
    } else if (selected == Arrow && length > 1) {
        kind = "arrow";
        arrowPath(stroke, anchor, point, radius);
    } else {
        kind = "line";
        add(anchor);
        add(point);
    }
    stroke.object = {{"kind", kind}, {"fill", false}};
    current.strokes[nextId] = std::move(stroke);
    rebuild.insert(nextId);
    dirty.insert(nextId);
}

// Intersect the actual outline, including rectangles and ellipses rotated after drawing.
static QPointF edge(const Stroke &shape, QPointF toward, QPointF fallback)
{
    QLineF ray(shape.bounds.center(), toward);
    if (ray.isNull())
        return fallback;
    ray.setLength(shape.bounds.width() + shape.bounds.height() + 1);
    QPointF hit;
    for (qsizetype i = 1; i < shape.samples.size(); ++i) {
        QLineF side(shape.samples.at(i - 1).point, shape.samples.at(i).point);
        if (ray.intersects(side, &hit) == QLineF::BoundedIntersection)
            return hit;
    }
    return fallback;
}

static void connectArrow(Stroke &arrow, const Stroke *from, const Stroke *to)
{
    const auto start = arrow.samples.at(0).point, end = arrow.samples.at(1).point;
    arrowPath(arrow, from ? edge(*from, to ? to->bounds.center() : end, start) : start,
              to ? edge(*to, from ? from->bounds.center() : start, end) : end, arrow.maxRadius);
}

void Canvas::bindArrow(Stroke &arrow)
{
    if (arrow.samples.size() < 2)
        return;
    int from = 0, to = 0;
    qreal start = 12 / scale(), end = start;
    for (const auto &[id, s] : std::as_const(current.strokes).asKeyValueRange()) {
        if (!s.isContainer())
            continue;
        const auto near = [&](QPointF point, qreal &distance, int &target) {
            const auto r = distance + s.maxRadius;
            if (!s.bounds.adjusted(-r, -r, r, r).contains(point))
                return;
            for (qsizetype i = 1; i < s.samples.size(); ++i) {
                const auto d = std::sqrt(Ink::distanceSquared(point, s.samples.at(i - 1).point,
                                                              s.samples.at(i).point)) - s.maxRadius;
                if (d <= distance) {
                    distance = d;
                    target = id;
                }
            }
        };
        near(arrow.samples.at(0).point, start, from);
        near(arrow.samples.at(1).point, end, to);
    }
    if (from == to)
        return;
    LinkIds keys(current);
    const auto attach = [&](int id, int &key) -> const Stroke * {
        if (!id)
            return nullptr;
        auto &shape = current.strokes[id];
        if (!shape.links.node) {
            pending.before.insert(id, shape);
            shape.links.node = keys.take();
            pending.after.insert(id, shape);
        }
        key = shape.links.node;
        return &shape;
    };
    const auto *a = attach(from, arrow.links.start);
    const auto *b = attach(to, arrow.links.end);
    connectArrow(arrow, a, b);
}

void Canvas::disconnectNodes(PageEdit &edit, const QSet<int> &nodes) const
{
    if (nodes.isEmpty())
        return;
    for (const auto &[id, s] : current.strokes.asKeyValueRange()) {
        if (!edit.before.contains(id) && (nodes.contains(s.links.node) || nodes.contains(s.links.start)
                                          || nodes.contains(s.links.end))) {
            edit.before.insert(id, s);
            edit.after.insert(id, s);
        }
    }
    for (auto &s : edit.after) {
        if (nodes.contains(s.links.node))
            s.links.node = 0;
        if (nodes.contains(s.links.start))
            s.links.start = 0;
        if (nodes.contains(s.links.end))
            s.links.end = 0;
    }
}

void Canvas::updateConnections(QMap<int, Stroke> &replacements) const
{
    QSet<int> moved;
    for (const auto &s : std::as_const(replacements))
        if (s.links.node && s.isContainer())
            moved.insert(s.links.node);
    for (auto &s : replacements) {
        if ((s.links.start || s.links.end) && !moved.contains(s.links.start) && !moved.contains(s.links.end))
            s.links.start = s.links.end = 0;
    }
    if (moved.isEmpty())
        return;
    QHash<int, Stroke> shapes;
    for (const auto &[id, s] : current.strokes.asKeyValueRange())
        if (s.links.node && s.isContainer())
            shapes.insert(s.links.node, replacements.value(id, s));
    const auto shape = [&](int key) -> const Stroke * {
        const auto it = shapes.constFind(key);
        return it == shapes.cend() ? nullptr : &*it;
    };
    for (const auto &[id, s] : current.strokes.asKeyValueRange()) {
        if (s.isText() && s.links.node && replacements.contains(id)) {
            if (const auto *owner = shape(s.links.node))
                replacements[id].bounds.moveCenter(owner->bounds.center());
        }
        if (!moved.contains(s.links.start) && !moved.contains(s.links.end))
            continue;
        auto arrow = replacements.value(id, s);
        if (arrow.links.locked) {
            if (moved.contains(arrow.links.start))
                arrow.links.start = 0;
            if (moved.contains(arrow.links.end))
                arrow.links.end = 0;
        } else {
            connectArrow(arrow, shape(arrow.links.start), shape(arrow.links.end));
        }
        replacements.insert(id, std::move(arrow));
    }
}

void Canvas::previewConnections()
{
    if (selection.size() == current.strokes.size())
        return;
    QMap<int, Stroke> preview;
    const auto transform = selectionTransform();
    for (int id : std::as_const(selection)) {
        const auto &s = *current.strokes.constFind(id);
        if (!((s.links.node && s.isContainer()) || s.links.start || s.links.end))
            continue;
        auto moved = s;
        moved.bounds = transform.mapRect(s.bounds);
        for (auto &sample : moved.samples)
            sample.point = transform.map(sample.point);
        preview.insert(id, std::move(moved));
    }
    if (preview.isEmpty())
        return;
    updateConnections(preview);
    preview.removeIf([](auto it) { return !(it->links.start || it->links.end) || it->links.locked; });
    arrowPreview = std::move(preview);
    for (auto it = arrowPreview.cbegin(); it != arrowPreview.cend(); ++it)
        invalidate(it.key());
}

void Canvas::clearPreview()
{
    for (auto it = arrowPreview.cbegin(); it != arrowPreview.cend(); ++it)
        invalidate(it.key());
    arrowPreview.clear();
}
