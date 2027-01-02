#include "sheet/writingsheet.h"
#include "library/catalog.h"
#include "page/editing/selection.h"
#include "page/format/codec.h"
#include "page/format/png.h"
#include "sharing/archive/exchange.h"
#include "sharing/output/export.h"
#include "sharing/output/save_file.h"

#include <QClipboard>
#include <QDir>
#include <QGuiApplication>
#include <QMimeData>
#include <QtConcurrentRun>
#include <new>

namespace {
// Qt owns this object until the clipboard changes. Only image/png is offered to other processes.
struct SelectionData final : QMimeData {
    QMap<int, Stroke> strokes;
};

bool ownsClipboard(QClipboard *clipboard)
{
    const auto platform = QGuiApplication::platformName();
    return platform == "offscreen" || clipboard->ownsClipboard();
}
}

QMap<int, Stroke> WritingSheet::copiedSelection()
{
    auto *clipboard = QGuiApplication::clipboard();
    if (!ownsClipboard(clipboard))
        return {};
    if (const auto *data = dynamic_cast<const SelectionData *>(clipboard->mimeData()))
        return data->strokes;
    return {};
}

bool WritingSheet::copySelection()
{
    if (busy() || writing() || !hasSelection())
        return fail("Finish selecting the objects to copy.");
    const auto png = Png::clipboardImage(Output::selection(sheet(), selectedIds()));
    if (png.isEmpty())
        return fail("Cannot render this selection for the clipboard.");

    QPointer<SelectionData> data = new SelectionData;
    data->strokes = selectedStrokes();
    data->setData("image/png", png);
    auto *clipboard = QGuiApplication::clipboard();
    clipboard->setMimeData(data);
    if (!message.isEmpty()) {
        message.clear();
        emit statusChanged();
    }
    if (!data || !ownsClipboard(clipboard) || clipboard->mimeData() != data)
        return fail("Cannot copy the selection to the clipboard.");
    return true;
}

bool WritingSheet::cutSelection()
{
    if (readOnly())
        return fail("This document is read-only.");
    if (selectionLocked())
        return fail("Unlock the selection first.");
    {
        // Publishing to the clipboard can synchronously change the selection or switch tabs.
        const auto ids = selectedIds();
        const auto strokes = sheet().strokes;
        if (!copySelection())
            return false;
        if (readOnly() || writing() || busy() || ids != selectedIds() || !strokes.isSharedWith(sheet().strokes))
            return fail("The selection or clipboard changed. Select the objects again.");
    }
    if (!checkpointBeforeCut())
        return false;
    if (copiedSelection().isEmpty())
        return fail("The clipboard changed. Select the objects again.");
    const QPointer<const QMimeData> clipboard = QGuiApplication::clipboard()->mimeData();
    const auto serial = standalone() ? sequence + 1 : 0;
    const auto source = standalone() ? QString() : Library::noteAt(book, row).pageFile(number);
    if (!deleteSelection())
        return false;
    cutClipboard = clipboard;
    cutSerial = serial;
    cutFolder = folder();
    cutPage = source;
    return true;
}

bool WritingSheet::hasCutSource() const
{
    return cutClipboard && hasClipboardSelection() && QGuiApplication::clipboard()->mimeData() == cutClipboard;
}

bool WritingSheet::returnToCut()
{
    if (!hasCutSource())
        return fail("The clipboard has changed. Restore a copy from Pages before Cut in Settings.");
    // Follow the history entry across tab and page moves. A later edit must never be undone here.
    if (standalone() && cutSerial) {
        for (int i = 0; i < int(sessions.size()); ++i) {
            const auto &tab = *sessions[i];
            for (const auto &change : tab.past) {
                if (change.serial != cutSerial)
                    continue;
                const int index = tab.file.pages.isEmpty() ? 0 : tab.file.pages.indexOf(change.page);
                if (index >= 0)
                    return activateTab(i) && goTo(index);
            }
        }
    } else if (!standalone() && !cutPage.isEmpty() && folder() == cutFolder) {
        for (int index : Library::noteRows(book)) {
            const auto note = Library::noteAt(book, index);
            for (int n = 0; n < note.pages.size(); ++n)
                if (note.pageFile(n) == cutPage)
                    return (index == row && n == number) || (save() && showPage(index, n));
        }
    }
    return fail("Cannot find the cut in open pages. Restore a copy from Pages before Cut in Settings.");
}

QString WritingSheet::pasteAt(QPointF center)
try
{
    if (readOnly())
        return "This document is read-only.";
    if (busy() || writing())
        return "Finish the current operation before pasting.";
    auto group = copiedSelection();
    if (group.isEmpty()) {
        Stroke picture;
        if (const auto error = makePicture({}, center, picture); !error.isEmpty())
            return error;
        group.insert(1, std::move(picture));
    }
    PageEdit edit;
    qreal factor;
    const auto issue = placeSelection(sheet(), group, lastId(), center, factor, edit.after);
    if (!issue.isEmpty())
        return issue;
    if (const auto error = objectIssue(edit); !error.isEmpty())
        return error;
    if (const auto error = insertSelection(edit); !error.isEmpty())
        return error;
    if (factor < 1)
        emit pasteScaled(factor);
    return {};
}
catch (const std::bad_alloc &)
{
    return QStringLiteral("Not enough memory to paste the selection. Try a smaller group.");
}

QString WritingSheet::objectIssue(const PageEdit &edit) const
{
    if (standalone()) {
        if (!Document::canStoreObjects(sheet(), edit.after))
            return "This page cannot store the whole selection. Try a new page.";
    } else {
        auto probe = sheet();
        probe.strokes.insert(edit.after);
        QString error;
        if (writePage(probe, error).isEmpty())
            return error.isEmpty() ? "This page cannot store the selection." : error;
    }
    return {};
}

void WritingSheet::completeOutput()
{
    auto result = output.future().takeResult();
    if (!result.png.isEmpty()) {
        auto *clipboard = QGuiApplication::clipboard();
        auto *data = new QMimeData;
        data->setData("image/png", result.png);
        // Qt Wayland re-encodes imageData() even when the exact MIME type is available.
        if (!QGuiApplication::platformName().startsWith("wayland"))
            data->setImageData(result.picture);
        clipboard->setMimeData(data);
        const auto *mime = clipboard->mimeData();
        if (mime != data || !ownsClipboard(clipboard))
            result.error = "Cannot copy the page to the clipboard.";
    }
    operating = false;
    message = result.error;
    emit statusChanged();
    emit outputFinished(result.error, !result.picture.isNull() && result.error.isEmpty());
}

bool WritingSheet::importNote(const QUrl &source)
{
    if (row < 0 || !save())
        return false;
    QString reason;
    if (!Exchange::importNote(book, source.toLocalFile(), reason))
        return fail(reason);
    return showPage(Library::items(book).size() - 1, -1);
}

bool WritingSheet::canExport(const QUrl &destination)
{
    const auto path = destination.toLocalFile();
    if (busy())
        return fail("Wait for the current operation to finish.");
    if (path.isEmpty())
        return fail("Choose a local file.");
    // Even an absent file in Scribble can be reserved for a blank page.
    if (row >= 0 && QFileInfo(path).dir() == QDir(Library::pageDirectory(book)))
        return fail("Export outside the library's Scribble folder.");
    return true;
}

bool WritingSheet::exportNote(const QUrl &destination)
{
    if (row < 0 || !canExport(destination) || !save())
        return false;
    QString reason;
    if (!Exchange::exportNote(book, Library::items(book).at(row).toObject(), destination.toLocalFile(), reason))
        return fail(reason);
    message.clear();
    emit statusChanged();
    return true;
}

bool WritingSheet::startOutput(QFuture<Result> task)
{
    operating = true;
    output.setFuture(task);
    emit statusChanged();
    return true;
}

bool WritingSheet::exportFile(const QUrl &destination, const QString &format)
{
    if (!canExport(destination))
        return false;
    const auto path = destination.toLocalFile();
    const auto suffix = QFileInfo(path).suffix().toLower();
    if ((format != "png" && format != "jpg" && format != "pdf") ||
        (suffix != format && !(format == "jpg" && suffix == "jpeg")))
        return fail("The filename extension must match the selected export format.");
    if (format == "pdf" && !isCanvas()) {
        if (row < 0)
            return fail("Save this sheet in a library before exporting a PDF.");
        if (!save())
            return false;
        return startOutput(QtConcurrent::run([book = book, row = row, path] {
            return Result{Output::pdf(book, row, path)};
        }));
    }
    finishStroke();
    return startOutput(QtConcurrent::run([page = sheet(), path, format] {
        if (format == "pdf")
            return Result{Output::saveNewFile(path, [&](QFile &file) {
                return Output::pdf(file, 1, [&](int, Page &out) {
                    out = page;
                    return QString();
                });
            })};
        return Result{Output::image(page, path)};
    }));
}

bool WritingSheet::copyPage()
{
    if (busy())
        return fail("Wait for the current operation to finish.");
    finishStroke();
    return startOutput(QtConcurrent::run([page = sheet()] {
        Result result;
        result.picture = Output::flatten(page);
        // Wayland requests PNG on the GUI thread, often during the next pen stroke.
        result.png = Png::clipboardImage(result.picture);
        if (result.png.isEmpty())
            result.error = "Cannot render this page for the clipboard.";
        return result;
    }));
}
