#include "page/objects/paint.h"

void paintObjects(QPainter &painter, const QMap<int, Stroke> &strokes, QRectF clip)
{
    paintObjects(painter, strokes, clip, {});
}

void paintObjects(QPainter &painter, const QMap<int, Stroke> &strokes, QRectF clip, std::stop_token stop)
{
    for (int layer = 0; layer < 3; ++layer)
        for (const auto &stroke : strokes) {
            if (stop.stop_requested())
                return;
            const auto r = stroke.maxRadius;
            if (stroke.layer() == layer && (clip.isEmpty() || clip.intersects(stroke.bounds.adjusted(-r, -r, r, r))))
                stroke.paint(painter);
        }
}
