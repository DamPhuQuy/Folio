#include "canvas/canvas.h"
#include "canvas/tools/laser_trail.h"
#include "canvas/tools/stencil.h"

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
    if (kind < NoGuide || kind > Protractor || writing())
        return;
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

QString Canvas::toolKey(Tool tool)
{
    switch (tool) {
    case Calligraphy: return QStringLiteral("calligraphy");
    case Eraser: return QStringLiteral("eraser");
    case Highlighter: return QStringLiteral("highlighter");
    default: return QStringLiteral("pen");
    }
}

Canvas::Tool Canvas::nextTool() const
{
    return deferredTools.isEmpty() ? selected : Tool(deferredTools.value("defaultTool", int(selected)).toInt());
}

void Canvas::setTool(int tool)
{
    if (buttonTool != Normal && tool >= Calligraphy && tool <= Laser)
        resetButtons();
    if (tool >= Calligraphy && tool <= Laser && tool != nextTool())
        changeToolField("defaultTool", tool);
}

void Canvas::setWidthMm(qreal mm)
{
    const auto tool = nextTool();
    if (!std::isfinite(mm) || tool == Select || tool == Laser || (!writing() && widthMm() == mm))
        return;
    changeToolField(toolKey(tool) + "Width", mm);
}

QColor Canvas::inkColor() const
{
    if (presets.colors[preset()].isValid())
        return presets.colors[preset()];
    if (darkPaper)
        return Qt::white;
    return QColor(0x17, 0x2f, 0x49);
}

void Canvas::setInkColor(QColor color)
{
    const auto tool = nextTool();
    if (tool == Eraser || tool == Select || tool == Laser || !color.isValid())
        return;
    if (!writing() && presets.colors[preset()] == color)
        return;
    changeToolField(toolKey(tool) + "Color", color.name());
}

void Canvas::setSegmentEraser(bool enabled)
{
    changeToolField("segmentEraser", enabled);
}

void Canvas::setLassoMode(bool enabled)
{
    changeToolField("lassoMode", enabled);
}

void Canvas::changeToolField(QString key, QVariant value)
{
    applyTools({{key, value}});
    if (writing())
        deferredEdit = true;
    else
        emit toolsEdited();
}

QVariantMap Canvas::toolState() const
{
    QVariantMap values{{"defaultTool", int(selected)}, {"segmentEraser", segmentEraser}, {"lassoMode", lassoMode}};
    for (const auto tool : {Calligraphy, Pen, Highlighter, Eraser}) {
        const auto key = toolKey(tool);
        values.insert(key + "Width", presets.widths[tool]);
        if (tool != Eraser) {
            const auto &color = presets.colors[tool];
            values.insert(key + "Color", color.isValid() ? color.name() : QStringLiteral("auto"));
        }
    }
    return values;
}

void Canvas::applyTools(const QVariantMap &values)
{
    if (values.isEmpty())
        return;
    if (writing()) {
        deferredTools.insert(values);
        return;
    }

    const auto old = selected;
    const auto oldWidth = widthMm();
    const auto oldEraser = presets.widths[Eraser];
    const auto oldColor = inkColor();
    bool valid = false;
    const int tool = values.value("defaultTool", int(selected)).toInt(&valid);
    if (valid && tool >= Calligraphy && tool <= Laser && tool != selected) {
        clearSelection();
        if (stencil && tool != Calligraphy && tool != Pen && tool != Highlighter)
            setGuide(NoGuide, {});
        delete std::exchange(laser, nullptr);
        selected = Tool(tool);
    }
    if (values.contains("lastPen")) {
        const int saved = values.value("lastPen").toInt();
        previousPen = saved == Pen || saved == Highlighter ? Tool(saved) : Calligraphy;
        const int other = values.value("otherPen", int(Pen)).toInt();
        alternatePen = other == Pen || other == Highlighter ? Tool(other) : Calligraphy;
        if (alternatePen == previousPen)
            alternatePen = previousPen == Pen ? Calligraphy : Pen;
    }
    if ((selected == Calligraphy || selected == Pen || selected == Highlighter) && selected != previousPen) {
        alternatePen = previousPen;
        previousPen = selected;
    }
    for (const auto pen : {Calligraphy, Pen, Highlighter, Eraser}) {
        const auto key = toolKey(pen);
        bool ok = false;
        const auto mm = values.value(key + "Width").toDouble(&ok);
        if (ok && std::isfinite(mm))
            presets.widths[pen] = pen == Eraser ? std::clamp(mm, 1., 30.)
                                 : pen == Highlighter ? std::clamp(mm, 1., 20.) : std::clamp(mm, 0.1, 4.);
        if (pen == Eraser)
            continue;
        const auto name = values.value(key + "Color").toString();
        if (name == "auto")
            presets.colors[pen] = QColor{};
        else if (QColor color(name); color.isValid()) {
            color.setAlpha(255);
            presets.colors[pen] = color;
        }
    }
    if (values.value("segmentEraser", segmentEraser).toBool() != segmentEraser) {
        segmentEraser = !segmentEraser;
        emit segmentEraserChanged();
    }
    if (values.value("lassoMode", lassoMode).toBool() != lassoMode) {
        lassoMode = !lassoMode;
        emit lassoModeChanged();
    }
    if (selected != old) {
        emit toolChanged();
        emit quickColorsChanged();
    }
    if (selected != old || oldColor != inkColor())
        emit inkColorChanged();
    if (selected != old || oldWidth != widthMm())
        emit widthChangedMm();
    else if (oldEraser != presets.widths[Eraser])
        rebuildCursors();
}
