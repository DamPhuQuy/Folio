#include "sharing/archive/exchange.h"
#include "page/format/codec.h"
#include "page/paper/paper.h"
#include "page/format/png.h"
#include "sharing/archive/archive.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QScopeGuard>
#include <QSet>
#include <algorithm>
#include <limits>
#include <utility>

namespace Exchange {
static bool readEntry(zip_t *zip, const QString &name, qint64 &remaining, QByteArray &bytes,
                      bool *unreadable = nullptr)
{
    zip_stat_t stat;
    if (zip_stat(zip, name.toUtf8(), 0, &stat) < 0 || stat.size == 0) {
        if (unreadable)
            *unreadable = true;
        return false;
    }
    if (stat.size > quint64(std::min(remaining, maxEntry)) || stat.comp_size > maxEntry ||
        (stat.comp_method != ZIP_CM_STORE && stat.comp_method != ZIP_CM_DEFLATE))
        return false;
    // Count damaged entries against the archive budget even if recovery continues.
    remaining -= stat.size;
    if (unreadable)
        *unreadable = true;
    auto *file = zip_fopen_index(zip, stat.index, 0);
    if (!file)
        return false;
    // Read through EOF to check the CRC and reject understated DEFLATE sizes.
    bytes.resize(stat.size + 1);
    const auto count = zip_fread(file, bytes.data(), bytes.size());
    if (zip_fclose(file) != 0 || count != qint64(stat.size))
        return false;
    bytes.chop(1);
    return true;
}

bool importNote(Library::Book &book, const QString &source, QString &error, QStringList *damaged)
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
        const auto path = Library::pageDirectory(book) + '/' + file;
        if (!entry.isObject() || (!paper.isUndefined() && !paper.isNull() && !paper.isObject()) ||
            QFileInfo::exists(path) || QFileInfo(path).isSymLink())
            return fail(error, "Invalid page or its destination already exists.");
        if (name.isUndefined() || name.isNull()) {
            // Import opens the first page immediately after committing the index.
            if (!damaged && pages.isEmpty() && blankPage(paper.toObject()).background.isNull())
                return fail(error, "Unsupported paper on the first blank page.");
            page["blank"] = true;
        } else {
            bool unreadable = false;
            if (!name.isString() || name.toString().size() > 128 || name.toString().contains(QChar::Null) ||
                !readEntry(zip.get(), name.toString(), remaining, bytes, &unreadable)) {
                if (!damaged || !unreadable)
                    return fail(error, QString("Missing, corrupt or oversized page %1.").arg(pages.size() + 1));
                damaged->append(QString("Missing or corrupt page %1.").arg(pages.size() + 1));
            } else if (damaged && !bytes.startsWith(Png::signature)) {
                damaged->append(QString("Invalid page image %1.").arg(pages.size() + 1));
            } else {
                Page decoded;
                if ((!damaged && !readPage(bytes, paper.toObject(), decoded, error)) ||
                    !Library::savePng(book, file, bytes, error, true))
                    return false;
                created.append(path);
            }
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
}
