#include "workspace/recovery/backup.h"
#include "document/document.h"
#include "document/names.h"
#include "library/storage/storage.h"

#include <QCryptographicHash>
#include <QDir>
#include <QDirListing>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QScopeGuard>
#include <QTemporaryDir>
#include <algorithm>
#include <utility>

namespace Backup {
static QString hash(const QByteArray &data)
{
    return QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex();
}

static QString checksum(const QString &path)
{
    QFile file(path);
    QCryptographicHash digest(QCryptographicHash::Sha256);
    if (file.open(QIODevice::ReadOnly) && digest.addData(&file) && file.error() == QFile::NoError)
        return digest.result().toHex();
    return {};
}

static QStringList matching(const QString &root, const QRegularExpression &pattern)
{
    QStringList paths;
    if (Library::directory(root)) {
        const auto list = QDir(root).entryInfoList(QDir::Files | QDir::NoSymLinks, QDir::Name | QDir::Reversed);
        for (const auto &item : list)
            if (pattern.match(item.fileName()).hasMatch())
                paths.append(item.filePath());
    }
    return paths;
}

static QDateTime timestamp(const QString &path)
{
    return QDateTime::fromMSecsSinceEpoch(QFileInfo(path).fileName().left(13).toLongLong(), QTimeZone::UTC);
}

QStringList history(const QString &root, const QString &path)
{
    static const QRegularExpression version(R"(^[0-9]{13}-[0-9a-f]{64}\.folio$)");
    auto paths = matching(root, version);
    if (path.isEmpty())
        return paths;
    Document::File file;
    QString error;
    if (!Document::open(file, path, error))
        return {};
    const auto suffix = '-' + hash(file.identity + file.id.toUtf8()) + ".folio";
    paths.removeIf([&](const QString &name) { return !name.endsWith(suffix); });
    return paths;
}

static bool privateFolder(const QString &folder)
{
#ifdef Q_OS_UNIX
    if (QFileInfo(folder).permissions() & (QFile::ReadGroup | QFile::WriteGroup | QFile::ExeGroup |
                                          QFile::ReadOther | QFile::WriteOther | QFile::ExeOther))
        return false;
#endif
    return Library::directory(folder) && QFileInfo(folder).isReadable();
}

QStringList cutPages(const QString &root)
{
    // These single pages are private. Only whole .folio versions enter scheduled backups.
    static const QRegularExpression version(R"(\A[0-9]{13}-.+\.cut\z)");
    const auto folder = root + "/Cuts";
    return Library::directory(root) && privateFolder(folder) ? matching(folder, version) : QStringList{};
}

static QString pruneVersions(const QStringList &versions, qint64 budget, QDateTime now)
{
    QSet<QString> days;
    QStringList expired;
    for (const auto &version : versions) {
        const auto time = timestamp(version);
        const auto key = QFileInfo(version).fileName().mid(14) + time.date().toString(Qt::ISODate);
        const auto size = QFileInfo(version).size();
        // A recent Cut may still be the only copy after autosave and a crash.
        if (size > budget && version.endsWith(".cut") && time >= now.addDays(-7))
            return "Increase the local history space limit to protect recent cuts.";
        if (time < now.addDays(-30) || (time < now.addDays(-7) && days.contains(key)) || size > budget) {
            expired.append(version);
            if (size > budget)
                budget = 0;
        } else {
            days.insert(key);
            budget -= size;
        }
    }
    for (const auto &version : std::as_const(expired))
        if (!QFile::remove(version))
            return "Cannot remove expired version " + version;
    return {};
}

QString prune(const QString &root, qint64 budget, QDateTime now)
{
    auto versions = history(root, {});
    const auto cuts = cutPages(root);
    if (!cuts.isEmpty()) {
        versions.append(cuts);
        std::ranges::sort(versions, std::greater{}, timestamp);
    }
    return pruneVersions(versions, budget, now);
}

QString checkpointCut(const QString &root, const QString &title, const Page &page, qint64 budget, QDateTime now)
{
    const auto folder = root + "/Cuts";
    if (!QDir().mkpath(root) || !Library::directory(root) || !QFileInfo(root).isReadable() ||
        !QDir().mkpath(folder, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner) || !privateFolder(folder))
        return "Cannot create recovery storage at " + folder;
    QLockFile lock(root + "/history.lock");
    if (!lock.tryLock())
        return "Local history is in use. Try again.";
    const auto dest = folder + '/' + QString::number(now.toMSecsSinceEpoch()) + '-' + Files::safeName(title) + ".cut";
    Document::File copy;
    QString error;
    if (!Document::create(copy, dest, page, error))
        return error;
    Page check;
    if (Document::load(copy, 0, check, error)) {
        // A cut must not evict a whole document version to make room for one page.
        for (const auto &version : history(root, {}))
            budget -= QFileInfo(version).size();
        error = pruneVersions(cutPages(root), budget, now);
        if (error.isEmpty() && Document::checkVersion(copy, error))
            return {};
    }
    QFile::remove(dest);
    return error.isEmpty() ? "Cannot verify the recovery page." : error;
}

QString checkpoint(const QString &root, const QString &path, qint64 budget, QDateTime now)
{
    if (!QDir().mkpath(root) || !Library::directory(root))
        return "Cannot create version history at " + root;
    QLockFile lock(root + "/history.lock");
    if (!lock.tryLock())
        return "Local history is in use.";
    const auto versions = history(root, path);
    if (!versions.isEmpty() && timestamp(versions.first()).addSecs(900) > now)
        return {};
    Document::File file, previous;
    QString error;
    if (!Document::open(file, path, error))
        return error;
    if (!versions.isEmpty() && Document::open(previous, versions.first(), error) &&
        previous.id == file.id && previous.revision == file.revision)
        return {};
    const auto dest = root + '/' + QString::number(now.toMSecsSinceEpoch()) + '-' + hash(file.identity + file.id.toUtf8()) + ".folio";
    if (!Document::copy(file, dest, error))
        return error;
    error = prune(root, budget, now);
    if (!error.isEmpty())
        QFile::remove(dest);
    return error;
}

static QString store(const QString &destination)
{
    return destination.isEmpty() ? QString() : destination + "/.folio-backups";
}

QStringList snapshots(const QString &destination)
{
    static const QRegularExpression point(R"(^[0-9]{13}\.json$)");
    return matching(store(destination), point);
}

QStringList contents(const QString &snapshot)
{
    return Library::loadIndex(snapshot).keys();
}

static bool valid(const QString &path, const QString &blob)
{
    static const QRegularExpression digest(R"(^[0-9a-f]{64}$)");
    if (!digest.match(blob).hasMatch() || !path.endsWith(".folio", Qt::CaseInsensitive))
        return false;
    const auto parts = path.split('/');
    return std::ranges::all_of(parts, [](const auto &name) { return Files::nameError(name).isEmpty(); });
}

// Read every retained manifest before removing anything it might reference.
static QString retain(const QString &destination, Policy policy)
{
    QSet<QDate> days, weeks, months;
    QSet<QString> live, obsolete;
    QStringList expired;
    const auto points = snapshots(destination);
    for (const auto &point : points) {
        const auto date = timestamp(point).date();
        const auto week = date.addDays(1 - date.dayOfWeek());
        const auto month = date.addDays(1 - date.day());
        const bool keep = (!days.contains(date) && days.size() < policy.daily) ||
                          (!weeks.contains(week) && weeks.size() < policy.weekly) ||
                          (!months.contains(month) && months.size() < policy.monthly) ||
                          point == points.first();
        days.insert(date);
        weeks.insert(week);
        months.insert(month);
        const auto manifest = Library::loadIndex(point);
        if (manifest.isEmpty())
            return "Cannot verify older backup " + point;
        for (auto it = manifest.begin(); it != manifest.end(); ++it) {
            const auto blob = it.value().toObject()["blob"].toString();
            if (!valid(it.key(), blob))
                return "Invalid backup entry in " + point;
            (keep ? live : obsolete).insert(blob);
        }
        if (!keep)
            expired.append(point);
    }
    for (const auto &path : expired)
        if (!QFile::remove(path))
            return "Cannot remove expired backup " + path;
    for (const auto &blob : obsolete - live)
        if (!QFile::remove(store(destination) + '/' + blob))
            return "Cannot remove unused backup data.";
    return {};
}

QString save(const QString &destination, const Sources &sources, Policy policy, QDateTime now)
{
    const auto root = store(destination);
    if (!Library::directory(destination) || !QDir(destination).mkpath(".folio-backups") ||
        !Library::directory(root))
        return "Backup location unavailable. Reconnect " + destination;
    QLockFile lock(root + "/backup.lock");
    lock.setStaleLockTime(0);
    if (!lock.tryLock())
        return "Cannot lock backup location " + destination;
    QTemporaryDir stage(root + "/pending-XXXXXX");
    if (!stage.isValid())
        return "Cannot write to " + destination;
    const auto points = snapshots(destination);
    const auto previous = points.isEmpty() ? QJsonObject{} : Library::loadIndex(points.first());
    QHash<QString, QString> reused;
    for (auto it = previous.begin(); it != previous.end(); ++it)
        reused[it.value().toObject()["version"].toString()] = it.value().toObject()["blob"].toString();
    QJsonObject manifest;
    QStringList created;
    auto rollback = qScopeGuard([&] {
        for (const auto &path : std::as_const(created))
            QFile::remove(path);
    });
    QSet<QString> seen, reserved;
    QString error;
    auto add = [&](const QString &path, const QString &name) -> bool {
        if (seen.contains(path))
            return true;
        seen.insert(path);
        Document::File file;
        if (!Document::open(file, path, error))
            return false;
        auto key = [&] {
            return hash(file.identity + file.id.toUtf8() + '/' + QByteArray::number(file.revision)
                        + '/' + QByteArray::number(file.modified) + '/' + QByteArray::number(file.size));
        };
        auto version = key();
        auto blob = reused.value(version);
        if (blob.isEmpty()) {
            const auto tmp = stage.filePath("snapshot.folio");
            if (!Document::copy(file, tmp, error)) {
                // Autosave may have committed between opening the index and taking the snapshot.
                Document::File next;
                QString retry;
                if (!Document::open(next, path, retry) || next.identity != file.identity ||
                    next.id != file.id || next.revision == file.revision || !Document::copy(next, tmp, error))
                    return false;
                file = std::move(next);
                version = key();
            }
            blob = checksum(tmp);
            const auto dest = root + '/' + blob;
            const bool exists = QFileInfo::exists(dest);
            if (blob.isEmpty() || !(exists ? QFile::remove(tmp) : QFile::rename(tmp, dest)))
                return Library::fail(error, "Cannot store backup of " + path);
            if (!exists)
                created << dest;
        }
        const auto dest = root + '/' + blob;
        if (!valid(name, blob) || QFileInfo(dest).isSymLink() || checksum(dest) != blob)
            return Library::fail(error, "Cannot verify backup for " + path);
        manifest[name] = QJsonObject{{"version", version}, {"blob", blob}};
        return true;
    };
    auto unique = [&](const QString &name) {
        auto candidate = name;
        for (int n = 1; reserved.contains(candidate.toCaseFolded()); ++n)
            candidate = name + QString(" (%1)").arg(n);
        reserved.insert(candidate.toCaseFolded());
        return candidate;
    };
    const auto versions = history(sources.history, {});
    if (!versions.isEmpty()) {
        const auto folder = unique("Version history");
        for (const auto &path : versions)
            if (!add(path, folder + '/' + QFileInfo(path).fileName()))
                return error;
    }
    for (const auto &pin : sources.pins) {
        if (!Library::directory(pin))
            return "Pinned folder unavailable. Reconnect " + pin;
        const auto prefix = unique(Files::safeName(QFileInfo(pin).fileName()));
        QStringList stack{pin};
        while (!stack.isEmpty()) {
            const auto folder = stack.takeLast();
            if (folder == root || folder == sources.history || (folder != pin && folder == destination))
                continue;
            if (!QFileInfo(folder).isReadable())
                return "Cannot read " + folder;
            for (const auto &entry : QDirListing(folder)) {
                if (entry.isSymLink() || entry.fileInfo().isJunction())
                    continue;
                if (entry.isDir())
                    stack << entry.filePath();
                else if (entry.isFile() && entry.fileName().endsWith(".folio", Qt::CaseInsensitive) &&
                         !add(entry.filePath(), prefix + '/' + QDir(pin).relativeFilePath(entry.filePath())))
                    return error;
            }
        }
    }
    for (const auto &path : sources.files) {
        const QFileInfo info(path);
        if (!info.isFile() || info.isSymLink() || seen.contains(path))
            continue;
        if (!add(path, unique(Files::safeName(info.completeBaseName())) + ".folio"))
            return error;
    }
    if (manifest.isEmpty())
        return "No documents available to back up.";
    if (manifest != previous) {
        const auto data = QJsonDocument(manifest).toJson(QJsonDocument::Compact);
        QFile tmp(stage.filePath("manifest.json"));
        const auto point = root + '/' + QString::number(now.toMSecsSinceEpoch()) + ".json";
        if (!tmp.open(QIODevice::WriteOnly) || tmp.write(data) != data.size() || !tmp.flush())
            return "Cannot write backup index.";
        tmp.close();
        if (Library::loadIndex(tmp.fileName()) != manifest || !tmp.rename(point))
            return "Cannot publish backup index.";
        rollback.dismiss();
        if (Library::loadIndex(point) != manifest)
            return "Cannot verify backup index.";
    }
    return retain(destination, policy);
}

QString restore(const QString &snapshot, const QString &entry, const QString &parent, QString &error)
{
    error = "Cannot read the selected backup.";
    const auto manifest = Library::loadIndex(snapshot);
    if (manifest.isEmpty() || (!entry.isEmpty() && !manifest.contains(entry)) || !Library::directory(parent))
        return {};
    QTemporaryDir stage(parent + "/.restore-XXXXXX");
    if (!stage.isValid())
        return {};
    for (auto it = manifest.begin(); it != manifest.end(); ++it) {
        if (!entry.isEmpty() && it.key() != entry)
            continue;
        const auto blob = it.value().toObject()["blob"].toString();
        if (!valid(it.key(), blob))
            return {};
        const auto source = QFileInfo(snapshot).absolutePath() + '/' + blob;
        const auto dest = stage.filePath(it.key());
        Document::File file;
        if (QFileInfo(source).isSymLink() || !QDir().mkpath(QFileInfo(dest).absolutePath()) ||
            !QFile::copy(source, dest) || checksum(dest) != blob || !Document::open(file, dest, error))
            return {};
    }
    const auto target = Files::uniquePath(parent, entry.isEmpty() ? "Restored" : QFileInfo(entry).fileName());
    if (entry.isEmpty() ? QDir().rename(stage.path(), target) : QFile::rename(stage.filePath(entry), target)) {
        if (entry.isEmpty())
            stage.setAutoRemove(false);
        error.clear();
        return target;
    }
    error = "Cannot restore " + target;
    return {};
}

qint64 bytes(const QString &root)
{
    qint64 total = 0;
    if (Library::directory(root))
        for (const auto &item : QDirListing(root, QDirListing::IteratorFlag::FilesOnly))
            total += item.size();
    return total;
}
}
