#include "library/library.h"
#include "library/storage/index.h"
#include "library/storage/storage.h"

#include <QDateTime>
#include <QDir>
#include <QJsonArray>
#include <QTemporaryDir>

namespace Library {
namespace {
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

}
