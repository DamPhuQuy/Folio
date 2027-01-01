#include "document/database.h"
#include "page/limits.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QSet>
#include <QTemporaryFile>
#include <QUuid>
#include <limits>
#ifdef Q_OS_WIN
#include <qt_windows.h>
#else
#include <sys/stat.h>
#endif

namespace Document {
static constexpr int maxPages = 1'000'000;
static constexpr char schema[] = R"(
    CREATE TABLE document (
        singleton INTEGER PRIMARY KEY CHECK(singleton=1),
        uuid BLOB NOT NULL, revision INTEGER NOT NULL, metadata BLOB NOT NULL, page_count INTEGER NOT NULL
    ) STRICT;
    CREATE TABLE pages (
        page INTEGER PRIMARY KEY AUTOINCREMENT, position INTEGER NOT NULL,
        paper BLOB, width INTEGER, height INTEGER, reduction INTEGER, flattened INTEGER,
        object_count INTEGER, asset_count INTEGER, replay_offset INTEGER
    ) STRICT;
    CREATE TABLE objects (
        page INTEGER NOT NULL REFERENCES pages ON DELETE CASCADE,
        id INTEGER NOT NULL, layer INTEGER NOT NULL, color INTEGER NOT NULL, pencil INTEGER NOT NULL,
        description BLOB NOT NULL, samples BLOB NOT NULL, PRIMARY KEY(page,id)
    ) STRICT;
    CREATE TABLE assets (
        page INTEGER NOT NULL REFERENCES pages ON DELETE CASCADE,
        id INTEGER NOT NULL, data BLOB NOT NULL, PRIMARY KEY(page,id)
    ) STRICT;
)";

QByteArray identity(const QString &path)
{
#ifdef Q_OS_WIN
    const auto name = QDir::toNativeSeparators(path);
    const auto handle = CreateFileW(reinterpret_cast<LPCWSTR>(name.utf16()), 0,
                                    FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                    nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (handle == INVALID_HANDLE_VALUE)
        return {};
    BY_HANDLE_FILE_INFORMATION info;
    const bool ok = GetFileInformationByHandle(handle, &info);
    CloseHandle(handle);
    if (!ok)
        return {};
    return QByteArray::number(info.dwVolumeSerialNumber) + ':' +
           QByteArray::number(info.nFileIndexHigh) + ':' + QByteArray::number(info.nFileIndexLow);
#else
    // Closing a second descriptor for the file would also drop SQLite's POSIX locks.
    struct stat info;
    if (stat(QFile::encodeName(path).constData(), &info) != 0 || !S_ISREG(info.st_mode))
        return {};
    return QByteArray::number(quint64(info.st_dev)) + ':' + QByteArray::number(quint64(info.st_ino));
#endif
}

static void stamp(File &file)
{
    const QFileInfo info(file.path);
    file.identity = identity(file.path);
    file.modified = info.lastModified().toMSecsSinceEpoch();
    file.size = info.size();
}

bool Database::connect(const QString &path, bool write)
{
    // A hot rollback journal may require recovery even when opening to read.
    if (path.isEmpty() || path.contains(QChar::Null) || !QFileInfo(path).isFile())
        return fail("The document is missing or inaccessible.");
    const auto name = QFileInfo(path).absoluteFilePath().toUtf8();
    int rc = sqlite3_open_v2(name.constData(), &db, SQLITE_OPEN_READWRITE, nullptr);
    if (rc != SQLITE_OK && !write) {
        sqlite3_close(db);
        rc = sqlite3_open_v2(name.constData(), &db, SQLITE_OPEN_READONLY, nullptr);
    }
    if (!check(rc))
        return false;
    sqlite3_busy_timeout(db, 3000);
    sqlite3_limit(db, SQLITE_LIMIT_LENGTH, PageLimits::maxPage + 4096);
    sqlite3_db_config(db, SQLITE_DBCONFIG_DEFENSIVE, 1, nullptr);
    sqlite3_db_config(db, SQLITE_DBCONFIG_ENABLE_TRIGGER, 0, nullptr);
    return exec("PRAGMA trusted_schema=OFF; PRAGMA foreign_keys=ON;") &&
           (!write || exec("PRAGMA synchronous=FULL; PRAGMA secure_delete=ON;"));
}

static bool header(Database &db, File &file, int &count)
{
    Query type(db, "PRAGMA application_id");
    if (!type.row() || (type.number(0) != 0x464f4c49 && type.number(0) != 0x464f4c43))
        return db.fail("This file is not a Folio document.");
    file.canvas = type.number(0) == 0x464f4c43;
    Query version(db, "PRAGMA user_version");
    if (!version.row() || (version.number(0) != (file.canvas ? 2 : 1) && !file.salvageOnly))
        return db.fail("Unsupported Folio document version. Open with a compatible version or recover a copy.");
    Query journal(db, "SELECT journal_mode='delete' FROM pragma_journal_mode");
    if (!journal.row() || (!journal.number(0) && !file.salvageOnly))
        return db.fail("This document uses an unsupported journal mode. Recover to a new file.");
    Query info(db, "SELECT uuid,revision,metadata,page_count FROM document WHERE singleton=1");
    if (!info.row())
        return false;
    file.id = QString::fromUtf8(info.bytes(0, 36));
    file.revision = info.number(1);
    const auto metadata = QJsonDocument::fromJson(info.bytes(2, maxSettings));
    const auto pages = info.number(3);
    if (!db.error.isEmpty() || QUuid(file.id).isNull() || file.revision < 1 ||
        file.revision == std::numeric_limits<qint64>::max() || pages < 1 || pages > maxPages ||
        (file.canvas && pages != 1) || (!metadata.isObject() && !file.salvageOnly))
        return db.fail("Invalid document header.");
    count = int(pages);
    file.metadata = metadata.object();
    return true;
}

bool Database::begin(const File &file, bool write)
{
    if (write && file.salvageOnly)
        return fail("Save recovered pages in a new document.");
    if (!connect(file.path, write) || !exec(write ? "BEGIN IMMEDIATE" : "BEGIN"))
        return false;
    File current;
    current.path = file.path;
    current.salvageOnly = file.salvageOnly;
    int count;
    if (!header(*this, current, count))
        return false;
    stamp(current);
    if (count != file.pages.size() || current.canvas != file.canvas || current.id != file.id ||
        current.revision != file.revision || current.identity != file.identity ||
        current.size != file.size || current.modified != file.modified)
        return fail("The document changed on disk. Reload it or save your changes to a new file.");
    return true;
}

static bool readIndex(File &file, const QString &path, QString &error, bool salvageOnly)
{
    Database db(error);
    File next;
    next.path = QFileInfo(path).absoluteFilePath();
    next.salvageOnly = salvageOnly;
    int count;
    if (!db.connect(path, false) || !db.exec("BEGIN") || !header(db, next, count))
        return false;
    Query pages(db, "SELECT page,position,coalesce(width,0),coalesce(height,0),coalesce(reduction,0) FROM pages");
    if (!pages.start())
        return false;
    // A missing row remains a damaged slot in a recovered copy, including the last page.
    next.pages.fill(0, count);
    next.sizes.resize(count);
    QSet<qint64> seen;
    while (pages.next()) {
        const auto id = pages.number(0), position = pages.number(1);
        if (id <= 0 || seen.contains(id) || position < 0 || position >= count || next.pages.at(position) != 0)
            return db.fail("Invalid page order.");
        seen.insert(id);
        next.pages[position] = id;
        const auto w = pages.number(2), h = pages.number(3), scale = pages.number(4);
        if (w > 0 && w <= 16384 && h > 0 && h <= 16384 && (scale == 1 || scale == 2))
            next.sizes[position] = QSize(w * scale, h * scale);
    }
    if (!error.isEmpty())
        return false;
    if (seen.size() != count && !salvageOnly)
        return db.fail("Missing pages. Recover this document to a new file.");
    stamp(next);
    if (seen.isEmpty() || next.identity.isEmpty())
        return db.fail("The document is missing or contains no pages.");
    file = std::move(next);
    return true;
}

bool open(File &file, const QString &path, QString &error)
{
    return readIndex(file, path, error, false);
}

bool salvage(File &file, const QString &path, QString &error)
{
    return readIndex(file, path, error, true);
}

static bool publish(File &result, const QString &path, QString &error, auto write)
{
    QFileInfo target(path);
    QTemporaryFile temp(target.absolutePath() + "/.folio-XXXXXX");
    if (path.isEmpty() || path.contains(QChar::Null) || target.exists() || target.isSymLink() || !temp.open()) {
        error = "Choose a new document name in a writable folder.";
        return false;
    }
    const auto staged = temp.fileName();
    temp.close();
    File verified;
    if (!write(staged) || !open(verified, staged, error))
        return false;
    if (!temp.rename(target.absoluteFilePath())) {
        error = temp.errorString();
        return false;
    }
    temp.setAutoRemove(false);
    verified.path = target.absoluteFilePath();
    stamp(verified);
    result = std::move(verified);
    return true;
}

bool create(File &file, const QString &path, const Page &page, QString &error)
{
    const auto metadata = QJsonDocument(file.metadata).toJson(QJsonDocument::Compact);
    return publish(file, path, error, [&](const QString &staged) {
        Database db(error);
        if (metadata.size() > maxSettings)
            return db.fail("Document metadata is too large.");
        // Older recovery readers ignore user_version. A distinct ID keeps them from cropping a canvas.
        const auto format = page.isCanvas() ? "PRAGMA application_id=0x464f4c43; PRAGMA user_version=2;"
                                            : "PRAGMA application_id=0x464f4c49; PRAGMA user_version=1;";
        return db.connect(staged, true) && db.exec("PRAGMA journal_mode=DELETE; BEGIN IMMEDIATE;") && db.exec(format) &&
               db.exec(schema) &&
               Query(db, "INSERT INTO document VALUES(1,?,1,?,1)")
                   .run(QUuid::createUuid().toByteArray(QUuid::WithoutBraces), metadata) &&
               db.exec("INSERT INTO pages(position) VALUES(0)") && writeContents(db, 1, page) && db.exec("COMMIT");
    });
}

bool copy(const File &file, const QString &dest, QString &error)
{
    File result;
    return publish(result, dest, error, [&](const QString &staged) {
        Database source(error), target(error);
        if (!source.begin(file, false) || !target.connect(staged, true))
            return false;
        auto *backup = sqlite3_backup_init(target.db, "main", source.db, "main");
        if (!backup)
            return target.check(sqlite3_errcode(target.db));
        const int rc = sqlite3_backup_step(backup, -1);
        return target.check(sqlite3_backup_finish(backup)) && (rc == SQLITE_DONE || target.check(rc));
    });
}

bool checkVersion(const File &file, QString &error)
{
    Database db(error);
    return db.begin(file, false);
}

bool load(const File &file, int index, Page &page, QString &error)
{
    Database db(error);
    if (index < 0 || index >= file.pages.size() || !file.pages.at(index))
        return db.fail("No such page.");
    Page next;
    if (!db.begin(file, false) || !readContents(db, file.pages.at(index), next))
        return false;
    if (next.isCanvas() != file.canvas)
        return db.fail("The page does not match the document type.");
    page = std::move(next);
    return true;
}

bool paper(const File &file, int index, QJsonObject &settings, QString &error)
{
    Database db(error);
    if (index < 0 || index >= file.pages.size())
        return db.fail("No such page.");
    if (!db.begin(file, false))
        return false;
    Query q(db, "SELECT paper FROM pages WHERE page=?");
    if (!q.row(file.pages.at(index)))
        return false;
    const auto json = QJsonDocument::fromJson(q.bytes(0, maxSettings));
    if (!json.isObject())
        return db.fail("Invalid paper settings.");
    settings = json.object();
    return true;
}

static bool edit(File &file, QString &error, auto change)
{
    auto next = file;
    const auto moved = QStringLiteral("The document moved or disappeared while saving. Save your changes to a new file.");
    {
        Database db(error);
        if (!db.begin(file, true) || !change(db, next) || !error.isEmpty())
            return false;
        if (identity(file.path) != file.identity)
            return db.fail(moved);
        if (!Query(db, "UPDATE document SET revision=revision+1,page_count=? WHERE singleton=1").run(next.pages.size()) ||
            !db.exec("COMMIT"))
            return false;
    }
    ++next.revision;
    stamp(next);
    if (next.identity != file.identity) {
        error = moved;
        return false;
    }
    file = std::move(next);
    return true;
}

bool save(File &file, int index, const Page &page, QString &error, const QSet<int> *changedInk)
{
    return edit(file, error, [&](Database &db, File &next) {
        if (index < 0 || index >= next.pages.size())
            return db.fail("No such page.");
        if (page.isCanvas() != file.canvas)
            return db.fail("A canvas and a paper note must be saved separately.");
        if (!writeContents(db, next.pages.at(index), page, changedInk))
            return false;
        next.sizes[index] = page.documentSize();
        return true;
    });
}

bool arrange(File &file, QList<qint64> order, const QMap<qint64, Page> &insertions, QString &error)
{
    return edit(file, error, [&](Database &db, File &next) {
        if (file.canvas)
            return db.fail("A canvas cannot contain paper pages.");
        if (order.isEmpty() || order.size() > maxPages)
            return db.fail("Keep at least one page and stay within the page limit.");
        QHash<qint64, int> old;
        for (int i = 0; i < file.pages.size(); ++i)
            old.insert(file.pages.at(i), i);
        const QSet<qint64> requested(order.cbegin(), order.cend());
        if (requested.size() != order.size() || requested.contains(0))
            return db.fail("Invalid page order.");
        for (auto it = insertions.cbegin(); it != insertions.cend(); ++it)
            if (it->isCanvas() || !requested.contains(it.key()) || old.contains(it.key()))
                return db.fail("Invalid page insertion.");

        Query remove(db, "DELETE FROM pages WHERE page=?");
        for (const auto id : file.pages)
            if (!requested.contains(id) && !remove.run(id))
                return false;

        Query position(db, "UPDATE pages SET position=? WHERE page=?");
        Query insert(db, "INSERT INTO pages(page,position) VALUES(NULLIF(?,0),?)");
        next.sizes.clear();
        for (int i = 0; i < order.size(); ++i) {
            const auto id = order.at(i);
            const auto before = old.value(id, -1);
            if (before >= 0) {
                if (i != before && !position.run(i, id))
                    return false;
                next.sizes.append(file.sizes.at(before));
            } else {
                const auto page = insertions.constFind(id);
                if (page == insertions.cend())
                    return db.fail("Missing page for insertion.");
                if (!insert.run(id < 0 ? 0 : id, i))
                    return false;
                order[i] = sqlite3_last_insert_rowid(db.db);
                if (!writeContents(db, order.at(i), *page))
                    return false;
                next.sizes.append(page->documentSize());
            }
        }
        next.pages = std::move(order);
        return true;
    });
}

bool insert(File &file, int index, const Page &page, QString &error, qint64 restoreId)
{
    auto order = file.pages;
    if (index < 0 || index > order.size() || restoreId < 0) {
        error = "Invalid page insertion.";
        return false;
    }
    const auto id = restoreId ? restoreId : -1;
    order.insert(index, id);
    return arrange(file, std::move(order), {{id, page}}, error);
}

bool remove(File &file, int index, QString &error)
{
    auto order = file.pages;
    if (index < 0 || index >= order.size()) {
        error = "No such page.";
        return false;
    }
    order.removeAt(index);
    return arrange(file, std::move(order), {}, error);
}

bool move(File &file, int from, int to, QString &error)
{
    auto order = file.pages;
    if (from < 0 || to < 0 || from >= order.size() || to >= order.size()) {
        error = "Invalid page move.";
        return false;
    }
    order.move(from, to);
    return arrange(file, std::move(order), {}, error);
}
}
