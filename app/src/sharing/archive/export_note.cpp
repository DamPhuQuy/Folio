#include "sharing/archive/exchange.h"
#include "page/format/codec.h"
#include "sharing/archive/archive.h"

#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QTemporaryDir>
#include <QTimeZone>
#include <utility>

namespace Exchange {
static bool addEntry(zip_t *zip, const QString &name, zip_source_t *source, QString &error)
{
    const auto id = source ? zip_file_add(zip, name.toUtf8(), source, ZIP_FL_ENC_UTF_8) : -1;
    if (id < 0)
        zip_source_free(source);
    if (id < 0 || zip_set_file_compression(zip, id, ZIP_CM_STORE, 0) < 0)
        return fail(error, QString::fromUtf8(zip_strerror(zip)));
    return true;
}

bool exportNote(const Library::Book &book, const QJsonObject &item, const QString &destination, QString &error)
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
            if (Page page; !readPage(bytes, p["paper"].toObject(), page, error))
                return false;
            const auto name = QString("page-%1.png").arg(entries.size() + 1, 2, 10, QChar('0'));
            // libzip consumes the sources at close. Stage each page to bound memory.
            bytes = exchangePng(std::move(bytes));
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
}
