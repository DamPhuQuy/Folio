#pragma once

#include "canvas/canvas.h"

#include <QQuickWindow>
#include <QTabletEvent>

struct Surface {
    QQuickWindow window;
    struct TestCanvas : Canvas {
        using Canvas::Canvas;
        using Canvas::insertSelection;
    } canvas{window.contentItem()};
    QPointingDevice pen;
    Qt::MouseButtons sides;

    explicit Surface(QPointingDevice::PointerType tip = QPointingDevice::PointerType::Pen)
        : pen(QStringLiteral("Stylus"), 42, QInputDevice::DeviceType::Stylus, tip,
              QInputDevice::Capability::Position | QInputDevice::Capability::Pressure, 1, 1)
    {
        window.resize(400, 400);
        // Keep the image size stable when a tiling compositor configures the window.
        window.setMinimumSize(window.size());
        window.setMaximumSize(window.size());
        canvas.setSize(window.size());
    }

    void tablet(QEvent::Type type, QPointF pos, qreal pressure, quint64 timestamp = 0)
    {
        QTabletEvent event(type, &pen, pos, window.mapToGlobal(pos), pressure, 0, 0, 0, 0, 0,
                           Qt::NoModifier, type == QEvent::TabletMove ? Qt::NoButton : Qt::LeftButton,
                           sides | (pressure > 0 ? Qt::LeftButton : Qt::NoButton));
        event.setTimestamp(timestamp);
        QCoreApplication::sendEvent(&window, &event);
    }

    void button(Qt::MouseButton key, bool down, bool tip = false)
    {
        const QPointF point(80, 60);
        sides.setFlag(key, down);
        auto held = sides;
        if (tip)
            held |= Qt::LeftButton;
        QTabletEvent event(down ? QEvent::TabletPress : QEvent::TabletRelease, &pen,
                           point, window.mapToGlobal(point), tip ? 0.5 : 0., 0, 0, 0, 0, 0,
                           Qt::NoModifier, key, held);
        QCoreApplication::sendEvent(&window, &event);
    }

    void stroke(QPointF start, QPointF end)
    {
        tablet(QEvent::TabletPress, start, 0.3);
        tablet(QEvent::TabletMove, end, 0.8);
        tablet(QEvent::TabletRelease, end, 0);
    }
};
