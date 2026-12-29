#include "canvas/render/base_layer.h"
#include "canvas/render/adaptive.h"
#include "canvas/render/page_node.h"
#include "canvas/tools/stencil.h"

#include <QQmlProperty>
#include <QQuickWindow>
#include <QSGTexture>
#include <QSGTransformNode>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <utility>

namespace {
// Ruled paper has constant rows between its margins. Leave room for mipmap filtering.
constexpr int edge = 256;

bool compactPaper(QImage &image)
{
    if (image.format() != QImage::Format_Indexed8 || image.width() <= 2 * edge)
        return false;
    for (int y = 0; y < image.height(); ++y) {
        const auto *middle = image.constScanLine(y) + edge / 2;
        if (std::memcmp(middle, middle + 1, image.width() - edge - 1))
            return false;
    }
    auto compact = image.copy(0, 0, 2 * edge, image.height());
    if (compact.isNull())
        return false;
    for (int y = 0; y < image.height(); ++y)
        std::memcpy(compact.scanLine(y) + edge, image.constScanLine(y) + image.width() - edge, edge);
    image = std::move(compact);
    return true;
}
}

class Canvas::InkTile final : public QQuickItem {
public:
    static bool intersects(const Stroke &stroke, QRectF area)
    {
        const auto r = stroke.maxRadius + 1;
        return stroke.layer() == 1 && stroke.bounds.adjusted(-r, -r, r, r).intersects(area);
    }

    InkTile(BaseLayer *layer, QRectF area, QSize pixels) : QQuickItem(layer)
    {
        setFlag(ItemHasContents);
        setPosition(area.topLeft());
        setSize(area.size());
        QQmlProperty::write(this, "layer.samples", 4);
        QQmlProperty::write(this, "layer.textureSize", pixels);
        QQmlProperty::write(this, "layer.enabled", true);
    }

    QSGNode *updatePaintNode(QSGNode *old, UpdatePaintNodeData *) override
    {
        auto *layer = static_cast<BaseLayer *>(parentItem());
        auto *canvas = static_cast<Canvas *>(layer->parentItem());
        if (canvas->baseLayer != layer)
            return old;
        // Keep stroke geometry in page coordinates, including strokes spanning several tiles.
        if (!old) {
            auto *offset = new QSGTransformNode;
            QMatrix4x4 matrix;
            matrix.translate(-x(), -y());
            offset->setMatrix(matrix);
            old = offset;
        }
        auto *page = canvas->syncPage(old->firstChild(), true, this);
        if (!page->parent())
            old->appendChildNode(page);
        return old;
    }

    QSet<int> dirty;
};

Canvas::BaseLayer::BaseLayer(Canvas *canvas) : QQuickItem(canvas)
{
    setFlag(ItemHasContents);
    setZ(-1);
    QQmlProperty::write(this, "layer.samples", 4);
    cacheTimer.setSingleShot(true);
    connect(&cacheTimer, &QTimer::timeout, canvas, &Canvas::cacheInk);
}

void Canvas::BaseLayer::updatePolish()
{
    auto *canvas = static_cast<Canvas *>(parentItem());
    if (!tiled || !window() || canvas->baseLayer != this)
        return;

    constexpr int side = 1024;
    const auto density = canvas->pixelDensity() * canvas->scale();
    const auto view = canvas->mapRectFromScene(QRectF({}, window()->size())).intersected(boundingRect());
    const auto pixels = [&](QRectF rect) {
        return QRectF(rect.x() * density.width(), rect.y() * density.height(),
                      rect.width() * density.width(), rect.height() * density.height()).toAlignedRect();
    };
    const auto visible = pixels(view);
    const auto page = pixels(boundingRect());
    auto previous = std::exchange(tiles, {});
    for (int y = visible.top() / side * side; y <= visible.bottom(); y += side) {
        for (int x = visible.left() / side * side; x <= visible.right(); x += side) {
            const QPoint origin(x, y);
            const auto rect = QRect(x, y, side, side).intersected(page);
            auto *tile = previous.take(origin);
            if (!tile || !dirty.isEmpty()) {
                const QRectF area(x / density.width(), y / density.height(),
                                  rect.width() / density.width(), rect.height() / density.height());
                // An empty layer still allocates a multisampled render target.
                const auto &strokes = canvas->current.strokes;
                auto it = strokes.cbegin();
                for (; it != strokes.cend() && it.key() <= lastInkId; ++it) {
                    const bool dragging = canvas->moving && canvas->selection.contains(it.key());
                    if (InkTile::intersects(*it, dragging ? area.translated(-canvas->drag) : area))
                        break;
                }
                if (it == strokes.cend() || it.key() > lastInkId) {
                    delete tile;
                    continue;
                }
                if (!tile)
                    tile = new InkTile(this, area, rect.size());
            }
            tiles.insert(origin, tile);
            tile->dirty.unite(dirty);
            if (canvas->moving)
                tile->dirty.unite(canvas->selection);
            if (!tile->dirty.isEmpty())
                tile->update();
        }
    }
    qDeleteAll(previous);
}

QSizeF Canvas::pixelDensity() const
{
    if (!window())
        return {1, 1};
    // Fractional scaling loses the exact frame size. Round half-pixel ties to even.
    const auto dpr = window()->effectiveDevicePixelRatio();
    const auto ratio = [dpr](int side) { return side ? std::nearbyint(side * dpr) / side : dpr; };
    return {ratio(window()->width()), ratio(window()->height())};
}

void Canvas::refreshLayer()
{
    const auto density = pixelDensity() * scale();
    const QSize pixels(qCeil(width() * density.width()), qCeil(height() * density.height()));
    const int needed = qRound(implicitWidth() * std::max(density.width(), density.height()));
    const int original = current.background.width();
    if (baseLayer->replaced) {
        // Round up for small resizes and only filter if it cuts the upload by at least half.
        const int preview = (needed + 255) / 256 * 256;
        baseLayer->paperWidth = preview > 0 && preview * 3 <= original * 2 ? preview : original;
    } else if (baseLayer->paperWidth < original && needed > baseLayer->paperWidth) {
        // Promote once per page. Mipmaps cover subsequent zoom-outs.
        baseLayer->paperWidth = original;
        baseLayer->update();
    }
    const bool dense = baseLayer->lastInkId && !pixels.isEmpty();
    const bool cache = dense && pixels.width() <= 4096 &&
                       pixels.height() <= 4096 && pixels.width() * pixels.height() <= 8'000'000;
    const bool tiled = dense && !cache;
    if (baseLayer->tiled != tiled) {
        baseLayer->tiled = tiled;
        setFlag(ItemObservesViewport, tiled);
        baseLayer->replaced = true;
        baseLayer->update();
    }
    qDeleteAll(baseLayer->tiles);
    baseLayer->tiles.clear();
    baseLayer->firstTileContact = tiled;
    if (tiled)
        baseLayer->polish();
    if (cache) {
        // Keep one texel per screen pixel instead of stretching ink to a fractional edge.
        baseLayer->setSize({pixels.width() / density.width(), pixels.height() / density.height()});
        QQmlProperty::write(baseLayer, "layer.textureSize", pixels);
    } else {
        baseLayer->setSize(size());
    }
    QQmlProperty::write(baseLayer, "layer.enabled", cache);
}

void Canvas::invalidate(int id)
{
    rebuild.insert(id);
    dirty.insert(id);
    baseLayer->dirty.insert(id);
    baseLayer->refreshInk();
}

void Canvas::refreshPaper()
{
    darkPaper = Adaptive::darkPaper(current);
    baseLayer->replaced = true;
    if (adaptive) {
        replaced = true;
        update();
    }
    const auto size = current.documentSize();
    setImplicitSize(size.width() * pageScale, size.height() * pageScale);
    refreshLayer();
    baseLayer->update();
}

void Canvas::setAdaptivePaper(bool enabled)
{
    if (writing()) {
        deferredAdaptive = enabled;
        return;
    }
    if (adaptive == enabled)
        return;
    adaptive = enabled;
    replaced = baseLayer->replaced = true;
    refreshLayer();
    rebuildCursors();
    baseLayer->update();
    update();
    emit adaptivePaperChanged();
}

void Canvas::scheduleCache()
{
    constexpr int cacheBatch = 64 * idStride;
    if (current.strokes.size() >= cacheThreshold &&
        (!baseLayer->lastInkId || nextId - baseLayer->lastInkId >= cacheBatch)) {
        // A cut already redraws cached ink. Leave unrelated new strokes above it until idle.
        if (!baseLayer->lastInkId || (!erasing && !baseLayer->dirty.isEmpty()))
            cacheInk();
        else
            baseLayer->cacheTimer.start(200);
    }
}

void Canvas::cacheInk()
{
    const auto &strokes = current.strokes;
    for (auto it = strokes.upperBound(baseLayer->lastInkId); it != strokes.cend(); ++it)
        if (it->layer() == 1)
            invalidate(it.key());
    // Later batches already mark the affected strokes. Keep the existing tile textures.
    if (!std::exchange(baseLayer->lastInkId, nextId))
        refreshLayer();
    update();
}

QSGNode *Canvas::updatePaintNode(QSGNode *old, UpdatePaintNodeData *)
{
    return syncPage(old, false);
}

QSGNode *Canvas::syncPage(QSGNode *old, bool behind, InkTile *tile)
{
    auto &changed = tile ? tile->dirty : behind ? baseLayer->dirty : dirty;
    auto &reset = behind ? baseLayer->replaced : replaced;
    if (!tile && reset) {
        delete old;
        old = nullptr;
        reset = false;
    }
    const auto sourceRect = [&](int id) {
        if (!tile)
            return boundingRect();
        // Crop filled shapes and translucent bitmaps with a gutter for linear filtering.
        QRectF area(tile->position(), tile->size());
        if (moving && selection.contains(id))
            area.translate(-drag);
        return boundingRect().intersected(area.adjusted(-1, -1, 1, 1).toAlignedRect());
    };
    const auto belongs = [&](int id, const Stroke &stroke) {
        if (!behind || !baseLayer->tiled)
            return behind == baseLayer->containsStroke(id, stroke);
        if (!tile)
            return stroke.isImage();
        return id <= baseLayer->lastInkId && InkTile::intersects(stroke, sourceRect(id));
    };
    auto *root = static_cast<PageNode *>(old);
    if (!root) {
        root = new PageNode;
        changed.clear();
        for (auto it = current.strokes.cbegin(); it != current.strokes.cend(); ++it)
            if (belongs(it.key(), *it))
                changed.insert(it.key());
    }

    auto *&paper = root->paper;
    const bool adapt = adaptive && Adaptive::allowed(current);
    if (behind && !tile && !current.background.isNull() && root->paperWidth < baseLayer->paperWidth) {
        auto image = current.background;
        // Smooth scaling expands indexed paper to RGB. Compact it first when it fits a texture.
        const bool preview = baseLayer->paperWidth < image.width();
        const bool compact = (!preview || image.height() <= 4096) && compactPaper(image);
        if (preview && !compact) {
            const auto scaled = image.scaledToWidth(baseLayer->paperWidth, Qt::SmoothTransformation);
            if (!scaled.isNull())
                image = scaled;
        }
        root->paperWidth = compact ? current.background.width() : image.width();
        if (adapt)
            image = Adaptive::paper(current, std::move(image));
        auto *texture = window()->createTextureFromImage(image, QQuickWindow::TextureHasMipmaps);
        const auto imageNode = [&] {
            auto *node = window()->createImageNode();
            node->setTexture(texture);
            node->setFiltering(QSGTexture::Linear);
            node->setMipmapFiltering(QSGTexture::Linear);
            return node;
        };
        delete paper;
        paper = imageNode();
        paper->setOwnsTexture(true);
        root->prependChildNode(paper);
        if (compact) {
            // Stretch only the uniform middle, preserving both margins at their original scale.
            constexpr int side = 3 * edge / 4;
            const auto margin = implicitWidth() * side / root->paperWidth;
            paper->setSourceRect(0, 0, side, image.height());
            paper->setRect(0, 0, margin, implicitHeight());
            auto *middle = imageNode();
            middle->setSourceRect(side, 0, image.width() - 2 * side, image.height());
            middle->setRect(margin, 0, implicitWidth() - 2 * margin, implicitHeight());
            paper->appendChildNode(middle);
            auto *right = imageNode();
            right->setSourceRect(image.width() - side, 0, side, image.height());
            right->setRect(implicitWidth() - margin, 0, margin, implicitHeight());
            paper->appendChildNode(right);
        } else {
            paper->setRect(0, 0, implicitWidth(), implicitHeight());
        }
    }

    root->setPageRect(boundingRect(), behind);
    if (!behind) {
        if (old)
            for (int id : std::as_const(rebuild))
                root->remove(id);
        rebuild.clear();
    }
    for (int id : std::as_const(changed)) {
        auto stroke = current.strokes.constFind(id);
        if (stroke == current.strokes.cend() || !belongs(id, *stroke)) {
            root->remove(id);
            continue;
        }
        if (behind && old)
            root->remove(id);
        const bool live = !behind && id == nextId && writing() && !erasing && !(stencil && stencil->dragging())
                          && (selected == Pen || selected == Calligraphy || selected == Highlighter);
        auto *node = root->stroke(stroke->layer(), id, live && selected != Highlighter);
        if (adapt)
            node->sync(Adaptive::ink(*stroke), window(), sourceRect(id), live);
        else
            node->sync(*stroke, window(), sourceRect(id), live);
    }
    changed.clear();
    if (moving) {
        QMatrix4x4 matrix;
        matrix.translate(drag.x(), drag.y());
        for (int id : std::as_const(selection)) {
            const auto stroke = current.strokes.constFind(id);
            if (stroke == current.strokes.cend())
                continue;
            if (auto *node = root->nodes.value({stroke->layer(), id}))
                node->previewMove(matrix);
        }
    }
    return root;
}
