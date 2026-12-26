#include "stroke.h"

#include <QHash>
#include <QLineF>
#include <QPainter>
#include <QPainterPath>
#include <QQuickWindow>
#include <QSGFlatColorMaterial>
#include <QSGImageNode>
#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <utility>
#include <vector>

qreal penRadius(qreal widthMm, bool calligraphy, qreal pressure)
{
    constexpr qreal unitsPerMm = 4;
    if (!std::isfinite(pressure))
        pressure = 0.5;
    const auto factor = calligraphy ? (1 + 2 * std::clamp(pressure, 0.0, 1.0)) / 3 : 1.0;
    return widthMm * unitsPerMm * factor / 2;
}

void Stroke::append(QPointF point, qreal radius)
{
    if (!samples.isEmpty())
        radius = std::lerp(samples.constLast().radius, radius, 0.55);
    appendExact(point, radius);
}

void Stroke::appendExact(QPointF point, qreal radius)
{
    maxRadius = std::max(maxRadius, radius);
    if (samples.isEmpty()) {
        bounds = QRectF(point, point);
    } else {
        auto &last = samples.last();
        if (point == last.point) {
            last.radius = radius;
            return;
        }
        bounds.setCoords(std::min(point.x(), bounds.left()), std::min(point.y(), bounds.top()),
                         std::max(point.x(), bounds.right()), std::max(point.y(), bounds.bottom()));
    }
    samples.append({point, radius});
}

static qreal distanceSquared(QPointF p, QPointF a, QPointF b)
{
    const auto v = b - a;
    const auto size = QPointF::dotProduct(v, v);
    const auto t = size ? std::clamp(QPointF::dotProduct(p - a, v) / size, 0.0, 1.0) : 0;
    const auto delta = p - (a + t * v);
    return QPointF::dotProduct(delta, delta);
}

static bool sharpTurn(QPointF in, QPointF out)
{
    // Treat a turn within 14 degrees of a right angle, or sharper, as a corner.
    return std::abs(in.x() * out.y() - in.y() * out.x()) >= 4 * QPointF::dotProduct(in, out);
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
        if (sharpTurn(lag, step) &&
            (QPointF::dotProduct(lag, step) < 0 || distanceSquared(previous, last.point, target) > 1))
            append(previous, last.radius);
    }

    auto radius = penRadius(widthMm, calligraphy, pressure);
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
        append(target, radius);
        return;
    }

    constexpr qreal lagMs = 9, maxTrail = 4;
    auto trail = (target - samples.constLast().point) * (lagMs / (lagMs + elapsedMs));
    const auto distance = std::hypot(trail.x(), trail.y());
    if (distance > maxTrail)
        trail *= maxTrail / distance;
    append(target - trail, radius);
}

namespace {
using Vertex = QSGGeometry::Point2D;
using Mesh = std::vector<Vertex>;

void vertex(Mesh &mesh, QPointF p)
{
    mesh.push_back({float(p.x()), float(p.y())});
}

void cap(Mesh &mesh, Sample s)
{
    static const auto circle = [] {
        std::array<QPointF, 20> ring;
        for (size_t i = 0; i < ring.size(); ++i) {
            const auto angle = i * 2 * std::numbers::pi / ring.size();
            ring[i] = {std::cos(angle), std::sin(angle)};
        }
        return ring;
    }();
    QPointF prev = s.point + circle.back() * s.radius;
    for (auto direction : circle) {
        vertex(mesh, s.point);
        vertex(mesh, prev);
        prev = s.point + direction * s.radius;
        vertex(mesh, prev);
    }
}

QPointF normal(QPointF tangent)
{
    return QPointF(-tangent.y(), tangent.x()) / std::hypot(tangent.x(), tangent.y());
}

void strip(Mesh &mesh, Sample a, QPointF na, Sample b, QPointF nb)
{
    const auto x = a.radius * normal(na), y = b.radius * normal(nb);
    vertex(mesh, a.point + x);
    vertex(mesh, a.point - x);
    vertex(mesh, b.point + y);
    vertex(mesh, b.point + y);
    vertex(mesh, a.point - x);
    vertex(mesh, b.point - y);
}

Sample mix(Sample a, Sample b, qreal t)
{
    return {a.point + t * (b.point - a.point), std::lerp(a.radius, b.radius, t)};
}

// Each piece owns the halves of the two segments meeting at its sample.
bool walkPiece(const QList<Sample> &samples, qsizetype i, auto segment)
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
        if (!first)
            segment(a, in, mid, in);
        if (!last)
            segment(mid, out, b, out);
        return true;
    }

    // The midpoint moves by (out - in) / 4. Keep corners within half a pixel,
    // but use more of the arc when the pen takes a smooth bend at speed.
    const auto limit = sharpTurn(in, out) ? 2.0 : 6.0;
    const auto reach = limit / std::max(limit, bend);
    const auto start = mix(mid, a, reach);
    const auto end = mix(mid, b, reach);
    if (reach < 1)
        segment(a, in, start, in);
    const int steps = bend > 1.5 ? 4 : 2;
    auto p = start;
    auto u = in;
    for (int j = 1; j < steps; ++j) {
        const auto t = qreal(j) / steps;
        const auto q = mix(mix(start, mid, t), mix(mid, end, t), t);
        const auto v = in + t * (out - in);
        segment(p, u, q, v);
        p = q;
        u = v;
    }
    segment(p, u, end, out);
    if (reach < 1)
        segment(end, out, b, out);
    return false;
}

class InkGeometry : public QSGGeometryNode {
    QSGGeometry vertices{QSGGeometry::defaultAttributes_Point2D(), 0};
    QSGFlatColorMaterial ink;

public:
    explicit InkGeometry(QColor color)
    {
        vertices.setDrawingMode(QSGGeometry::DrawTriangles);
        setGeometry(&vertices);
        ink.setColor(color);
        setMaterial(&ink);
    }

    void fill(const Mesh &mesh)
    {
        vertices.allocate(int(mesh.size()));
        std::copy(mesh.begin(), mesh.end(), vertices.vertexDataAsPoint2D());
        markDirty(DirtyGeometry);
    }
};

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

// Replace covered pixels within a stroke. Blend only once against the page.
class Highlight : public QSGNode {
    struct Tile {
        QSGImageNode *node = nullptr;
        QImage stable;
    };
    QHash<QPoint, Tile> tiles;
    QRectF previousTip;
    qsizetype settled = 0;

public:
    void sync(const Stroke &stroke, QQuickWindow *window, const QRectF &page, bool writing)
    {
        const auto count = stroke.samples.size();
        if (settled == count)
            return;
        // The last two pieces may still change if the last sample moves or changes width.
        const auto end = writing ? std::max<qsizetype>(0, count - 2) : count;
        const auto added = outline(stroke.samples, settled, end);
        const auto tip = outline(stroke.samples, end, count);
        settled = end;
        const auto bounds = previousTip | added.controlPointRect() | tip.controlPointRect();
        previousTip = tip.controlPointRect();
        const auto area = bounds.adjusted(-1, -1, 1, 1).intersected(page).toAlignedRect();
        constexpr int side = 256;
        for (int y = area.top() / side * side; y <= area.bottom(); y += side) {
            for (int x = area.left() / side * side; x <= area.right(); x += side) {
                auto &[node, stable] = tiles[QPoint(x, y)];
                auto rect = area.intersected(QRect(x, y, side, side));
                if (!node) {
                    node = window->createImageNode();
                    node->setOwnsTexture(true);
                    node->setFiltering(QSGTexture::Linear);
                    stable = QImage(rect.size() * 2, QImage::Format_ARGB32_Premultiplied);
                    stable.fill(Qt::transparent);
                } else {
                    const auto old = node->rect().toRect();
                    rect |= old;
                    if (rect != old)
                        stable = stable.copy(QRect((rect.topLeft() - old.topLeft()) * 2, rect.size() * 2));
                }
                // Supersample before compositing to avoid seams between successive pieces.
                const auto fill = [&](QImage &image, const QPainterPath &path) {
                    if (path.isEmpty())
                        return;
                    QPainter painter(&image);
                    painter.scale(2, 2);
                    painter.translate(-rect.topLeft());
                    painter.setCompositionMode(QPainter::CompositionMode_Source);
                    painter.fillPath(path, stroke.color);
                };
                fill(stable, added);
                auto image = stable;
                fill(image, tip);
                const auto pixels = image.scaled(rect.size(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
                node->setTexture(window->createTextureFromImage(pixels));
                node->setRect(rect);
                // Qt's software renderer reads the texture as soon as the node is attached.
                if (!node->parent())
                    appendChildNode(node);
            }
        }
        if (!writing)
            tiles.clear();
    }
};
}

static QPainterPath shapePath(const Stroke &stroke)
{
    QPainterPath path;
    if (!stroke.samples.isEmpty()) {
        path.moveTo(stroke.samples.first().point);
        for (const auto &sample : stroke.samples)
            path.lineTo(sample.point);
    }
    return path;
}

void Stroke::paint(QPainter &painter) const
{
    if (!picture.isNull())
        painter.drawImage(bounds, picture);
    else if (object.isEmpty())
        painter.fillPath(outline(samples, 0, samples.size()), color);
    else if (object["fill"].toBool())
        painter.fillPath(shapePath(*this), color);
    else
        painter.strokePath(shapePath(*this), QPen(color, maxRadius * 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
}

static bool overlaps(QRectF bounds, QRectF area)
{
    // A horizontal line or single dot can have zero area.
    return bounds.left() <= area.right() && bounds.right() >= area.left() &&
           bounds.bottom() >= area.top() && bounds.top() <= area.bottom();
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
        return shapePath(*this).contains(from) || shapePath(*this).intersects(area);

    for (qsizetype i = 0; i < samples.size(); ++i) {
        bool hit = false;
        const bool hasCap = walkPiece(samples, i, [&](Sample a, QPointF, Sample b, QPointF) {
            const auto r = eraserRadius + std::max(a.radius, b.radius);
            hit = hit || distanceSquared(a.point, from, to) <= r * r ||
                  distanceSquared(b.point, from, to) <= r * r ||
                  distanceSquared(from, a.point, b.point) <= r * r ||
                  distanceSquared(to, a.point, b.point) <= r * r ||
                  QLineF(from, to).intersects(QLineF(a.point, b.point)) == QLineF::BoundedIntersection;
        });
        const auto r = eraserRadius + samples[i].radius;
        if (hit || (hasCap && distanceSquared(samples[i].point, from, to) <= r * r))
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
        return distanceSquared(s.point, from, to) < r * r;
    };
    QList<Stroke> pieces;
    qsizetype first = 0;
    std::optional<Sample> start;
    const auto keep = [&](qsizetype end, std::optional<Sample> tip) {
        auto &part = pieces.emplaceBack();
        part.color = color;
        part.pencil = pencil;
        part.samples.reserve(end - first + 2);
        if (start)
            part.appendExact(start->point, start->radius);
        for (auto i = first; i < end; ++i)
            part.appendExact(samples[i].point, samples[i].radius);
        if (tip)
            part.appendExact(tip->point, tip->radius);
    };

    const QPointF perpendicular(from.y() - to.y(), to.x() - from.x());
    bool covered = inside(samples.front());
    for (qsizetype i = 1; i < samples.size(); ++i) {
        const auto &a = samples[i - 1], &b = samples[i];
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
                if (t > 0 && t < 1 && inside(mix(a, b, t))) {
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
                if (inside(mix(a, b, t)))
                    within = t;
                else
                    outside = t;
            }
            return mix(a, b, outside);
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

void StrokeNode::previewMove(const QMatrix4x4 &matrix)
{
    // Only the selected strokes need a transform during a drag.
    if (!firstChild() || firstChild()->type() != TransformNodeType) {
        auto *preview = new QSGTransformNode;
        reparentChildNodesTo(preview);
        appendChildNode(preview);
    }
    static_cast<QSGTransformNode *>(firstChild())->setMatrix(matrix);
}

void StrokeNode::sync(const Stroke &stroke, QQuickWindow *window, const QRectF &pageRect, bool writing)
{
    if (!stroke.picture.isNull() || stroke.object["fill"].toBool()) {
        auto pixels = stroke.picture;
        auto rect = stroke.bounds;
        if (pixels.isNull()) {
            rect = rect.intersected(pageRect);
            if (rect.isEmpty())
                return;
            pixels = QImage((rect.size() * 2).toSize().expandedTo({1, 1}), QImage::Format_ARGB32_Premultiplied);
            pixels.fill(Qt::transparent);
            QPainter painter(&pixels);
            painter.setRenderHint(QPainter::Antialiasing);
            painter.scale(pixels.width() / rect.width(), pixels.height() / rect.height());
            painter.translate(-rect.topLeft());
            stroke.paint(painter);
        }
        auto *image = window->createImageNode();
        image->setOwnsTexture(true);
        image->setTexture(window->createTextureFromImage(pixels, QQuickWindow::TextureHasMipmaps));
        image->setFiltering(QSGTexture::Linear);
        image->setMipmapFiltering(QSGTexture::Linear);
        image->setRect(rect);
        appendChildNode(image);
        return;
    }
    if (!stroke.object.isEmpty()) {
        Mesh mesh;
        for (qsizetype i = 0; i < stroke.samples.size(); ++i) {
            const auto &point = stroke.samples[i];
            if (i) {
                const auto &prev = stroke.samples[i - 1];
                const auto delta = point.point - prev.point;
                strip(mesh, prev, delta, point, delta);
            }
            cap(mesh, point);
        }
        auto *geometry = new InkGeometry(stroke.color);
        geometry->fill(mesh);
        appendChildNode(geometry);
        return;
    }
    if (stroke.color.alpha() < 255) {
        if (!firstChild())
            appendChildNode(new Highlight);
        static_cast<Highlight *>(firstChild())->sync(stroke, window, pageRect, writing);
        return;
    }
    // Only the last chunk changes. Keep its neighbours fixed across frame boundaries.
    constexpr int chunk = 96;
    const auto size = stroke.samples.size();
    auto *tail = static_cast<InkGeometry *>(lastChild());
    Mesh mesh;
    while (settled < size) {
        if (!tail) {
            tail = new InkGeometry(stroke.color);
            appendChildNode(tail);
        }
        mesh.clear();
        const auto end = size <= settled + chunk + 1 ? size : settled + chunk;
        for (auto i = settled; i < end; ++i) {
            const bool hasCap = walkPiece(stroke.samples, i, [&](Sample a, QPointF u, Sample b, QPointF v) {
                strip(mesh, a, u, b, v);
            });
            if (hasCap)
                cap(mesh, stroke.samples[i]);
        }
        tail->fill(mesh);
        if (end == size)
            break;
        settled = end;
        tail = nullptr;
    }
}
