#include "library/pages/pages.h"
#include "library/catalog.h"
#include "library/pages/page_store.h"
#include "library/storage/storage.h"
#include "page/page.h"

#include <algorithm>

namespace Library {
bool appendBlank(Book &book, int row, const QString &title, int parent, QString &error)
{
    const auto list = items(book);
    auto next = book;
    auto item = list.at(row).toObject();
    if (row == list.size()) {
        item["type"] = "note";
        if (!placeItem(next, item, title.trimmed(), parent, error))
            return false;
    } else if (item["type"] != "note") {
        return fail(error, "No such note or page.");
    }
    auto pages = item["note"].toObject()["pages"].toArray();
    const auto file = freePageFile(book, item);
    if (file.isEmpty()) {
        error = "This note has no free page files.";
        return false;
    }
    const QJsonObject paper{{"size", "letter"}, {"orientation", "portrait"}, {"template", "ruled"},
                            {"bg", "#FFFFFFFF"}, {"borderLines", true}};
    pages.append(QJsonObject{{"file", file}, {"blank", true}, {"paper", paper}});
    putNote(next, row, item, pages, pages.size() - 1);
    if (!saveIndex(next, error))
        return false;
    book = std::move(next);
    return true;
}

static bool replacePages(Book &book, int row, const QJsonArray &pages, int target, Page *page, QString &error)
{
    auto next = book;
    putNote(next, row, items(book).at(row).toObject(), pages, target);
    Page loaded;
    if ((page && !loadPage(next, row, target, loaded, error)) || !saveIndex(next, error))
        return false;
    if (page)
        *page = std::move(loaded);
    book = std::move(next);
    return true;
}

bool movePage(Book &book, int row, int number, int destination, QString &error)
{
    auto pages = noteAt(book, row).pages;
    if (number < 0 || number >= pages.size() || destination < 0 || destination >= pages.size())
        return fail(error, "No such page.");
    pages.insert(destination, pages.takeAt(number));
    // The page still points to the same file. Keep the active undo history.
    return replacePages(book, row, pages, destination, nullptr, error);
}

bool duplicatePage(Book &book, int row, int number, Page &page, QString &error)
{
    const auto item = items(book).at(row).toObject();
    auto pages = noteAt(book, row).pages;
    if (number < 0 || number >= pages.size())
        return fail(error, "No such note or page.");
    const auto file = freePageFile(book, item);
    if (file.isEmpty())
        return fail(error, "This note has no free page files.");
    auto entry = pages.at(number).toObject();
    QByteArray bytes;
    if (!readPng(book, entry["file"].toString(), bytes, error))
        return false;
    const bool copy = !bytes.isEmpty();
    if (copy) {
        if (!savePng(book, file, bytes, error, true))
            return false;
        bytes.clear();
        entry.remove("blank");
    }
    entry["file"] = file;
    pages.insert(number + 1, entry);
    if (replacePages(book, row, pages, number + 1, &page, error))
        return true;
    if (copy && !removePng(book, file))
        error += " Could not remove " + file;
    return false;
}

bool removePage(Book &book, int row, int &number, Page &page, QString &error)
{
    auto pages = noteAt(book, row).pages;
    if (number < 0 || number >= pages.size())
        return fail(error, "No such page.");
    if (pages.size() == 1)
        return fail(error, "Keep at least one page in the note.");
    pages.removeAt(number);
    const int target = std::min(number, int(pages.size()) - 1);
    if (!replacePages(book, row, pages, target, &page, error))
        return false;
    number = target;
    return true;
}
}
