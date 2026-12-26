#include "library.h"

#include <QDateTime>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QTemporaryDir>
#include <limits>

namespace Library {
QString pageFile(int id, int zeroBasedPage)
{
    return QString("%1-%2.png").arg(id).arg(zeroBasedPage + 1);
}

namespace {
constexpr qint64 maxPage = 200 * 1024 * 1024;
constexpr qint64 maxIndex = 32 * 1024 * 1024;

bool fail(QString &error, const QString &message)
{
    error = message;
    return false;
}

bool linked(const QFileInfo &info)
{
    return info.isSymLink() || info.isJunction();
}

bool directory(const QString &path)
{
    const QFileInfo info(path);
    return !path.isEmpty() && !linked(info) && info.isDir();
}

bool nativeRoot(const QString &root)
{
    const QFileInfo index(root + "/native.json");
    return directory(root) && directory(root + "/Scribble") && !linked(index) && index.isFile()
        && !QFileInfo::exists(root + "/index.json");
}

bool writeFile(const QString &path, const QByteArray &data, QString &error)
{
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit())
        return fail(error, QString("Cannot save %1 (%2)").arg(path, file.errorString()));
    return true;
}

bool writeIndex(const Book &book, QString &error)
{
    const auto data = QJsonDocument(book.index).toJson(QJsonDocument::Compact);
    if (data.size() > maxIndex)
        return fail(error, "Library index exceeds 32 MiB.");
    return writeFile(book.root + "/native.json", data, error);
}

QJsonObject loadIndex(const QString &path)
{
    const QFileInfo info(path);
    QFile file(path);
    if (linked(info) || !info.isFile() || info.size() > maxIndex || !file.open(QIODevice::ReadOnly))
        return {};
    if (file.size() != info.size())
        return {};
    return QJsonDocument::fromJson(file.read(info.size())).object();
}

bool png(const QByteArray &bytes)
{
    return bytes.size() <= maxPage && bytes.startsWith("\x89PNG\r\n\x1a\n");
}

bool loadPng(const QFileInfo &info, QByteArray &bytes, QString &error)
{
    QFile file(info.filePath());
    if (linked(info) || !info.isFile() || info.size() > maxPage || !file.open(QIODevice::ReadOnly))
        return fail(error, "Cannot read page " + info.filePath());
    auto data = file.read(info.size());
    if (data.size() != info.size() || file.size() != info.size() || !png(data))
        return fail(error, "Invalid PNG page " + info.fileName());
    bytes = std::move(data);
    return true;
}

bool validFile(const QString &name)
{
    static const QRegularExpression pattern(R"(\A[1-9][0-9]{0,9}-[1-9][0-9]{0,3}\.png\z)");
    return pattern.match(name).hasMatch();
}

bool checkIndex(Book &book, QString &error, const QString &source = {})
{
    auto items = book.index["items"].toArray();
    const int next = book.index["nextId"].toInt();
    if (book.index["version"].toInt() != 1 || book.index["nativeVersion"].toInt() != 1 ||
        items.isEmpty() || next < 2 || next == std::numeric_limits<int>::max())
        return fail(error, "Unsupported library index.");

    QHash<int, int> parents;
    QSet<int> folders;
    QSet<QString> seen;
    for (int i = 0; i < items.size(); ++i) {
        auto item = items.at(i).toObject();
        const int id = item["id"].toInt();
        const int parent = item["parent"].toInt(-1);
        if (id < 1 || id >= next || parents.contains(id) || item["name"].toString().trimmed().isEmpty())
            return fail(error, "Invalid name or duplicate library ID.");
        parents.insert(id, parent);
        if (item["type"] == "folder") {
            folders.insert(id);
            continue;
        }
        auto note = item["note"].toObject();
        auto pages = note["pages"].toArray();
        if (item["type"] != "note" || pages.isEmpty() || pages.size() > 9999)
            return fail(error, "Invalid note or page count.");
        const auto prefix = QString::number(id) + '-';
        for (int n = 0; n < pages.size(); ++n) {
            if (!pages.at(n).isObject())
                return fail(error, "Invalid page entry.");
            auto page = pages.at(n).toObject();
            if (source.isEmpty()) {
                const auto file = page["file"].toString();
                if (!file.startsWith(prefix) || !validFile(file) || seen.contains(file))
                    return fail(error, "Invalid or duplicate native page name.");
                seen.insert(file);
                continue;
            }
            const auto target = pageFile(id, n);
            const auto old = page.value("file");
            if (old.isUndefined() || old.isNull()) {
                page["blank"] = true;
            } else {
                const auto name = old.toString();
                const auto key = name.toCaseFolded();
                if (!name.endsWith(".png", Qt::CaseInsensitive) || name.contains('/') || name.contains('\\')
                    || name.contains(':') || name.contains(QChar::Null) || seen.contains(key))
                    return fail(error, "Unsafe or duplicate page name in index.");
                seen.insert(key);
                QByteArray bytes;
                if (!loadPng(QFileInfo(source + "/Scribble/" + name), bytes, error) ||
                    !writeFile(book.root + "/Scribble/" + target, bytes, error))
                    return false;
                page.remove("blank");
            }
            page["file"] = target;
            pages[n] = page;
        }
        if (!source.isEmpty()) {
            note["pages"] = pages;
            item["note"] = note;
            items[i] = item;
        }
    }

    if (!folders.contains(1) || parents.value(1) != 0)
        return fail(error, "Missing root folder.");
    QSet<int> connected{1};
    for (int id : parents.keys()) {
        QSet<int> chain;
        while (!connected.contains(id)) {
            chain.insert(id);
            id = parents.value(id);
            if (!folders.contains(id) || chain.contains(id))
                return fail(error, "Missing folder or cycle in library.");
        }
        connected.unite(chain);
    }
    if (!source.isEmpty())
        book.index["items"] = items;
    return true;
}

bool publish(const QString &parent, const QString &source, QJsonObject index, Book &out, QString &error)
{
    if (!directory(parent))
        return fail(error, "Choose an existing destination folder.");
    QDir base(QFileInfo(parent).canonicalFilePath());
    if (!source.isEmpty()) {
        const auto path = QDir(source).relativeFilePath(base.path());
        if (path != ".." && !path.startsWith("../") && !QDir::isAbsolutePath(path))
            return fail(error, "Choose a destination outside the source library.");
    }
    QTemporaryDir staging(base.filePath(".writecanvas-XXXXXX"));
    if (!staging.isValid() || !QDir(staging.path()).mkdir("Scribble"))
        return fail(error, "Cannot create a library in this folder.");
    index["nativeVersion"] = 1;
    Book book{staging.path(), index};
    if (!checkIndex(book, error, source) || !writeIndex(book, error))
        return false;

    QString target = base.filePath("Folio");
    for (int n = 2; QFileInfo::exists(target); ++n)
        target = base.filePath(QString("Folio %1").arg(n));
    if (!base.rename(staging.path(), target))
        return fail(error, "Cannot finish creating " + target);
    staging.setAutoRemove(false);
    out = {target, book.index};
    return true;
}
}

bool create(const QString &parent, Book &out, QString &error)
{
    QJsonObject folder{{"id", 1}, {"name", "My Notes"}, {"type", "folder"}, {"parent", 0},
                       {"created", QDateTime::currentMSecsSinceEpoch()}};
    return publish(parent, {}, {{"version", 1}, {"nextId", 2}, {"items", QJsonArray{folder}}}, out, error);
}

bool importCopy(const QString &source, const QString &parent, Book &out, QString &error)
{
    if (!directory(source) || !directory(source + "/Scribble"))
        return fail(error, "Choose an older library containing index.json and Scribble.");
    auto index = loadIndex(source + "/index.json");
    if (index.isEmpty())
        index = loadIndex(source + "/index.json.bak");
    if (index.isEmpty() || index.contains("nativeVersion"))
        return fail(error, "Cannot read an older library index from index.json or index.json.bak.");
    return publish(parent, QFileInfo(source).canonicalFilePath(), index, out, error);
}

bool open(const QString &root, Book &out, QString &error)
{
    if (!nativeRoot(root))
        return fail(error, "Choose a folder containing native.json. For index.json, use Import older library.");
    Book book{QFileInfo(root).canonicalFilePath(), loadIndex(root + "/native.json")};
    if (!checkIndex(book, error))
        return false;
    out = std::move(book);
    return true;
}

bool saveIndex(const Book &book, QString &error)
{
    if (!nativeRoot(book.root))
        return fail(error, "The native library is no longer available.");
    Book checked = book;
    return checkIndex(checked, error) && writeIndex(book, error);
}

bool readPng(const Book &book, const QString &file, QByteArray &bytes, QString &error)
{
    if (book.index["nativeVersion"] != 1 || !nativeRoot(book.root) || !validFile(file))
        return fail(error, "Invalid library or page path.");
    const QFileInfo info(book.root + "/Scribble/" + file);
    if (!info.exists() && !linked(info)) {
        for (auto item : book.index["items"].toArray()) {
            const auto pages = item.toObject()["note"].toObject()["pages"].toArray();
            for (auto p : pages) {
                const auto page = p.toObject();
                if (page["file"] == file && page["blank"].toBool()) {
                    bytes.clear();
                    return true;
                }
            }
        }
    }
    return loadPng(info, bytes, error);
}

bool savePng(const Book &book, const QString &file, const QByteArray &bytes, QString &error, bool newOnly)
{
    if (book.index["nativeVersion"] != 1 || !nativeRoot(book.root) || !validFile(file) || !png(bytes))
        return fail(error, "Invalid library or PNG page.");
    const QFileInfo info(book.root + "/Scribble/" + file);
    if (linked(info) || (newOnly && info.exists()))
        return fail(error, "Cannot replace " + file);
    return writeFile(info.filePath(), bytes, error);
}
}
