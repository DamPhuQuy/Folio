#include "sheet/writingsheet.h"
#include "library/catalog.h"
#include "library/pages/pages.h"
#include "page/format/png.h"
#include "page/paper/paper.h"

#include <QClipboard>
#include <QGuiApplication>

WritingSheet::WritingSheet(QQuickItem *parent) : Canvas(parent)
{
    sessions.emplace_back(std::make_unique<Session>());
    defaultTools = toolState();
    loadPage(blankCanvas());
    setupAutosave();
    tabVisit.setSingleShot(true);
    tabVisit.setInterval(250);
    connect(&tabVisit, &QTimer::timeout, this, [this] {
        if (writing())
            tabVisit.start();
        else
            recordVisit();
    });
    connect(QGuiApplication::clipboard(), &QClipboard::dataChanged, this, &WritingSheet::clipboardChanged);
    connect(&output, &QFutureWatcher<Result>::finished, this, &WritingSheet::completeOutput);
}

WritingSheet::~WritingSheet()
{
    documentWriter.waitForFinished();
    writer.waitForFinished();
    output.waitForFinished();
}

bool WritingSheet::fail(const QString &reason)
{
    message = reason;
    emit statusChanged();
    return false;
}

bool WritingSheet::documentUpdated()
{
    message.clear();
    emit documentChanged();
    emit statusChanged();
    return true;
}

bool WritingSheet::activate(Library::Book candidate, const QString &newTitle)
{
    if (candidate.root == book.root)
        return true;
    auto guard = Library::lockLibrary(candidate);
    if (!guard)
        return fail("Cannot lock this library. Check permissions or close the other window.");
    QString reason;
    if (!Library::open(candidate.root, candidate, reason))
        return fail(reason);
    auto rows = Library::openingOrder(candidate);
    if (rows.isEmpty()) {
        const int firstNote = Library::items(candidate).size();
        if (!Library::appendBlank(candidate, firstNote, newTitle.isEmpty() ? "Untitled" : newTitle, 1, reason))
            return fail(reason);
        rows.append(firstNote);
    }
    const bool keepSheet = standalone() && !newTitle.isEmpty() && !isCanvas();
    Page page;
    int n = -1;
    int first = rows.first();
    QString warning;
    if (!keepSheet) {
        for (int index : std::as_const(rows)) {
            n = -1;
            if (Library::loadPage(candidate, index, n, page, reason)) {
                first = index;
                break;
            }
            warning = "Skipped an unreadable page. " + reason;
        }
        if (page.background.isNull())
            return fail(reason);
    }
    if (keepSheet) {
        // An untouched legacy page is already represented by the blank index entry.
        changed = !sheet().strokes.isEmpty() || !sheet().paper.isEmpty() ||
                  !sheet().raster.isEmpty() || sheet().metadata != Png::paperChunks({});
        for (const auto &entry : session().past)
            if (entry.before.isEmpty() && entry.page == file().pages.value(number))
                Canvas::record(entry.edit);
    }
    lock = std::move(guard);
    book = std::move(candidate);
    row = first;
    number = keepSheet ? 0 : n;
    if (!keepSheet)
        loadPage(std::move(page));
    message = warning;
    emit documentChanged();
    emit statusChanged();
    return save();
}

bool WritingSheet::createLibrary(const QUrl &parent, const QString &name)
{
    if (busy())
        return fail("Wait for the current operation to finish.");
    finishStroke();
    if (isCanvas() && !sheet().strokes.isEmpty())
        return fail("Save this canvas as a .folio file. Legacy libraries only support paper.");
    if (!save())
        return false;
    Library::Book next;
    QString reason;
    if (!Library::create(parent.toLocalFile(), next, reason))
        return fail(reason);
    return activate(next, name.trimmed().isEmpty() ? "Untitled" : name.trimmed());
}

bool WritingSheet::openLibrary(const QUrl &root)
{
    if (!save())
        return false;
    Library::Book next;
    QString reason;
    if (!Library::open(root.toLocalFile(), next, reason))
        return fail(reason);
    return activate(next);
}

bool WritingSheet::importLibrary(const QUrl &source, const QUrl &parent)
{
    if (!save())
        return false;
    Library::Book next;
    QString reason;
    if (!Library::importCopy(source.toLocalFile(), parent.toLocalFile(), next, reason))
        return fail(reason);
    return activate(next);
}

bool WritingSheet::showPage(int index, int n)
{
    Page page;
    QString reason;
    if (!Library::loadPage(book, index, n, page, reason))
        return fail(reason);
    row = index;
    number = n;
    loadPage(std::move(page));
    return documentUpdated();
}

bool WritingSheet::select(int index, int n)
{
    if (standalone())
        return goTo(n);
    const int target = Library::noteRows(book).value(index, -1);
    if (target < 0 || n < -1 || n >= Library::noteAt(book, target).pages.size())
        return fail("No such note or page.");
    if (row == target && (n == number || n == -1))
        return true;
    return save() && showPage(target, n);
}
