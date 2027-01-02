#include "document/database.h"
#include "page/objects/objects_p.h"
#include "page/objects/objects.h"
#include "page/paper/paper.h"
#include "page/format/png.h"
#include "page/format/vectors.h"

#include <QJsonDocument>
#include <QPainter>
#include <QtEndian>
#include <bit>
#include <cmath>

namespace Document {
using namespace PageLimits;

// Positive keys belong to image objects. Folio v1 stores the opaque sINK chunk separately.
enum Asset { Metadata = -1, Raster = -2, LegacyChunk = -3 };
static constexpr int maxObjects = 100'000, maxId = 1'000'000'000;
static constexpr int sampleBytes = 4 * sizeof(double);

static bool validSize(qint64 w, qint64 h, qint64 reduction)
{
    return w > 0 && w <= 16384 && h > 0 && h <= 16384 &&
           quint64(w * h) <= maxPixels && (reduction == 1 || reduction == 2);
}

static bool validSurface(const Page &page, QSize size)
{
    return !page.isCanvas() || (size == QSize(1, 1) && page.reduction == 1 && !page.flattened &&
        page.raster.isEmpty() && page.paper["template"] == "blank" && page.paper["borderLines"] == false);
}

static bool valid(const Sample &sample)
{
    return std::abs(sample.point.x()) <= 1e6 && std::abs(sample.point.y()) <= 1e6 &&
           sample.radius > 0 && sample.radius <= maxWidth &&
           (sample.pressure == -1 || (sample.pressure >= 0 && sample.pressure <= 1));
}

static qint64 colorCode(QRgba64 c)
{
    return std::bit_cast<qint64>((quint64(c.red()) << 48) | (quint64(c.green()) << 32) |
                                 (quint64(c.blue()) << 16) | c.alpha());
}

static bool validShape(const Stroke &s)
{
    return s.object.isEmpty() || (!s.object["kind"].toString().isEmpty() && s.samples.size() >= 2 &&
                                  (!s.object.contains("fill") || s.object["fill"].isBool()));
}

static bool splitMetadata(const QByteArray &bytes, QMap<int, QByteArray> &assets, int &offset)
{
    auto metadata = bytes;
    for (auto rest = QByteArrayView(bytes); !rest.isEmpty();) {
        const auto chunk = Png::nextChunk(rest);
        if (chunk.isEmpty())
            return false;
        if (chunk.sliced(4, 4) == "sINK") {
            if (offset >= 0)
                return false;
            offset = bytes.size() - rest.size() - chunk.size();
            // The page owns these bytes until all assets are written.
            assets.insert(LegacyChunk, QByteArray::fromRawData(chunk.data(), chunk.size()));
            metadata = bytes.left(offset);
            metadata.append(rest);
        }
    }
    if (!metadata.isEmpty())
        assets.insert(Metadata, std::move(metadata));
    return true;
}

static bool prune(Database &db, qint64 page, const auto &wanted, const char *select, const char *remove)
{
    Query rows(db, select);
    if (!rows.start(page))
        return false;
    QList<int> obsolete;
    qsizetype retained = 0;
    while (rows.next()) {
        const auto id = rows.number(0);
        if (id < LegacyChunk || id > maxId || obsolete.size() > maxObjects)
            return db.fail("Invalid object reference.");
        if (!wanted.contains(int(id)))
            obsolete.append(id);
        else
            ++retained;
    }
    if (retained != wanted.size())
        return db.fail("Missing objects while saving the page.");
    Query erase(db, remove);
    for (int id : std::as_const(obsolete))
        if (!erase.run(page, id))
            return false;
    return db.error.isEmpty();
}

static QJsonObject descriptionFor(const Stroke &s)
{
    auto description = s.object;
    if (s.isText() && description.contains("frame") && !validTextFrame(description))
        description.remove("frame");
    if (s.isText() || s.isImage()) {
        description["x"] = s.bounds.x() / pageScale;
        description["y"] = s.bounds.y() / pageScale;
        if (s.isImage()) {
            description["w"] = s.bounds.width() / pageScale;
            description["h"] = s.bounds.height() / pageScale;
            description.remove("data");
        }
    }
    return description;
}

bool canStoreObjects(const Page &page, const QMap<int, Stroke> &changes)
{
    if (changes.isEmpty() || changes.firstKey() <= 0 || changes.lastKey() > maxId || changes.size() > maxObjects)
        return false;
    const bool appending = page.strokes.isEmpty() || changes.firstKey() > page.strokes.lastKey();
    int count = 0;
    qsizetype available = maxVectors;
    for (const auto *group : {&page.strokes, &changes}) {
        for (const auto &[id, s] : group->asKeyValueRange()) {
            if (!appending && group == &page.strokes && changes.contains(id))
                continue;
            const auto bytes = s.object.isEmpty() ? 2 : QJsonDocument(descriptionFor(s)).toJson(QJsonDocument::Compact).size();
            available -= bytes + s.samples.size() * sampleBytes;
            if (++count > maxObjects || available < 0 || bytes > maxSettings)
                return false;
        }
    }
    return true;
}

bool writeContents(Database &db, qint64 id, const Page &page, const QSet<int> *changedInk)
{
    const auto paper = QJsonDocument(page.paper).toJson(QJsonDocument::Compact);
    if (!validSize(page.background.width(), page.background.height(), page.reduction) ||
        !validSurface(page, page.background.size()) ||
        page.strokes.size() > maxObjects || page.packedCount < 0 || page.packedCount > page.strokes.size() ||
        paper.size() > maxSettings ||
        page.metadata.size() + page.raster.size() > maxPage ||
        ((page.flattened || page.paper["template"] == "custom") && page.raster.isEmpty()))
        return db.fail("Invalid or oversized page.");

    QMap<int, QByteArray> assets;
    int offset = -1;
    if (!splitMetadata(page.metadata, assets, offset))
        return db.fail("Damaged page metadata.");
    if (!page.raster.isEmpty())
        assets.insert(Raster, page.raster);

    Query stroke(db, R"(
        INSERT INTO objects VALUES(?,?,?,?,?,?,?)
        ON CONFLICT(page,id) DO UPDATE SET
            layer=excluded.layer,color=excluded.color,pencil=excluded.pencil,
            description=excluded.description,samples=excluded.samples
        WHERE (layer,color,pencil,description,samples) !=
              (excluded.layer,excluded.color,excluded.pencil,excluded.description,excluded.samples)
    )");
    ObjectBudget budget;
    qsizetype available = maxVectors;
    QSet<int> storedIds;
    QJsonArray links;
    storedIds.reserve(page.strokes.size());
    for (auto it = page.strokes.cbegin(); it != page.strokes.cend(); ++it) {
        const auto &s = *it;
        if (it.key() <= 0 || it.key() > maxId || !s.color.isValid() ||
            (!s.object.isEmpty() && !budget.take(s)))
            return db.fail("Invalid page object or too many images.");
        // Translate just the IDs of older imports, without copying the strokes on every save.
        int key = it.key();
        if (storedIds.size() < page.packedCount) {
            key = int(storedIds.size()) + 1;
            if (it.key() != key * Page::idStride)
                return db.fail("Inconsistent imported stroke order.");
        }
        storedIds.insert(key);
        appendLinks(links, key, s.links);
        // Plain ink was validated when loaded. Count its samples and empty JSON without rebuilding it.
        if (changedInk && s.object.isEmpty() && !s.samples.isEmpty() && !changedInk->contains(it.key())) {
            available -= 2 + s.samples.size() * sampleBytes;
            if (available < 0)
                return db.fail("Too much ink on one page.");
            continue;
        }
        const auto description = descriptionFor(s);
        if (s.isText() || s.isImage()) {
            if (s.isText() == s.isImage() || s.picture.isNull() || !s.samples.isEmpty() ||
                !canvasArea.contains(s.bounds.topLeft()))
                return db.fail("Invalid image or text.");
            if (s.isImage())
                assets.insert(key, s.object["data"].toString().toLatin1());
        } else if (s.samples.isEmpty() || !validShape(s)) {
            return db.fail("Invalid stroke or shape.");
        }

        const auto json = QJsonDocument(description).toJson(QJsonDocument::Compact);
        available -= json.size() + s.samples.size() * sampleBytes;
        if (available < 0 || json.size() > maxSettings)
            return db.fail("Too much ink on one page.");
        QByteArray data(s.samples.size() * sampleBytes, Qt::Uninitialized);
        auto *out = data.data();
        for (const auto &sample : s.samples) {
            if (!valid(sample))
                return db.fail("Invalid ink sample.");
            for (double n : {sample.point.x(), sample.point.y(), sample.radius, sample.pressure}) {
                qToLittleEndian(std::bit_cast<quint64>(n), out);
                out += sizeof(double);
            }
        }
        if (!stroke.run(id, key, s.layer(), colorCode(s.color.rgba64()), s.pencil, json, data))
            return false;
    }

    // Older Folio readers require an empty description for freehand ink, including a single dot.
    if (!links.isEmpty()) {
        const auto bytes = QJsonDocument(links).toJson(QJsonDocument::Compact);
        if (page.metadata.size() + page.raster.size() + bytes.size() + 12 > maxPage)
            return db.fail("Too much editing data on one page.");
        Png::appendChunk(assets[Metadata], "foEd", bytes);
    }
    Query asset(db, "INSERT INTO assets VALUES(?,?,?) ON CONFLICT(page,id) DO UPDATE "
                    "SET data=excluded.data WHERE data!=excluded.data");
    for (auto it = assets.cbegin(); it != assets.cend(); ++it) {
        if (it->isEmpty())
            return db.fail("Missing image data.");
        if (!asset.run(id, it.key(), *it))
            return false;
    }

    return prune(db, id, storedIds, "SELECT id FROM objects WHERE page=?", "DELETE FROM objects WHERE page=? AND id=?") &&
           prune(db, id, assets, "SELECT id FROM assets WHERE page=?", "DELETE FROM assets WHERE page=? AND id=?") &&
           Query(db, "UPDATE pages SET paper=?,width=?,height=?,reduction=?,flattened=?,"
                     "object_count=?,asset_count=?,replay_offset=? WHERE page=?")
               .run(paper, page.background.width(), page.background.height(), page.reduction, page.flattened,
                    page.strokes.size(), assets.size(), offset, id) &&
           (sqlite3_changes(db.db) == 1 || db.fail("Cannot find the page to update."));
}

static bool readAssets(Database &db, qint64 id, int count, qint64 offset, QMap<int, QByteArray> &assets,
                       QJsonArray &links)
{
    // Read metadata before the legacy chunk so we can insert it straight from SQLite.
    Query q(db, "SELECT id,data FROM assets WHERE page=? ORDER BY id DESC");
    if (!q.start(id))
        return false;
    qsizetype remaining = maxPage, images = ObjectBudget{}.chars, legacySize = 0;
    while (q.next()) {
        const auto key = q.number(0);
        if (key < LegacyChunk || key == 0 || key > maxId || count == 0 || assets.contains(key))
            return db.fail("Invalid image reference.");
        --count;
        const auto data = q.view(1, key > 0 ? images : remaining);
        if (data.isEmpty())
            return db.fail("Missing or oversized image or page metadata.");
        (key > 0 ? images : remaining) -= data.size();
        if (key == LegacyChunk) {
            auto &metadata = assets[Metadata];
            if (legacySize || offset < 0 || offset > metadata.size())
                return db.fail("Invalid metadata reference.");
            metadata.insert(offset, data);
            legacySize = data.size();
        } else {
            assets.insert(key, data.toByteArray());
        }
    }
    if (!db.error.isEmpty())
        return false;
    if (count)
        return db.fail("Missing page assets.");
    auto &metadata = assets[Metadata];
    QByteArrayView editing;
    for (auto rest = QByteArrayView(metadata); !rest.isEmpty();) {
        const auto pos = metadata.size() - rest.size();
        const auto chunk = Png::nextChunk(rest);
        if (chunk.isEmpty())
            return db.fail("Corrupt page metadata.");
        if (chunk.sliced(4, 4) == "sINK") {
            if (pos != offset || chunk.size() != legacySize)
                return db.fail("Invalid metadata reference.");
            offset = -1;
        } else if (chunk.sliced(4, 4) == "foEd") {
            if (!editing.isEmpty() || chunk.size() > 64 * maxObjects)
                return db.fail("Duplicate or oversized editing data.");
            editing = chunk;
        }
    }
    if (!editing.isEmpty()) {
        const auto data = QJsonDocument::fromJson(editing.sliced(8, editing.size() - 12).toByteArray());
        if (!data.isArray() || data.array().size() > maxObjects)
            return db.fail("Damaged object links.");
        links = data.array();
        metadata.remove(editing.data() - metadata.constData(), editing.size());
    }
    return offset == -1 || db.fail("Missing page metadata.");
}

static bool readInk(Stroke &s, QByteArrayView data, ObjectBudget &budget)
{
    if (data.isEmpty() || data.size() % sampleBytes || s.isImage() || s.isText())
        return false;
    const auto number = [](const char *p) { return std::bit_cast<double>(qFromLittleEndian<quint64>(p)); };
    s.samples.reserve(data.size() / sampleBytes);
    for (auto *p = data.data(); p < data.end(); p += sampleBytes) {
        Sample sample{{number(p), number(p + 8)}, number(p + 16), number(p + 24)};
        if (!valid(sample) || (!s.samples.isEmpty() && s.samples.constLast().point == sample.point))
            return false;
        s.appendExact(sample.point, sample.radius, sample.pressure);
    }
    return validShape(s) && budget.take(s);
}

static bool readObjects(Database &db, qint64 id, int count, QMap<int, QByteArray> &assets, Page &page)
{
    Query q(db, "SELECT id,layer,color,pencil,description,samples FROM objects WHERE page=? ORDER BY id");
    if (!q.start(id))
        return false;
    ObjectBudget budget;
    qsizetype available = maxVectors;
    while (q.next()) {
        const auto key = q.number(0), layer = q.number(1), pencil = q.number(3);
        const auto rgba = quint64(q.number(2));
        if (key <= 0 || key > maxId || layer < 0 || layer > 2 || (pencil != 0 && pencil != 1) ||
            page.strokes.size() >= count || page.strokes.contains(key))
            return db.fail("Invalid object ID, layer or style.");
        auto json = q.bytes(4, std::min<qsizetype>(maxSettings, available));
        available -= json.size();
        const auto samples = q.view(5, available);
        available -= samples.size();
        const auto desc = QJsonDocument::fromJson(json);
        if (!db.error.isEmpty() || !desc.isObject())
            return db.fail("Invalid or oversized object data.");
        Stroke s;
        s.object = desc.object();
        s.color = QColor::fromRgba64(rgba >> 48, rgba >> 32, rgba >> 16, rgba);
        s.pencil = pencil;
        if (layer == 1) {
            if (!readInk(s, samples, budget))
                return db.fail("Damaged ink samples or geometry.");
        } else {
            if (layer == 0)
                s.object["data"] = QString::fromLatin1(assets.take(key));
            if (!samples.isEmpty() || s.layer() != layer || !readObject(s, s.object, budget))
                return db.fail("Damaged image or text object.");
        }
        page.strokes.insert(key, std::move(s));
    }
    return db.error.isEmpty() && ((page.strokes.size() == count && assets.isEmpty()) || db.fail("Broken object references."));
}

bool readContents(Database &db, qint64 id, Page &page)
{
    Query q(db, "SELECT paper,width,height,reduction,flattened,object_count,asset_count,replay_offset "
                "FROM pages WHERE page=?");
    if (!q.row(id))
        return false;
    const auto paper = QJsonDocument::fromJson(q.bytes(0, maxSettings));
    const auto w = q.number(1), h = q.number(2), scale = q.number(3), flat = q.number(4);
    const auto objects = q.number(5), count = q.number(6), offset = q.number(7);
    if (!db.error.isEmpty() || !paper.isObject() || !validSize(w, h, scale) || (flat != 0 && flat != 1) ||
        objects < 0 || objects > maxObjects || count < 0 || count > ObjectBudget{}.images + 3)
        return db.fail("Invalid page dimensions, settings or object count.");
    page.paper = paper.object();
    page.reduction = scale;
    page.flattened = flat;
    QMap<int, QByteArray> assets;
    QJsonArray links;
    if (!readAssets(db, id, count, offset, assets, links))
        return false;
    page.metadata = assets.take(Metadata);
    page.raster = assets.take(Raster);

    const QSize size(w, h);
    if (!validSurface(page, size))
        return db.fail("Invalid canvas background.");
    if (!page.raster.isEmpty()) {
        const auto raster = Png::decode(page.raster);
        if (raster.isNull())
            return db.fail("Corrupt page background.");
        if (raster.size() == size && (flat || !raster.hasAlphaChannel())) {
            page.background = raster;
        } else if (!flat) {
            page.background = paperImage(page.paper, size * scale).convertToFormat(QImage::Format_RGB32);
            if (!page.background.isNull())
                QPainter(&page.background).drawImage(0, 0, raster);
        }
    } else if (!flat) {
        page.background = paperImage(page.paper, size * scale);
    }
    if (page.background.size() != size)
        return db.fail("Missing or invalid paper background.");
    if (!readObjects(db, id, objects, assets, page))
        return false;
    return readLinks(page, links) || db.fail("Damaged object links.");
}
}
