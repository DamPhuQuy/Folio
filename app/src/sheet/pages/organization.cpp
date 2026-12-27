#include "sheet/writingsheet.h"
#include "library/catalog.h"
#include "library/pages/pages.h"
#include <QFileInfo>

QStringList WritingSheet::titles() const
{
    return Library::titles(book);
}

QStringList WritingSheet::folders() const
{
    QStringList result;
    for (const auto &choice : Library::folderChoices(book))
        result.append(choice.first);
    return result;
}

int WritingSheet::folderIndex() const
{
    const auto parent = Library::noteAt(book, row).parent;
    const auto choices = Library::folderChoices(book);
    for (int i = 0; i < choices.size(); ++i)
        if (choices[i].second == parent)
            return i;
    return -1;
}

QString WritingSheet::noteTitle() const
{
    if (standalone())
        return draft() ? QString("Untitled") : QFileInfo(filePath()).completeBaseName();
    return Library::noteAt(book, row).title;
}

int WritingSheet::noteIndex() const
{
    return Library::noteRows(book).indexOf(row);
}

int WritingSheet::pageCount() const
{
    return standalone() ? qMax(1, int(file().pages.size())) : Library::noteAt(book, row).pages.size();
}

bool WritingSheet::add(const QString &name, bool newNote)
{
    if (row < 0)
        return fail("Create a library first.");
    if (!save())
        return false;
    const int index = newNote ? Library::items(book).size() : row;
    QString reason;
    if (!Library::appendBlank(book, index, name, Library::noteAt(book, row).parent, reason))
        return fail(reason);
    return showPage(index, -1);
}

bool WritingSheet::addNote(const QString &name) { return add(name, true); }
bool WritingSheet::addPage() { return standalone() ? editPages({number}, "add") : add({}, false); }

bool WritingSheet::movePage(int destinationIndex)
{
    if (standalone())
        return editPages({number}, "move", destinationIndex);
    if (row < 0 || destinationIndex < 0 || destinationIndex >= pageCount())
        return fail("No such page.");
    if (!save())
        return false;
    QString reason;
    if (!Library::movePage(book, row, number, destinationIndex, reason))
        return fail(reason);
    number = destinationIndex;
    return documentUpdated();
}

bool WritingSheet::duplicatePage()
{
    if (standalone())
        return editPages({number}, "duplicate");
    if (row < 0)
        return fail("Create a library first.");
    if (!save())
        return false;
    QString reason;
    Page page;
    if (!Library::duplicatePage(book, row, number, page, reason))
        return fail(reason);
    ++number;
    loadPage(std::move(page));
    return documentUpdated();
}

bool WritingSheet::removePage()
{
    if (standalone())
        return editPages({number}, "remove");
    if (pageCount() <= 1)
        return fail("Keep at least one page in the note.");
    if (!save())
        return false;
    QString reason;
    Page page;
    if (!Library::removePage(book, row, number, page, reason))
        return fail(reason);
    loadPage(std::move(page));
    return documentUpdated();
}

bool WritingSheet::addFolder(const QString &title, int parentIndex)
{
    return organize(title.trimmed(), Library::folderChoices(book).value(parentIndex).second, true);
}

bool WritingSheet::renameNote(const QString &title)
{
    return organize(title.trimmed(), Library::noteAt(book, row).parent, false);
}

bool WritingSheet::moveNote(int destinationIndex)
{
    return organize(noteTitle(), Library::folderChoices(book).value(destinationIndex).second, false);
}

bool WritingSheet::organize(const QString &name, int parent, bool newFolder)
{
    if (row < 0 || !parent)
        return fail("Choose a folder in the open library.");
    if (!save())
        return false;
    auto next = book;
    QString reason;
    if (!Library::organize(next, row, number, name, parent, newFolder, reason) || !Library::saveIndex(next, reason))
        return fail(reason);
    book = std::move(next);
    return documentUpdated();
}
