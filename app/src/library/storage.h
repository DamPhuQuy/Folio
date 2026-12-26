#pragma once

#include "library/library.h"

namespace Library {
bool fail(QString &error, const QString &message);
bool directory(const QString &path);
bool nativeRoot(const QString &root);
bool writeIndex(const Book &book, QString &error);
QJsonObject loadIndex(const QString &path);
bool validFile(const QString &name);
bool copyLegacyPage(const QString &source, const QString &name, const Book &book, const QString &target, QString &error);
QString freePageFile(const Book &book, const QJsonObject &item);
bool removePng(const Book &book, const QString &file);
}
