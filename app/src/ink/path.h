#pragma once

#include "ink/stroke.h"
#include <QPainterPath>
#include <algorithm>
#include <cmath>

namespace Ink {
inline qreal distanceSquared(QPointF p, QPointF a, QPointF b)
{
    const auto v = b - a;
    const auto size = QPointF::dotProduct(v, v);
    const auto t = size ? std::clamp(QPointF::dotProduct(p - a, v) / size, 0.0, 1.0) : 0;
    const auto delta = p - (a + t * v);
    return QPointF::dotProduct(delta, delta);
}

inline bool sharpTurn(QPointF in, QPointF out)
{
    // Treat a turn within 14 degrees of a right angle, or sharper, as a corner.
    return std::abs(in.x() * out.y() - in.y() * out.x()) >= 4 * QPointF::dotProduct(in, out);
}

inline QPointF normal(QPointF tangent)
{
    return QPointF(-tangent.y(), tangent.x()) / std::hypot(tangent.x(), tangent.y());
}

inline Sample mix(Sample a, Sample b, qreal t)
{
    return {a.point + t * (b.point - a.point), std::lerp(a.radius, b.radius, t)};
}

// Render the latest contact like a lift, without appending it to the filtered stroke.
struct SampleView {
    const QList<Sample> &stored;
    const QPointF *contact;

    SampleView(const QList<Sample> &samples, const QPointF *tip = nullptr) : stored(samples), contact(tip) {}
    qsizetype size() const { return stored.size() + (contact != nullptr); }
    Sample operator[](qsizetype i) const
    {
        return contact && i == stored.size() ? Sample{*contact, stored.constLast().radius} : stored[i];
    }
};

// Each piece owns the halves of the two segments meeting at its sample.
bool walkPiece(SampleView samples, qsizetype i, auto direction, auto segment)
{
    const auto mid = samples[i];
    const bool first = i == 0, last = i == samples.size() - 1;
    const auto a = first ? mid : mix(samples[i - 1], mid, 0.5);
    const auto b = last ? mid : mix(mid, samples[i + 1], 0.5);
    const auto in = mid.point - a.point, out = b.point - mid.point;
    const auto tangent = in + out;
    const auto bend = (out - in).manhattanLength();
    // Small sideways wobbles can look like right angles when the pen moves slowly.
    const bool turnsBack = QPointF::dotProduct(in, tangent) <= 0 || QPointF::dotProduct(out, tangent) <= 0;
    if (first || last || turnsBack || (bend > 2 && QPointF::dotProduct(in, out) <= 0)) {
        if (!first) {
            const auto n = direction(in);
            segment(a, n, mid, n);
        }
        if (!last) {
            const auto n = direction(out);
            segment(mid, n, b, n);
        }
        return true;
    }

    // The midpoint moves by (out - in) / 4. Keep corners within half a pixel,
    // but use more of the arc when the pen takes a smooth bend at speed.
    const auto limit = sharpTurn(in, out) ? 2.0 : 6.0;
    const auto reach = limit / std::max(limit, bend);
    const auto start = mix(mid, a, reach);
    const auto end = mix(mid, b, reach);
    // Adjacent strips share a normal. Only normalize once per join.
    auto u = direction(in);
    if (reach < 1)
        segment(a, u, start, u);
    const int steps = bend > 1.5 ? 4 : 2;
    auto p = start;
    for (int j = 1; j < steps; ++j) {
        const auto t = qreal(j) / steps;
        const auto q = mix(mix(start, mid, t), mix(mid, end, t), t);
        const auto v = direction(in + t * (out - in));
        segment(p, u, q, v);
        p = q;
        u = v;
    }
    const auto v = direction(out);
    segment(p, u, end, v);
    if (reach < 1)
        segment(end, v, b, v);
    return false;
}

QPainterPath outline(SampleView samples, qsizetype from, qsizetype to);
QPainterPath shapePath(const Stroke &stroke);
}
