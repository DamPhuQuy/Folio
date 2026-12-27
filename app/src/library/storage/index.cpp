#include "library/storage/index.h"
#include "library/storage/storage.h"

#include <QHash>
#include <QJsonArray>
#include <QSet>
#include <limits>

namespace Library {
bool checkIndex(Book &book, QString &error, const QString &source, QStringList *damaged)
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
                if (!copyLegacyPage(source, name, book, target, error)) {
                    if (!damaged)
                        return false;
                    damaged->append(error);
                    error.clear();
                }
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
}
