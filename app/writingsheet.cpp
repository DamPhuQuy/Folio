#include "writingsheet.h"
#include "page/paper.h"
#include "page/codec.h"
#include "sharing/exchange.h"
#include "sharing/export.h"
#include <QClipboard>
#include <QDateTime>
#include <QDir>
#include <QGuiApplication>
#include <QJsonArray>
#include <QMimeData>
#include <QtConcurrentRun>
#include <algorithm>
#include <limits>

namespace {
QJsonArray items(const Library::Book &book)
{
    return book.index["items"].toArray();
}

QJsonObject noteAt(const Library::Book &book, int row)
{
    return items(book).at(row).toObject()["note"].toObject();
}

QList<int> noteRows(const Library::Book &book)
{
    QList<int> rows;
    const auto list = items(book);
    for (int n = 0; n < list.size(); ++n)
        if (list.at(n).toObject()["type"] == "note")
            rows.append(n);
    return rows;
}

QHash<int, QJsonObject> folderMap(const Library::Book &book)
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

QList<QPair<QString, int>> folderChoices(const Library::Book &book)
{
    const auto folders = folderMap(book);
    QList<QPair<QString, int>> choices;
    for (auto it = folders.cbegin(); it != folders.cend(); ++it)
        choices.append({displayPath(folders, it.value(), 0), it.key()});
    std::sort(choices.begin(), choices.end());
    return choices;
}

bool placeItem(Library::Book &book, QJsonObject &item, const QString &name, int parent, QString &error)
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

void putNote(Library::Book &book, int row, QJsonObject item, QJsonArray pages, int current)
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

QString freePageFile(const Library::Book &book, const QJsonObject &item)
{
    // A blank page reserves a name before saving, and removed pages can still have a PNG.
    QSet<QString> used;
    for (const QJsonValue page : item["note"]["pages"].toArray())
        used.insert(page["file"].toString());
    const int id = item["id"].toInt();
    for (int i = 0; i < 9999; ++i) {
        const auto file = Library::pageFile(id, i);
        if (used.contains(file))
            continue;
        const QFileInfo path(book.root + "/Scribble/" + file);
        if (!path.exists() && !path.isSymLink() && !path.isJunction())
            return file;
    }
    return {};
}

bool appendBlank(Library::Book &book, int row, const QString &title, int parent, QString &error)
{
    const auto list = items(book);
    auto item = list.at(row).toObject();
    if (row == list.size()) {
        item["type"] = "note";
        if (!placeItem(book, item, title.trimmed(), parent, error))
            return false;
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
    putNote(book, row, item, pages, pages.size() - 1);
    return Library::saveIndex(book, error);
}

}

bool WritingSheet::load(const Library::Book &book, int row, int &number, Page &page, QString &error)
{
    const auto note = noteAt(book, row);
    const auto pages = note["pages"].toArray();
    if (number == -1)
        number = std::clamp(note["currentPage"].toInt(), 0, int(pages.size()) - 1);
    const auto entry = pages.at(number).toObject();
    QByteArray bytes;
    if (!Library::readPng(book, entry["file"].toString(), bytes, error))
        return false;
    const auto paper = entry["paper"].toObject();
    if (!bytes.isEmpty())
        return readPage(bytes, paper, page, error);
    page = blankPage(paper);
    if (page.background.isNull()) {
        error = "Cannot create a page of this size.";
        return false;
    }
    return true;
}

WritingSheet::WritingSheet(QQuickItem *parent) : Canvas(parent)
{
    loadPage(blankPage());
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
    connect(&writer, &QFutureWatcher<QString>::finished, this, [this] {
        if (inFlight && writer.isFinished())
            completeSave();
    });
    connect(&output, &QFutureWatcher<Result>::finished, this, [this] {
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
        message = result.error;
        emit statusChanged();
        emit outputFinished(result.error, !result.picture.isNull() && result.error.isEmpty());
    });
}

WritingSheet::~WritingSheet()
{
    writer.waitForFinished();
    output.waitForFinished();
}

QStringList WritingSheet::titles() const
{
    QStringList result;
    const auto list = items(book);
    const auto folders = folderMap(book);
    for (int i : noteRows(book))
        result.append(displayPath(folders, list.at(i).toObject(), 1));
    return result;
}

QStringList WritingSheet::folders() const
{
    QStringList result;
    for (const auto &choice : folderChoices(book))
        result.append(choice.first);
    return result;
}

int WritingSheet::folderIndex() const
{
    const auto parent = items(book).at(row)["parent"].toInt();
    const auto choices = folderChoices(book);
    for (int i = 0; i < choices.size(); ++i)
        if (choices[i].second == parent)
            return i;
    return -1;
}

QString WritingSheet::noteTitle() const
{
    return items(book).at(row)["name"].toString();
}

int WritingSheet::noteIndex() const
{
    return noteRows(book).indexOf(row);
}

int WritingSheet::pageCount() const
{
    return row < 0 ? 1 : noteAt(book, row)["pages"].toArray().size();
}

bool WritingSheet::fail(const QString &reason)
{
    message = reason;
    emit statusChanged();
    return false;
}

void WritingSheet::startSave()
{
    const auto item = items(book).at(row).toObject();
    auto pages = item["note"].toObject()["pages"].toArray();
    auto entry = pages.at(number).toObject();
    const auto file = entry["file"].toString();
    entry.remove("blank");
    entry["paper"] = sheet().paper;
    pages[number] = entry;
    auto next = book;
    putNote(next, row, item, pages, number);
    pendingIndex = next.index;
    changed = false;
    inFlight = true;
    message.clear();
    // Qt's shared containers give the worker a stable snapshot while writing continues.
    writer.setFuture(QtConcurrent::run([next, file, snapshot = sheet()] {
        QString error;
        const auto png = writePage(snapshot, error);
        if (!png.isEmpty() && Library::savePng(next, file, png, error))
            Library::saveIndex(next, error);
        return error;
    }));
    emit statusChanged();
}

bool WritingSheet::completeSave()
{
    writer.waitForFinished();
    inFlight = false;
    const auto reason = writer.result();
    if (!reason.isEmpty()) {
        changed = true;
        return fail(reason);
    }
    book.index = pendingIndex;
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

bool WritingSheet::activate(Library::Book candidate, const QString &newTitle)
{
    if (candidate.root == book.root)
        return true;
    auto guard = std::make_unique<QLockFile>(candidate.root + "/.native.lock");
    guard->setStaleLockTime(0);
    if (!guard->tryLock())
        return fail("Cannot lock this library. Check permissions or close the other window.");
    QString reason;
    if (!Library::open(candidate.root, candidate, reason))
        return fail(reason);
    if (noteRows(candidate).isEmpty() &&
        !appendBlank(candidate, items(candidate).size(), newTitle.isEmpty() ? "Untitled" : newTitle, 1, reason))
        return fail(reason);
    auto rows = noteRows(candidate);
    const auto list = items(candidate);
    const auto last = candidate.index["currentNoteId"];
    for (int i = 0; i < rows.size(); ++i) {
        if (list.at(rows[i])["id"] == last) {
            rows.move(i, 0);
            break;
        }
    }
    const bool keepSheet = book.root.isEmpty() && !newTitle.isEmpty();
    Page page;
    int n = -1;
    int first = rows.first();
    QString warning;
    if (!keepSheet) {
        for (int index : std::as_const(rows)) {
            n = -1;
            if (load(candidate, index, n, page, reason)) {
                first = index;
                break;
            }
            warning = "Skipped an unreadable page. " + reason;
        }
        if (page.background.isNull())
            return fail(reason);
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
    if (!book.root.isEmpty() && !save())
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
    if (!load(book, index, n, page, reason))
        return fail(reason);
    row = index;
    number = n;
    loadPage(std::move(page));
    message.clear();
    emit documentChanged();
    emit statusChanged();
    return true;
}

bool WritingSheet::select(int index, int n)
{
    const int target = noteRows(book).value(index, -1);
    if (target < 0 || n < -1 || n >= noteAt(book, target)["pages"].toArray().size())
        return fail("No such note or page.");
    if (row == target && (n == number || n == -1))
        return true;
    return save() && showPage(target, n);
}

bool WritingSheet::add(const QString &name, bool newNote)
{
    if (row < 0)
        return fail("Create a library first.");
    if (!save())
        return false;
    const int index = newNote ? items(book).size() : row;
    auto next = book;
    QString reason;
    if (!appendBlank(next, index, name, items(book).at(row)["parent"].toInt(), reason))
        return fail(reason);
    book = std::move(next);
    return showPage(index, -1);
}

bool WritingSheet::addNote(const QString &name) { return add(name, true); }
bool WritingSheet::addPage() { return add({}, false); }

bool WritingSheet::replacePages(const QJsonArray &pages, int target)
{
    auto next = book;
    const auto item = items(book).at(row).toObject();
    putNote(next, row, item, pages, target);
    const bool switching = pages.at(target)["file"] != item["note"]["pages"][number]["file"];
    Page page;
    QString reason;
    if ((switching && !load(next, row, target, page, reason)) || !Library::saveIndex(next, reason))
        return fail(reason);
    book = std::move(next);
    number = target;
    if (switching)
        loadPage(std::move(page));
    message.clear();
    emit documentChanged();
    emit statusChanged();
    return true;
}

bool WritingSheet::movePage(int destinationIndex)
{
    if (row < 0 || destinationIndex < 0 || destinationIndex >= pageCount())
        return fail("No such page.");
    if (!save())
        return false;
    auto pages = noteAt(book, row)["pages"].toArray();
    pages.insert(destinationIndex, pages.takeAt(number));
    return replacePages(pages, destinationIndex);
}

bool WritingSheet::duplicatePage()
{
    if (row < 0)
        return fail("Create a library first.");
    if (!save())
        return false;
    const auto item = items(book).at(row).toObject();
    const auto file = freePageFile(book, item);
    if (file.isEmpty())
        return fail("This note has no free page files.");
    auto pages = item["note"]["pages"].toArray();
    auto entry = pages.at(number).toObject();
    QString reason;
    QByteArray bytes;
    if (!Library::readPng(book, entry["file"].toString(), bytes, reason))
        return fail(reason);
    const bool copy = !bytes.isEmpty();
    if (copy) {
        if (!Library::savePng(book, file, bytes, reason, true))
            return fail(reason);
        bytes.clear();
        entry.remove("blank");
    }
    entry["file"] = file;
    pages.insert(number + 1, entry);
    if (replacePages(pages, number + 1))
        return true;
    if (copy && !QFile::remove(book.root + "/Scribble/" + file))
        return fail(message + " Could not remove " + file);
    return false;
}

bool WritingSheet::removePage()
{
    if (pageCount() <= 1)
        return fail("Keep at least one page in the note.");
    if (!save())
        return false;
    auto pages = noteAt(book, row)["pages"].toArray();
    pages.removeAt(number);
    return replacePages(pages, std::min(number, int(pages.size()) - 1));
}

bool WritingSheet::addFolder(const QString &title, int parentIndex)
{
    return organize(title.trimmed(), folderChoices(book).value(parentIndex).second, true);
}

bool WritingSheet::renameNote(const QString &title)
{
    return organize(title.trimmed(), items(book).at(row)["parent"].toInt(), false);
}

bool WritingSheet::moveNote(int destinationIndex)
{
    return organize(noteTitle(), folderChoices(book).value(destinationIndex).second, false);
}

bool WritingSheet::organize(const QString &name, int parent, bool newFolder)
{
    if (row < 0 || !parent)
        return fail("Choose a folder in the open library.");
    if (!save())
        return false;
    auto next = book;
    auto list = items(next);
    auto item = newFolder ? QJsonObject{{"type", "folder"}} : list.at(row).toObject();
    QString reason;
    if (!placeItem(next, item, name, parent, reason))
        return fail(reason);
    if (newFolder) {
        list.append(item);
        next.index["items"] = list;
    } else {
        putNote(next, row, item, noteAt(book, row)["pages"].toArray(), number);
    }
    if (!Library::saveIndex(next, reason))
        return fail(reason);
    book = std::move(next);
    message.clear();
    emit documentChanged();
    emit statusChanged();
    return true;
}

bool WritingSheet::importNote(const QUrl &source)
{
    if (row < 0 || !save())
        return false;
    QString reason;
    if (!Exchange::importNote(book, source.toLocalFile(), reason))
        return fail(reason);
    return showPage(items(book).size() - 1, -1);
}

bool WritingSheet::canExport(const QUrl &destination)
{
    const auto path = destination.toLocalFile();
    if (busy())
        return fail("Wait for the current operation to finish.");
    if (path.isEmpty())
        return fail("Choose a local file.");
    // Even an absent file in Scribble can be reserved for a blank page.
    if (row >= 0 && QFileInfo(path).dir() == QDir(book.root + "/Scribble"))
        return fail("Export outside the library's Scribble folder.");
    return true;
}

bool WritingSheet::exportNote(const QUrl &destination)
{
    if (row < 0 || !canExport(destination) || !save())
        return false;
    QString reason;
    if (!Exchange::exportNote(book, items(book).at(row).toObject(), destination.toLocalFile(), reason))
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
    if (row < 0 || !replay || replay->source() != this ||
        !(remove ? replay->hasRecording() : replay->available()))
        return fail("Choose a replay on a saved page.");
    if (!save())
        return false;
    const auto file = noteAt(book, row)["pages"][number]["file"].toString();
    const auto recording = remove ? Replay::Recording{} : replay->recording();
    return startOutput(QtConcurrent::run([book = book, file, page = sheet(), recording, remove]() -> Result {
        const auto gif = remove ? QByteArray{} : recording.encode(page);
        if (!remove && gif.isEmpty())
            return {"Cannot encode the replay within 64 MiB.", {}};
        QByteArray png;
        QString error;
        if (!Library::readPng(book, file, png, error))
            return {error, {}};
        if (png.isEmpty()) {
            png = writePage(page, error);
            if (png.isEmpty())
                return {error, {}};
        }
        auto metadata = page.metadata;
        if (!replaceReplay(png, metadata, gif))
            return {"The page is damaged or would exceed 200 MiB.", {}};
        if (!Library::savePng(book, file, png, error))
            return {error, {}};
        return {{}, metadata};
    }));
}
