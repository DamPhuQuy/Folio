#pragma once

#include "library/book.h"
#include <QStringList>

namespace Library {
QJsonArray items(const Book &book);
Note noteAt(const Book &book, int row);
QList<int> noteRows(const Book &book);
QList<int> openingOrder(const Book &book);
QStringList titles(const Book &book);
QList<QPair<QString, int>> folderChoices(const Book &book);
bool placeItem(Book &book, QJsonObject &item, const QString &name, int parent, QString &error);
void putNote(Book &book, int row, QJsonObject item, QJsonArray pages, int current);
bool organize(Book &book, int row, int number, const QString &name, int parent, bool newFolder, QString &error);
}
