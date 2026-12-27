#include "canvas/render/base_layer.h"
#include "canvas/render/adaptive.h"
#include "canvas/render/page_node.h"
#include "canvas/tools/stencil.h"

#include <QQmlProperty>
#include <QQuickWindow>
#include <QSGTexture>
#include <algorithm>
#include <cmath>
#include <utility>

Canvas::BaseLayer::BaseLayer(Canvas *canvas) : QQuickItem(canvas)
{
    setFlag(ItemHasContents);
    setZ(-1);
    QQmlProperty::write(this, "layer.samples", 4);
    cacheTimer.setSingleShot(true);
    connect(&cacheTimer, &QTimer::timeout, canvas, &Canvas::cacheInk);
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
    // shortcut: render oversize pages as vectors, tile the cache if deep zoom becomes a bottleneck.
    const bool cache = baseLayer->lastInkId && !pixels.isEmpty() && pixels.width() <= 4096 &&
                       pixels.height() <= 4096 && pixels.width() * pixels.height() <= 8'000'000;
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
    baseLayer->update();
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
        // An extra dense-layer repaint at pen-up can stall the next stroke.
        if (!baseLayer->lastInkId || !baseLayer->dirty.isEmpty())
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
    baseLayer->lastInkId = nextId;
    refreshLayer();
    update();
}

QSGNode *Canvas::updatePaintNode(QSGNode *old, UpdatePaintNodeData *)
{
    return syncPage(old, false);
}

QSGNode *Canvas::syncPage(QSGNode *old, bool behind)
{
    auto &changed = behind ? baseLayer->dirty : dirty;
    auto &reset = behind ? baseLayer->replaced : replaced;
    if (reset) {
        delete old;
        old = nullptr;
        reset = false;
    }
    auto *root = static_cast<PageNode *>(old);
    if (!root) {
        root = new PageNode;
        changed.clear();
        for (auto it = current.strokes.cbegin(); it != current.strokes.cend(); ++it)
            if (behind == baseLayer->containsStroke(it.key(), *it))
                changed.insert(it.key());
    }

    auto *&paper = root->paper;
    const bool adapt = adaptive && Adaptive::allowed(current);
    if (behind && !current.background.isNull() &&
        (!paper || paper->texture()->textureSize().width() < baseLayer->paperWidth)) {
        auto image = current.background;
        if (baseLayer->paperWidth < image.width()) {
            const auto preview = image.scaledToWidth(baseLayer->paperWidth, Qt::SmoothTransformation);
            if (!preview.isNull())
                image = preview;
        }
        if (adapt)
            image = Adaptive::paper(current, std::move(image));
        auto *texture = window()->createTextureFromImage(image, QQuickWindow::TextureHasMipmaps);
        if (paper) {
            paper->setTexture(texture);
        } else {
            paper = window()->createImageNode();
            paper->setTexture(texture);
            paper->setOwnsTexture(true);
            paper->setFiltering(QSGTexture::Linear);
            paper->setMipmapFiltering(QSGTexture::Linear);
            paper->setRect(0, 0, implicitWidth(), implicitHeight());
            root->prependChildNode(paper);
        }
    }

    if (!behind) {
        root->setPageRect(boundingRect());
        if (old)
            for (int id : std::as_const(rebuild))
                root->remove(id);
        rebuild.clear();
    }
    for (int id : std::as_const(changed)) {
        auto stroke = current.strokes.constFind(id);
        if (stroke == current.strokes.cend() || behind != baseLayer->containsStroke(id, *stroke)) {
            root->remove(id);
            continue;
        }
        if (behind && old)
            root->remove(id);
        const bool live = !behind && id == nextId && writing() && !erasing && !(stencil && stencil->dragging())
                          && (selected == Pen || selected == Calligraphy || selected == Highlighter);
        auto *node = root->stroke(stroke->layer(), id, live && selected != Highlighter);
        if (adapt)
            node->sync(Adaptive::ink(*stroke), window(), boundingRect(), live);
        else
            node->sync(*stroke, window(), boundingRect(), live);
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
