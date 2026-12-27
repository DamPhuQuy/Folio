#include "library/storage/storage.h"
#include "page/limits.h"

#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>

namespace Library {
using PageLimits::maxPage;
constexpr qint64 maxIndex = 32 * 1024 * 1024;

bool fail(QString &error, const QString &message)
{
    error = message;
    return false;
}

static bool linked(const QFileInfo &info)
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

static bool writeFile(const QString &path, const QByteArray &data, QString &error)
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

static bool png(const QByteArray &bytes)
{
    return bytes.size() <= maxPage && bytes.startsWith("\x89PNG\r\n\x1a\n");
}

static bool loadPng(const QFileInfo &info, QByteArray &bytes, QString &error)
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

QString pageFile(int id, int zeroBasedPage)
{
    return QString("%1-%2.png").arg(id).arg(zeroBasedPage + 1);
}

QString pageDirectory(const Book &book)
{
    return book.root + "/Scribble";
}

std::unique_ptr<QLockFile> lockLibrary(const Book &book)
{
    auto lock = std::make_unique<QLockFile>(book.root + "/.native.lock");
    lock->setStaleLockTime(0);
    if (!lock->tryLock())
        return {};
    return lock;
}

bool copyLegacyPage(const QString &source, const QString &name, const Book &book, const QString &target, QString &error)
{
    QByteArray bytes;
    return loadPng(QFileInfo(source + "/Scribble/" + name), bytes, error)
        && writeFile(pageDirectory(book) + '/' + target, bytes, error);
}

QString freePageFile(const Book &book, const QJsonObject &item)
{
    // A blank page reserves a name before saving, and removed pages can still have a PNG.
    QSet<QString> used;
    for (const QJsonValue page : item["note"]["pages"].toArray())
        used.insert(page["file"].toString());
    const int id = item["id"].toInt();
    for (int i = 0; i < 9999; ++i) {
        const auto file = pageFile(id, i);
        if (used.contains(file))
            continue;
        const QFileInfo path(pageDirectory(book) + '/' + file);
        if (!path.exists() && !linked(path))
            return file;
    }
    return {};
}

bool readPng(const Book &book, const QString &file, QByteArray &bytes, QString &error)
{
    if (book.index["nativeVersion"] != 1 || !nativeRoot(book.root) || !validFile(file))
        return fail(error, "Invalid library or page path.");
    const QFileInfo info(pageDirectory(book) + '/' + file);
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
    const QFileInfo info(pageDirectory(book) + '/' + file);
    if (linked(info) || (newOnly && info.exists()))
        return fail(error, "Cannot replace " + file);
    return writeFile(info.filePath(), bytes, error);
}

bool removePng(const Book &book, const QString &file)
{
    return validFile(file) && directory(pageDirectory(book)) && QFile::remove(pageDirectory(book) + '/' + file);
}
}
