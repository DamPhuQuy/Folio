#include "sheet/writingsheet.h"
#include "sheet/pages/preview.h"
#include "workspace/recovery/backup.h"

#include <QCoreApplication>
#include <QFileInfo>
#include <QSettings>
#include <QStandardPaths>
#include <QtConcurrentRun>
#include <utility>

bool WritingSheet::checkpointBeforeCut()
{
    const auto data = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    if (data.isEmpty())
        return fail("Cannot locate local recovery storage.");
    QSettings settings("Folio", QCoreApplication::applicationName());
    const auto options = settings.value("workspace/preferences").toMap();
    const auto title = noteTitle().left(48) + " p" + QString::number(number + 1);
    const auto reason = Backup::checkpointCut(data + "/History", title, sheet(),
        qint64(options.value("historyMiB", 2048).toInt()) * 1024 * 1024, QDateTime::currentDateTimeUtc());
    return reason.isEmpty() || fail("Cannot keep a recovery copy before cutting. " + reason);
}

void WritingSheet::setupAutosave()
{
    idle.setSingleShot(true);
    continuous.setSingleShot(true);
    connect(this, &Canvas::pageLoaded, this, [this](bool storedIds) {
        editBurst = QDeadlineTimer();
        changedInk.reset();
        if (standalone() && storedIds)
            changedInk.emplace();
    });
    connect(this, &Canvas::editApplied, this, [this](const auto &before, const QMap<int, Stroke> &after) {
        if (!standalone())
            return;
        // First edit inside an older packed run commits the new IDs and all affected rows together.
        const int last = sheet().packedCount * Page::idStride;
        if (last && ((!before.empty() && before.firstKey() <= last) || (!after.empty() && after.firstKey() <= last))) {
            useSpacedIds();
            changedInk.reset();
        }
        // Deletions are reconciled against all surviving IDs in the same transaction.
        if (changedInk)
            for (auto it = after.cbegin(); it != after.cend(); ++it)
                changedInk->insert(it.key());
    });
    connect(this, &Canvas::edited, this, [this] {
        const bool wasModified = modified();
        changed = true;
        if (standalone() && filePath().isEmpty() && !inFlight) {
            startSave();
            return;
        }
        // A press on a neighboring page waits for disk. Save early once per burst.
        const int delay = neighborVisible && editBurst.hasExpired() ? 25 : 700;
        editBurst.setRemainingTime(350);
        if (!idle.isActive() || idle.interval() >= delay)
            idle.start(delay);
        if (!continuous.isActive())
            continuous.start(5000);
        if (!wasModified)
            emit statusChanged();
    });
    const auto flush = [this] {
        if (!changed)
            return;
        // Never include a live, cancellable stroke in a snapshot.
        if (writing() || inFlight || busy())
            continuous.start(100);
        else
            startSave();
    };
    connect(&idle, &QTimer::timeout, this, flush);
    connect(&continuous, &QTimer::timeout, this, flush);
    connect(&writer, &QFutureWatcherBase::finished, this, [this] {
        if (inFlight && !standalone() && writer.isFinished())
            completeSave();
    });
    connect(&documentWriter, &QFutureWatcherBase::finished, this, [this] {
        if (inFlight && standalone() && documentWriter.isFinished())
            completeSave();
    });
}

void WritingSheet::startSave()
{
    idle.stop();
    continuous.stop();
    changed = false;
    inFlight = true;
    // Shared containers give the worker a stable snapshot while later edits mark the page dirty again.
    if (!standalone()) {
        writer.setFuture(QtConcurrent::run(Library::savePage, book, row, number, sheet()));
    } else {
        documentWriter.setFuture(QtConcurrent::run([file = file(), index = number, page = sheet(),
                                                    ink = std::exchange(changedInk, QSet<int>{}),
                                                    previous = session().recovery]() mutable {
            Write result;
            QString &error = result.error;
            const bool ok = file.path.isEmpty()
                ? Document::create(file, draftPath("Draft"), page, error)
                : Document::save(file, index, page, error, ink ? &*ink : nullptr);
            if (ok) {
                result.file = std::move(file);
                return result;
            }
            QString reason;
            Session rescue;
            rescue.file = std::move(previous);
            takeLock(rescue);
            if ((!rescue.readOnly && Document::save(rescue.file, 0, page, reason)) ||
                Document::create(rescue.file, draftPath("Recovery " + QFileInfo(file.path).completeBaseName().left(30)
                                                       + " p" + QString::number(index + 1)), page, reason)) {
                result.recovery = std::move(rescue.file);
                error = file.pages.size() > 1
                    ? "Original unsaved. Use Save page to keep this page before switching tabs. " + error
                    : "Original unsaved. Use Save As to keep this document before switching tabs. " + error;
            } else {
                error += " Unsaved. Latest edits are only in memory. " + reason;
            }
            return result;
        }));
    }
    emit statusChanged();
}

bool WritingSheet::completeSave()
{
    if (standalone()) {
        documentWriter.waitForFinished();
        auto result = documentWriter.result();
        inFlight = false;
        session().recovery = result.recovery;
        if (!result.error.isEmpty() || result.file.path.isEmpty()) {
            changedInk.reset(); // Retry the whole snapshot, including edits made while the write was running.
            changed = true;
            emit draftsChanged();
            return fail(result.error.isEmpty() ? "Cannot save this page." : result.error);
        }
        const bool created = filePath().isEmpty();
        const bool resized = file().sizes != result.file.sizes;
        if (!created)
            PagePreview::pageSaved(file(), result.file, number);
        session().file = std::move(result.file);
        saved();
        if (created || resized)
            emit documentChanged();
        if (created)
            rememberLast();
    } else {
        writer.waitForFinished();
        inFlight = false;
        const auto result = writer.result();
        if (!result.error.isEmpty()) {
            changed = true;
            return fail(result.error);
        }
        book.index = result.index;
    }
    message.clear();
    emit statusChanged();
    return true;
}

bool WritingSheet::save()
{
    if (busy())
        return fail("Wait for the current operation to finish.");
    finishStroke();
    idle.stop();
    continuous.stop();
    if (inFlight && !completeSave())
        return false;
    if (!changed)
        return true;
    if (readOnly())
        return fail("This document is read-only. Choose Save As.");
    startSave();
    return completeSave();
}

bool WritingSheet::ensureFile()
{
    if (readOnly())
        return fail("This document is read-only. Choose Save As.");
    if (!save())
        return false;
    if (!filePath().isEmpty())
        return true;
    startSave();
    return completeSave();
}
