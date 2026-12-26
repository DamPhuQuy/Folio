#include "ink/path.h"

namespace Ink {
QPainterPath outline(const QList<Sample> &samples, qsizetype from, qsizetype to)
{
    QPainterPath path;
    path.setFillRule(Qt::WindingFill);
    for (auto i = from; i < to; ++i) {
        const bool hasCap = walkPiece(samples, i, [&](Sample a, QPointF u, Sample b, QPointF v) {
            const auto da = normal(u) * a.radius, db = normal(v) * b.radius;
            path.moveTo(a.point - da);
            path.lineTo(b.point - db);
            path.lineTo(b.point + db);
            path.lineTo(a.point + da);
            path.closeSubpath();
        });
        if (hasCap) {
            const auto &s = samples[i];
            path.addEllipse(s.point, s.radius, s.radius);
        }
    }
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
