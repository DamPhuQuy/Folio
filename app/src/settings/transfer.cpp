#include "settings/settings.h"

#include <QDir>
#include <QFileInfo>
#include <utility>

namespace {
QString portableGroup(const QString &key)
{
    if (key == "highContrast" || key == "reduceMotion")
        return "Appearance";
    static const QStringList groups{"Appearance", "Layout", "Writing", "Cursor", "Paper", "Calibration", "Pen buttons"};
    const auto group = Preferences::group(key);
    return groups.contains(group) ? group : QString{};
}

bool conflictsWith(const QVariantMap &current, const QString &key, const QJsonValue &incoming)
{
    const auto local = QJsonValue::fromVariant(current.value(key));
    return local != incoming && local != QJsonValue::fromVariant(Preferences::defaults().value(key));
}

QString duplicateName(const QJsonObject &themes, const QString &name)
{
    const auto names = themes.keys();
    for (int n = 2;; ++n) {
        const auto copy = name.left(42).trimmed() + ' ' + QString::number(n);
        if (!names.contains(copy, Qt::CaseInsensitive))
            return copy;
    }
}

QJsonObject difference(const QJsonObject &before, const QJsonObject &after)
{
    QJsonObject changes;
    for (auto i = after.begin(); i != after.end(); ++i)
        if (before[i.key()] != i.value())
            changes[i.key()] = QJsonObject{{"old", before.contains(i.key()) ? before[i.key()] : QJsonValue(QJsonValue::Null)},
                                           {"new", i.value()}};
    return changes;
}
}

bool Settings::writeExport(const QUrl &file, const QJsonObject &data)
{
    const QFileInfo info(file.toLocalFile());
    const auto destination = info.dir().canonicalPath();
    const auto home = QFileInfo(folder).canonicalFilePath();
    if (!file.isLocalFile() || info.suffix().compare("json", Qt::CaseInsensitive) || info.isSymbolicLink()
        || destination.isEmpty() || (destination + '/').startsWith(home + '/', Qt::CaseInsensitive))
        return report("Choose a local JSON file outside Folio’s settings folder.");
    if (!Preferences::writeJson(info.absoluteFilePath(), data))
        return report("Could not write the selected JSON file.");
    return true;
}

bool Settings::exportTheme(const QUrl &file, const QString &name)
{
    if (!current.themes.contains(name))
        return report("Choose a custom theme to export.");
    return writeExport(file, {{"schemaVersion", 1}, {"values", QJsonObject{}},
                              {"themes", QJsonObject{{name, current.themes.value(name)}}}});
}

bool Settings::exportSettings(const QUrl &file)
{
    QJsonObject entries;
    for (const auto &[key, value] : std::as_const(current.values).asKeyValueRange())
        if (!portableGroup(key).isEmpty())
            entries[key] = QJsonValue::fromVariant(value);
    return writeExport(file, {{"schemaVersion", 1}, {"values", entries}, {"themes", current.themes}});
}

bool Settings::previewImport(const QUrl &file)
{
    if (previewing() || safe)
        return report("Finish reviewing your layout or exit Safe Mode before importing.");
    incoming = {};
    groups.clear();
    conflicts.clear();
    const auto json = Preferences::readJson(file.toLocalFile());
    auto entries = json["values"].toObject();
    const auto themes = json["themes"].toObject();
    if (!file.isLocalFile() || json.size() != 3 || json["schemaVersion"].toInt() != 1
        || !json["values"].isObject() || !json["themes"].isObject() || entries.size() > defaults().size()
        || themes.size() > 128 || (entries.isEmpty() && themes.isEmpty()))
        return report("Choose a valid Folio settings or theme file.");

    QStringList offered, existing, names;
    for (auto i = entries.begin(); i != entries.end(); ++i) {
        i.value() = Preferences::storedValue(i.key(), i.value());
        const auto group = portableGroup(i.key());
        if (group.isEmpty() || !Preferences::valid(i.key(), i.value()))
            return report("Invalid or unsupported setting in the selected file.");
        if (!offered.contains(group))
            offered.append(group);
        if (conflictsWith(current.values, i.key(), i.value()) && !existing.contains(group))
            existing.append(group);
    }
    for (auto i = themes.begin(); i != themes.end(); ++i) {
        if (!Preferences::themeName(i.key()) || names.contains(i.key(), Qt::CaseInsensitive)
            || !Preferences::validTheme(i.value().toObject()))
            return report("The selected file contains an invalid theme.");
        names.append(i.key());
        if (themeNames().contains(i.key(), Qt::CaseInsensitive))
            existing.append(i.key());
    }
    if (!themes.isEmpty())
        offered.append("Themes");
    const auto theme = entries["theme"].toString();
    if (!theme.isEmpty() && !Preferences::builtin(theme) && !themes.contains(theme))
        return report("The selected theme is missing from this file.");
    incoming = json;
    incoming["values"] = entries;
    groups = offered;
    conflicts = existing;
    emit importChanged();
    return true;
}

bool Settings::applyImport(const QStringList &selected, const QString &conflict)
{
    if (selected.isEmpty() || previewing() || incoming.isEmpty()
        || (conflict != "copy" && conflict != "replace" && conflict != "keep"))
        return report("Select at least one group to import.");
    for (const auto &group : selected)
        if (!groups.contains(group))
            return report("Select a group from this file.");
    if (selected.contains("Layout")) {
        const auto entries = incoming["values"].toObject();
        QVariantMap layout;
        for (auto i = entries.begin(); i != entries.end(); ++i)
            if (portableGroup(i.key()) == "Layout" && QJsonValue::fromVariant(value(i.key())) != i.value()
                && !(conflict == "keep" && conflictsWith(current.values, i.key(), i.value())))
                layout[i.key()] = i.value().toVariant();
        if (!layout.isEmpty()) {
            importTrial = selected;
            trialPolicy = conflict;
            return preview(layout);
        }
    }
    return commitImport(selected, conflict);
}

bool Settings::commitImport(const QStringList &selected, const QString &conflict)
{
    return transact([&](Profile &next) {
        const auto oldThemes = next.themes;
        const auto oldValues = QJsonObject::fromVariantMap(next.values);
        const auto entries = incoming["values"].toObject();
        const auto themes = incoming["themes"].toObject();
        auto imported = entries["theme"].toString();
        if (selected.contains("Themes")) {
            for (auto i = themes.begin(); i != themes.end(); ++i) {
                auto key = i.key();
                const auto names = next.themes.keys();
                const auto match = names.indexOf(key, 0, Qt::CaseInsensitive);
                if (match >= 0) {
                    key = conflict == "copy" ? duplicateName(next.themes, key) : names[match];
                    if (imported == i.key())
                        imported = key;
                    if (conflict == "keep")
                        continue;
                }
                if (!next.themes.contains(key) && next.themes.size() >= 128)
                    return report("This import exceeds the limit of 128 custom themes.");
                next.themes.insert(key, i.value());
            }
        }
        const bool keepTheme = conflict == "keep" && conflictsWith(next.values, "theme", entries["theme"]);
        for (auto i = entries.begin(); i != entries.end(); ++i) {
            const auto group = portableGroup(i.key());
            if (!selected.contains(group) || (group == "Appearance" && keepTheme)
                || (conflict == "keep" && conflictsWith(next.values, i.key(), i.value())))
                continue;
            next.values[i.key()] = i.value().toVariant();
        }
        if (selected.contains("Appearance") && !keepTheme && !imported.isEmpty()) {
            if (!Preferences::builtin(imported) && (!selected.contains("Themes") || !next.themes.contains(imported)))
                imported = next.values.value("themeBase").toString();
            next.values["theme"] = imported;
        }
        const auto active = next.values.value("theme").toString();
        if (next.themes.contains(active))
            Preferences::selectTheme(next.values, active, next.themes);
        const auto changed = difference(oldValues, QJsonObject::fromVariantMap(next.values));
        const auto changedThemes = difference(oldThemes, next.themes);
        if (!changed.isEmpty() || !changedThemes.isEmpty())
            next.undo = {{"values", changed}, {"themes", changedThemes}};
        return true;
    });
}

bool Settings::undoImport()
{
    return transact([this](Profile &next) {
        if (next.undo.isEmpty())
            return report("No import to undo.");
        const auto entries = next.undo["values"].toObject();
        const auto themes = next.undo["themes"].toObject();
        for (auto i = entries.begin(); i != entries.end(); ++i) {
            const auto patch = i.value().toObject();
            const auto old = Preferences::storedValue(i.key(), patch["old"]);
            if (portableGroup(i.key()).isEmpty() || !Preferences::valid(i.key(), old)
                || Preferences::storedValue(i.key(), patch["new"]) != QJsonValue::fromVariant(next.values.value(i.key())))
                return report("An imported setting changed. Undo would overwrite your edits.");
            next.values[i.key()] = old.toVariant();
        }
        for (auto i = themes.begin(); i != themes.end(); ++i) {
            const auto patch = i.value().toObject();
            if (!Preferences::themeName(i.key()) || patch["new"] != next.themes.value(i.key())
                || (!patch["old"].isNull() && !Preferences::validTheme(patch["old"].toObject())))
                return report("An imported theme changed. Undo would overwrite your edits.");
            if (patch["old"].isNull())
                next.themes.remove(i.key());
            else
                next.themes[i.key()] = patch["old"];
        }
        next.undo = {};
        return true;
    });
}
