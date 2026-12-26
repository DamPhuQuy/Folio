#include "library/catalog.h"

#include <QDateTime>
#include <QHash>
#include <algorithm>
#include <limits>

namespace Library {
QJsonArray items(const Book &book)
{
    return book.index["items"].toArray();
}

Note noteAt(const Book &book, int row)
{
    const auto item = items(book).at(row);
    if (item["type"] != "note")
        return {};
    const auto note = item["note"].toObject();
    return {item["name"].toString(), item["parent"].toInt(),
            note["pages"].toArray(), note["currentPage"].toInt()};
}

QList<int> noteRows(const Book &book)
{
    QList<int> rows;
    const auto list = items(book);
    for (int n = 0; n < list.size(); ++n)
        if (list.at(n).toObject()["type"] == "note")
            rows.append(n);
    return rows;
}

QList<int> openingOrder(const Book &book)
{
    auto rows = noteRows(book);
    const auto list = items(book);
    const auto last = book.index["currentNoteId"];
    for (int i = 0; i < rows.size(); ++i) {
        if (list.at(rows[i])["id"] == last) {
            rows.move(i, 0);
            break;
        }
    }
    return rows;
}

namespace {
QHash<int, QJsonObject> folderMap(const Book &book)
{
    QHash<int, QJsonObject> folders;
    for (const QJsonValue item : items(book))
        if (item["type"] == "folder")
            folders.insert(item["id"].toInt(), item.toObject());
    return folders;
}

QString displayPath(const QHash<int, QJsonObject> &folders, QJsonObject item, int stopAt)
{
    QStringList path{item["name"].toString()};
    while (item["parent"].toInt() > stopAt) {
        item = folders.value(item["parent"].toInt());
        path.prepend(item["name"].toString());
    }
    return path.join(" / ");
}
}

QStringList titles(const Book &book)
{
    QStringList result;
    const auto list = items(book);
    const auto folders = folderMap(book);
    for (int i : noteRows(book))
        result.append(displayPath(folders, list.at(i).toObject(), 1));
    return result;
}

QList<QPair<QString, int>> folderChoices(const Book &book)
{
    const auto folders = folderMap(book);
    QList<QPair<QString, int>> choices;
    for (auto it = folders.cbegin(); it != folders.cend(); ++it)
        choices.append({displayPath(folders, it.value(), 0), it.key()});
    std::sort(choices.begin(), choices.end());
    return choices;
}

bool placeItem(Book &book, QJsonObject &item, const QString &name, int parent, QString &error)
{
    const auto type = item["type"].toString();
    if (name.isEmpty()) {
        error = "Enter a " + type + " name.";
        return false;
    }
    for (const QJsonValue existing : items(book)) {
        if (existing["parent"] == parent && existing["type"] == type && existing["id"] != item.value("id") &&
            existing["name"].toString().compare(name, Qt::CaseInsensitive) == 0) {
            error = "A " + type + " with this name already exists in this folder.";
            return false;
        }
    }
    if (!item.contains("id")) {
        const int id = book.index["nextId"].toInt();
        if (id >= std::numeric_limits<int>::max() - 1) {
            error = "This library is full.";
            return false;
        }
        item["id"] = id;
        item["created"] = QDateTime::currentMSecsSinceEpoch();
        book.index["nextId"] = id + 1;
    }
    item["name"] = name;
    item["parent"] = parent;
    return true;
}

void putNote(Book &book, int row, QJsonObject item, QJsonArray pages, int current)
{
    auto note = item["note"].toObject();
    note["pages"] = pages;
    note["currentPage"] = current;
    item["note"] = note;
    item["modified"] = QDateTime::currentMSecsSinceEpoch();
    auto list = items(book);
    if (row == list.size())
        list.append(item);
    else
        list[row] = item;
    book.index["items"] = list;
    book.index["currentNoteId"] = item["id"];
}

bool organize(Book &book, int row, int number, const QString &name, int parent, bool newFolder, QString &error)
{
    auto list = items(book);
    const auto pages = noteAt(book, row).pages;
    if (number < 0 || number >= pages.size()) {
        error = "No such note or page.";
        return false;
    }
    auto item = newFolder ? QJsonObject{{"type", "folder"}} : list.at(row).toObject();
    if (!placeItem(book, item, name, parent, error))
        return false;
    if (newFolder) {
        list.append(item);
        book.index["items"] = list;
    } else {
        putNote(book, row, item, pages, number);
    }
    return true;
}
}
