#include "sheet/writingsheet.h"

#include <QtConcurrentRun>

void WritingSheet::setupAutosave()
{
    idle.setSingleShot(true);
    idle.setInterval(700);
    connect(this, &Canvas::edited, this, [this] {
        changed = !book.root.isEmpty() || !sheet().strokes.isEmpty() || !sheet().paper.isEmpty();
        if (!book.root.isEmpty())
            idle.start();
        emit statusChanged();
    });
    connect(&idle, &QTimer::timeout, this, [this] {
        if (writing() || inFlight || busy())
            idle.start();
        else if (changed)
            startSave();
    });
    connect(&writer, &QFutureWatcher<Library::SaveResult>::finished, this, [this] {
        if (inFlight && writer.isFinished())
            completeSave();
    });
}

void WritingSheet::startSave()
{
    changed = false;
    inFlight = true;
    message.clear();
    // Qt's shared containers give the worker a stable snapshot while writing continues.
    writer.setFuture(QtConcurrent::run(Library::savePage, book, row, number, sheet()));
    emit statusChanged();
}

bool WritingSheet::completeSave()
{
    writer.waitForFinished();
    inFlight = false;
    const auto result = writer.result();
    if (!result.error.isEmpty()) {
        changed = true;
        return fail(result.error);
    }
    book.index = result.index;
    emit statusChanged();
    return true;
}

bool WritingSheet::save()
{
    if (busy())
        return fail("Wait for the current operation to finish.");
    finishStroke();
    idle.stop();
    if (inFlight && !completeSave())
        return false;
    if (!changed)
        return true;
    if (book.root.isEmpty())
        return fail("Save this sheet in a new library before switching.");
    startSave();
    return completeSave();
}
