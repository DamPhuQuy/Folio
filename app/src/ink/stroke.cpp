#include "ink/stroke.h"
#include "ink/path.h"

#include <algorithm>
#include <cmath>

qreal penRadius(qreal widthMm, bool calligraphy, qreal pressure)
{
    constexpr qreal unitsPerMm = 4;
    if (!std::isfinite(pressure))
        pressure = 0.5;
    const auto factor = calligraphy ? (1 + 2 * std::clamp(pressure, 0.0, 1.0)) / 3 : 1.0;
    return widthMm * unitsPerMm * factor / 2;
}

void Stroke::append(QPointF point, qreal radius, qreal pressure)
{
    if (!samples.isEmpty())
        radius = std::lerp(samples.constLast().radius, radius, 0.55);
    appendExact(point, radius, pressure);
}

void Stroke::appendExact(QPointF point, qreal radius, qreal pressure)
{
    maxRadius = std::max(maxRadius, radius);
    if (samples.isEmpty()) {
        bounds = QRectF(point, point);
    } else {
        auto &last = samples.last();
        if (point == last.point) {
            last.radius = radius;
            last.pressure = pressure;
            return;
        }
        bounds.setCoords(std::min(point.x(), bounds.left()), std::min(point.y(), bounds.top()),
                         std::max(point.x(), bounds.right()), std::max(point.y(), bounds.bottom()));
    }
    samples.append({point, radius, pressure});
}

static qreal nibOpening(QPointF travel)
{
    const auto direction = travel / std::hypot(travel.x(), travel.y());
    // Open smoothly on downstrokes, with a finer line when moving to the right.
    const auto down = (1 + direction.y()) * 0.5;
    return std::lerp(down, down * down, (1 + direction.x()) * 0.5);
}

void Stroke::follow(QPointF previous, QPointF target, qreal widthMm, quint64 elapsedMs,
                    bool calligraphy, qreal pressure)
{
    if (!samples.isEmpty() && target != previous) {
        const auto last = samples.constLast();
        const auto lag = previous - last.point, step = target - previous;
        // Pin turns before measuring the nib so the first return sample gets the new direction.
        if (Ink::sharpTurn(lag, step) &&
            (QPointF::dotProduct(lag, step) < 0 || Ink::distanceSquared(previous, last.point, target) > 1))
            append(previous, last.radius, last.pressure);
    }

    if (!(pressure >= 0 && pressure <= 1))
        pressure = -1;
    auto radius = penRadius(widthMm, calligraphy, pressure < 0 ? 0.5 : pressure);
    if (calligraphy && !samples.isEmpty()) {
        auto travel = target - samples.constLast().point;
        if (travel.isNull() && samples.size() > 1)
            travel = samples.constLast().point - samples.at(samples.size() - 2).point;
        if (!travel.isNull()) {
            const auto opening = nibOpening(travel);
            const auto limit = penRadius(widthMm, false, 1);
            const auto shape = [=](qreal r) {
                const auto fine = 0.28 * limit + 0.04 * r;
                const auto broad = std::lerp(r, limit, r / limit);
                return std::lerp(fine, broad, opening);
            };
            // The first movement gives the initial dot its angle.
            if (samples.size() == 1) {
                maxRadius = shape(std::min(samples.first().radius, limit));
                samples.first().radius = maxRadius;
            }
            radius = shape(radius);
        }
    }
    if (samples.isEmpty() || target == previous) {
        append(target, radius, pressure);
        return;
    }

    constexpr qreal lagMs = 9, maxTrail = 4;
    auto trail = (target - samples.constLast().point) * (lagMs / (lagMs + elapsedMs));
    const auto distance = std::hypot(trail.x(), trail.y());
    if (distance > maxTrail)
        trail *= maxTrail / distance;
    append(target - trail, radius, pressure);
}
