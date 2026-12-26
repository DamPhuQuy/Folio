#include "canvas/canvas.h"
#include "canvas/base_layer.h"
#include "canvas/laser_trail.h"
#include "page/paper.h"

#include <QGuiApplication>
#include <QQuickWindow>
#include <QSurfaceFormat>
#include <utility>

void Canvas::configureSurface()
{
    auto format = QSurfaceFormat::defaultFormat();
    format.setSamples(4);
    // Wayland already schedules presentation. Waiting again added a frame in the ink benchmark.
    if (QGuiApplication::platformName().startsWith("wayland"))
        format.setSwapInterval(0);
    QSurfaceFormat::setDefaultFormat(format);
}

Canvas::Canvas(QQuickItem *parent) : QQuickItem(parent), baseLayer(new BaseLayer(this))
{
    setFlag(ItemHasContents);
    setClip(true);
    setAcceptedMouseButtons(Qt::LeftButton);
    setKeepMouseGrab(true);
    connect(this, &Canvas::widthChangedMm, this, &Canvas::rebuildCursors);
    connect(this, &QQuickItem::scaleChanged, this, &Canvas::rebuildCursors);
    rebuildCursors();
    connect(this, &QQuickItem::widthChanged, this, &Canvas::refreshLayer);
    connect(this, &QQuickItem::heightChanged, this, &Canvas::refreshLayer);
    connect(this, &QQuickItem::scaleChanged, this, &Canvas::refreshLayer);
    settleTimer.setSingleShot(true);
    settleTimer.setTimerType(Qt::PreciseTimer);
    connect(&settleTimer, &QTimer::timeout, this, [this] { settleTip(previous); });

    // Handle tablet events before Qt Quick converts an unhandled pen to a mouse.
    host = window();
    if (host)
        host->installEventFilter(this);
}

void Canvas::itemChange(ItemChange change, const ItemChangeData &data)
{
    QQuickItem::itemChange(change, data);
    if (change == ItemSceneChange) {
        cancel();
        if (host)
            host->removeEventFilter(this);
        host = data.window;
        if (host)
            host->installEventFilter(this);
    }
    if (change == ItemSceneChange || change == ItemDevicePixelRatioHasChanged) {
        emit pixelDensityChanged();
        rebuildCursors();
        refreshLayer();
    }
}

void Canvas::loadPage(Page page)
{
    baseLayer->cacheTimer.stop();
    cancel();
    clearSelection();
    if (stencil)
        setGuide(NoGuide, {});
    delete std::exchange(laser, nullptr);
    history = {};
    if (page.strokes.size() >= cacheThreshold) {
        QMap<int, Stroke> spaced;
        int id = 0;
        for (auto &stroke : page.strokes) {
            id += idStride;
            spaced.insert(spaced.end(), id, std::move(stroke));
        }
        page.strokes = std::move(spaced);
    }
    current = std::move(page);
    nextId = current.strokes.isEmpty() ? 0 : current.strokes.lastKey();
    baseLayer->lastInkId = current.strokes.size() >= cacheThreshold ? nextId : 0;
    baseLayer->dirty.clear();
    refreshPaper();
    dirty.clear();
    rebuild.clear();
    replaced = true;
    update();
    emit historyChanged();
    emit inkColorChanged();
    emit pageLoaded();
}

void Canvas::apply(const PageEdit &edit, bool reverse)
{
    if (edit.paper) {
        if (stencil)
            setGuide(NoGuide, {});
        if (laser)
            laser->clear();
        swapPaper(current, *edit.paper);
        refreshPaper();
        emit inkColorChanged();
        return;
    }
    const auto &old = reverse ? edit.after : edit.before;
    const auto &replacements = reverse ? edit.before : edit.after;
    for (auto it = old.cbegin(); it != old.cend(); ++it) {
        if (!replacements.contains(it.key())) {
            current.strokes.remove(it.key());
            invalidate(it.key());
        }
    }
    for (auto it = replacements.cbegin(); it != replacements.cend(); ++it) {
        current.strokes.insert(it.key(), *it);
        invalidate(it.key());
    }
    update();
}

void Canvas::commit(PageEdit edit)
{
    if (!edit.paper && edit.before.isEmpty() && edit.after.isEmpty())
        return;
    scheduleCache();
    const auto saved = history.commit(std::move(edit));
    emit editApplied(saved.before, saved.after);
    emit historyChanged();
    emit edited();
}

void Canvas::undo()
{
    cancel();
    clearSelection();
    if (!canUndo())
        return;
    const auto edit = history.undo();
    apply(edit, true);
    emit editApplied(edit.after, edit.before);
    emit historyChanged();
    emit edited();
}

void Canvas::redo()
{
    cancel();
    clearSelection();
    if (!canRedo())
        return;
    const auto edit = history.redo();
    apply(edit, false);
    emit editApplied(edit.before, edit.after);
    emit historyChanged();
    emit edited();
}
