#include "canvas/render/base_layer.h"
#include "canvas/render/adaptive.h"
#include "canvas/render/page_node.h"
#include "canvas/tools/stencil.h"
#include "page/paper/paper.h"

#include <QQmlProperty>
#include <QQuickWindow>
#include <QSGImageNode>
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

// A drag can transform the cached ink without moving the paper underneath it.
class Canvas::PaperLayer final : public QQuickItem {
    QImage source;
    int renderedWidth = 0, reduction = 0;
    bool recolored = false;

public:
    int paperWidth = 0;

    explicit PaperLayer(Canvas *canvas) : QQuickItem(canvas)
    {
        setFlag(ItemHasContents);
        setZ(-2);
    }

    QSGNode *updatePaintNode(QSGNode *old, UpdatePaintNodeData *) override
    {
        auto *canvas = static_cast<Canvas *>(parentItem());
        const auto &page = canvas->current;
        const bool adapt = canvas->adaptive && !canvas->darkPaper && Adaptive::allowed(page);
        const bool indexed = page.background.format() == QImage::Format_Indexed8;
        // Share the active page's pixels. Reuploading identical ruled paper stalls a press on the next page.
        const bool reuse = old && indexed && paperWidth == renderedWidth && page.reduction == reduction
                           && adapt == recolored && samePaperImage(source, page.background);
        source = indexed ? page.background : QImage{};
        if (reuse)
            return old;
        delete old;
        if (page.background.isNull())
            return nullptr;
        renderedWidth = paperWidth;
        reduction = page.reduction;
        recolored = adapt;
        auto image = page.background;
        // Smooth scaling expands indexed paper to RGB. Compact it first when it fits a texture.
        const bool preview = paperWidth < image.width();
        const bool compact = (!preview || image.height() <= 4096) && compactPaper(image);
        if (preview && !compact) {
            const auto scaled = image.scaledToWidth(paperWidth, Qt::SmoothTransformation);
            if (!scaled.isNull())
                image = scaled;
        }
        if (adapt)
            image = Adaptive::paper(page, std::move(image));
        auto *texture = window()->createTextureFromImage(image, QQuickWindow::TextureHasMipmaps);
        const auto imageNode = [&] {
            auto *node = window()->createImageNode();
            node->setTexture(texture);
            node->setFiltering(QSGTexture::Linear);
            node->setMipmapFiltering(QSGTexture::Linear);
            return node;
        };
        auto *paper = imageNode();
        paper->setOwnsTexture(true);
        if (compact) {
            // Stretch only the uniform middle, preserving both margins at their original scale.
            constexpr int side = 3 * edge / 4;
            const auto margin = canvas->implicitWidth() * side / page.background.width();
            paper->setSourceRect(0, 0, side, image.height());
            paper->setRect(0, 0, margin, canvas->implicitHeight());
            auto *middle = imageNode();
            middle->setSourceRect(side, 0, image.width() - 2 * side, image.height());
            middle->setRect(margin, 0, canvas->implicitWidth() - 2 * margin, canvas->implicitHeight());
            paper->appendChildNode(middle);
            auto *right = imageNode();
            right->setSourceRect(image.width() - side, 0, side, image.height());
            right->setRect(canvas->implicitWidth() - margin, 0, margin, canvas->implicitHeight());
            paper->appendChildNode(right);
        } else {
            paper->setRect(canvas->isCanvas() ? boundingRect() : QRectF(0, 0, canvas->implicitWidth(), canvas->implicitHeight()));
        }
        return paper;
    }
};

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
        setTransformOrigin(TopLeft);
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
        if (!layer->tileSide)
            return canvas->syncPage(old, true, this);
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
    setTransformOrigin(TopLeft);
    QQmlProperty::write(this, "layer.samples", 4);
    cacheTimer.setSingleShot(true);
    connect(&cacheTimer, &QTimer::timeout, canvas, &Canvas::cacheInk);
}

void Canvas::BaseLayer::preview()
{
    auto *canvas = static_cast<Canvas *>(parentItem());
    const auto &strokes = canvas->current.strokes;
    if (!transformed && !tileSide && lastInkId && canvas->arrowPreview.isEmpty()) {
        if (canvas->selection.size() == strokes.size()) {
            transformed = this;
        } else if (groupStart) {
            qsizetype matches = 0;
            for (auto it = strokes.lowerBound(groupStart); it != strokes.cend() && it.key() <= lastInkId; ++it) {
                if (it->layer() != 1)
                    continue;
                if (!canvas->selection.contains(it.key())) {
                    matches = 0;
                    break;
                }
                ++matches;
            }
            if (matches && matches == canvas->selection.size())
                transformed = tiles.value({});
        }
    }
    if (!transformed) {
        refreshInk();
        return;
    }
    transformed->setPosition(canvas->selectionTransform().map(QPointF{}));
    transformed->setRotation(canvas->angle);
}

void Canvas::BaseLayer::updatePolish()
{
    auto *canvas = static_cast<Canvas *>(parentItem());
    if (!window() || canvas->baseLayer != this)
        return;
    if (!tileSide) {
        if (auto *group = tiles.value({})) {
            group->dirty.unite(dirty);
            if (!dirty.isEmpty() || canvas->moving)
                group->update();
        }
        return;
    }

    const int side = tileSide;
    const auto density = canvas->pixelDensity() * canvas->scale();
    const auto bounds = canvas->boundingRect();
    const auto view = canvas->mapRectFromScene(QRectF({}, window()->size())).intersected(bounds);
    const auto pixels = [&](QRectF rect) {
        return QRectF(rect.x() * density.width(), rect.y() * density.height(),
                      rect.width() * density.width(), rect.height() * density.height()).toAlignedRect();
    };
    const auto visible = pixels(view);
    const auto page = pixels(bounds);
    const auto inverse = canvas->selectionTransform().inverted();
    auto previous = std::exchange(tiles, {});
    for (int y = qFloor(qreal(visible.top()) / side) * side; y <= visible.bottom(); y += side) {
        for (int x = qFloor(qreal(visible.left()) / side) * side; x <= visible.right(); x += side) {
            const QPoint origin(x, y);
            const auto rect = QRect(x, y, side, side).intersected(page);
            auto *tile = previous.take(origin);
            if (!tile || !dirty.isEmpty()) {
                const QRectF area(rect.x() / density.width(), rect.y() / density.height(),
                                  rect.width() / density.width(), rect.height() / density.height());
                const auto source = inverse.mapRect(area);
                // An empty layer still allocates a multisampled render target.
                const auto &strokes = canvas->current.strokes;
                auto it = strokes.cbegin();
                for (; it != strokes.cend() && it.key() <= lastInkId; ++it) {
                    const bool dragging = canvas->moving && canvas->selection.contains(it.key());
                    if (InkTile::intersects(*it, dragging ? source : area))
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
    if (baseLayer->transformed)
        baseLayer->refreshInk();
    const auto density = pixelDensity() * scale();
    const QSize pixels(qCeil(width() * density.width()), qCeil(height() * density.height()));
    const int needed = qRound(implicitWidth() * std::max(density.width(), density.height()));
    if (!paperLayer)
        paperLayer = new PaperLayer(this);
    const int original = current.background.width();
    if (baseLayer->replaced) {
        // Round up for small resizes and only filter if it cuts the upload by at least half.
        const int preview = (needed + 255) / 256 * 256;
        paperLayer->paperWidth = preview > 0 && preview * 3 <= original * 2 ? preview : original;
        const auto area = boundingRect();
        paperLayer->setPosition(area.topLeft());
        paperLayer->setSize(area.size());
        paperLayer->update();
    } else if (paperLayer->paperWidth < original && needed > paperLayer->paperWidth) {
        // Promote once per page. Mipmaps cover subsequent zoom-outs.
        paperLayer->paperWidth = original;
        paperLayer->update();
    }
    const bool dense = baseLayer->lastInkId && !pixels.isEmpty();
    const bool large = isCanvas() || pixels.width() > 4096 || pixels.height() > 4096 ||
                       pixels.width() * pixels.height() > 8'000'000;
    int side = dense && large ? 1024 : 0;
    if (dense && window() && !baseLayer->groupStart && selection.isEmpty()) {
        // Skip offscreen rows of handwriting without duplicating long strokes across many tiles.
        const int small = large ? 512 : 256;
        const auto excess = pixels - window()->size() * window()->effectiveDevicePixelRatio();
        if (std::max(excess.width(), excess.height()) >= 2 * small &&
            std::ranges::all_of(current.strokes, [&](const Stroke &s) {
                return s.bounds.width() * density.width() <= 2 * small &&
                       s.bounds.height() * density.height() <= 2 * small;
            }))
            side = small;
    }
    const bool cache = dense && !side;
    if (baseLayer->tileSide != side) {
        baseLayer->tileSide = side;
        setFlag(ItemObservesViewport, side != 0);
        baseLayer->replaced = true;
        baseLayer->update();
    }
    qDeleteAll(baseLayer->tiles);
    baseLayer->tiles.clear();
    if (side)
        baseLayer->polish();
    if (cache) {
        // Keep one texel per screen pixel instead of stretching ink to a fractional edge.
        baseLayer->setSize({pixels.width() / density.width(), pixels.height() / density.height()});
        QQmlProperty::write(baseLayer, "layer.textureSize", pixels);
        if (baseLayer->groupStart)
            baseLayer->tiles.insert({}, new InkTile(baseLayer, baseLayer->boundingRect(), pixels));
    } else {
        baseLayer->setSize(size());
    }
    QQmlProperty::write(baseLayer, "layer.enabled", cache);
    if (cache && moving)
        baseLayer->preview();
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
    // Qt Quick's local origin stays at (0,0). The viewport can move into negative coordinates.
    if (isCanvas())
        setImplicitSize(canvasRadius, canvasRadius);
    else
        setImplicitSize(size.width() * pageScale, size.height() * pageScale);
    refreshLayer();
    // Include the negative half in Qt Quick's mouse hit test. The canvas above handles the press.
    paperLayer->setAcceptedMouseButtons(isCanvas() ? acceptedMouseButtons() : Qt::NoButton);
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
    if (std::exchange(pendingTip, NoTip) != NoTip) {
        tipFrame = Submitting;
        auto *surface = window();
        connect(surface, &QQuickWindow::afterFrameEnd, this, [this, surface] {
            if (host == surface && std::exchange(tipFrame, Idle) == Requested)
                surface->requestUpdate();
        }, Qt::ConnectionType(Qt::QueuedConnection | Qt::SingleShotConnection));
    }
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
    } else if (behind && changed.size() >= cacheThreshold && changed.size() >= current.strokes.size()) {
        delete old;
        old = nullptr;
    }
    const auto preview = selectionTransform();
    const auto inverse = preview.inverted();
    const auto sourceRect = [&](int id) {
        if (!tile || !baseLayer->tileSide)
            return boundingRect();
        // Crop filled shapes and translucent bitmaps with a gutter for linear filtering.
        QRectF area(tile->position(), tile->size());
        if (moving && selection.contains(id))
            area = inverse.mapRect(area);
        return boundingRect().intersected(area.adjusted(-1, -1, 1, 1).toAlignedRect());
    };
    const auto belongs = [&](int id, const Stroke &stroke) {
        if (id == editingText)
            return false;
        if (moving && arrowPreview.contains(id))
            return !behind;
        if (!behind)
            return !baseLayer->containsStroke(id, stroke);
        if (!baseLayer->tileSide) {
            const bool grouped = baseLayer->groupStart && id >= baseLayer->groupStart && stroke.layer() == 1;
            return baseLayer->containsStroke(id, stroke) && grouped == bool(tile);
        }
        if (!tile)
            return stroke.isImage();
        return id <= baseLayer->lastInkId && InkTile::intersects(stroke, sourceRect(id));
    };
    auto *root = old ? static_cast<PageNode *>(old) : new PageNode;
    const bool adapt = adaptive && Adaptive::allowed(current);
    root->setPageRect(boundingRect(), behind);
    if (!behind) {
        if (old)
            for (int id : std::as_const(rebuild))
                root->remove(id);
        rebuild.clear();
    }
    const auto sync = [&](int id, const Stroke &stroke) {
        if (moving && arrowPreview.contains(id)) {
            const auto &arrow = *arrowPreview.constFind(id);
            root->stroke(1, id, false)->sync(adapt ? Adaptive::ink(arrow) : arrow, window(), boundingRect(), false, nullptr);
            return;
        }
        const bool live = !behind && id == nextId && writing() && !erasing && !(stencil && stencil->dragging())
                          && (selected == Pen || selected == Calligraphy || selected == Highlighter);
        auto *node = root->stroke(stroke.layer(), id, live && selected != Highlighter);
        const auto *contact = live && settleTimer.isActive() ? &previous : nullptr;
        if (adapt)
            node->sync(Adaptive::ink(stroke), window(), sourceRect(id), live, contact);
        else
            node->sync(stroke, window(), sourceRect(id), live, contact);
    };
    if (!old) {
        for (const auto &[id, stroke] : std::as_const(current.strokes).asKeyValueRange())
            if (belongs(id, stroke))
                sync(id, stroke);
    } else {
        for (int id : std::as_const(changed)) {
            const auto it = current.strokes.constFind(id);
            if (it == current.strokes.cend() || !belongs(id, *it)) {
                root->remove(id);
                continue;
            }
            if (behind)
                root->remove(id);
            sync(id, *it);
        }
    }
    changed.clear();
    if (moving && !(behind && baseLayer->transformed) && !root->nodes.isEmpty()) {
        const QMatrix4x4 matrix(preview);
        for (int id : std::as_const(selection)) {
            if (arrowPreview.contains(id))
                continue;
            const auto stroke = current.strokes.constFind(id);
            if (stroke == current.strokes.cend())
                continue;
            if (auto *node = root->nodes.value({stroke->layer(), id}))
                node->previewMove(matrix);
        }
    }
    return root;
}
