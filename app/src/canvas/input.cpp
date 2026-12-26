#include "canvas/canvas.h"
#include "canvas/base_layer.h"

#include <QCoreApplication>
#include <QMouseEvent>
#include <QQuickWindow>
#include <QTabletEvent>

bool Canvas::eventFilter(QObject *, QEvent *event)
{
    const auto type = event->type();
    if (type == QEvent::Resize) {
        emit pixelDensityChanged();
        if (baseLayer->lastInkId)
            refreshLayer();
    }
    if (type == QEvent::WindowDeactivate || type == QEvent::Hide)
        cancel();
    // A disconnected device can disappear without sending a release.
    if (active == Tablet && !stylus && (type == QEvent::TabletPress || type == QEvent::MouseButtonPress))
        finish(previous, previousPressure);
    if (type != QEvent::TabletPress && type != QEvent::TabletMove && type != QEvent::TabletRelease)
        return false;
    if (type != QEvent::TabletPress && active != Tablet)
        return false;

    auto *e = static_cast<QTabletEvent *>(event);
    const QPointF point = mapFromScene(e->position());
    const auto p = e->pressure();
    if (active == Tablet && e->pointingDevice() != stylus)
        return true;
    // Some Wayland tools report fractional pressure before advertising the capability.
    if (active != Tablet)
        hasPressure = e->device()->hasCapability(QInputDevice::Capability::Pressure);
    hasPressure |= p > 0 && p < 1;
    const auto pressure = hasPressure ? p : 0.5;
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
                               0, 0, 0, 0, 0, 0, e->modifiers(), Qt::NoButton, Qt::NoButton);
            hover.setTimestamp(e->timestamp());
            QCoreApplication::sendEvent(host, &hover);
        }
        stylus = e->pointingDevice();
        begin(Tablet, point, pressure, e->timestamp(), e->pointerType() == QPointingDevice::PointerType::Eraser);
    } else if (active != Tablet) {
        return false;
    } else if (type == QEvent::TabletMove) {
        if (e->buttons().testFlag(Qt::LeftButton))
            move(point, pressure, e->timestamp());
        else
            finish(previous);
    } else if (type == QEvent::TabletRelease && e->button() == Qt::LeftButton) {
        // A zero-pressure lift can already be at the first hover position.
        finish(p > 0 ? point : previous, pressure, e->timestamp());
    }
    event->accept();
    return true;
}

void Canvas::mousePressEvent(QMouseEvent *event)
{
    if (active == None)
        begin(Mouse, event->position(), 0.5, event->timestamp());
}

void Canvas::mouseMoveEvent(QMouseEvent *event)
{
    if (active == Mouse)
        move(event->position(), 0.5, event->timestamp());
}

void Canvas::mouseReleaseEvent(QMouseEvent *event)
{
    if (active == Mouse)
        finish(event->position(), 0.5, event->timestamp());
}

void Canvas::mouseUngrabEvent()
{
    if (active == Mouse)
        cancel();
}
