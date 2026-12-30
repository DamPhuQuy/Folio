#include "canvas/canvas.h"

#include <algorithm>
#include <utility>

namespace {
PenProfile profile(const QVariantMap &values, const QString &key, bool calligraphy)
{
    const auto number = [&](QString suffix, int fallback, int low, int high) {
        return std::clamp(values.value(key + suffix, fallback).toInt(), low, high);
    };
    PenProfile result;
    const auto preset = values.value(key + "Preset").toString();
    if (preset == "responsive") {
        result.smoothingMs = 3;
        result.maxTrail = 2;
        result.settleMs = 8;
    } else if (preset == "smooth") {
        result.smoothingMs = 15;
        result.maxTrail = 6;
        result.settleMs = 25;
    } else if (preset == "custom") {
        result.smoothingMs = number("Smoothing", 9, 0, 30);
        result.maxTrail = number("Trail", 4, 0, 12);
        result.settleMs = number("Settle", 18, 1, 50);
    }
    result.pressure = values.value(key + "Pressure", calligraphy).toBool();
    result.minimum = number("Minimum", 0, 0, 20) / 100.;
    result.sensitivity = number("Sensitivity", 100, 25, 200) / 100.;
    result.taperStart = number("TaperStart", 0, 0, 100) / 100.;
    result.taperEnd = number("TaperEnd", 0, 0, 100) / 100.;
    const auto curve = values.value(key + "Curve").toString();
    if (curve == "soft")
        result.midpoint = 0.75;
    else if (curve == "firm")
        result.midpoint = 0.25;
    else if (curve == "custom")
        result.midpoint = number("Midpoint", 50, 0, 100) / 100.;
    return result;
}
}

void Canvas::setWritingOptions(const QVariantMap &values)
{
    if (writing()) {
        deferredOptions = values;
        return;
    }
    if (options.isSharedWith(values))
        return;
    // Ignore changes outside a pen's settings (including lastTools from the live toolbar).
    const auto changed = [&](const QString &prefix) {
        auto a = std::as_const(options).lowerBound(prefix), b = values.lowerBound(prefix);
        for (; a != options.cend() && a.key().startsWith(prefix); ++a, ++b)
            if (b == values.cend() || a.key() != b.key() || a.value() != b.value())
                return true;
        return b != values.cend() && b.key().startsWith(prefix);
    };
    const auto quickChanged = changed(toolKey(selected) + "Quick");
    if (changed(QStringLiteral("button")))
        resetButtons();
    const auto cursorChanged = changed(QStringLiteral("mouse")) || changed(QStringLiteral("stylus"));
    for (const auto tool : {Calligraphy, Pen, Highlighter}) {
        const auto key = toolKey(tool);
        if (changed(key))
            profiles[tool] = profile(values, key, tool == Calligraphy);
    }
    options = values;
    highlighterOpacity = std::clamp(options.value("highlighterOpacity", 24).toInt(), 5, 80) / 100.;
    if (cursorChanged)
        rebuildCursors();
    emit writingOptionsChanged();
    if (quickChanged)
        emit quickColorsChanged();
}

QStringList Canvas::quickColors() const
{
    const auto key = toolKey(selected);
    const bool marker = selected == Highlighter;
    return {options.value(key + "Quick1", marker ? "#ffe600" : "#172f49").toString(),
            options.value(key + "Quick2", marker ? "#2ef0ff" : "#004de6").toString(),
            options.value(key + "Quick3", marker ? "#ff80ff" : "#cc243d").toString()};
}

void Canvas::applyDeferred()
{
    if (deferredOptions)
        setWritingOptions(*std::exchange(deferredOptions, std::nullopt));
    if (deferredAdaptive)
        setAdaptivePaper(*std::exchange(deferredAdaptive, std::nullopt));
    if (!deferredTools.isEmpty())
        applyTools(std::exchange(deferredTools, {}));
    applyButton();
    if (std::exchange(deferredEdit, false))
        emit toolsEdited();
}

void Canvas::clearTrial()
{
    if (current.background.isNull())
        loadPage({});
}
