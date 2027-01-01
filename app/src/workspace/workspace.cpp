#include "workspace/workspace.h"
#include "document/document.h"
#include "document/names.h"
#include "library/storage/storage.h"
#include "page/paper/paper.h"

#include <QDirListing>
#include <QTemporaryDir>
#include <QtConcurrentRun>
#include <utility>

namespace {
bool document(const QString &path)
{
    return path.endsWith(".folio", Qt::CaseInsensitive);
}

struct Tree {
    QVariantList rows;
    QStringList watch;
    QHash<QString, QByteArray> files;
};

Tree list(const QStringList &pins, const QStringList &recent, const QStringList &drafts,
          const QStringList &favorites, const QStringList &expanded, const QString &query, std::stop_token stop)
{
    Tree tree;
    QSet<QString> found;
    auto group = [&](const QString &name) {
        if (query.isEmpty())
            tree.rows.append(QVariantMap{{"heading", name}});
    };
    auto item = [&](const QString &path, int depth, bool folder = false) {
        if (stop.stop_requested())
            return;
        const QFileInfo info(path);
        const auto id = folder ? QByteArray{} : Document::identity(path);
        if (!id.isEmpty())
            tree.files.insert(path, id);
        if (!query.isEmpty() && (folder || !path.contains(query, Qt::CaseInsensitive) || found.contains(path)))
            return;
        found.insert(path);
        const bool draft = drafts.contains(path);
        const auto title = draft ? info.completeBaseName().section(' ', 0, -4) + " · " +
                                   info.lastModified().toString("yyyy-MM-dd hh:mm:ss") :
                           folder ? info.fileName() : info.completeBaseName();
        tree.rows.append(QVariantMap{{"path", path}, {"parentFolder", info.absolutePath()}, {"title", title.isEmpty() ? path : title},
            {"directory", folder}, {"depth", query.isEmpty() ? depth : 0}, {"draft", draft},
            {"favorite", favorites.contains(path)}, {"pin", pins.contains(path)},
            {"expanded", expanded.contains(path)}, {"missing", !info.exists()}});
    };
    group("Recent");
    for (const auto &path : recent)
        if (!drafts.contains(path))
            item(path, 0);
    group("Drafts");
    for (const auto &path : drafts)
        item(path, 0);
    group("Favorites");
    for (const auto &path : favorites)
        item(path, 0);
    group("Folders");
    QList<QPair<QString, int>> stack;
    for (auto it = pins.crbegin(); it != pins.crend(); ++it)
        stack.append({*it, 0});
    while (!stack.isEmpty()) {
        if (stop.stop_requested())
            return {};
        const auto [path, depth] = stack.takeLast();
        if (!QFileInfo(path).isDir() && depth != 0) {
            if (document(path))
                item(path, depth);
            continue;
        }
        item(path, depth, true);
        if (!Library::directory(path) || (query.isEmpty() && !expanded.contains(path)))
            continue;
        tree.watch << path;
        const auto children = QDir(path).entryInfoList(
            QDir::AllEntries | QDir::NoDotAndDotDot | QDir::NoSymLinks, QDir::Name | QDir::IgnoreCase | QDir::DirsFirst);
        for (auto it = children.crbegin(); it != children.crend(); ++it) {
            if (stop.stop_requested())
                return {};
            if (!it->isJunction() && (it->isDir() || document(it->fileName())))
                stack.append({it->filePath(), depth + 1});
        }
    }
    tree.watch.removeDuplicates();
    return tree;
}

bool childOf(const QString &path, const QString &folder)
{
    return path == folder || path.startsWith(folder + '/');
}

QString filename(const QString &name, bool directory)
{
    return directory || document(name) ? name : name + ".folio";
}
}

void Workspace::watchCurrent()
{
    const auto old = currentWatcher.files() + currentWatcher.directories();
    if (!old.isEmpty())
        currentWatcher.removePaths(old);
    currentIdentity = Document::identity(current);
    if (!currentIdentity.isEmpty())
        currentWatcher.addPaths({current, QFileInfo(current).absolutePath()});
}

void Workspace::checkCurrent()
{
    if (currentIdentity.isEmpty() || currentIdentity == Document::identity(current))
        return;
    const auto expected = std::exchange(currentIdentity, {});
    QtConcurrent::run([expected, path = current, roots = pins] {
        if (QFileInfo::exists(path))
            return QString();
        using Flag = QDirListing::IteratorFlag;
        auto find = [&](const QString &root, QDirListing::IteratorFlags flags) {
            for (const auto &entry : QDirListing(root, flags | Flag::FilesOnly))
                if (document(entry.fileName()) && Document::identity(entry.filePath()) == expected)
                    return entry.filePath();
            return QString();
        };
        auto found = find(QFileInfo(path).absolutePath(), {});
        for (const auto &root : roots) {
            if (!found.isEmpty())
                break;
            if (Library::directory(root))
                found = find(root, Flag::Recursive);
        }
        return found;
    }).then(this, [this, path = current](const QString &found) {
        if (path != current)
            return;
        if (found.isEmpty())
            emit unavailable(path);
        else
            relocate(path, found);
    });
}

void Workspace::refresh()
{
    if (!browsing)
        return;
    if (scanning) {
        scanStop.request_stop();
        rescan = true;
        return;
    }
    scanning = true;
    scanStop = {};
    auto scan = QtConcurrent::run(list, pins, recent, drafts, favorites, expanded, query, scanStop.get_token());
    scan.then(this, [this](Tree tree) {
        if (!scanStop.stop_requested()) {
            rows = std::move(tree.rows);
            const auto old = watcher.directories();
            if (!old.isEmpty())
                watcher.removePaths(old);
            if (!tree.watch.isEmpty())
                watcher.addPaths(tree.watch);
            const auto previous = std::exchange(identities, std::move(tree.files));
            for (auto it = previous.begin(); it != previous.end(); ++it) {
                if (it.key() != current && !identities.contains(it.key()) && !QFileInfo::exists(it.key())) {
                    const auto movedTo = identities.key(it.value());
                    if (!movedTo.isEmpty())
                        relocate(it.key(), movedTo);
                }
            }
            emit entriesChanged();
        }
        scanning = false;
        if (std::exchange(rescan, false))
            refresh();
    });
}

void Workspace::browse(const QString &search)
{
    if (!browsing) {
        settings.sync();
        readLists();
    }
    browsing = true;
    query = search.trimmed();
    refresh();
}

void Workspace::stopBrowsing()
{
    browsing = rescan = false;
    scanStop.request_stop();
    const auto folders = watcher.directories();
    if (!folders.isEmpty())
        watcher.removePaths(folders);
    query.clear();
    if (!rows.isEmpty()) {
        rows.clear();
        emit entriesChanged();
    }
}

void Workspace::expand(const QString &path)
{
    if (!expanded.removeAll(path))
        expanded << path;
    refresh();
}

void Workspace::recordOpen(const QString &path)
{
    if (path.isEmpty() || drafts.contains(path))
        return;
    remember([&] {
        recent.removeAll(path);
        recent.prepend(path);
        if (recent.size() > 20)
            recent.removeLast();
    });
}

void Workspace::pin(const QUrl &url)
{
    const auto path = QFileInfo(url.toLocalFile()).canonicalFilePath();
    if (!Library::directory(path))
        return emit failed("Choose an available folder.");
    remember([&] {
        if (!pins.contains(path))
            pins << path;
        if (!expanded.contains(path))
            expanded << path;
    });
}

void Workspace::unpin(const QString &path)
{
    remember([&] {
        pins.removeAll(path);
        expanded.removeAll(path);
    });
}

void Workspace::favorite(const QString &path)
{
    remember([&] {
        if (!favorites.removeAll(path))
            favorites.prepend(path);
    });
}

QUrl Workspace::location(const QString &path) const
{
    const QFileInfo info(path);
    return QUrl::fromLocalFile(info.isDir() ? path : info.absolutePath());
}

QString Workspace::nameError(const QString &folder, const QString &name, bool directory) const
{
    if (!Library::directory(folder))
        return "This folder is unavailable.";
    const auto file = filename(name, directory);
    const auto error = Files::nameError(name);
    if (!error.isEmpty())
        return error;
    if (Files::exists(folder, file))
        return "A name with the same spelling or different capitalization already exists.";
    return Files::nameError(file);
}

QString Workspace::create(const QString &folder, const QString &name, bool directory, bool paper)
{
    auto error = nameError(folder, name, directory);
    const auto path = QDir(folder).filePath(filename(name, directory));
    Document::File file;
    if (!error.isEmpty() || !(directory ? QDir().mkdir(path) :
            Document::create(file, path, paper ? blankPage(defaultPaper) : blankCanvas(), error))) {
        emit failed(error.isEmpty() ? "Cannot create " + path : error);
        return {};
    }
    if (!expanded.contains(folder))
        expanded << folder;
    refresh();
    return path;
}

void Workspace::relocate(const QString &from, const QString &to)
{
    remember([&] {
        for (auto *items : {&recent, &favorites, &pins, &expanded}) {
            if (to.isEmpty()) {
                items->removeIf([&](const QString &path) { return childOf(path, from); });
            } else {
                for (auto &path : *items)
                    if (childOf(path, from))
                        path = to + path.mid(from.size());
                items->removeDuplicates();
            }
        }
    });
    for (const auto &path : pending.keys()) {
        if (childOf(path, from)) {
            const auto time = pending.take(path);
            if (!to.isEmpty())
                pending.insert(to + path.mid(from.size()), time);
        }
    }
    if (to.isEmpty())
        emit trashed(from);
    else
        emit moved(from, to);
}

static bool copyFile(const QString &from, const QString &to, QString &error)
{
    if (!document(from))
        return QFile::copy(from, to);
    Document::File file;
    return Document::open(file, from, error) && Document::copy(file, to, error);
}

static bool copyFolder(const QString &from, const QString &to, QString &error)
{
    QTemporaryDir stage(QFileInfo(to).absolutePath() + "/.folio-copy-XXXXXX");
    if (!stage.isValid())
        return false;
    using Flag = QDirListing::IteratorFlag;
    for (const auto &entry : QDirListing(from, Flag::Recursive | Flag::IncludeHidden)) {
        const auto path = stage.filePath(QDir(from).relativeFilePath(entry.filePath()));
        if (entry.isSymLink() || entry.fileInfo().isJunction() ||
            !(entry.isDir() ? QDir().mkdir(path) : entry.isFile() && copyFile(entry.filePath(), path, error)))
            return false;
    }
    if (!QDir().rename(stage.path(), to))
        return false;
    stage.setAutoRemove(false);
    return true;
}

void Workspace::move(const QString &from, const QString &to, bool copy)
{
    const QFileInfo source(from), dest(to);
    if (source.isRoot() || source.isSymLink() || source.isJunction() || !source.exists() || !Library::directory(dest.absolutePath()) ||
        childOf(dest.canonicalPath(), source.canonicalFilePath()) || Files::exists(dest.absolutePath(), dest.fileName()) ||
        (identities.contains(from) && Document::identity(from) != identities[from]))
        return emit failed("The source changed, the destination is unavailable or a name already exists.");
    if (copy) {
        QString reason;
        if (!(source.isDir() ? copyFolder(from, to, reason) : copyFile(from, to, reason)))
            return emit failed(reason.isEmpty() ? "Cannot copy " + from : reason);
        refresh();
        emit copied(to, source.isDir());
    } else if (QDir().rename(from, to)) {
        relocate(from, to);
    } else {
        emit failed("Cannot move " + from + ". Check permissions or copy to the other drive first.");
    }
}

void Workspace::transfer(const QString &path, const QUrl &folder, bool copy)
{
    const auto base = QFileInfo(folder.toLocalFile()).canonicalFilePath();
    if (!Library::directory(base))
        return emit failed("Choose an available folder.");
    const auto name = QFileInfo(path).fileName();
    move(path, copy ? Files::uniquePath(base, name) : QDir(base).filePath(name), copy);
}

void Workspace::duplicate(const QString &path)
{
    transfer(path, QUrl::fromLocalFile(QFileInfo(path).absolutePath()), true);
}

void Workspace::rename(const QString &path, const QString &name)
{
    const QFileInfo info(path);
    const auto error = nameError(info.absolutePath(), name, info.isDir());
    if (!error.isEmpty())
        return emit failed(error);
    move(path, info.dir().filePath(filename(name, info.isDir())), false);
}

QString Workspace::confirmTrash(const QString &path) const
{
    int count = 0, other = 0;
    const auto info = QFileInfo(path);
    if (info.isRoot() || !info.isReadable() || !info.exists() || info.isSymLink() || info.isJunction() ||
        (identities.contains(path) && Document::identity(path) != identities[path]))
        return {};
    auto message = QString("Move “%1” to the system trash?").arg(info.fileName());
    if (info.isDir()) {
        using Flag = QDirListing::IteratorFlag;
        for (const auto &entry : QDirListing(path, Flag::Recursive | Flag::IncludeHidden | Flag::IncludeBrokenSymlinks)) {
            ++count;
            if (!entry.isReadable() || entry.fileInfo().isJunction())
                return {};
            if (entry.isSymLink() || (!entry.isDir() && !document(entry.fileName())))
                ++other;
        }
        message += QString("\nThis folder contains %1 items.").arg(count);
        if (other)
            message += QString("\nWarning: %1 items are outside Folio.").arg(other);
    }
    return message;
}

void Workspace::trash(const QString &path, const QString &confirmation)
{
    if (confirmation.isEmpty() || confirmation != confirmTrash(path))
        return emit failed("The selection changed or cannot be inspected. Check the folder and try again.");
    if (!QFile::supportsMoveToTrash() || !QFile::moveToTrash(path))
        return emit failed("The system trash is unavailable. Nothing was permanently deleted.");
    relocate(path, {});
}
