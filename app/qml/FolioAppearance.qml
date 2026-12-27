pragma ComponentBehavior: Bound

import QtQuick

QtObject {
    required property var options
    readonly property string theme: ["System", "Light", "Dark", "Graphite", "Paper"].includes(options.theme)
                                    ? options.theme : options.themeBase || "System"
    readonly property bool dark: theme === "Dark" || theme === "Graphite" ||
                                 (theme === "System" && Application.styleHints.colorScheme === Qt.Dark)
    readonly property bool contrast: options.highContrast
    readonly property real scale: options.scale / 100
    readonly property bool dense: options.density === "Compact"
    readonly property int iconSize: Math.round(Math.min(1, scale) *
                                        (options.iconSize === "Large" ? 28 : options.iconSize === "Small" ? 20 : 24))

    // WCAG relative luminance for the current sRGB surface.
    function linear(channel: real): real {
        return channel <= 0.04045 ? channel / 12.92 : Math.pow((channel + 0.055) / 1.055, 2.4)
    }
    function luminance(surface: color): real {
        return 0.2126 * linear(surface.r) + 0.7152 * linear(surface.g) + 0.0722 * linear(surface.b)
    }
    function textOn(surface: color): color {
        const l = luminance(surface)
        if (contrast) return l > 0.179 ? "black" : "white"
        if (l >= 0.31) return "#382a34"
        if (l <= 0.15) return "#fff9fa"
        return l > 0.179 ? "black" : "white"
    }
    function secondaryOn(surface: color): color {
        const l = luminance(surface)
        if (!contrast && l > 0.83) return "#6e5861"
        if (!contrast && l < 0.075) return "#d3c4cb"
        return textOn(surface)
    }
    function accentOn(surface: color): color {
        const a = luminance(accent), b = luminance(surface)
        return (Math.max(a, b) + 0.05) / (Math.min(a, b) + 0.05) >= 4.5 ? accent : textOn(surface)
    }
    function buttonOn(surface: color): color {
        if (contrast) return surface
        if (surface === panel) return dark ? "#493a44" : theme === "Paper" ? "#ede1c9" : "#f4e9eb"
        return Qt.tint(surface, Qt.alpha(textOn(surface), 0.09))
    }
    readonly property color panel: contrast ? (dark ? "black" : "white")
                                 : theme === "Graphite" ? "#323439" : dark ? "#28232b"
                                 : theme === "Paper" ? "#fff8e8" : "#fffcfb"
    readonly property color desk: contrast ? panel : options.desk ||
                                  (theme === "Graphite" ? "#202225" : dark ? "#18151d"
                                  : theme === "Paper" ? "#ece5d5" : "#f0eae9")
    readonly property color toolbar: contrast ? panel : options.toolbar || panel
    readonly property color sidebar: contrast ? panel : options.sidebar || panel
    readonly property color accent: contrast ? (dark ? "#ffe572" : "#002eb5") : options.accent ||
                                    (theme === "Graphite" ? "#9cd1ff" : dark ? "#ffa5bb"
                                    : theme === "Paper" ? "#814824" : "#9e304c")
    readonly property color text: textOn(panel)
    readonly property color muted: secondaryOn(panel)
    readonly property color button: buttonOn(panel)
    readonly property color border: contrast ? text : dark ? "#615762" : theme === "Paper" ? "#d8cab4" : "#d9ced0"
}
