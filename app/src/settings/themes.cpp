#include "settings/settings.h"

namespace Preferences {
namespace {
const QStringList colorKeys{"themeBase", "accent", "desk", "toolbar", "sidebar"};
}

bool validTheme(const QJsonObject &colors)
{
    if (colors.size() != colorKeys.size())
        return false;
    for (const auto &key : colorKeys)
        if (!valid(key, colors[key]))
            return false;
    return true;
}

QJsonObject palette(const QVariantMap &values)
{
    QJsonObject colors;
    for (const auto &key : colorKeys)
        colors.insert(key, QJsonValue::fromVariant(values.value(key)));
    const auto name = values.value("theme").toString();
    if (builtin(name))
        colors["themeBase"] = name;
    return colors;
}

void selectTheme(QVariantMap &values, const QString &name, const QJsonObject &themes)
{
    const auto colors = themes.value(name).toObject();
    values["theme"] = name;
    for (const auto &key : colorKeys)
        values[key] = colors.value(key).toString(key == "themeBase" ? name : QString{});
}
}

bool Settings::saveTheme(const QString &name)
{
    return transact([&](Profile &next) {
        if (!Preferences::themeName(name) || next.themes.keys().contains(name, Qt::CaseInsensitive))
            return report("Choose a unique name of up to 48 letters, numbers, spaces, underscores or hyphens.");
        if (next.themes.size() >= 128)
            return report("Delete an unused theme before adding another.");
        next.themes.insert(name, Preferences::palette(next.values));
        Preferences::selectTheme(next.values, name, next.themes);
        return true;
    });
}

bool Settings::renameTheme(const QString &name, const QString &replacement)
{
    return transact([&](Profile &next) {
        auto others = next.themes.keys();
        if (!others.removeOne(name) || !Preferences::themeName(replacement)
            || others.contains(replacement, Qt::CaseInsensitive))
            return report("Choose an existing custom theme and a unique new name.");
        next.themes.insert(replacement, next.themes.take(name));
        if (next.values.value("theme") == name)
            next.values["theme"] = replacement;
        return true;
    });
}

bool Settings::deleteTheme(const QString &name)
{
    return transact([&](Profile &next) {
        if (!next.themes.contains(name))
            return report("Choose a custom theme to delete.");
        next.themes.remove(name);
        if (next.values.value("theme") == name)
            Preferences::selectTheme(next.values, next.values.value("themeBase").toString(), next.themes);
        return true;
    });
}
