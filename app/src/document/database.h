#pragma once

#include "document/document.h"
#include <sqlite3.h>

namespace Document {
struct Database {
    explicit Database(QString &message) : error(message) { error.clear(); }
    Q_DISABLE_COPY_MOVE(Database)
    ~Database() { sqlite3_close(db); } // Rolls back any uncommitted transaction.

    sqlite3 *db = nullptr;
    QString &error;

    bool fail(const QString &message)
    {
        // A failed read can also fail validation. Keep the original reason.
        if (error.isEmpty())
            error = message;
        return false;
    }

    bool check(int status)
    {
        if (status == SQLITE_OK)
            return true;
        if (status == SQLITE_BUSY || status == SQLITE_LOCKED)
            return fail("The document is locked. Wait a moment and try again.");
        return fail("Cannot access the document. " + QString::fromUtf8(sqlite3_errmsg(db)));
    }

    bool exec(const char *sql) { return check(sqlite3_exec(db, sql, nullptr, nullptr, nullptr)); }
    bool connect(const QString &path, bool write);
    bool begin(const File &file, bool write);
};

class Query {
    Database &database;
    sqlite3_stmt *sql = nullptr;

    bool bind(int i, qint64 n) { return database.check(sqlite3_bind_int64(sql, i, n)); }
    bool bind(int i, const QByteArray &bytes)
    {
        return database.check(sqlite3_bind_blob64(sql, i, bytes.constData(), bytes.size(), SQLITE_TRANSIENT));
    }

public:
    Query(Database &db, const char *text) : database(db)
    {
        db.check(sqlite3_prepare_v2(db.db, text, -1, &sql, nullptr));
    }
    Q_DISABLE_COPY_MOVE(Query)
    ~Query() { sqlite3_finalize(sql); }

    bool start(const auto &...values)
    {
        int i = 0;
        return sql && database.check(sqlite3_reset(sql)) && (bind(++i, values) && ...);
    }

    bool run(const auto &...values)
    {
        if (!start(values...))
            return false;
        const auto rc = sqlite3_step(sql);
        return rc == SQLITE_DONE || database.check(rc);
    }

    bool next()
    {
        const int rc = sqlite3_step(sql);
        if (rc != SQLITE_DONE && rc != SQLITE_ROW)
            database.check(rc);
        return rc == SQLITE_ROW;
    }

    bool row(const auto &...values)
    {
        if (!start(values...))
            return false;
        return next() || database.fail("Missing document data.");
    }

    qint64 number(int i) const
    {
        if (sqlite3_column_type(sql, i) != SQLITE_INTEGER)
            database.fail("Invalid numeric field in the document.");
        return sqlite3_column_int64(sql, i);
    }

    // SQLite owns the blob until the query advances, resets or is finalized.
    QByteArrayView view(int i, qsizetype limit) const
    {
        if (sqlite3_column_type(sql, i) != SQLITE_BLOB || sqlite3_column_bytes(sql, i) > limit) {
            database.fail("Invalid or oversized document data.");
            return {};
        }
        return {static_cast<const char *>(sqlite3_column_blob(sql, i)), sqlite3_column_bytes(sql, i)};
    }

    QByteArray bytes(int i, qsizetype limit) const { return view(i, limit).toByteArray(); }
};

constexpr int maxSettings = 1024 * 1024;
bool writeContents(Database &db, qint64 id, const Page &page, const QSet<int> *changedInk = nullptr);
bool readContents(Database &db, qint64 id, Page &page);
}
