#include "canvas/canvas.h"
#include "canvas/render/base_layer.h"
#include "canvas/tools/laser_trail.h"
#include "page/paper/paper.h"

#include <QFontInfo>
#include <QGuiApplication>
#include <QQuickWindow>
#include <QSurfaceFormat>
#include <utility>

void Canvas::configureSurface()
{
    QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL);
#ifdef Q_OS_LINUX
    // The 2D scene clips to axis-aligned rectangles. Avoid depth/stencil attachments for MSAA.
    if (!qEnvironmentVariableIsSet("QSG_NO_DEPTH_BUFFER"))
        qputenv("QSG_NO_DEPTH_BUFFER", "1");
    if (!qEnvironmentVariableIsSet("QSG_NO_STENCIL_BUFFER"))
        qputenv("QSG_NO_STENCIL_BUFFER", "1");
#endif
    auto format = QSurfaceFormat::defaultFormat();
    format.setSamples(4);
    // Wayland already schedules presentation. Waiting again added a frame in the ink benchmark.
    if (QGuiApplication::platformName().startsWith("wayland"))
        format.setSwapInterval(0);
    QSurfaceFormat::setDefaultFormat(format);
    // Resolve the default font before the first ruler label blocks scene graph sync.
    (void)QFontInfo(QGuiApplication::font()).family();
}

Canvas::Canvas(QQuickItem *parent) : QQuickItem(parent), baseLayer(new BaseLayer(this))
{
    setFlag(ItemHasContents);
    setClip(true);
    setAcceptedMouseButtons(Qt::LeftButton);
    setKeepMouseGrab(true);
    connect(this, &Canvas::widthChangedMm, this, &Canvas::rebuildCursors);
    connect(this, &Canvas::inkColorChanged, this, &Canvas::rebuildCursors);
    connect(this, &QQuickItem::scaleChanged, this, &Canvas::rebuildCursors);
    rebuildCursors();
    connect(this, &QQuickItem::widthChanged, this, &Canvas::refreshLayer);
    connect(this, &QQuickItem::heightChanged, this, &Canvas::refreshLayer);
    connect(this, &QQuickItem::scaleChanged, this, &Canvas::refreshLayer);
    settleTimer.setSingleShot(true);
    settleTimer.setTimerType(Qt::PreciseTimer);
    connect(&settleTimer, &QTimer::timeout, this, [this] { settleTip(previous); });
    pendingFrame.setSingleShot(true);
    pendingFrame.setTimerType(Qt::PreciseTimer);
    connect(&pendingFrame, &QTimer::timeout, this, [this] {
        if (pendingTip != NoTip && host && host->isExposed() && (isVisible() || pendingTip == ScheduledTip))
            QCoreApplication::postEvent(host, new QEvent(QEvent::UpdateRequest));
    });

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
        resetButtons();
        if (host) {
            host->removeEventFilter(this);
            if (tipFrame == Requested || pendingTip == ScheduledTip)
                host->requestUpdate();
        }
        pendingTip = NoTip;
        tipFrame = Idle;
        host = data.window;
        if (host)
            host->installEventFilter(this);
    }
    if ((change == ItemEnabledHasChanged || change == ItemVisibleHasChanged) && !data.boolValue)
        resetButtons();
    if (change == ItemSceneChange || change == ItemDevicePixelRatioHasChanged) {
        emit pixelDensityChanged();
        rebuildCursors();
        refreshLayer();
    }
    if (change == ItemTransformHasChanged && baseLayer->tileSide)
        baseLayer->polish();
}

void Canvas::loadPage(Page page, bool storedIds, bool pressed)
{
    baseLayer->cacheTimer.stop();
    cancel();
    clearSelection();
    resetButtons();
    if (stencil)
        setGuide(NoGuide, {});
    delete std::exchange(laser, nullptr);
    history = {};
    // Keep at most one hidden dense scene. Releasing its GPU buffers on contact stalls the first stroke.
    delete baseLayer->retiring.data();
    if (pressed && baseLayer->lastInkId && !baseLayer->replaced && window()) {
        auto *old = std::exchange(baseLayer, new BaseLayer(this));
        baseLayer->retiring = old;
        // Keep the replacement before the hidden layer and its shader source, below live ink.
        baseLayer->stackBefore(old);
        old->setVisible(false);
        auto &release = old->cacheTimer;
        release.disconnect(this);
        connect(&release, &QTimer::timeout, old, &QObject::deleteLater);
        connect(this, &Canvas::writingChanged, old, [this, old] {
            if (writing())
                old->cacheTimer.stop();
            else
                old->cacheTimer.start();
        });
        release.start(200);
    }
    if (page.strokes.size() >= cacheThreshold && !storedIds) {
        page.spaceStrokeIds(page.strokes.size());
    } else if (storedIds && page.strokes.size() >= cacheThreshold && page.strokes.firstKey() == 1) {
        // Old conversions can have a packed prefix followed by newly appended, already spaced strokes.
        auto it = page.strokes.cbegin();
        int count = 0;
        while (it != page.strokes.cend() && it.key() == count + 1) {
            ++it;
            ++count;
        }
        if (count >= cacheThreshold && (it == page.strokes.cend() || it.key() > count * idStride) &&
            !hasStrokeHistory(count * idStride)) {
            page.spaceStrokeIds(count);
            page.packedCount = count;
        }
    }
    const bool modeChanged = isCanvas() != page.isCanvas();
    current = std::move(page);
    if (modeChanged) {
        setClip(!isCanvas());
        setAcceptedMouseButtons(isCanvas() ? Qt::LeftButton | Qt::MiddleButton : Qt::LeftButton);
    }
    editingText = 0;
    nextId = current.strokes.isEmpty() ? 0 : current.strokes.lastKey();
    baseLayer->lastInkId = current.strokes.size() >= cacheThreshold ? nextId : 0;
    baseLayer->groupStart = 0;
    baseLayer->dirty.clear();
    refreshPaper();
    dirty.clear();
    if (pendingTip == ScheduledTip && host)
        host->requestUpdate();
    pendingTip = NoTip;
    rebuild.clear();
    replaced = true;
    update();
    emit historyChanged();
    emit inkColorChanged();
    if (modeChanged)
        emit canvasModeChanged();
    emit pageLoaded(storedIds);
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
        nextId = qMax(nextId, it.key());
        invalidate(it.key());
    }
    update();
}

QString Canvas::record(const PageEdit &edit)
{
    return history.commit(edit, current) ? QString() : "This edit is too large to undo safely. Try a smaller change.";
}

QString Canvas::commit(PageEdit edit)
{
    if (!edit.paper && edit.before.isEmpty() && edit.after.isEmpty())
        return {};
    if (const auto error = record(edit); !error.isEmpty()) {
        apply(edit, true);
        clearSelection();
        return error;
    }
    scheduleCache();
    emit editApplied(edit.before, edit.after);
    emit historyChanged();
    emit edited();
    return {};
}

void Canvas::applyHistoryEdit(const PageEdit &edit, bool reverse)
{
    cancel();
    clearSelection();
    apply(edit, reverse);
    emit editApplied(reverse ? edit.after : edit.before, reverse ? edit.before : edit.after);
    emit historyChanged();
    emit edited();
}

void Canvas::undo()
{
    if (canUndo())
        applyHistoryEdit(history.undo(), true);
}

void Canvas::redo()
{
    if (canRedo())
        applyHistoryEdit(history.redo(), false);
}
