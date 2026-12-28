#pragma once

#include <QJsonObject>
#include <QVariantMap>

namespace Preferences {

struct Profile {
    QJsonObject original;
    QVariantMap values;
    QJsonObject themes, undo;
};

const QVariantMap &defaults();
QString group(const QString &key);
QJsonValue storedValue(const QString &key, const QJsonValue &value);
bool valid(const QString &key, const QJsonValue &value);
bool builtin(const QString &theme);
bool themeName(const QString &name);
bool validTheme(const QJsonObject &colors);
QJsonObject palette(const QVariantMap &values);
void selectTheme(QVariantMap &values, const QString &name, const QJsonObject &themes);

QJsonObject readJson(const QString &path);
bool writeJson(const QString &path, const QJsonObject &json);
QString load(const QString &folder, const QString &file, Profile &profile);
bool save(const QString &folder, const Profile &profile);

}
