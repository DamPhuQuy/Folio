#include "workspace/recovery/migration.h"
#include "document/document.h"
#include "document/names.h"
#include "library/storage/index.h"
#include "library/pages/page_store.h"
#include "library/storage/storage.h"
#include "page/format/codec.h"
#include "page/objects/objects.h"
#include "page/paper/paper.h"
#include "page/format/png.h"
#include "page/format/vectors.h"
#include "sharing/archive/exchange.h"

#include <QDir>
#include <QJsonArray>
#include <QTemporaryDir>

namespace Migration {
using namespace Library;

static Page placeholder(int number)
{
    const auto text = QString("Page %1 could not be recovered.").arg(number);
    auto page = blankPage({{"size", "a5"}, {"template", "blank"}, {"recovery", text}});
    Stroke label;
    if (makeObject(label, {{"txt", text}, {"x", 150}, {"y", 200}, {"size", 64}, {"color", "#a12b27"}}))
        page.strokes.insert(1, label);
    return page;
}

static bool readLibraryPage(const Book &book, int row, int i, const QJsonObject &entry, Page &page, QString &error)
{
    if (loadPage(book, row, i, page, error)) {
        page.spaceStrokeIds(page.strokes.size());
        return true;
    }
    // A corrupt private ink chunk need not destroy a readable PNG preview.
    QByteArray bytes;
    if (!readPng(book, entry["file"].toString(), bytes, error))
        return false;
    page.background = Png::decode(bytes);
    if (page.background.isNull())
        return false;
    page.paper = entry["paper"].toObject();
    page.flattened = true;
    page.raster = std::move(bytes);
    return true;
}

static bool convertNote(const QString &source, const QString &dest, int count, QJsonObject metadata,
                        auto read, Result &out, std::stop_token stop)
{
    QTemporaryDir stage(QFileInfo(dest).absolutePath() + "/.folio-XXXXXX");
    QString reason;
    auto fail = [&](const QString &message) {
        out.report << source + " — " + message;
        return false;
    };
    if (!stage.isValid())
        return fail("Cannot create a temporary document.");
    Document::File file;
    file.metadata = metadata;
    int recovered = 0;
    for (int i = 0; i < count; ++i) {
        if (stop.stop_requested())
            return false;
        Page page;
        if (!read(i, page, reason)) {
            out.report << QString("%1, page %2 — %3").arg(source).arg(i + 1).arg(reason);
            page = placeholder(i + 1);
        } else {
            if (page.flattened)
                out.report << QString("%1, page %2 — preserved as a locked background.").arg(source).arg(i + 1);
            ++recovered;
        }
        if (i == 0 ? !Document::create(file, stage.filePath("converted.folio"), page, reason)
                   : !Document::insert(file, i, page, reason))
            return fail(reason);
        Page check;
        Document::File reopened;
        if (!Document::open(reopened, file.path, reason) || !Document::load(reopened, i, check, reason))
            return fail(reason);
        if (file.pages != reopened.pages || reopened.pages.size() != i + 1 ||
            page.paper != check.paper || page.background != check.background ||
            page.flattened != check.flattened || vectorBytes(page) != vectorBytes(check) ||
            replayData(page.metadata) != replayData(check.metadata))
            return fail(QString("Could not verify page %1.").arg(i + 1));
    }
    if (!recovered)
        return fail("No readable pages.");
    if (stop.stop_requested())
        return false;
    if (!QFile::rename(file.path, dest))
        return fail("Cannot publish " + dest);
    out.paths << dest;
    out.report << QString("%1 → %2 (%3/%4 pages)").arg(source, dest).arg(recovered).arg(count);
    return true;
}

static bool legacy(Book &book, const QString &source, Result &out)
{
    auto index = loadIndex(source + "/index.json");
    if (index.isEmpty()) {
        index = loadIndex(source + "/index.json.bak");
        out.report << "Used index.json.bak.";
    }
    if (index.isEmpty() || index.contains("nativeVersion"))
        return fail(out.error, "Cannot read an older library index.");
    index["nativeVersion"] = 1;
    book.index = index;
    return checkIndex(book, out.error, source, &out.report) && writeIndex(book, out.error);
}

Result convert(const QString &source, const QString &parent, std::stop_token stop)
{
    Result out;
    const QFileInfo info(source);
    const auto base = QFileInfo(parent).canonicalFilePath();
    if (!directory(base) || !info.exists() || info.isSymLink() || info.isJunction()) {
        out.error = "Choose an existing source and destination folder.";
        return out;
    }
    if (info.isFile() && source.endsWith(".folio", Qt::CaseInsensitive)) {
        Document::File original;
        if (!Document::open(original, source, out.error)) {
            out.report << out.error;
            if (!Document::salvage(original, source, out.error))
                return out;
            out.error.clear();
        }
        const auto name = Files::safeName(info.completeBaseName()) + " recovered.folio";
        convertNote(source, Files::uniquePath(base, name), original.pages.size(), original.metadata,
                    [&](int i, Page &page, QString &error) { return Document::load(original, i, page, error); },
                    out, stop);
    } else {
        Book book;
        const bool archive = info.isFile() && source.endsWith(".wcanvas", Qt::CaseInsensitive);
        if (!archive && (!directory(source) || !directory(source + "/Scribble"))) {
            out.error = "Choose a library, a .wcanvas archive or a .folio document.";
            return out;
        }
        const auto relative = QDir(info.canonicalFilePath()).relativeFilePath(base);
        if (!archive && relative != ".." && !relative.startsWith("../") && !QDir::isAbsolutePath(relative)) {
            out.error = "Choose a destination outside the source library.";
            return out;
        }
        QTemporaryDir staging(base + "/.folio-library-XXXXXX");
        if (nativeRoot(source)) {
            if (!Library::open(source, book, out.error))
                return out;
        } else if (!staging.isValid() || !create(staging.path(), book, out.error) ||
                   !(archive ? Exchange::importNote(book, source, out.error, &out.report)
                             : legacy(book, source, out))) {
            if (out.error.isEmpty())
                out.error = stop.stop_requested() ? "Canceled." : "Cannot prepare a temporary library.";
            return out;
        }
        const auto items = book.index["items"].toArray();
        QHash<int, QJsonObject> folders;
        for (const QJsonValue item : items)
            if (item["type"] == "folder")
                folders.insert(item["id"].toInt(), item.toObject());
        QHash<int, QString> paths{{0, base}}, titles{{0, source}};
        if (archive)
            paths[1] = base;
        for (int id : folders.keys()) {
            QList<int> chain;
            while (!paths.contains(id)) {
                chain.prepend(id);
                id = folders[id]["parent"].toInt();
            }
            for (int child : chain) {
                const auto folder = folders[child];
                const auto name = folder["name"].toString();
                const auto path = Files::uniquePath(paths[id], Files::safeName(name));
                if (!QDir().mkdir(path)) {
                    out.error = "Cannot create " + path;
                    return out;
                }
                paths[child] = path;
                titles[child] = titles[id] + '/' + name;
                out.report << titles[child] + " → " + path;
                id = child;
            }
        }
        out.folder = paths[1];
        for (int row = 0; row < items.size() && !stop.stop_requested(); ++row) {
            auto item = items.at(row).toObject();
            if (item["type"] != "note")
                continue;
            const auto name = item["name"].toString();
            const int parentId = item["parent"].toInt();
            const auto note = item.take("note").toObject();
            item["currentPage"] = note["currentPage"];
            const auto path = Files::uniquePath(paths[parentId], Files::safeName(name) + ".folio");
            const auto pages = note["pages"].toArray();
            convertNote(archive ? source : titles[parentId] + '/' + name, path, pages.size(), item,
                        [&](int i, Page &page, QString &error) {
                            return readLibraryPage(book, row, i, pages.at(i).toObject(), page, error);
                        }, out, stop);
        }
    }
    if (stop.stop_requested())
        out.error = "Canceled. Completed documents remain available.";
    else if (out.paths.isEmpty())
        out.error = "No documents recovered.";
    return out;
}
}
