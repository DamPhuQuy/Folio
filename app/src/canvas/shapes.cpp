#include "canvas/canvas.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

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
    } else {
        kind = "line";
        add(anchor);
        add(point);
        if (selected == Arrow && length > 1) {
            kind = "arrow";
            const auto head = delta * std::min(0.3, 26.0 / length);
            const auto wing = QPointF(-head.y(), head.x()) * 0.5;
            add(point - head + wing);
            add(point);
            add(point - head - wing);
        }
    }
    stroke.object = {{"kind", kind}, {"fill", false}};
    current.strokes[nextId] = std::move(stroke);
    rebuild.insert(nextId);
    dirty.insert(nextId);
}
