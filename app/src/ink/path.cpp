#include "ink/path.h"

namespace Ink {
QPainterPath outline(const QList<Sample> &samples, qsizetype from, qsizetype to)
{
    QPainterPath path;
    path.setFillRule(Qt::WindingFill);
    // Adjacent strips share an edge with opposite winding. Trace the two outer edges once.
    QList<QPointF> reverse;
    if (to > from) {
        path.reserve(4 * (to - from) + 30);
        reverse.reserve(2 * (to - from) + 4);
    }
    const auto close = [&] {
        if (reverse.isEmpty())
            return;
        for (auto it = reverse.crbegin(); it != reverse.crend(); ++it)
            path.lineTo(*it);
        path.closeSubpath();
        reverse.clear();
    };
    for (auto i = from; i < to; ++i) {
        const bool hasCap = walkPiece(samples, i, normal, [&](Sample a, QPointF u, Sample b, QPointF v) {
            const auto da = u * a.radius, db = v * b.radius;
            if (!reverse.isEmpty() && (path.currentPosition() != a.point - da || reverse.constLast() != a.point + da))
                close();
            if (reverse.isEmpty()) {
                path.moveTo(a.point - da);
                reverse.append(a.point + da);
            }
            path.lineTo(b.point - db);
            reverse.append(b.point + db);
        });
        if (hasCap) {
            close();
            const auto &s = samples[i];
            path.addEllipse(s.point, s.radius, s.radius);
        }
    }
    close();
    return path;
}

QPainterPath shapePath(const Stroke &stroke)
{
    QPainterPath path;
    if (!stroke.samples.isEmpty()) {
        path.moveTo(stroke.samples.first().point);
        for (const auto &sample : stroke.samples)
            path.lineTo(sample.point);
    }
    return path;
}
}
