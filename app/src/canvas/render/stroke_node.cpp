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
#include <bit>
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

void vertex(auto &mesh, QPointF p)
{
    mesh.push_back({float(p.x()), float(p.y())});
}

void cap(auto &mesh, Sample s, Indices *indices = nullptr)
{
    static const auto circle = [] {
        std::array<QPointF, capSides> ring;
        for (size_t i = 0; i < ring.size(); ++i) {
            const auto angle = i * 2 * std::numbers::pi / ring.size();
            ring[i] = {std::cos(angle), std::sin(angle)};
        }
        return ring;
    }();
    if (indices) {
        const auto center = mesh.size();
        vertex(mesh, s.point);
        for (auto direction : circle) {
            const auto n = mesh.size();
            const auto prev = n == center + 1 ? center + capSides : n - 1;
            for (auto i : {center, prev, n})
                indices->push_back(quint16(i));
            vertex(mesh, s.point + direction * s.radius);
        }
        return;
    }
    QPointF prev = s.point + circle.back() * s.radius;
    for (auto direction : circle) {
        vertex(mesh, s.point);
        vertex(mesh, prev);
        prev = s.point + direction * s.radius;
        vertex(mesh, prev);
    }
}

void strip(auto &mesh, Sample a, QPointF na, Sample b, QPointF nb, Indices *indices = nullptr)
{
    const auto x = a.radius * na, y = b.radius * nb;
    if (indices) {
        // Settled strips share both ends. Preserve the exact triangles and winding of live ink.
        const auto matches = [](Vertex v, QPointF p) { return v.x == float(p.x()) && v.y == float(p.y()); };
        if (mesh.size() < 2 || !matches(mesh[mesh.size() - 2], a.point + x) || !matches(mesh.back(), a.point - x)) {
            vertex(mesh, a.point + x);
            vertex(mesh, a.point - x);
        }
        const auto n = mesh.size();
        for (auto i : {n - 2, n - 1, n, n, n - 1, n + 1})
            indices->push_back(quint16(i));
        vertex(mesh, b.point + y);
        vertex(mesh, b.point - y);
        return;
    }
    vertex(mesh, a.point + x);
    vertex(mesh, a.point - x);
    vertex(mesh, b.point + y);
    vertex(mesh, b.point + y);
    vertex(mesh, a.point - x);
    vertex(mesh, b.point - y);
}

class InkGeometry : public QSGGeometryNode {
    QSGGeometry vertices{QSGGeometry::defaultAttributes_Point2D(), 0};
    QSGFlatColorMaterial ink;
    int capacity = 0;

public:
    explicit InkGeometry(QColor color)
    {
        vertices.setDrawingMode(QSGGeometry::DrawTriangles);
        setGeometry(&vertices);
        ink.setColor(color);
        setMaterial(&ink);
    }

    void fill(auto &mesh, int keep, bool growing, const Indices &indices)
    {
        const int count = keep + int(mesh.size());
        if (count > capacity || (!growing && count < capacity) || int(indices.size()) != vertices.indexCount()) {
            // allocate() discards the previous vertices. Preserve the stable prefix on resize.
            if (keep) {
                const auto *data = vertices.vertexDataAsPoint2D();
                mesh.insert(mesh.begin(), data, data + keep);
                keep = 0;
            }
            capacity = growing ? int(std::bit_ceil(unsigned(count))) : count;
            vertices.allocate(capacity, int(indices.size()));
        }
        vertices.setVertexCount(count);
        if (!indices.empty())
            std::ranges::copy(indices, vertices.indexDataAsUShort());
        std::ranges::copy(mesh, vertices.vertexDataAsPoint2D() + keep);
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
    void sync(const Stroke &stroke, QQuickWindow *window, const QRectF &page, bool writing)
    {
        const auto count = stroke.samples.size();
        if (settled == count)
            return;
        const bool rebuild = !writing && tiles.isEmpty();
        // The last two pieces may still change if the last sample moves or changes width.
        const auto end = writing ? std::max<qsizetype>(0, count - 2) : count;
        const auto added = Ink::outline(stroke.samples, settled, end);
        const auto tip = Ink::outline(stroke.samples, end, count);
        settled = end;
        const auto bounds = previousTip | added.controlPointRect() | tip.controlPointRect();
        previousTip = tip.controlPointRect();
        const auto area = bounds.adjusted(-1, -1, 1, 1).intersected(page).toAlignedRect();
        // Replay a short stored highlight once. Keep large and live strokes in small patches.
        const int side = rebuild && qint64(area.width()) * area.height() <= 128 * 1024 ? 1024 : 256;
        for (int y = area.top() / side * side; y <= area.bottom(); y += side) {
            for (int x = area.left() / side * side; x <= area.right(); x += side) {
                const auto patch = area.intersected(QRect(x, y, side, side));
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
                auto rect = patch;
                if (!node) {
                    node = window->createImageNode();
                    node->setOwnsTexture(true);
                    node->setFiltering(QSGTexture::Linear);
                    stable = QImage(rect.size() * 2, QImage::Format_ARGB32_Premultiplied);
                    stable.fill(Qt::transparent);
                } else {
                    const auto old = node->rect().toRect();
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
                if (node->rect() == rect && matches(pixels, offset, scaled))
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
    if (!stroke.picture.isNull() || stroke.object[QLatin1StringView("fill")].toBool()) {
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
    const bool shape = !stroke.object.isEmpty();
    if (!shape && stroke.color.alpha() < 255) {
        if (!firstChild())
            appendChildNode(new Highlight);
        static_cast<Highlight *>(firstChild())->sync(stroke, window, pageRect, writing);
        return;
    }
    const auto size = stroke.samples.size();
    auto *tail = static_cast<InkGeometry *>(lastChild());
#ifdef __cpp_lib_inplace_vector
    // A shape uses at most one strip and a cap per sample.
    // walkPiece emits at most a cap and two strips, or six strips without a cap.
    constexpr int maxVertices = std::max(capSides * 3 + 2 * 6, 6 * 6);
    thread_local std::inplace_vector<Vertex, (storedChunk + 1) * maxVertices> mesh;
#else
    thread_local std::vector<Vertex> mesh;
#endif
    // Rebuild settled ink in fewer scene nodes without enlarging the live tip's update region.
    const int block = !writing && !tail ? storedChunk : chunk;
    static_assert((storedChunk + 1) * (capSides * 3 + 12) < 65536);
    const bool indexed = block == storedChunk && !shape;
    thread_local Indices indices;
    while (settled < size) {
        if (!tail) {
            tail = new InkGeometry(stroke.color);
            appendChildNode(tail);
        }
        mesh.clear();
        indices.clear();
        const auto boundary = (settled / block + 1) * block;
        const auto end = size <= boundary + 1 ? size : boundary;
        const bool growing = writing && end == size;
        // A change in tip position or pressure can affect the two most recent pieces.
        const auto stable = growing ? std::max(settled, end - 2) : end;
        const int keep = std::exchange(settledVertices, 0);
        for (auto i = settled; i < end; ++i) {
            if (i == stable)
                settledVertices = keep + int(mesh.size());
            if (shape) {
                const auto &point = stroke.samples[i];
                if (i) {
                    const auto &prev = stroke.samples[i - 1];
                    const auto n = Ink::normal(point.point - prev.point);
                    strip(mesh, prev, n, point, n);
                }
                cap(mesh, point);
                continue;
            }
            const bool hasCap = Ink::walkPiece(stroke.samples, i, Ink::normal, [&](Sample a, QPointF u, Sample b, QPointF v) {
                strip(mesh, a, u, b, v, indexed ? &indices : nullptr);
            });
            if (hasCap)
                cap(mesh, stroke.samples[i], indexed ? &indices : nullptr);
        }
        tail->fill(mesh, keep, growing, indices);
        settled = stable;
        if (end == size)
            break;
        tail = nullptr;
    }
}
