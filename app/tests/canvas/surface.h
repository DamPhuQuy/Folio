#pragma once

#include "canvas/canvas.h"

#include <QQuickWindow>
#include <QTabletEvent>

struct Surface {
    QQuickWindow window;
    Canvas canvas{window.contentItem()};
    QPointingDevice pen;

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
                           pressure > 0 ? Qt::LeftButton : Qt::NoButton);
        event.setTimestamp(timestamp);
        QCoreApplication::sendEvent(&window, &event);
    }

    void stroke(QPointF start, QPointF end)
    {
        tablet(QEvent::TabletPress, start, 0.3);
        tablet(QEvent::TabletMove, end, 0.8);
        tablet(QEvent::TabletRelease, end, 0);
    }
};
