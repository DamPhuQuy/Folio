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

qreal PenProfile::response(qreal input) const
{
    if (input < 0)
        return 0.5;
    if (minimum == 0 && sensitivity == 1 && midpoint == 0.5)
        return input;
    const auto p = std::clamp((input - minimum) * sensitivity / (1 - minimum), 0., 1.);
    return p < 0.5 ? p * 2 * midpoint : std::lerp(midpoint, 1., p * 2 - 1);
}

void Stroke::taper(const PenProfile &profile)
{
    if (samples.size() < 2 || (!profile.taperStart && !profile.taperEnd))
        return;
    // Two tapered endpoints still need a full-width body on a sparse or very short mark.
    if (samples.size() == 2 && profile.taperStart && profile.taperEnd) {
        const auto a = samples.first(), b = samples.last();
        samples.insert(1, Sample{(a.point + b.point) / 2, (a.radius + b.radius) / 2,
                                 a.pressure < 0 || b.pressure < 0 ? -1. : (a.pressure + b.pressure) / 2});
    }
    const auto length = std::max(4., 2 * maxRadius);
    const auto fade = [&](auto it, auto end, qreal amount) {
        if (!amount)
            return;
        qreal distance = 0;
        auto last = it->point;
        for (qsizetype i = 0; i < samples.size() / 2 && it != end; ++i, ++it) {
            const auto delta = it->point - last;
            distance += std::hypot(delta.x(), delta.y());
            if (distance >= length)
                break;
            it->radius *= std::max(0.1, 1 - amount * (1 - distance / length));
            last = it->point;
        }
    };
    fade(samples.begin(), samples.end(), profile.taperStart);
    fade(samples.rbegin(), samples.rend(), profile.taperEnd);
    maxRadius = std::ranges::max_element(samples, {}, &Sample::radius)->radius;
}

bool Stroke::follow(QPointF previous, QPointF target, qreal widthMm, quint64 elapsedMs,
                    bool calligraphy, qreal pressure, const PenProfile &profile)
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
    const bool variable = pressure >= 0 && profile.pressure.value_or(calligraphy);
    auto radius = penRadius(widthMm, variable || calligraphy, variable ? profile.response(pressure) : 0.5);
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
        // A stationary tablet can keep reporting pressure even if the visible tip is unchanged.
        if (!samples.isEmpty() && target == samples.constLast().point && radius == samples.constLast().radius) {
            samples.last().pressure = pressure;
            return false;
        }
        append(target, radius, pressure);
        return true;
    }

    const auto lagMs = profile.smoothingMs, maxTrail = profile.maxTrail;
    auto trail = (target - samples.constLast().point) * (lagMs ? lagMs / (lagMs + elapsedMs) : 0);
    const auto distance = std::hypot(trail.x(), trail.y());
    if (distance > maxTrail)
        trail *= maxTrail / distance;
    append(target - trail, radius, pressure);
    return true;
}
