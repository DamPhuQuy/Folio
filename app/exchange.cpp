#include "exchange.h"
#include "page/paper.h"
#include "page/codec.h"
#include "page/page.h"

#include <QDateTime>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QScopeGuard>
#include <QSet>
#include <QTemporaryDir>
#include <limits>
#include <memory>
#include <zip.h>

namespace {
constexpr int maxPages = 9999;
constexpr qint64 maxEntry = 200 * 1024 * 1024;
constexpr qint64 maxTotal = 1024 * 1024 * 1024;
using Archive = std::unique_ptr<zip_t, decltype(&zip_discard)>;

bool fail(QString &error, const QString &message)
{
    error = message;
    return false;
}

bool addEntry(zip_t *zip, const QString &name, zip_source_t *source, QString &error)
{
    const auto id = source ? zip_file_add(zip, name.toUtf8(), source, ZIP_FL_ENC_UTF_8) : -1;
    if (id < 0)
        zip_source_free(source);
    if (id < 0 || zip_set_file_compression(zip, id, ZIP_CM_STORE, 0) < 0)
        return fail(error, QString::fromUtf8(zip_strerror(zip)));
    return true;
}

bool readEntry(zip_t *zip, const QString &name, qint64 &remaining, QByteArray &bytes)
{
    zip_stat_t stat;
    if (zip_stat(zip, name.toUtf8(), 0, &stat) < 0 || stat.size == 0 ||
        stat.size > quint64(std::min(remaining, maxEntry)) || stat.comp_size > maxEntry ||
        (stat.comp_method != ZIP_CM_STORE && stat.comp_method != ZIP_CM_DEFLATE))
        return false;
    auto *file = zip_fopen_index(zip, stat.index, 0);
    if (!file)
        return false;
    // Read through EOF to check the CRC and reject understated DEFLATE sizes.
    bytes.resize(stat.size + 1);
    const auto count = zip_fread(file, bytes.data(), bytes.size());
    if (zip_fclose(file) != 0 || count != qint64(stat.size))
        return false;
    bytes.chop(1);
    remaining -= count;
    return true;
}
}

bool Exchange::exportNote(const Library::Book &book, const QJsonObject &item, const QString &destination, QString &error)
{
    error.clear();
    const auto pages = item["note"]["pages"].toArray();
    if (pages.isEmpty() || pages.size() > maxPages || item["name"].toString().trimmed().isEmpty())
        return fail(error, "Invalid note or page count.");
    QTemporaryDir temp(QFileInfo(destination).absolutePath() + "/.writecanvas-XXXXXX");
    if (QFileInfo::exists(destination) || QFileInfo(destination).isSymLink() || !temp.isValid())
        return fail(error, "Choose a new file in a writable folder.");
    const auto path = temp.filePath("note.wcanvas");
    QByteArray manifest;
    Archive zip(zip_open(path.toUtf8(), ZIP_CREATE | ZIP_EXCL, nullptr), zip_discard);
    if (!zip)
        return fail(error, "Cannot create a .wcanvas archive.");

    QJsonArray entries;
    qint64 remaining = maxTotal;
    for (const QJsonValue p : pages) {
        const auto file = p["file"].toString();
        QByteArray bytes;
        if (!Library::readPng(book, file, bytes, error))
            return false;
        QJsonObject entry{{"file", QJsonValue::Null}, {"paper", p["paper"]}};
        if (!bytes.isEmpty()) {
            if (bytes.size() > maxEntry || bytes.size() > remaining)
                return fail(error, "Note exceeds the .wcanvas size limit.");
            remaining -= bytes.size();
            Page page;
            if (!readPage(bytes, p["paper"].toObject(), page, error))
                return false;
            const auto name = QString("page-%1.png").arg(entries.size() + 1, 2, 10, QChar('0'));
            // libzip consumes the sources at close. Stage each page to bound memory.
            bytes = exchangePng(bytes);
            QFile source(temp.filePath(name));
            if (bytes.isEmpty() || !source.open(QIODevice::NewOnly | QIODevice::WriteOnly) ||
                source.write(bytes) != bytes.size() || !source.flush())
                return fail(error, "Cannot prepare " + name + " for export.");
            source.close();
            if (!addEntry(zip.get(), name, zip_source_file(zip.get(), source.fileName().toUtf8(), 0, bytes.size()), error))
                return false;
            entry["file"] = name;
        }
        entries.append(entry);
    }

    auto project = item["project"];
    if (project.isUndefined()) {
        for (const QJsonValue folder : book.index["items"].toArray())
            if (folder["id"] == item["parent"])
                project = folder["name"];
    }
    const auto date = [](QJsonValue value) {
        return QDateTime::fromMSecsSinceEpoch(value.toInteger(QDateTime::currentMSecsSinceEpoch()),
                                             QTimeZone::UTC).toString(Qt::ISODateWithMs);
    };
    manifest = QJsonDocument(QJsonObject{
        {"schemaVersion", 1}, {"app", "writecanvas"}, {"kind", "note"}, {"name", item["name"]},
        {"createdAt", date(item["created"])}, {"modifiedAt", date(item["modified"])},
        {"project", project}, {"tool", item["tool"]}, {"pages", entries}
    }).toJson(QJsonDocument::Compact);
    if (manifest.size() > maxEntry || manifest.size() > remaining)
        return fail(error, "Note exceeds the .wcanvas size limit.");
    if (!addEntry(zip.get(), "manifest.json", zip_source_buffer(zip.get(), manifest.data(), manifest.size(), 0), error))
        return false;
    if (zip_close(zip.get()) < 0)
        return fail(error, QString::fromUtf8(zip_strerror(zip.get())));
    zip.release();
    if (QFileInfo(path).size() > maxTotal || !QFile::rename(path, destination))
        return fail(error, "Archive too large or destination unavailable.");
    return true;
}

bool Exchange::importNote(Library::Book &book, const QString &source, QString &error)
{
    error.clear();
    const QFileInfo info(source);
    if (!info.isFile() || info.size() > maxTotal)
        return fail(error, "File missing or larger than the 1 GiB .wcanvas limit.");
    Archive zip(zip_open(source.toUtf8(), ZIP_RDONLY | ZIP_CHECKCONS, nullptr), zip_discard);
    if (!zip || zip_get_num_entries(zip.get(), 0) > 65535)
        return fail(error, "Invalid .wcanvas archive.");
    for (auto i = 0; i < zip_get_num_entries(zip.get(), 0); ++i) {
        const auto name = QString::fromUtf8(zip_get_name(zip.get(), i, 0));
        if (name.isEmpty() || name.toUtf8().size() > 1024 || name.contains('\\') || name.contains(':') ||
            name.startsWith('/') || name == "." || name == ".." || name.startsWith("../") ||
            QDir::cleanPath(name) != name)
            return fail(error, "Unsafe archive entry.");
    }
    qint64 remaining = maxTotal;
    QByteArray bytes;
    if (!readEntry(zip.get(), "manifest.json", remaining, bytes))
        return fail(error, "Missing or unreadable manifest.json.");
    const auto m = QJsonDocument::fromJson(bytes).object();
    const auto list = m["pages"].toArray();
    const auto base = m["name"].toString().trimmed();
    const auto version = m["schemaVersion"].toInt(-1);
    if ((version != 0 && version != 1) || m["app"] != "writecanvas" || m["kind"] != "note" ||
        (m.contains("tool") && !m["tool"].isNull() && !m["tool"].isObject()) ||
        (m.contains("project") && !m["project"].isNull() && !m["project"].isString()) ||
        base.isEmpty() || list.isEmpty() || list.size() > maxPages)
        return fail(error, "Invalid or unsupported .wcanvas manifest.");

    auto updated = book;
    const int id = book.index.value("nextId").toInt();
    if (id < 2 || id == std::numeric_limits<int>::max())
        return fail(error, "No valid note ID available.");
    QJsonArray pages;
    QStringList created;
    auto rollback = qScopeGuard([&] {
        for (const auto &path : std::as_const(created))
            if (!QFile::remove(path))
                error += " Could not remove " + path;
    });
    for (const QJsonValue entry : list) {
        const auto name = entry["file"];
        const auto file = Library::pageFile(id, pages.size());
        const auto paper = entry["paper"];
        QJsonObject page{{"file", file}, {"paper", paper}};
        const auto path = book.root + "/Scribble/" + file;
        if (!entry.isObject() || (!paper.isUndefined() && !paper.isNull() && !paper.isObject()) ||
            QFileInfo::exists(path) || QFileInfo(path).isSymLink())
            return fail(error, "Invalid page or its destination already exists.");
        if (name.isUndefined() || name.isNull()) {
            // Import opens the first page immediately after committing the index.
            if (pages.isEmpty() && blankPage(paper.toObject()).background.isNull())
                return fail(error, "Unsupported paper on the first blank page.");
            page["blank"] = true;
        } else {
            if (!name.isString() || name.toString().size() > 128 || name.toString().contains(QChar::Null) ||
                !readEntry(zip.get(), name.toString(), remaining, bytes))
                return fail(error, QString("Missing, corrupt or oversized page %1.").arg(pages.size() + 1));
            Page decoded;
            if (!readPage(bytes, paper.toObject(), decoded, error) ||
                !Library::savePng(book, file, bytes, error, true))
                return false;
            created.append(path);
        }
        pages.append(page);
    }

    auto items = book.index["items"].toArray();
    QSet<QString> names;
    for (const QJsonValue item : std::as_const(items))
        names.insert(item["name"].toString().toCaseFolded());
    QString title = base;
    for (int suffix = 2; names.contains(title.toCaseFolded()); ++suffix)
        title = base + " " + QString::number(suffix);
    const auto date = [](QJsonValue value) {
        const auto time = QDateTime::fromString(value.toString(), Qt::ISODateWithMs);
        return time.isValid() ? time.toMSecsSinceEpoch() : QDateTime::currentMSecsSinceEpoch();
    };
    items.append(QJsonObject{
        {"id", id}, {"type", "note"}, {"parent", 1}, {"name", title},
        {"created", date(m["createdAt"])}, {"modified", date(m["modifiedAt"])},
        {"tool", m["tool"]}, {"project", m["project"]}, {"paper", pages.first()["paper"]},
        {"note", QJsonObject{{"pages", pages}, {"currentPage", 0}}}
    });
    updated.index["items"] = items;
    updated.index["nextId"] = id + 1;
    if (!Library::saveIndex(updated, error))
        return false;
    book = std::move(updated);
    rollback.dismiss();
    return true;
}
