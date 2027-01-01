#include "canvas/canvas.h"
#include "canvas/render/adaptive.h"

#include <QPainter>
#include <QQuickWindow>
#include <algorithm>
#include <cmath>

namespace {
QCursor drawCursor(const QString &style, qreal radius, qreal dpr, QColor color, int line, bool contrast)
{
    if (style == "hidden")
        return Qt::BlankCursor;
    const int hot = qCeil(radius) + line + 1;
    const int side = qRound((2 * hot + 1) * dpr);
    QPixmap image(side, side);
    image.setDevicePixelRatio(dpr);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    const QPointF center(hot + 0.5, hot + 0.5);
    const auto draw = [&](QColor tint, int outline) {
        painter.setPen(QPen(tint, line + 2 * outline, Qt::SolidLine, Qt::RoundCap));
        if (style == "dot") {
            painter.setPen(Qt::NoPen);
            painter.setBrush(tint);
            painter.drawEllipse(center, radius + outline, radius + outline);
        } else if (style == "crosshair") {
            const QPointF x(radius, 0), y(0, radius);
            painter.drawLine(center - x, center + x);
            painter.drawLine(center - y, center + y);
        } else {
            painter.drawEllipse(center, radius, radius);
        }
    };
    if (contrast) {
        QColor edge(color.lightness() < 128 ? Qt::white : Qt::black);
        edge.setAlpha(color.alpha());
        draw(edge, 1);
        painter.setCompositionMode(QPainter::CompositionMode_Source);
    }
    draw(color, 0);
    painter.end();
    return QCursor(image, hot, hot);
}
}

void Canvas::rebuildCursors()
{
    const auto dpr = window() ? window()->effectiveDevicePixelRatio() : 1.;
    const auto zoom = std::clamp(scale(), 0.01, 4.);
    const bool dark = darkPaper || (adaptive && Adaptive::allowed(current));
    const auto build = [&](ToolCursor &cursor, Tool tool, bool stylus, const ToolCursor *same = nullptr) {
        auto key = toolKey(tool);
        key[0] = key[0].toUpper();
        key.prepend(stylus ? "stylus" : "mouse");
        const auto get = [&](QString suffix, QVariant fallback) { return options.value(key + suffix, fallback); };
        cursor.hover = get("Hover", true).toBool();
        cursor.contact = get("Contact", !stylus || tool == Eraser || tool == Highlighter).toBool();
        const auto style = get("Style", "default").toString();
        const auto tip = penRadius(presets.widths[tool], false, 1) * zoom;
        const auto fixed = std::clamp(get("Size", 8).toInt(), 4, 64) * (get("Zoom", false).toBool() ? zoom : 1.) / 2;
        const auto radius = style == "outline" ? tip
                          : style == "default" ? (tool == Eraser || tool == Highlighter ? tip : std::max(4., tip))
                          : fixed;
        const auto choice = get("Color", "auto").toString();
        QColor color = choice == "ink" && tool != Eraser ? inkColor() : QColor(choice);
        if (!color.isValid()) {
            if (tool == Eraser)
                color = dark ? QColor(0xff, 0x9b, 0x9b) : QColor(0xb3, 0x35, 0x35);
            else
                color = dark ? QColor(0xe6, 0xf2, 0xff) : QColor(0x17, 0x2f, 0x49);
        }
        color.setAlphaF(std::clamp(get("Opacity", 100).toInt(), 10, 100) / 100.);
        const int line = std::clamp(get("Border", 1).toInt(), 1, 4);
        // A paired edge stays legible over photos and ink without reading back every hover pixel.
        const auto mode = get("Contrast", "auto").toString();
        const bool solidDot = style == "dot" && choice == "auto" && current.strokes.isEmpty() && Adaptive::allowed(current);
        const bool contrast = mode == "on" || (mode == "auto" && !solidDot);
        const CursorStyle next{style, color, radius, dpr, line, contrast};
        if (cursor.style == next)
            return;
        cursor.style = next;
        cursor.image = same && same->style == next ? same->image : drawCursor(style, radius, dpr, color, line, contrast);
    };
    if (selected <= Highlighter) {
        build(mouseCursor, selected, false);
        build(penCursor, selected, true, &mouseCursor);
    }
    build(eraserCursor, Eraser, true, selected == Eraser ? &penCursor : nullptr);
    updateCursor();
}

void Canvas::updateCursor()
{
    const bool tablet = active == Tablet || (!writing() && tabletHover);
    const bool inverted = buttonTool == EraseInk || (tablet && (writing() ? erasing : eraserHover));
    if (panning || spaceHeld || (buttonTool == Pan && !inverted)) {
        setCursor(writing() ? Qt::ClosedHandCursor : Qt::OpenHandCursor);
    } else if (tool() <= Highlighter || inverted) {
        const auto &cursor = inverted ? eraserCursor : tablet ? penCursor : mouseCursor;
        setCursor((writing() ? cursor.contact : cursor.hover) ? cursor.image : QCursor(Qt::BlankCursor));
    } else if (tool() == Text) {
        setCursor(Qt::IBeamCursor);
    } else {
        setCursor(tool() == Select ? Qt::ArrowCursor : Qt::CrossCursor);
    }
}
