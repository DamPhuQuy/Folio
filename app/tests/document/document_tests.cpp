#include "document/document.h"
#include "page/objects/objects.h"
#include "page/objects/paint.h"
#include "page/paper/paper.h"
#include "page/format/png.h"

#include <QBuffer>
#include <QPainter>
#include <QProcess>
#include <QTemporaryDir>
#include <QtTest>
#include <cstdlib>
#include <memory>
#include <sqlite3.h>

namespace {
using namespace Document;

Page fixture(const QString &size = "a8")
{
    Page page = blankPage({{"size", size}, {"template", "dotted10"}});
    auto &ink = page.strokes[8];
    ink.follow({22, 32}, {22, 32}, 0.5, 5, true, 0.2);
    ink.follow({22, 32}, {40, 56}, 0.5, 5, true, 0.75);
    ink.color.setAlphaF(0.24);
    auto &line = page.strokes[18];
    line.appendExact({13, 34}, 1.125);
    line.appendExact({80, 34}, 1.125);
    line.object = {{"kind", "line"}, {"fill", false}};
    return page;
}

QImage rendered(const Page &page)
{
    auto image = page.background.convertToFormat(QImage::Format_RGB32);
    QPainter painter(&image);
    painter.scale(1 / pageScale, 1 / pageScale);
    paintObjects(painter, page.strokes);
    painter.end();
    return image;
}

bool execute(const QString &path, const char *sql)
{
    sqlite3 *db = nullptr;
    const bool ok = sqlite3_open_v2(path.toUtf8(), &db, SQLITE_OPEN_READWRITE, nullptr) == SQLITE_OK &&
                    sqlite3_exec(db, sql, nullptr, nullptr, nullptr) == SQLITE_OK;
    if (!ok)
        qWarning() << sqlite3_errmsg(db);
    sqlite3_close(db);
    return ok;
}

// Install hooks only in the test process. SQLite calls these on the real storage connections.
int objects = 0, assets = 0, upserts = 0;
const char *simulate = nullptr;
QString moveDuringSave;

int observe(sqlite3 *db, char **, const sqlite3_api_routines *)
{
    sqlite3_trace_v2(db, SQLITE_TRACE_STMT, [](unsigned, void *, void *, void *text) {
        if (QByteArrayView(static_cast<const char *>(text)).contains("INSERT INTO objects VALUES"))
            ++upserts;
        return 0;
    }, nullptr);
    if (simulate)
        sqlite3_exec(db, simulate, nullptr, nullptr, nullptr);
    sqlite3_update_hook(db, [](void *, int, const char *, const char *table, sqlite3_int64) {
        objects += QByteArrayView(table) == "objects";
        assets += QByteArrayView(table) == "assets";
        if (!moveDuringSave.isEmpty() && QByteArrayView(table) == "objects")
            QFile::rename(moveDuringSave, moveDuringSave + ".moved");
    }, nullptr);
    if (qEnvironmentVariable("FOLIO_TEST_KILL") == "during") {
        sqlite3_exec(db, "PRAGMA cache_size=4", nullptr, nullptr, nullptr);
        sqlite3_trace_v2(db, SQLITE_TRACE_STMT, [](unsigned, void *, void *, void *text) {
            if (QByteArrayView(static_cast<const char *>(text)).startsWith("UPDATE document SET revision"))
                std::_Exit(47);
            return 0;
        }, nullptr);
    }
    return SQLITE_OK;
}
}

class DocumentTests : public QObject {
    Q_OBJECT
private slots:
    void initTestCase()
    {
        QCOMPARE(sqlite3_auto_extension(reinterpret_cast<void (*)()>(observe)), SQLITE_OK);
    }

    void canvasPreservesSignedCoordinatesAndCannotMixWithPaper()
    {
        QTemporaryDir dir;
        QString error;
        auto board = blankCanvas();
        auto &stroke = board.strokes[8];
        stroke.appendExact({-7400, -2600}, 2.25, 0.7);
        stroke.appendExact({13200, 6400}, 3, 0.4);
        QVERIFY(makeObject(board.strokes[16], {{"x", -6400}, {"y", -3400}, {"size", 50},
                                                 {"color", "#123456"}, {"txt", "Ghi chú"}}));
        File canvas, paper;
        QVERIFY2(create(canvas, dir.filePath("board.folio"), board, error), qPrintable(error));
        QVERIFY2(create(paper, dir.filePath("paper.folio"), fixture(), error), qPrintable(error));
        QVERIFY(canvas.canvas && !paper.canvas);
        QVERIFY(!save(canvas, 0, fixture(), error));
        QVERIFY(!save(paper, 0, board, error));
        QVERIFY(!insert(canvas, 1, fixture(), error));
        QVERIFY(!insert(paper, 1, board, error));
        QVERIFY(!insert(canvas, 1, board, error));
        File reopened;
        Page loaded;
        QVERIFY2(Document::open(reopened, canvas.path, error), qPrintable(error));
        QCOMPARE(reopened.revision, 1);
        QVERIFY2(load(reopened, 0, loaded, error), qPrintable(error));
        QVERIFY(loaded.isCanvas());
        QCOMPARE(loaded.background.size(), QSize(1, 1));
        QCOMPARE(loaded.contentBounds(), board.contentBounds());
        QCOMPARE(loaded.strokes[8].samples.first().point, QPointF(-7400, -2600));
        QCOMPARE(loaded.strokes[16].bounds, board.strokes[16].bounds);
        QVERIFY(execute(canvas.path, "UPDATE pages SET width=400;"));
        QVERIFY(Document::open(reopened, canvas.path, error));
        QVERIFY(!load(reopened, 0, loaded, error));
    }

    void portableV1()
    {
        // Every desktop reads the same bytes prepared on Linux. Only edit the temporary copy.
        const auto source = QFINDTESTDATA("portable-v1.folio");
        QTemporaryDir dir;
        const auto path = dir.filePath("Tài liệu.folio");
        QVERIFY(QFile::copy(source, path));
        File file;
        QString error;
        QVERIFY2(Document::open(file, path, error), qPrintable(error));
        QCOMPARE(file.pages.size(), 2);
        const auto order = file.pages;
        Page page;
        QVERIFY2(load(file, 0, page, error), qPrintable(error));
        QCOMPARE(page.strokes[40].object["txt"].toString(), "Tiếng Việt");
        QCOMPARE(page.strokes[66].picture.pixelColor(0, 0), QColor(Qt::red));
        QCOMPARE(page.strokes[8].samples.at(1).pressure, 0.75);
        const auto metadata = page.metadata;
        QVERIFY(metadata.contains("sINK"));
        page.strokes[8].appendExact({70, 20}, 2.25, 0.5);
        QVERIFY2(save(file, 0, page, error), qPrintable(error));
        QVERIFY(load(file, 1, page, error));
        QVERIFY(page.strokes.isEmpty());
        page.strokes[8].appendExact({70, 20}, 2.25, 0.5);
        QVERIFY2(save(file, 1, page, error), qPrintable(error));
        QVERIFY(Document::open(file, path, error));
        QCOMPARE(file.pages, order);
        QVERIFY(load(file, 1, page, error));
        QCOMPARE(page.strokes[8].samples.first().radius, 2.25);
        QVERIFY(load(file, 0, page, error));
        QCOMPARE(page.strokes[8].samples.last().point, QPointF(70, 20));
        QCOMPARE(page.metadata, metadata);
    }

    void linksAndLocksSurviveNativeSaves()
    {
        QTemporaryDir dir;
        auto page = fixture();
        page.metadata += Png::chunk("sINK", "legacy");
        page.strokes[8].links.group = 3;
        page.strokes[8].links.locked = true;
        auto &rect = page.strokes[24];
        rect.object = {{"kind", "rectangle"}};
        for (const QPointF p : {QPointF(12, 20), QPointF(112, 20), QPointF(112, 75), QPointF(12, 75), QPointF(12, 20)})
            rect.appendExact(p, 1);
        rect.links = {.group = 3, .node = 1, .locked = true};
        auto &arrow = page.strokes[18];
        arrow.object["kind"] = "arrow";
        arrow.links.start = 1;
        auto &label = page.strokes[32];
        QVERIFY(makeObject(label, {{"txt", "Chữ"}, {"x", 100}, {"y", 100}, {"size", 48}, {"color", "black"}}));
        label.links = rect.links;
        auto &dot = page.strokes[40];
        dot.appendExact({110, 90}, 1);
        dot.links.locked = true;
        File file;
        QString error;
        const auto path = dir.filePath("diagram.folio");
        QVERIFY2(create(file, path, page, error), qPrintable(error));
        File reopened;
        Page out;
        QVERIFY(open(reopened, path, error));
        QVERIFY2(load(reopened, 0, out, error), qPrintable(error));
        QCOMPARE(out.metadata, page.metadata);
        QCOMPARE(rendered(out), rendered(page));
        for (const auto &[id, s] : std::as_const(page.strokes).asKeyValueRange())
            QVERIFY(out.strokes[id].links == s.links);
        QVERIFY(out.strokes[40].object.isEmpty());
        for (auto &stroke : out.strokes)
            stroke.links = {};
        QVERIFY(save(reopened, 0, out, error));
        QVERIFY(load(reopened, 0, out, error));
        QCOMPARE(out.metadata, page.metadata);
        for (const auto &stroke : std::as_const(out.strokes))
            QVERIFY(stroke.links == Stroke::Links{});
    }

    void rejectCorruptEditingData()
    {
        QTemporaryDir dir;
        const auto path = dir.filePath("links.folio");
        File file;
        QString error;
        auto page = fixture();
        page.strokes[8].links.locked = true;
        QVERIFY(create(file, path, page, error));
        for (const auto &chunk : {Png::chunk("foEd", "[[]]"), Png::chunk("foEd", "[[8,0,0,0,0,1]]"),
                                  Png::chunk("foEd", "[[8,-1,0,0,0,true]]"),
                                  Png::chunk("foEd", "[[8,0,0,0,0,true],[8,1,0,0,0,false]]"),
                                  Png::chunk("foEd", "[]").repeated(2)}) {
            QVERIFY(execute(path, "UPDATE assets SET data=x'" + chunk.toHex() + "' WHERE id=-1"));
            QVERIFY(open(file, path, error));
            Page loaded;
            QVERIFY(!load(file, 0, loaded, error));
            QVERIFY2(error.contains("editing data") || error.contains("object links"), qPrintable(error));
        }
    }

    void editingBooks()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto output = qEnvironmentVariable("FOLIO_TEST_EDITING_DIR");
        const QDir books(output.isEmpty() ? dir.path() : output);
        if (!output.isEmpty()) {
            QVERIFY(QDir().mkdir(output));
            QVERIFY(QFile::copy(QFINDTESTDATA("portable-v1.folio"), books.filePath("portable-v1.folio")));
        }

        // The white-on-red marker is inside the image, below a separate opaque stroke.
        QImage card(256, 96, QImage::Format_ARGB32);
        card.fill(Qt::transparent);
        QPainter painter(&card);
        auto font = painter.font();
        font.setPixelSize(14);
        painter.setFont(font);
        painter.fillRect(16, 32, 224, 32, Qt::red);
        painter.setPen(Qt::white);
        painter.drawText(card.rect(), Qt::AlignCenter, "M0-HIDDEN");
        painter.end();
        QBuffer png;
        QVERIFY(png.open(QIODevice::WriteOnly));
        QVERIFY(card.save(&png, "PNG"));
        const auto data = QString::fromLatin1("data:image/png;base64," + png.data().toBase64());

        for (const QString &size : {QStringLiteral("a7"), QStringLiteral("a8")}) {
            auto page = fixture(size);
            page.metadata += Png::chunk("sINK", "M0-METADATA");
            page.strokes[8].color.setAlpha(255);
            page.strokes[24].appendExact({56, 50}, 1, 0.6);
            for (int i = 0; i < 2; ++i) {
                auto &mark = page.strokes[32 + i * 8];
                mark.color = QColor(255, 190, 0, 61);
                mark.appendExact({24. + i * 32, 72}, 7);
                mark.appendExact({72. + i * 32, 72}, 7);
            }
            QVERIFY(makeObject(page.strokes[48], {{"txt", "Tiếng Việt"}, {"x", 72}, {"y", 180},
                                                  {"size", 32}, {"color", "#102030"}}));
            QVERIFY(makeObject(page.strokes[56], {{"data", data}, {"x", 72}, {"y", 288}, {"w", 256}, {"h", 96}}));
            const auto exposed = rendered(page);
            auto &cover = page.strokes[64];
            cover.appendExact(QPointF(72, 336) * pageScale, 24 * pageScale);
            cover.appendExact(QPointF(328, 336) * pageScale, 24 * pageScale);
            const auto expected = rendered(page);
            QImage covered(224, 32, QImage::Format_RGB32);
            covered.fill(cover.color);
            QCOMPARE(expected.copy(88, 320, 224, 32), covered);

            QString error;
            File original;
            QVERIFY2(create(original, books.filePath(size + ".folio"), page, error), qPrintable(error));
            auto second = blankPage({{"size", size}, {"template", "blank"}});
            QVERIFY(makeObject(second.strokes[8], {{"txt", "M0-DELETED"}, {"x", 72}, {"y", 64},
                                                   {"size", 24}, {"color", "#102030"}}));
            QVERIFY2(insert(original, 1, second, error), qPrintable(error));
            second.strokes.clear();
            QVERIFY2(save(original, 1, second, error), qPrintable(error));
            if (!output.isEmpty())
                QVERIFY(expected.save(books.filePath(size + ".png")));

            const auto copy = dir.filePath(size + "-edit.folio");
            QVERIFY(QFile::copy(original.path, copy));
            File reopened;
            Page check;
            QVERIFY2(Document::open(reopened, copy, error), qPrintable(error));
            QCOMPARE(reopened.pages, original.pages);
            QVERIFY(load(reopened, 1, check, error));
            QCOMPARE(check.paper, second.paper);
            QVERIFY(check.strokes.isEmpty());
            QVERIFY(load(reopened, 0, check, error));
            QCOMPARE(check.paper, page.paper);
            QCOMPARE(check.metadata, page.metadata);
            QCOMPARE(check.strokes.keys(), page.strokes.keys());
            QCOMPARE(check.strokes[8].samples.first().pressure, 0.2);
            QCOMPARE(check.strokes[8].samples.last().pressure, 0.75);
            QCOMPARE(check.strokes[8].samples.first().radius, page.strokes[8].samples.first().radius);
            QCOMPARE(check.strokes[48].object["txt"].toString(), QStringLiteral("Tiếng Việt"));
            QCOMPARE(check.strokes[56].object["data"].toString(), data);
            QCOMPARE(rendered(check), expected);
            check.strokes.remove(64);
            QVERIFY2(save(reopened, 0, check, error), qPrintable(error));
            QVERIFY(Document::open(reopened, copy, error));
            QVERIFY(load(reopened, 0, check, error));
            QCOMPARE(rendered(check), exposed);
            QCOMPARE(exposed.pixelColor(96, 328), QColor(Qt::red));
            QVERIFY(load(original, 0, check, error));
            QCOMPARE(rendered(check), expected);
        }
    }

    void legacyMetadataIntegrity()
    {
        QTemporaryDir dir;
        QString error;
        File file;
        auto page = fixture();
        const auto chunk = Png::chunk("sINK", "opaque");
        page.metadata = chunk;
        QVERIFY2(create(file, dir.filePath("legacy.folio"), page, error), qPrintable(error));
        page.metadata += chunk;
        QVERIFY(!save(file, 0, page, error));
        QVERIFY2(load(file, 0, page, error), qPrintable(error));
        QCOMPARE(page.metadata, chunk);
        QVERIFY(execute(file.path, "UPDATE pages SET replay_offset=1"));
        QVERIFY(Document::open(file, file.path, error));
        QVERIFY(!load(file, 0, page, error));
    }

    void roundTrip()
    {
        QTemporaryDir dir;
        const auto path = dir.filePath("Một tài liệu.folio");
        QString error;
        File file;
        file.metadata = {{"name", "Tiếng Việt"}};
        auto page = fixture();
        page.metadata += Png::chunk("sINK", "opaque");
        page.metadata += Png::chunk("sXYZ", "extension");
        QVERIFY(makeObject(page.strokes[40], {{"txt", "Tiếng Việt"}, {"x", 32}, {"y", 120},
                                             {"size", 28}, {"bold", true}, {"color", "#102030"}}));
        QImage image(20, 30, QImage::Format_RGB32);
        image.fill(Qt::red);
        QBuffer encoded;
        QVERIFY(encoded.open(QIODevice::WriteOnly));
        QVERIFY(image.save(&encoded, "PNG"));
        const auto data = QString::fromLatin1("data:image/png;base64," + encoded.data().toBase64());
        QVERIFY(makeObject(page.strokes[66], {{"data", data}, {"x", 140}, {"y", 55}, {"w", 12}, {"h", 30}}));
        QVERIFY2(create(file, path, page, error), qPrintable(error));
        QVERIFY(!create(file, path, page, error));
        QCOMPARE(QDir(dir.path()).entryList(QDir::Files | QDir::Hidden).size(), 1);
        const auto standalone = dir.filePath("copy.folio");
        QVERIFY(QFile::copy(path, standalone));
        File moved;
        QVERIFY2(Document::open(moved, standalone, error), qPrintable(error));
        QCOMPARE(moved.metadata, file.metadata);
        QCOMPARE(moved.pages, file.pages);
        QVERIFY(moved.identity != file.identity);
        Page check;
        QVERIFY2(load(moved, 0, check, error), qPrintable(error));
        QCOMPARE(check.strokes.keys(), page.strokes.keys());
        QCOMPARE(check.metadata, page.metadata);
        QCOMPARE(check.strokes[8].color, page.strokes[8].color);
        QCOMPARE(check.strokes[8].samples[1].point, page.strokes[8].samples[1].point);
        QCOMPARE(check.strokes[8].samples[1].radius, page.strokes[8].samples[1].radius);
        QCOMPARE(check.strokes[8].samples[1].pressure, 0.75);
        QCOMPARE(check.strokes[18].samples[0].pressure, -1.);
        QCOMPARE(check.strokes[66].object["data"].toString(), data);
        QCOMPARE(rendered(check), rendered(page));
        auto next = check;
        next.strokes[8].appendExact({50, 70}, 2, 0.8);
        assets = objects = 0;
        QVERIFY2(save(moved, 0, next, error), qPrintable(error));
        QCOMPARE(objects, 1);
        QCOMPARE(assets, 0);
        QVERIFY2(load(file, 0, check, error), qPrintable(error));
        QCOMPARE(check.strokes[8].samples.size(), 2);
        next.strokes.remove(66);
        QVERIFY2(save(moved, 0, next, error), qPrintable(error));
        QVERIFY2(load(moved, 0, check, error), qPrintable(error));
        QVERIFY(!check.strokes.contains(66));
        QCOMPARE(check.metadata, page.metadata);
    }

    void packedImagesKeepTheirAssetKeys()
    {
        QTemporaryDir dir;
        File file;
        Page page, check;
        QString error;
        QVERIFY(Document::open(file, QFINDTESTDATA("portable-v1.folio"), error));
        QVERIFY(load(file, 0, page, error));
        page.packedCount = page.strokes.size();
        page.spaceStrokeIds(page.packedCount);
        QVERIFY(create(file, dir.filePath("images.folio"), page, error));
        QVERIFY(load(file, 0, check, error));
        QCOMPARE(check.strokes.firstKey(), 1);
        QCOMPARE(check.strokes.lastKey(), page.packedCount);
        QCOMPARE(rendered(check), rendered(page));
        const auto revision = file.revision;
        page.strokes.remove(Page::idStride);
        page.strokes[999].appendExact({30, 40}, 1);
        QVERIFY(!save(file, 0, page, error));
        QCOMPARE(file.revision, revision);
        QVERIFY(load(file, 0, check, error));
        QCOMPARE(check.strokes.firstKey(), 1);
    }

    void trackedInkSavesKeepUnchangedRowsAndValidateTheDelta()
    {
        QTemporaryDir dir;
        QString error;
        File file;
        auto page = blankPage({{"size", "a8"}});
        for (int i = 1; i <= 128; ++i)
            page.strokes[i * 8].appendExact({double(i), 15}, 1);
        QVERIFY(create(file, dir.filePath("ink.folio"), page, error));
        page.strokes.remove(16);
        page.strokes[8].color = Qt::red;
        page.strokes[1032].appendExact({20, 45}, 2);
        const QSet<int> changed{8, 1032};
        upserts = 0;
        QVERIFY2(save(file, 0, page, error, &changed), qPrintable(error));
        QCOMPARE(upserts, 2);
        Page loaded;
        QVERIFY(load(file, 0, loaded, error));
        QCOMPARE(loaded.strokes.keys(), page.strokes.keys());
        const auto actual = rendered(loaded);
        QVERIFY(actual != loaded.background.convertToFormat(QImage::Format_RGB32));
        QCOMPARE(actual, rendered(page));
        const auto revision = file.revision;
        auto incomplete = page;
        incomplete.strokes[24].samples.clear();
        QVERIFY(!save(file, 0, incomplete, error, &changed));
        page.strokes[1032].samples.first().radius = -1;
        QVERIFY(!save(file, 0, page, error, &changed));
        page.strokes[1032].samples.first().radius = 2;
        page.strokes[1040].appendExact({20, 50}, 1);
        QVERIFY(!save(file, 0, page, error, &changed));
        QCOMPARE(file.revision, revision);
        QVERIFY(load(file, 0, loaded, error));
        QVERIFY(!loaded.strokes.contains(1040));
        QCOMPARE(loaded.strokes[1032].samples.first().radius, 2.);
    }

    void orderAndRollback()
    {
        QTemporaryDir dir;
        QString error;
        File file;
        const auto first = fixture();
        QImage image(32, 20, QImage::Format_RGB32);
        image.fill(Qt::blue);
        const auto second = blankPage({{"size", "a8"}, {"orientation", "landscape"}, {"template", "custom"}}, image);
        QVERIFY2(create(file, dir.filePath("book.folio"), first, error), qPrintable(error));
        QVERIFY(!Document::remove(file, 0, error));
        QVERIFY2(insert(file, 1, second, error), qPrintable(error));
        const auto ids = file.pages;
        QCOMPARE(file.sizes.at(1), second.documentSize());
        QVERIFY2(Document::move(file, 1, 0, error), qPrintable(error));
        QCOMPARE(file.pages.at(0), ids.at(1));
        QCOMPARE(file.sizes.at(0), second.documentSize());
        QJsonObject paper;
        QVERIFY2(Document::paper(file, 0, paper, error), qPrintable(error));
        QCOMPARE(paper, second.paper);
        Page check;
        QVERIFY2(load(file, 0, check, error), qPrintable(error));
        QCOMPARE(check.background, second.background);
        QVERIFY2(Document::remove(file, 0, error), qPrintable(error));
        QVERIFY2(insert(file, 1, second, error, ids.at(1)), qPrintable(error));
        QCOMPARE(file.pages, ids);
        auto broken = first;
        broken.strokes[18].samples[1].radius = qQNaN();
        const auto rev = file.revision;
        QVERIFY(!arrange(file, {ids.first(), -1, -2}, {{-1, second}, {-2, broken}}, error));
        QCOMPARE(file.pages, ids);
        QCOMPARE(file.revision, rev);
        QVERIFY2(load(file, 1, check, error), qPrintable(error));
        QCOMPARE(check.background, second.background);
        QVERIFY2(arrange(file, {-1, ids.first()}, {{-1, first}}, error), qPrintable(error));
        QVERIFY(!ids.contains(file.pages.first()));
        QVERIFY(!arrange(file, {ids.first(), ids.first()}, {}, error));
    }

    void staleWriterAndSnapshot()
    {
        QTemporaryDir dir;
        QString error;
        File file;
        const auto page = fixture();
        QVERIFY2(create(file, dir.filePath("original.folio"), page, error), qPrintable(error));
        auto stale = file;
        const auto dest = dir.filePath("backup.folio");
        sqlite3 *writer = nullptr;
        QCOMPARE(sqlite3_open_v2(file.path.toUtf8(), &writer, SQLITE_OPEN_READWRITE, nullptr), SQLITE_OK);
        std::unique_ptr<sqlite3, decltype(&sqlite3_close)> guard(writer, &sqlite3_close);
        QCOMPARE(sqlite3_exec(writer, "BEGIN EXCLUSIVE", nullptr, nullptr, nullptr), SQLITE_OK);
        QVERIFY(!Document::open(stale, file.path, error));
        QVERIFY2(error.contains("locked"), qPrintable(error));
        QCOMPARE(sqlite3_exec(writer, "ROLLBACK; BEGIN IMMEDIATE; DELETE FROM pages", nullptr, nullptr, nullptr), SQLITE_OK);
        QVERIFY2(Document::copy(file, dest, error), qPrintable(error));
        guard.reset();
        QVERIFY(!Document::copy(file, dest, error));
        QVERIFY2(insert(file, 1, page, error), qPrintable(error));
        QVERIFY(!save(stale, 0, page, error));
        QVERIFY(!Document::copy(stale, dir.filePath("stale.folio"), error));
        QVERIFY(QFile::remove(file.path));
        QVERIFY(!save(file, 0, page, error));
        QVERIFY(!QFileInfo::exists(file.path));
        QVERIFY(QFile::rename(dest, stale.path));
        QVERIFY(!save(stale, 0, page, error));
        File opened;
        QVERIFY2(Document::open(opened, stale.path, error), qPrintable(error));
        QCOMPARE(opened.pages.size(), 1);
        QCOMPARE(opened.revision, stale.revision);
    }

    void storageFailures()
    {
        QTemporaryDir dir;
        QString error;
        File file;
        const auto page = fixture();
        QVERIFY2(create(file, dir.filePath("book.folio"), page, error), qPrintable(error));
        auto changed = page;
        Png::appendChunk(changed.metadata, "sXYZ", QByteArray(1000000, 'X'));
        for (const char *pragma : {"PRAGMA max_page_count=1", "PRAGMA query_only=ON"}) {
            {
                QScopedValueRollback guard(simulate, pragma);
                QVERIFY(!save(file, 0, changed, error));
                QVERIFY(!error.isEmpty());
            }
            QCOMPARE(file.revision, 1);
            Page check;
            QVERIFY2(load(file, 0, check, error), qPrintable(error));
            QCOMPARE(check.metadata, page.metadata);
        }
        QVERIFY2(save(file, 0, changed, error), qPrintable(error));
    }

#ifdef Q_OS_UNIX
    void movedWhileSaving()
    {
        QTemporaryDir dir;
        QString error;
        File file;
        auto page = fixture();
        const auto path = dir.filePath("active.folio");
        QVERIFY2(create(file, path, page, error), qPrintable(error));
        QScopedValueRollback guard(moveDuringSave, path);
        page.strokes[8].appendExact({100, 100}, 2);
        QVERIFY(!save(file, 0, page, error));
        QVERIFY(!error.isEmpty());
        QVERIFY(!QFileInfo::exists(path));
        QVERIFY2(Document::open(file, path + ".moved", error), qPrintable(error));
        QCOMPARE(file.revision, 1);
        QVERIFY2(load(file, 0, page, error), qPrintable(error));
        QCOMPARE(page.strokes[8].samples.size(), 2);
    }
#endif

    void damagedPageAndVersion()
    {
        QTemporaryDir dir;
        QString error;
        File file;
        const auto page = fixture();
        const auto path = dir.filePath("damaged.folio");
        QVERIFY2(create(file, path, page, error), qPrintable(error));
        QVERIFY2(insert(file, 1, page, error), qPrintable(error));
        QVERIFY(execute(path, "UPDATE objects SET samples=x'0102' WHERE page=1; PRAGMA user_version=2;"));
        QVERIFY(!Document::open(file, path, error));
        QVERIFY(!save(file, 1, page, error));
        QVERIFY2(salvage(file, path, error), qPrintable(error));
        QVERIFY(!save(file, 1, page, error));
        Page check;
        QVERIFY(!load(file, 0, check, error));
        QVERIFY2(load(file, 1, check, error), qPrintable(error));
        QCOMPARE(rendered(check), rendered(page));
        QVERIFY(execute(path, "PRAGMA user_version=1; UPDATE pages SET width=2147483648 WHERE page=1; "
                              "DELETE FROM objects WHERE page=2;"));
        QVERIFY2(Document::open(file, path, error), qPrintable(error));
        QVERIFY(!load(file, 0, check, error));
        QVERIFY(!load(file, 1, check, error));
        QVERIFY(execute(path, "PRAGMA application_id=0;"));
        QVERIFY(!Document::open(file, path, error));
        QCOMPARE(error, "This file is not a Folio document.");
        QVERIFY(!salvage(file, path, error));
    }

    void thousandPages()
    {
        QTemporaryDir dir;
        QString error;
        File file;
        const auto page = fixture(), blank = blankPage({{"size", "a8"}});
        QVERIFY2(create(file, dir.filePath("large.folio"), page, error), qPrintable(error));
        QList<qint64> order = file.pages;
        QMap<qint64, Page> insertions;
        for (int i = 1; i < 1000; ++i) {
            order.append(-i);
            insertions.insert(-i, i == 500 || i == 999 ? page : blank);
        }
        QVERIFY2(arrange(file, order, insertions, error), qPrintable(error));
        QElapsedTimer timer;
        timer.start();
        File reopened;
        Page check;
        QVERIFY2(Document::open(reopened, file.path, error), qPrintable(error));
        QVERIFY2(load(reopened, 500, check, error), qPrintable(error));
        const auto openMs = timer.restart();
        QCOMPARE(check.strokes.size(), 2);
        QCOMPARE(reopened.pages, file.pages);
        QVERIFY2(Document::copy(reopened, dir.filePath("snapshot.folio"), error), qPrintable(error));
        qInfo() << "1000 pages, open middle" << openMs << "ms, snapshot" << timer.elapsed() << "ms,"
                << file.size << "bytes";
        QVERIFY(execute(file.path, "DELETE FROM pages WHERE position IN (51,999)"));
        QVERIFY(!Document::open(reopened, file.path, error));
        QVERIFY2(salvage(reopened, file.path, error), qPrintable(error));
        QCOMPARE(reopened.pages.size(), 1000);
        QVERIFY(!load(reopened, 51, check, error));
        QVERIFY(!load(reopened, 999, check, error));
        QCOMPARE(reopened.pages.at(52), file.pages.at(52));
        QVERIFY2(load(reopened, 500, check, error), qPrintable(error));
        QCOMPARE(check.strokes.size(), 2);
    }

    void pasteStorageLimits()
    {
        Page dense;
        Stroke stroke;
        for (int n = 0; n < 200; ++n)
            stroke.appendExact({20. + n, 30}, 0.5, 0.9);
        QMap<int, Stroke> group;
        for (int i = 1; i <= 10'000; ++i) {
            dense.strokes.insert(i * Page::idStride, stroke);
            group.insert((10'000 + i) * Page::idStride, stroke);
        }
        QVERIFY(canStoreObjects({}, group));
        QVERIFY(!canStoreObjects(dense, group));
        QVERIFY(!canStoreObjects({}, {{1'000'000'001, stroke}}));
        stroke.samples.resize(1);
        dense.strokes.clear();
        for (int id = 1; id <= 100'000; ++id)
            dense.strokes.insert(dense.strokes.cend(), id, stroke);
        QVERIFY(!canStoreObjects(dense, {{100'001, stroke}}));
        QVERIFY(canStoreObjects(dense, {{1, stroke}}));
        dense.strokes.remove(1);
        QVERIFY(canStoreObjects(dense, {{100'001, stroke}}));
    }

    void interrupted()
    {
        QString error;
        File file;
        const auto page = fixture();
        const auto point = qEnvironmentVariable("FOLIO_TEST_KILL");
        if (!point.isEmpty()) {
            QVERIFY(Document::open(file, qEnvironmentVariable("FOLIO_TEST_FILE"), error));
            if (point == "before")
                std::_Exit(47);
            auto changed = page;
            changed.strokes[18].appendExact({108, 40}, 1.125);
            Png::appendChunk(changed.metadata, "sXYZ", QByteArray(1000000, 'R'));
            QVERIFY2(save(file, 1, changed, error), qPrintable(error));
            if (point == "after")
                std::_Exit(47);
            QFAIL("Did not reach the interruption point.");
        }
        for (QString phase : {"before", "during", "after"}) {
            QTemporaryDir dir;
            QVERIFY2(create(file, dir.filePath("interrupt.folio"), page, error), qPrintable(error));
            QVERIFY2(insert(file, 1, page, error), qPrintable(error));
            QProcess child;
            auto env = QProcessEnvironment::systemEnvironment();
            env.insert("FOLIO_TEST_FILE", file.path);
            env.insert("FOLIO_TEST_KILL", phase);
            child.setProcessEnvironment(env);
            child.setProcessChannelMode(QProcess::MergedChannels);
            child.start(QCoreApplication::applicationFilePath(), {"interrupted"});
            QVERIFY(child.waitForFinished());
            QVERIFY2(child.exitCode() == 47, child.readAll().constData());
            if (phase == "during")
                QVERIFY(QFileInfo::exists(file.path + "-journal"));
            File recovered;
            QVERIFY2(Document::open(recovered, file.path, error), qPrintable(error));
            Page check;
            QVERIFY2(load(recovered, 0, check, error), qPrintable(error));
            QCOMPARE(rendered(check), rendered(page));
            QVERIFY2(load(recovered, 1, check, error), qPrintable(error));
            QCOMPARE(check.strokes[18].samples.size(), phase == "after" ? 3 : 2);
            QCOMPARE(check.metadata.size(), page.metadata.size() + (phase == "after" ? 1000012 : 0));
            QCOMPARE(recovered.revision, file.revision + (phase == "after"));
        }
    }
};

QTEST_MAIN(DocumentTests)
#include "document_tests.moc"
