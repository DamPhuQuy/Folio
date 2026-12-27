#include "library/pages/page_store.h"
#include "library/catalog.h"
#include "page/format/codec.h"
#include "page/page.h"
#include "page/paper/paper.h"

#include <algorithm>

namespace Library {
bool loadPage(const Book &book, int row, int &number, Page &page, QString &error)
{
    const auto note = noteAt(book, row);
    const auto &pages = note.pages;
    if (pages.isEmpty() || number < -1 || number >= pages.size()) {
        error = "No such note or page.";
        return false;
    }
    if (number == -1)
        number = std::clamp(note.currentPage, 0, int(pages.size()) - 1);
    const auto entry = pages.at(number).toObject();
    QByteArray bytes;
    if (!readPng(book, entry["file"].toString(), bytes, error))
        return false;
    const auto paper = entry["paper"].toObject();
    if (!bytes.isEmpty())
        return readPage(bytes, paper, page, error);
    auto blank = blankPage(paper);
    if (blank.background.isNull()) {
        error = "Cannot create a page of this size.";
        return false;
    }
    page = std::move(blank);
    return true;
}

SaveResult savePage(Book book, int row, int number, const Page &page)
{
    const auto item = items(book).at(row).toObject();
    auto pages = noteAt(book, row).pages;
    if (number < 0 || number >= pages.size())
        return {{}, "No such note or page."};
    auto entry = pages.at(number).toObject();
    const auto file = entry["file"].toString();
    entry.remove("blank");
    entry["paper"] = page.paper;
    pages[number] = entry;
    putNote(book, row, item, pages, number);
    QString error;
    const auto png = writePage(page, error);
    if (png.isEmpty() || !savePng(book, file, png, error) || !saveIndex(book, error))
        return {{}, error};
    return {book.index, {}};
}

bool saveReplay(const Book &book, const QString &file, const Page &page, const QByteArray &gif,
                QByteArray &metadata, QString &error)
{
    QByteArray png;
    if (!readPng(book, file, png, error))
        return false;
    if (png.isEmpty()) {
        png = writePage(page, error);
        if (png.isEmpty())
            return false;
    }
    metadata = page.metadata;
    if (!replaceReplay(png, metadata, gif)) {
        error = "The page is damaged or would exceed 200 MiB.";
        return false;
    }
    return savePng(book, file, png, error);
}
}
