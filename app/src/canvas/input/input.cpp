#include "canvas/canvas.h"
#include "canvas/render/base_layer.h"

#include <QCoreApplication>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QQuickWindow>
#include <QScreen>
#include <QTabletEvent>
#include <algorithm>

void Canvas::watchStylus(const QPointingDevice *device)
{
    if (stylus == device)
        return;
    resetButtons();
    disconnect(stylusLost);
    stylus = device;
    stylusLost = connect(device, &QObject::destroyed, this, [this] {
        if (active == Tablet)
            finish(previous, previousPressure);
        resetButtons();
    });
}

void Canvas::applyButton()
{
    if (writing() || buttonTool == requestedButtonTool)
        return;
    // A completed temporary lasso remains editable until the user taps outside it.
    if (buttonTool == Loop && requestedButtonTool == Normal && hasSelection())
        return;
    buttonTool = requestedButtonTool;
    if (hasSelection() && buttonTool != Loop && buttonTool != Pan)
        clearSelection();
    rebuildCursors();
    emit toolChanged();
    emit widthChangedMm();
    emit inkColorChanged();
}

void Canvas::resetButtons()
{
    if (std::exchange(spaceHeld, false))
        updateCursor();
    heldButtons = {};
    activeButton = Qt::NoButton;
    requestedButtonTool = Normal;
    if (!writing() && buttonTool == Loop && hasSelection())
        clearSelection();
    applyButton();
}

void Canvas::handleButton(Qt::MouseButton key, bool pressed, bool tipDown)
{
    if (heldButtons.testFlag(key) == pressed)
        return;
    heldButtons.setFlag(key, pressed);
    const bool first = key == Qt::RightButton;
    emit penButton(first ? 1 : 2, pressed);
    if (!pressed) {
        if (activeButton == key && !toggled) {
            activeButton = Qt::NoButton;
            requestedButtonTool = Normal;
            applyButton();
        }
        return;
    }
    const auto action = options.value(first ? "button1Action" : "button2Action", first ? "eraser" : "lasso").toString();
    if (action == "undo" || action == "redo") {
        if (!writing() && !tipDown)
            action == "undo" ? undo() : redo();
        return;
    }
    if (action == "switch") {
        setTool(alternatePen);
        return;
    }
    if (action == "off")
        return;
    toggled = options.value(first ? "button1Mode" : "button2Mode") == "toggle";
    activeButton = toggled && activeButton == key ? Qt::NoButton : key;
    requestedButtonTool = activeButton == Qt::NoButton ? Normal : action == "pan" ? Pan :
                          action == "lasso" ? Loop : EraseInk;
    applyButton();
}

bool Canvas::eventFilter(QObject *, QEvent *event)
{
    const auto type = event->type();
    // A second submission before Wayland has the first can allocate another full window buffer.
    if (type == QEvent::UpdateRequest && tipFrame != Idle) {
        tipFrame = Requested;
        return true;
    }
    // Wayland can request a frame just after refresh. Collect newer moves for at most
    // half a refresh, without extending the original retry deadline.
    if (type == QEvent::UpdateRequest && pendingTip == MovingTip && active == Tablet && host->screen()) {
        const int halfFrame = int(500. / std::max(60., host->screen()->refreshRate()));
        const int wait = std::min(halfFrame, pendingFrame.remainingTime());
        if (wait > 0) {
            pendingTip = ScheduledTip;
            pendingFrame.start(wait);
            return true;
        }
    }
    if (type == QEvent::Resize) {
        emit pixelDensityChanged();
        if (baseLayer->lastInkId)
            refreshLayer();
    }
    if (type == QEvent::WindowDeactivate || type == QEvent::Hide) {
        cancel();
        resetButtons();
    }
    if ((type == QEvent::KeyPress || type == QEvent::KeyRelease) && isCanvas() && isVisible() && isEnabled()) {
        const auto *key = static_cast<QKeyEvent *>(event);
        if (key->key() == Qt::Key_Space) {
            const auto *focus = host->activeFocusItem();
            // Leave typing and keyboard activation of focused controls to Qt Quick.
            if (!spaceHeld && (type == QEvent::KeyRelease || key->modifiers() || writing() ||
                (focus && (focus->flags().testFlag(ItemAcceptsInputMethod) || focus->property("visualFocus").toBool()))))
                return false;
            if (!key->isAutoRepeat()) {
                spaceHeld = type == QEvent::KeyPress;
                updateCursor();
            }
            return true;
        }
    }
    if (type == QEvent::MouseMove && !writing() && tabletHover) {
        const auto *mouse = static_cast<QMouseEvent *>(event);
        if (mouse->source() == Qt::MouseEventNotSynthesized &&
            mouse->pointingDevice()->type() == QInputDevice::DeviceType::Mouse) {
            tabletHover = eraserHover = false;
            updateCursor();
        }
    }
    if (rotating() || (type != QEvent::TabletPress && type != QEvent::TabletMove && type != QEvent::TabletRelease))
        return false;
    auto *e = static_cast<QTabletEvent *>(event);
    if ((type == QEvent::TabletPress || type == QEvent::TabletRelease) &&
        (e->button() == Qt::RightButton || e->button() == Qt::MiddleButton) &&
        e->pointerType() == QPointingDevice::PointerType::Pen) {
        if (!isVisible() || !isEnabled() || (writing() && e->pointingDevice() != stylus))
            return false;
        if (type == QEvent::TabletPress && !writing()) {
            for (auto *item = static_cast<QQuickItem *>(this); item; item = item->parentItem())
                if ((item == this || item->clip()) && !item->contains(item->mapFromScene(e->position())))
                    return false;
            watchStylus(e->pointingDevice());
        } else if (stylus != e->pointingDevice()) {
            return false;
        }
        handleButton(e->button(), type == QEvent::TabletPress, e->buttons().testFlag(Qt::LeftButton));
        if (active == Tablet && !e->buttons().testFlag(Qt::LeftButton))
            finish(previous, previousPressure);
        e->accept();
        return true;
    }
    // Wayland can deliver tip-up and side-button-up in one event with only LeftButton as the changed key.
    const auto syncButtons = [&] {
        const auto side = e->buttons() & (Qt::RightButton | Qt::MiddleButton);
        if (side == heldButtons || e->pointerType() != QPointingDevice::PointerType::Pen)
            return;
        for (auto key : {Qt::RightButton, Qt::MiddleButton})
            if (heldButtons.testFlag(key) != side.testFlag(key))
                handleButton(key, side.testFlag(key), true);
    };
    if (type != QEvent::TabletPress && active != Tablet) {
        if (heldButtons && stylus == e->pointingDevice())
            syncButtons();
        const bool tip = e->pointerType() == QPointingDevice::PointerType::Eraser;
        if (type == QEvent::TabletMove && !writing() && (!tabletHover || eraserHover != tip)) {
            tabletHover = true;
            eraserHover = tip;
            updateCursor();
        }
        return false;
    }
    const QPointF point = mapFromScene(e->position());
    const auto p = e->pressure();
    if (active == Tablet && e->pointingDevice() != stylus)
        return true;
    // Some Wayland tools report fractional pressure before advertising the capability.
    if (active != Tablet)
        hasPressure = e->device()->hasCapability(QInputDevice::Capability::Pressure);
    hasPressure |= p > 0 && p < 1;
    const auto pressure = hasPressure ? p : -1;
    if (type == QEvent::TabletPress && e->button() == Qt::LeftButton && active != Mouse) {
        if (active == Tablet)
            finish(previous);
        if (!isVisible() || !isEnabled() || !contains(point))
            return false;
        // The scrolled part of the sheet can extend behind the toolbar.
        for (auto *item = parentItem(); item; item = item->parentItem())
            if (item->clip() && !item->contains(item->mapFromScene(e->position())))
                return false;
        // A pen can touch down without hovering first. Let Qt Quick locate the cursor item.
        if (host && host->cursor() != cursor()) {
            QTabletEvent hover(QEvent::TabletMove, e->pointingDevice(), e->position(), e->globalPosition(),
                               0, 0, 0, 0, 0, 0, e->modifiers(), Qt::NoButton, heldButtons);
            hover.setTimestamp(e->timestamp());
            QCoreApplication::sendEvent(host, &hover);
        }
        watchStylus(e->pointingDevice());
        syncButtons();
        begin(Tablet, point, pressure, e->timestamp(), e->pointerType() == QPointingDevice::PointerType::Eraser);
    } else if (active != Tablet) {
        return false;
    } else if (type == QEvent::TabletMove) {
        syncButtons();
        if (e->buttons().testFlag(Qt::LeftButton))
            move(point, pressure, e->timestamp());
        else
            finish(previous);
    } else if (type == QEvent::TabletRelease && e->button() == Qt::LeftButton) {
        syncButtons();
        // A zero-pressure lift can already be at the first hover position.
        finish(p > 0 ? point : previous, pressure, e->timestamp());
    }
    event->accept();
    return true;
}

void Canvas::mousePressEvent(QMouseEvent *event)
{
    if (active == None) {
        panning = event->button() == Qt::MiddleButton;
        begin(Mouse, event->position(), -1, event->timestamp());
    }
}

void Canvas::mouseMoveEvent(QMouseEvent *event)
{
    if (active == Mouse)
        move(event->position(), -1, event->timestamp());
}

void Canvas::mouseReleaseEvent(QMouseEvent *event)
{
    if (active == Mouse)
        finish(event->position(), -1, event->timestamp());
}

void Canvas::mouseUngrabEvent()
{
    if (active == Mouse)
        cancel();
}
