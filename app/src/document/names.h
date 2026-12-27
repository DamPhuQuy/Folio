#pragma once

#include <QString>

namespace Files {
QString nameError(const QString &name);
QString safeName(QString name);
bool exists(const QString &folder, const QString &name);
QString uniquePath(const QString &folder, const QString &name);
}
