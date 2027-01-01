#include "canvas/render/stroke_node.h"
#include "ink/path.h"

#include <QHash>
#include <QPainter>
#include <QQuickWindow>
#include <QSGFlatColorMaterial>
#include <QSGImageNode>
#include <QSGTransformNode>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <numbers>
#include <utility>
#include <vector>
#include <version>
#ifdef __cpp_lib_inplace_vector
#include <inplace_vector>
#endif

namespace {
using Vertex = QSGGeometry::Point2D;
using Indices = std::vector<quint16>;
constexpr int chunk = 96;
constexpr int storedChunk = 4 * chunk;
constexpr int capSides = 20;
constexpr int textureSide = 4096;

void vertex(auto &mesh, QPointF p)
{
    mesh.push_back({float(p.x()), float(p.y())});
}

void cap(auto &mesh, Sample s, Indices &indices)
{
    static const auto circle = [] {
        std::array<QPointF, capSides> ring;
        for (size_t i = 0; i < ring.size(); ++i) {
            const auto angle = i * 2 * std::numbers::pi / ring.size();
            ring[i] = {std::cos(angle), std::sin(angle)};
        }
        return ring;
    }();
    const auto center = mesh.size();
    vertex(mesh, s.point);
    for (auto direction : circle) {
        const auto n = mesh.size();
        const auto prev = n == center + 1 ? center + capSides : n - 1;
        for (auto i : {center, prev, n})
            indices.push_back(quint16(i));
        vertex(mesh, s.point + direction * s.radius);
    }
}

void strip(auto &mesh, Sample a, QPointF na, Sample b, QPointF nb, Indices &indices)
{
    const auto x = a.radius * na, y = b.radius * nb;
    const auto matches = [](Vertex v, QPointF p) { return v.x == float(p.x()) && v.y == float(p.y()); };
    if (mesh.size() < 2 || !matches(mesh[mesh.size() - 2], a.point + x) || !matches(mesh.back(), a.point - x)) {
        vertex(mesh, a.point + x);
        vertex(mesh, a.point - x);
    }
    const auto n = mesh.size();
    for (auto i : {n - 2, n - 1, n, n, n - 1, n + 1})
        indices.push_back(quint16(i));
    vertex(mesh, b.point + y);
    vertex(mesh, b.point - y);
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

    void fill(const auto &mesh, const Indices &indices)
    {
        vertices.allocate(int(mesh.size()), int(indices.size()));
        std::ranges::copy(indices, vertices.indexDataAsUShort());
        std::ranges::copy(mesh, vertices.vertexDataAsPoint2D());
        markDirty(DirtyGeometry);
    }
};

// Replace covered pixels within a stroke. Blend only once against the page.
class Highlight : public QSGNode {
    struct Tile {
        QSGImageNode *node = nullptr;
        bool hasInk = false;
        QImage stable; // Supersampled ink without the moving tip.
        QImage pixels; // Last displayed tile, retained only while writing.
    };
    QHash<QPoint, Tile> tiles;
    QRectF previousTip;
    qsizetype settled = 0;
    int unit = 1;

    static bool matches(const QImage &pixels, QPoint offset, const QImage &patch)
    {
        if (patch.isNull() || pixels.format() != QImage::Format_ARGB32_Premultiplied
            || pixels.format() != patch.format() || !pixels.rect().contains(QRect(offset, patch.size())))
            return false;
        for (int y = 0; y < patch.height(); ++y)
            if (std::memcmp(pixels.constScanLine(offset.y() + y) + offset.x() * 4,
                            patch.constScanLine(y), patch.width() * 4) != 0)
                return false;
        return true;
    }

public:
    void sync(const Stroke &stroke, QQuickWindow *window, const QRectF &clip, bool writing, Ink::SampleView samples)
    {
        const auto count = stroke.samples.size();
        if (settled == count)
            return;
        // A single drag while zoomed out can cross hundreds of thousands of canvas units.
        const auto boundsOnPage = stroke.footprint().intersected(clip);
        const auto sideLength = std::max(boundsOnPage.width(), boundsOnPage.height());
        if (sideLength > unit * textureSide) {
            while (sideLength > unit * textureSide)
                unit *= 2;
            while (firstChild())
                delete firstChild();
            tiles.clear();
            previousTip = {};
            settled = 0;
        }
        const auto toPixels = QTransform::fromScale(1. / unit, 1. / unit);
        const auto page = toPixels.mapRect(clip);
        const bool rebuild = !writing && tiles.isEmpty();
        // The last two pieces may still change if the last sample moves or changes width.
        const auto end = writing ? std::max<qsizetype>(0, count - 2) : count;
        const auto added = toPixels.map(Ink::outline(stroke.samples, settled, end));
        const auto tip = toPixels.map(Ink::outline(samples, end, samples.size()));
        settled = end;
        const auto bounds = previousTip | added.controlPointRect() | tip.controlPointRect();
        previousTip = tip.controlPointRect();
        const auto region = bounds.adjusted(-1, -1, 1, 1).intersected(page);
        const auto area = region.toAlignedRect();
        // Replay a short stored highlight once. Keep large and live strokes in small patches.
        const int side = rebuild && qint64(area.width()) * area.height() <= 128 * 1024 ? 1024 : 256;
        auto storage = area;
        if (writing) {
            // Grow in half-tile steps so the driver can reuse texture sizes as the tip moves.
            const int step = side / 2;
            const auto blocks = QRectF(region.topLeft() / step, region.size() / step).toAlignedRect();
            storage = QRect(blocks.topLeft() * step, blocks.size() * step).intersected(page.toAlignedRect());
        }
        for (int y = qFloor(qreal(area.top()) / side) * side; y <= area.bottom(); y += side) {
            for (int x = qFloor(qreal(area.left()) / side) * side; x <= area.right(); x += side) {
                const QRect tile(x, y, side, side);
                const auto patch = area.intersected(tile);
                const QPoint key(x, y);
                const auto it = tiles.find(key);
                const bool permanent = (it != tiles.end() && it->hasInk) || added.intersects(patch);
                if (!permanent && !tip.intersects(patch)) {
                    // A shrinking tip may have been the only ink in this tile.
                    if (it != tiles.end()) {
                        delete it->node;
                        tiles.erase(it);
                    }
                    continue;
                }
                Tile scratch;
                auto &[node, hasInk, stable, pixels] = rebuild ? scratch : tiles[key];
                hasInk = permanent;
                auto rect = storage.intersected(tile);
                if (!node) {
                    node = window->createImageNode();
                    node->setOwnsTexture(true);
                    node->setFiltering(QSGTexture::Linear);
                    stable = QImage(rect.size() * 2, QImage::Format_ARGB32_Premultiplied);
                    stable.fill(Qt::transparent);
                    if (patch != rect) {
                        pixels = QImage(rect.size(), stable.format());
                        pixels.fill(Qt::transparent);
                    }
                } else {
                    const auto old = toPixels.mapRect(node->rect()).toRect();
                    rect |= old;
                    if (rect != old) {
                        const auto offset = rect.topLeft() - old.topLeft();
                        stable = stable.copy(QRect(offset * 2, rect.size() * 2));
                        if (patch != rect)
                            pixels = pixels.copy(QRect(offset, rect.size()));
                    }
                }
                // Supersample before compositing to avoid seams between successive pieces.
                const auto fill = [&](QImage &image, QPoint origin, const QPainterPath &path) {
                    if (path.isEmpty())
                        return;
                    QPainter painter(&image);
                    painter.setRenderHint(QPainter::Antialiasing, unit > 1);
                    painter.scale(2, 2);
                    painter.translate(-origin);
                    painter.setCompositionMode(QPainter::CompositionMode_Source);
                    painter.fillPath(path, stroke.color);
                };
                fill(stable, rect.topLeft(), added);
                const auto offset = patch.topLeft() - rect.topLeft();
                auto image = patch == rect ? stable : stable.copy(QRect(offset * 2, patch.size() * 2));
                fill(image, patch.topLeft(), tip);
                auto scaled = image.scaled(patch.size(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
                const QRectF target(rect.topLeft() * unit, rect.size() * unit);
                if (node->rect() == target && matches(pixels, offset, scaled))
                    continue;
                if (patch == rect) {
                    pixels = std::move(scaled);
                } else {
                    // Replace the old tip even where the new patch has become transparent.
                    QPainter painter(&pixels);
                    painter.setCompositionMode(QPainter::CompositionMode_Source);
                    painter.drawImage(offset, scaled);
                }
                node->setTexture(window->createTextureFromImage(pixels));
                node->setRect(target);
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

void StrokeNode::sync(const Stroke &stroke, QQuickWindow *window, const QRectF &pageRect, bool writing,
                      const QPointF *contact)
{
    if (!stroke.picture.isNull() || stroke.object[QLatin1StringView("fill")].toBool()) {
        auto pixels = stroke.picture;
        auto rect = stroke.bounds;
        if (pixels.isNull()) {
            rect = rect.intersected(pageRect);
            if (rect.isEmpty())
                return;
            const auto scale = std::min(2., textureSide / std::max(rect.width(), rect.height()));
            pixels = QImage((rect.size() * scale).toSize().expandedTo({1, 1}), QImage::Format_ARGB32_Premultiplied);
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
    const bool shape = !stroke.object.isEmpty();
    const Ink::SampleView samples(stroke.samples, contact);
    if (!shape && stroke.color.alpha() < 255) {
        if (!firstChild())
            appendChildNode(new Highlight);
        static_cast<Highlight *>(firstChild())->sync(stroke, window, pageRect, writing, samples);
        return;
    }
    const auto size = samples.size();
    auto *tail = static_cast<InkGeometry *>(lastChild());
    // At most a cap and two strips per sample, or six strips without a cap.
    constexpr int maxVertices = (storedChunk + 1) * std::max(capSides + 1 + 2 * 4, 6 * 4);
    static_assert(maxVertices < 65536);
#ifdef __cpp_lib_inplace_vector
    thread_local std::inplace_vector<Vertex, maxVertices> mesh;
#else
    thread_local std::vector<Vertex> mesh;
#endif
    // Rebuild settled ink in fewer scene nodes without enlarging the live tip's update region.
    const int block = !writing && !tail ? storedChunk : chunk;
    thread_local Indices indices;
    while (settled < size) {
        if (!tail) {
            tail = new InkGeometry(stroke.color);
            appendChildNode(tail);
        }
        mesh.clear();
        indices.clear();
        const auto boundary = (settled / block + 1) * block;
        // A temporary contact cannot seal a chunk whose last two pieces may still change.
        const auto end = stroke.samples.size() <= boundary + 1 ? size : boundary;
        for (auto i = settled; i < end; ++i) {
            if (shape) {
                const auto &point = stroke.samples[i];
                if (i) {
                    const auto &prev = stroke.samples[i - 1];
                    const auto n = Ink::normal(point.point - prev.point);
                    strip(mesh, prev, n, point, n, indices);
                }
                cap(mesh, point, indices);
                continue;
            }
            const bool hasCap = Ink::walkPiece(samples, i, Ink::normal, [&](Sample a, QPointF u, Sample b, QPointF v) {
                strip(mesh, a, u, b, v, indices);
            });
            if (hasCap)
                cap(mesh, samples[i], indices);
        }
        tail->fill(mesh, indices);
        if (writing && end == size)
            break;
        settled = end;
        tail = nullptr;
    }
}
