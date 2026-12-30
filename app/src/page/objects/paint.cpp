#include "page/objects/paint.h"

#include <QPainter>

void paintObjects(QPainter &painter, const QMap<int, Stroke> &strokes, QRectF clip,
                  std::stop_token stop, const QSet<int> *selection)
{
    for (int layer = 0; layer < 3; ++layer)
        for (const auto &[id, stroke] : strokes.asKeyValueRange()) {
            if (stop.stop_requested())
                return;
            const auto r = stroke.maxRadius;
            if (stroke.layer() != layer || (!clip.isEmpty() && !clip.intersects(stroke.bounds.adjusted(-r, -r, r, r))))
                continue;
            // In drawing order, an unselected object removes only the ink it covers.
            if (selection)
                painter.setCompositionMode(selection->contains(id) ? QPainter::CompositionMode_SourceOver
                                                                   : QPainter::CompositionMode_DestinationOut);
            stroke.paint(painter);
        }
}
