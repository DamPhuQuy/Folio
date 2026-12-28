#include "settings/profile/profile.h"

#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSaveFile>
#include <QScopeGuard>
#include <QSet>
#include <QUuid>
#include <utility>

namespace Preferences {
namespace {
constexpr int maxBytes = 1024 * 1024;

bool bounded(const QJsonValue &node, int depth, int &remaining)
{
    if (--remaining < 0 || depth > 8)
        return false;
    if (node.isObject()) {
        const auto object = node.toObject();
        for (const auto child : object)
            if (!bounded(child, depth + 1, remaining))
                return false;
    } else if (node.isArray()) {
        const auto array = node.toArray();
        for (const auto child : array)
            if (!bounded(child, depth + 1, remaining))
                return false;
    }
    return true;
}

QString themePath(const QString &folder, const QString &id)
{
    static const QRegularExpression pattern(R"(^[0-9a-f]{32}\z)");
    return pattern.match(id).hasMatch() ? folder + "/themes/" + id + ".json" : QString{};
}

QJsonObject readTheme(const QString &path)
{
    const auto json = readJson(path);
    if (json.size() != 2 || json["schemaVersion"].toInt() != 1)
        return {};
    const auto colors = json["colors"].toObject();
    return validTheme(colors) ? colors : QJsonObject{};
}
}

QJsonObject readJson(const QString &path)
{
    if (path.isEmpty() || !QFileInfo(path).isFile())
        return {};
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly) || file.size() > maxBytes)
        return {};
    const auto bytes = file.read(maxBytes + 1);
    if (bytes.size() > maxBytes || file.error() != QFile::NoError)
        return {};
    const auto json = QJsonDocument::fromJson(bytes).object();
    int remaining = 8192;
    return bounded(json, 0, remaining) ? json : QJsonObject{};
}

bool writeJson(const QString &path, const QJsonObject &json)
{
    const auto bytes = QJsonDocument(json).toJson(QJsonDocument::Compact);
    QSaveFile file(path);
    int remaining = 8192;
    return bytes.size() <= maxBytes && bounded(json, 0, remaining) && file.open(QIODevice::WriteOnly)
        && file.write(bytes) == bytes.size() && file.commit();
}

QString load(const QString &folder, const QString &file, Profile &profile)
{
    profile = {};
    profile.values = defaults();
    const auto json = readJson(folder + '/' + file);
    profile.original = json;
    const auto version = json["schemaVersion"].toInt(-1);
    if (version > 1)
        return "These settings need a newer version of Folio. The file has been preserved.";
    const auto entries = json["values"].toObject();
    const auto refs = json["themes"].toObject();
    if (version < 0 || !json["values"].isObject() || entries.size() > 512 || refs.size() > 128
        || (json.contains("themes") && !json["themes"].isObject()))
        return "Cannot read settings. Restore the last saved copy or reset personal settings.";

    // Accept flat version 0 without a theme index and upgrade it on the next save.
    for (auto i = entries.begin(); i != entries.end(); ++i) {
        const auto value = storedValue(i.key(), i.value());
        if (valid(i.key(), value))
            profile.values[i.key()] = value.toVariant();
    }
    for (auto i = refs.begin(); i != refs.end(); ++i) {
        const auto colors = readTheme(themePath(folder, i.value().toString()));
        if (themeName(i.key()) && !colors.isEmpty())
            profile.themes.insert(i.key(), colors);
    }
    const auto selected = profile.values.value("theme").toString();
    if (!builtin(selected))
        selectTheme(profile.values, profile.themes.contains(selected) ? selected : QStringLiteral("System"), profile.themes);
    profile.undo = json["undo"].toObject();
    return {};
}

bool save(const QString &folder, const Profile &profile)
{
    auto json = profile.original;
    auto entries = json["values"].toObject();
    for (const auto &[key, value] : profile.values.asKeyValueRange()) {
        if (defaults().value(key) == value)
            entries.remove(key);
        else
            entries[key] = QJsonValue::fromVariant(value);
    }
    if (profile.themes.size() > 128 || entries.size() > 512)
        return false;

    const auto old = json["themes"].toObject();
    QJsonObject refs;
    QStringList created;
    auto rollback = qScopeGuard([&] {
        for (const auto &path : std::as_const(created))
            QFile::remove(path);
    });
    // Publish the index last. The previous index still points at immutable files.
    for (auto i = profile.themes.begin(); i != profile.themes.end(); ++i) {
        auto id = old[i.key()].toString();
        if (readTheme(themePath(folder, id)) != i.value().toObject()) {
            id = QUuid::createUuid().toString(QUuid::Id128);
            const auto path = themePath(folder, id);
            if (!QDir().mkpath(folder + "/themes")
                || !writeJson(path, {{"schemaVersion", 1}, {"colors", i.value()}}))
                return false;
            created.append(path);
        }
        refs.insert(i.key(), id);
    }
    json["schemaVersion"] = 1;
    json["values"] = entries;
    json["themes"] = refs;
    if (profile.undo.isEmpty())
        json.remove("undo");
    else
        json["undo"] = profile.undo;
    if (json == profile.original)
        return true;
    const auto backup = folder + "/previous.json";
    const auto stale = readJson(backup)["themes"].toObject();
    if (!profile.original.isEmpty() && !writeJson(backup, profile.original))
        return false;
    if (!writeJson(folder + "/settings.json", json))
        return false;
    rollback.dismiss();

    if (!profile.original.isEmpty()) {
        QSet<QString> retained;
        for (const auto id : old)
            retained.insert(id.toString());
        for (const auto id : std::as_const(refs))
            retained.insert(id.toString());
        for (const auto id : stale) {
            const auto path = themePath(folder, id.toString());
            if (!path.isEmpty() && !retained.contains(id.toString()))
                QFile::remove(path);
        }
    }
    return true;
}
}
