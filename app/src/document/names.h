#pragma once

#include <QSet>
#include <QString>

namespace Files {
QString nameError(const QString &name);
QString safeName(QString name);
bool exists(const QString &folder, const QString &name);
QSet<QString> taken(const QString &folder);
QString reserveName(QSet<QString> &names, const QString &name);
QString uniquePath(const QString &folder, const QString &name);
}
