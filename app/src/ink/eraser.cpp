#include "ink/stroke.h"
#include "ink/path.h"

#include <QLineF>
#include <algorithm>
#include <functional>
#include <utility>

static bool overlaps(QRectF bounds, QRectF area)
{
    // A horizontal line or single dot can have zero area.
    return bounds.left() <= area.right() && bounds.right() >= area.left() &&
           bounds.bottom() >= area.top() && bounds.top() <= area.bottom();
}

// A one-unit margin leaves tangencies to the exact tests despite rounding in QRectF.
static bool outsideSweep(const QRectF &area, auto... points)
{
    return std::max({points.x()...}) < area.left() - 1 || std::min({points.x()...}) > area.right() + 1 ||
           std::max({points.y()...}) < area.top() - 1 || std::min({points.y()...}) > area.bottom() + 1;
}

bool Stroke::hit(QPointF from, QPointF to, qreal eraserRadius) const
{
    const auto pad = eraserRadius + maxRadius;
    const auto area = QRectF(from, to).normalized().adjusted(-pad, -pad, pad, pad);
    if (!overlaps(bounds, area))
        return false;
    if (!picture.isNull())
        return true;
    if (object["fill"].toBool())
        return Ink::shapePath(*this).contains(from) || Ink::shapePath(*this).intersects(area);

    for (qsizetype i = 0; i < samples.size(); ++i) {
        // The smoothed piece stays inside the bounds of its three control samples.
        const auto p = samples[i].point;
        const auto prev = i ? samples[i - 1].point : p;
        const auto next = i + 1 < samples.size() ? samples[i + 1].point : p;
        if (outsideSweep(area, prev, p, next))
            continue;
        bool hit = false;
        const bool hasCap = Ink::walkPiece(samples, i, std::identity{}, [&](Sample a, QPointF, Sample b, QPointF) {
            const auto r = eraserRadius + std::max(a.radius, b.radius);
            hit = hit || Ink::distanceSquared(a.point, from, to) <= r * r ||
                  Ink::distanceSquared(b.point, from, to) <= r * r ||
                  Ink::distanceSquared(from, a.point, b.point) <= r * r ||
                  Ink::distanceSquared(to, a.point, b.point) <= r * r ||
                  QLineF(from, to).intersects(QLineF(a.point, b.point)) == QLineF::BoundedIntersection;
        });
        const auto r = eraserRadius + samples[i].radius;
        if (hit || (hasCap && Ink::distanceSquared(p, from, to) <= r * r))
            return true;
    }
    return false;
}

std::optional<QList<Stroke>> Stroke::cut(QPointF from, QPointF to, qreal eraserRadius) const
{
    const auto pad = eraserRadius + maxRadius;
    const auto area = QRectF(from, to).normalized().adjusted(-pad, -pad, pad, pad);
    if (samples.isEmpty() || !object.isEmpty() || !overlaps(bounds, area))
        return std::nullopt;

    // Leave room for the round cap at each new end.
    const auto inside = [&](Sample s) {
        const auto r = eraserRadius + s.radius;
        return Ink::distanceSquared(s.point, from, to) < r * r;
    };
    QList<Stroke> pieces;
    qsizetype first = 0;
    std::optional<Sample> start;
    const auto keep = [&](qsizetype end, std::optional<Sample> tip) {
        auto &part = pieces.emplaceBack();
        part.color = color;
        part.pencil = pencil;
        part.links.group = links.group;
        part.samples.reserve(end - first + 2);
        if (start)
            part.appendExact(start->point, start->radius);
        for (auto i = first; i < end; ++i)
            part.appendExact(samples[i].point, samples[i].radius, samples[i].pressure);
        if (tip)
            part.appendExact(tip->point, tip->radius);
    };

    const QPointF perpendicular(from.y() - to.y(), to.x() - from.x());
    bool covered = inside(samples.front());
    for (qsizetype i = 1; i < samples.size(); ++i) {
        const auto &a = samples[i - 1], &b = samples[i];
        if (!covered && outsideSweep(area, a.point, b.point))
            continue;
        const bool wasCovered = std::exchange(covered, inside(b));
        qreal middle = wasCovered ? 0 : 1;
        if (!wasCovered && !covered) {
            if (!overlaps(QRectF(a.point, b.point).normalized(), area))
                continue;
            // Sparse segments can cross the sweep between samples. Test the axis
            // crossing and the minimum of distance² − radius² at either end.
            const auto delta = b.point - a.point;
            const auto dr = b.radius - a.radius;
            const auto divisor = QPointF::dotProduct(delta, delta) - dr * dr;
            if (divisor <= 0)
                continue;
            const auto cap = [&](QPointF center) {
                return (QPointF::dotProduct(center - a.point, delta) + (eraserRadius + a.radius) * dr) / divisor;
            };
            const auto cross = QPointF::dotProduct(delta, perpendicular);
            const auto axis = cross ? QPointF::dotProduct(from - a.point, perpendicular) / cross : 0;
            for (auto t : {axis, cap(from), cap(to)}) {
                if (t > 0 && t < 1 && inside(Ink::mix(a, b, t))) {
                    middle = t;
                    break;
                }
            }
            if (middle == 1)
                continue;
        }
        const auto boundary = [&](qreal outside) {
            auto within = middle;
            // The outside endpoint stays outside on a second pass over the same gap.
            for (int step = 0; step < 48; ++step) {
                const auto t = (outside + within) / 2;
                if (inside(Ink::mix(a, b, t)))
                    within = t;
                else
                    outside = t;
            }
            return Ink::mix(a, b, outside);
        };
        if (!wasCovered)
            keep(i, boundary(0));
        first = i;
        if (!covered)
            start = boundary(1);
    }
    if (first == 0 && !covered)
        return std::nullopt;
    if (!covered)
        keep(samples.size(), std::nullopt);
    return pieces;
}
