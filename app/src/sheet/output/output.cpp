#include "sheet/writingsheet.h"
#include "library/catalog.h"
#include "page/format/codec.h"
#include "playback/replay.h"
#include "replay/recording.h"
#include "sharing/archive/exchange.h"
#include "sharing/output/export.h"

#include <QClipboard>
#include <QDir>
#include <QGuiApplication>
#include <QMimeData>
#include <QtConcurrentRun>

void WritingSheet::completeOutput()
{
    auto result = output.future().takeResult();
    if (result.metadata)
        setMetadata(*result.metadata);
    if (!result.picture.isNull()) {
        auto *clipboard = QGuiApplication::clipboard();
        clipboard->setImage(result.picture);
        const auto *mime = clipboard->mimeData();
        const auto platform = QGuiApplication::platformName();
        if (!mime || !mime->hasImage() ||
            ((platform.startsWith("wayland") || platform == "xcb") && !clipboard->ownsClipboard()))
            result.error = "Cannot copy the page to the clipboard.";
    }
    operating = false;
    if (result.metadata && standalone()) {
        changed = true;
        if (!save())
            result.error = message;
    }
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
    if (format == "pdf") {
        if (row < 0)
            return fail("Save this sheet in a library before exporting a PDF.");
        if (!save())
            return false;
        return startOutput(QtConcurrent::run([book = book, row = row, path] {
            return Result{Output::pdf(book, row, path), {}};
        }));
    }
    finishStroke();
    return startOutput(QtConcurrent::run([page = sheet(), path] {
        return Result{Output::image(page, path), {}};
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
        if (result.picture.isNull())
            result.error = "Cannot render this page for the clipboard.";
        return result;
    }));
}

bool WritingSheet::storeReplay(Replay *replay, bool remove)
{
    if (readOnly() || !replay || replay->source() != this ||
        !(remove ? replay->hasRecording() : replay->available()))
        return fail("Choose a replay on a saved page.");
    if (!save())
        return false;
    const auto file = standalone() ? QString{} : Library::noteAt(book, row).pageFile(number);
    const auto recording = remove ? Recording{} : replay->recording();
    return startOutput(QtConcurrent::run([book = book, file, page = sheet(), recording, remove]() -> Result {
        const auto gif = remove ? QByteArray{} : recording.encode(page);
        if (!remove && gif.isEmpty())
            return {"Cannot encode the replay within 64 MiB.", {}};
        QByteArray metadata;
        QString error;
        if (file.isEmpty()) {
            metadata = page.metadata;
            if (!replaceReplay(metadata, gif))
                return {"Cannot update this recording.", {}};
        } else if (!Library::saveReplay(book, file, page, gif, metadata, error))
            return {error, {}};
        return {{}, metadata};
    }));
}
