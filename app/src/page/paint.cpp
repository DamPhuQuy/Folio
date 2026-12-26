#include "page/paint.h"

void paintObjects(QPainter &painter, const QMap<int, Stroke> &strokes, QRectF clip)
{
    for (int layer = 0; layer < 3; ++layer)
        for (const auto &stroke : strokes) {
            const auto r = stroke.maxRadius;
            if (stroke.layer() == layer && (clip.isEmpty() || clip.intersects(stroke.bounds.adjusted(-r, -r, r, r))))
                stroke.paint(painter);
        }
}
