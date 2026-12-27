#pragma once

#include "library/library.h"

namespace Exchange {
bool exportNote(const Library::Book &book, const QJsonObject &item, const QString &destination, QString &error);
bool importNote(Library::Book &book, const QString &source, QString &error,
                QStringList *damaged = nullptr);
}
