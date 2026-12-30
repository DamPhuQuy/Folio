#include "settings/profile/profile.h"

#include <QJsonArray>
#include <QRegularExpression>
#include <cmath>

namespace Preferences {
namespace {
struct Rule {
    QString group;
    QVariant initial;
    QStringList choices = {};
    double min = 0, max = 0, step = 1;
};

const QStringList builtins{"System", "Light", "Dark", "Paper", "Graphite"};
const QStringList tools{"Writing", "Editing", "History"};

QMap<QString, Rule> rules()
{
    QMap<QString, Rule> keys{
        {"settingsSection", {"Local", "General", {"General", "Appearance", "Writing", "Cursor", "Paper", "Storage", "Storage & Recovery"}}},
        {"lastTools", {"Local", QVariantMap{}}},
        {"startup", {"General", "continue", {"continue", "blank", "restore"}}},
        {"theme", {"Appearance", "System"}},
        {"themeBase", {"Appearance", "System", builtins}},
        {"accent", {"Appearance", "", {""}}},
        {"desk", {"Appearance", "", {""}}},
        {"toolbar", {"Appearance", "", {""}}},
        {"sidebar", {"Appearance", "", {""}}},
        {"highContrast", {"General", false}},
        {"reduceMotion", {"General", false}},
        {"adaptivePaper", {"Appearance", false}},
        {"scale", {"Layout", 100}},
        {"iconSize", {"Layout", "Medium", {"Small", "Medium", "Large"}}},
        {"density", {"Layout", "Comfortable", {"Compact", "Comfortable"}}},
        {"pageSide", {"Layout", "Right", {"Left", "Right"}}},
        {"tabBar", {"Layout", "Auto", {"Auto", "Always", "Hidden"}}},
        {"layout", {"Layout", "Standard", {"Standard", "Minimal", "Focus"}}},
        {"focusPosition", {"Layout", "Center", {"Left", "Center", "Right"}}},
        {"toolbarOrder", {"Layout", tools}},
        {"hiddenGroups", {"Layout", QStringList{}}},
        {"paperSize", {"Paper", "letter", {"letter", "legal", "tabloid", "a0", "a1", "a2", "a3", "a4", "a5", "a6", "a7", "a8"}}},
        {"paperOrientation", {"Paper", "portrait", {"portrait", "landscape"}}},
        {"paperColor", {"Paper", "#ffffff"}},
        {"paperPattern", {"Paper", "ruled", {"blank", "ruled", "ruled10", "ruled15", "ruled20", "ruled30", "ruled40",
            "dotted10", "dotted20", "graph", "isometric", "math", "math10", "math15", "math20", "math30", "math40", "music", "todo"}}},
        {"paperMargins", {"Paper", true}},
        {"alwaysDefaultPaper", {"Paper", false}},
        {"rememberLastUsed", {"Writing", true}},
        {"defaultTool", {"Writing", 0, {}, 0, 10}},
        {"segmentEraser", {"Writing", false}},
        {"lassoMode", {"Writing", false}},
        {"eraserWidth", {"Writing", 4, {}, 1, 30, .5}},
        {"highlighterOpacity", {"Writing", 24, {}, 5, 80}}
    };
    const QStringList actions{"eraser", "lasso", "pan", "undo", "redo", "switch", "off"};
    for (const QString button : {"button1", "button2"}) {
        keys[button + "Action"] = {"Pen buttons", button == "button1" ? "eraser" : "lasso", actions};
        keys[button + "Mode"] = {"Pen buttons", "hold", {"hold", "toggle"}};
    }
    for (const QString pen : {"calligraphy", "pen", "highlighter"}) {
        const bool marker = pen == "highlighter";
        keys[pen + "Width"] = marker ? Rule{"Writing", 4., {}, 1, 20, .5} : Rule{"Writing", .6, {}, .1, 4, .1};
        keys[pen + "Color"] = {"Writing", marker ? "#ffe600" : "auto", {"auto"}};
        keys[pen + "Quick1"] = {"Writing", marker ? "#ffe600" : "#172f49"};
        keys[pen + "Quick2"] = {"Writing", marker ? "#2ef0ff" : "#004de6"};
        keys[pen + "Quick3"] = {"Writing", marker ? "#ff80ff" : "#cc243d"};
        keys[pen + "Preset"] = {"Writing", "natural", {"natural", "responsive", "smooth", "custom"}};
        keys[pen + "Smoothing"] = {"Writing", 9, {}, 0, 30};
        keys[pen + "Trail"] = {"Writing", 4, {}, 0, 12};
        keys[pen + "Settle"] = {"Writing", 18, {}, 1, 50};
        keys[pen + "Pressure"] = {"Writing", pen == "calligraphy"};
        keys[pen + "Curve"] = {"Writing", "linear", {"linear", "soft", "firm", "custom"}};
        keys[pen + "Midpoint"] = {"Writing", 50, {}, 0, 100};
        keys[pen + "Minimum"] = {"Calibration", 0, {}, 0, 20};
        keys[pen + "Sensitivity"] = {"Calibration", 100, {}, 25, 200};
        keys[pen + "TaperStart"] = {"Writing", 0, {}, 0, 100};
        keys[pen + "TaperEnd"] = {"Writing", 0, {}, 0, 100};
    }
    for (const QString device : {"mouse", "stylus"}) {
        for (const QString tool : {"Calligraphy", "Pen", "Eraser", "Highlighter"}) {
            const QString prefix = device + tool;
            keys[prefix + "Style"] = {"Cursor", "default", {"default", "dot", "ring", "crosshair", "outline", "hidden"}};
            keys[prefix + "Size"] = {"Cursor", 8, {}, 4, 64};
            keys[prefix + "Border"] = {"Cursor", 1, {}, 1, 4};
            keys[prefix + "Opacity"] = {"Cursor", 100, {}, 10, 100};
            keys[prefix + "Color"] = {"Cursor", "auto", {"auto", "ink"}};
            keys[prefix + "Contrast"] = {"Cursor", "auto", {"auto", "on", "off"}};
            keys[prefix + "Hover"] = {"Cursor", true};
            keys[prefix + "Contact"] = {"Cursor", device != "stylus" || tool == "Eraser" || tool == "Highlighter"};
            keys[prefix + "Zoom"] = {"Cursor", false};
        }
    }
    return keys;
}

const auto schema = rules();
}

const QVariantMap &defaults()
{
    static const auto values = [] {
        QVariantMap map;
        for (const auto &[key, rule] : schema.asKeyValueRange())
            map.insert(key, rule.initial);
        return map;
    }();
    return values;
}

QString group(const QString &key)
{
    return schema.value(key).group;
}

bool builtin(const QString &theme)
{
    return builtins.contains(theme);
}

bool themeName(const QString &name)
{
    static const QRegularExpression pattern(R"(^[\p{L}\p{N}][\p{L}\p{M}\p{N} _-]{0,47}\z)");
    return name.trimmed() == name && pattern.match(name).hasMatch() && !builtins.contains(name, Qt::CaseInsensitive);
}

QJsonValue storedValue(const QString &key, const QJsonValue &value)
{
    // Older layouts could place or hide a fourth toolbar group.
    if (key == "toolbarOrder" || key == "hiddenGroups") {
        auto groups = value.toArray();
        for (qsizetype i = 0; i < groups.size(); ++i) {
            if (groups.at(i) == "Extras") {
                groups.removeAt(i);
                return groups;
            }
        }
    }
    return value;
}

bool valid(const QString &key, const QJsonValue &value)
{
    const auto rule = schema.constFind(key);
    if (rule == schema.cend())
        return false;
    if (key == "lastTools") {
        static const QStringList allowed{"defaultTool", "calligraphyWidth", "penWidth", "highlighterWidth",
            "eraserWidth", "calligraphyColor", "penColor", "highlighterColor", "segmentEraser", "lassoMode"};
        const auto last = value.toObject();
        for (auto i = last.begin(); i != last.end(); ++i)
            if (!allowed.contains(i.key()) || !valid(i.key(), i.value()))
                return false;
        return value.isObject();
    }
    if (key == "toolbarOrder" || key == "hiddenGroups") {
        auto remaining = tools;
        for (const auto item : value.toArray())
            if (!remaining.removeOne(item.toString()))
                return false;
        return value.isArray() && (key == "hiddenGroups" || remaining.isEmpty());
    }
    if (rule->initial.typeId() == QMetaType::Bool)
        return value.isBool();
    if (rule->initial.typeId() == QMetaType::QString) {
        if (!value.isString())
            return false;
        const auto text = value.toString();
        if (key == "theme")
            return builtin(text) || themeName(text);
        if (rule->choices.contains(text))
            return true;
        static const QRegularExpression hex(R"(^#[a-fA-F0-9]{6}\z)");
        const bool color = key.endsWith("Color") || key.contains("Quick") || rule->initial.toString().isEmpty();
        return color && hex.match(text).hasMatch();
    }
    if (!value.isDouble())
        return false;
    if (key == "scale")
        return QList<int>{85, 90, 100, 110, 125, 150}.contains(value.toInt());
    const auto number = value.toDouble();
    const auto steps = (number - rule->min) / rule->step;
    return number >= rule->min && number <= rule->max && std::abs(steps - std::round(steps)) < 1e-6;
}
}
