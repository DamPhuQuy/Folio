#include "canvas/canvas.h"
#include "canvas/laser_trail.h"
#include "canvas/stencil.h"

#include <QPainter>
#include <QPixmap>
#include <QQuickWindow>
#include <algorithm>
#include <cmath>
#include <utility>

int Canvas::guide() const
{
    if (!stencil)
        return NoGuide;
    return stencil->isRuler() ? Ruler : Protractor;
}

void Canvas::setGuide(int kind, QPointF center)
{
    if (kind < NoGuide || kind > Protractor)
        return;
    cancel();
    delete std::exchange(stencil, nullptr);
    if (kind != NoGuide)
        stencil = new Stencil(this, kind == Ruler, center);
    emit guideChanged();
}

void Canvas::turnGuide(int degrees)
{
    if (stencil && !writing())
        stencil->turn(stencil->rotation() + degrees);
}

void Canvas::rebuildCursors()
{
    const auto dpr = window() ? window()->effectiveDevicePixelRatio() : 1.0;
    const auto ring = [dpr](qreal radius, QColor color) {
        const int hot = qCeil(radius) + 2;
        const int side = qRound((2 * hot + 1) * dpr);
        QPixmap image(side, side);
        image.setDevicePixelRatio(dpr);
        image.fill(Qt::transparent);
        QPainter painter(&image);
        painter.setRenderHint(QPainter::Antialiasing);
        const QPointF center(hot + 0.5, hot + 0.5);
        painter.setPen(Qt::white);
        painter.drawEllipse(center, radius + 1, radius + 1);
        painter.setPen(color);
        painter.drawEllipse(center, radius, radius);
        painter.end();
        return QCursor(image, hot, hot);
    };
    const auto radius = penRadius(widthMm(), false, 1) * scale();
    tipCursor = ring(std::max(4.0, radius), QColor(0x17, 0x2f, 0x49));
    eraserCursor = ring(eraserRadius * scale(), QColor(0xb3, 0x35, 0x35));
    updateCursor();
}

void Canvas::updateCursor()
{
    if (selected == Eraser || (active == Tablet && erasing))
        setCursor(eraserCursor);
    else if (selected == Calligraphy || selected == Pen)
        setCursor(active == Tablet ? QCursor(Qt::BlankCursor) : tipCursor);
    else if (selected == Highlighter)
        setCursor(tipCursor);
    else if (selected == Text)
        setCursor(Qt::IBeamCursor);
    else
        setCursor(selected == Select ? Qt::ArrowCursor : Qt::CrossCursor);
}

void Canvas::setTool(int tool)
{
    if (tool < Calligraphy || tool > Laser || tool == selected)
        return;
    cancel();
    clearSelection();
    if (stencil && tool != Calligraphy && tool != Pen && tool != Highlighter)
        setGuide(NoGuide, {});
    delete std::exchange(laser, nullptr);
    selected = static_cast<Tool>(tool);
    emit toolChanged();
    emit inkColorChanged();
    emit widthChangedMm();
}

void Canvas::setWidthMm(qreal mm)
{
    if (!std::isfinite(mm) || selected == Eraser || selected == Select || selected == Laser)
        return;
    mm = selected == Highlighter ? std::clamp(mm, 1.0, 12.0) : std::clamp(mm, 0.2, 2.0);
    if (mm == widthMm())
        return;
    presets.widths[preset()] = mm;
    emit widthChangedMm();
}

QColor Canvas::inkColor() const
{
    if (presets.colors[preset()].isValid())
        return presets.colors[preset()];
    if (!current.background.isNull() && current.background.pixelColor(0, 0).lightness() < 108)
        return Qt::white;
    return QColor(0x17, 0x2f, 0x49);
}

void Canvas::setInkColor(QColor color)
{
    if (selected == Eraser || selected == Select || selected == Laser || !color.isValid())
        return;
    color.setAlpha(255);
    if (presets.colors[preset()] == color)
        return;
    presets.colors[preset()] = color;
    emit inkColorChanged();
}
