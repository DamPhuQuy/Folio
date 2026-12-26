#include "page/page.h"
#include "page/objects.h"
#include "page/paper.h"
#include "page/codec.h"

#include <QBuffer>
#include <QPainter>
#include <QtEndian>
#include <QtTest>
#include <zlib.h>

namespace {
QByteArray chunk(QByteArray tag, const QByteArray &data)
{
    tag += data;
    const auto size = qToBigEndian<quint32>(data.size());
    const auto crc = qToBigEndian<quint32>(crc32(0, reinterpret_cast<const Bytef *>(tag.constData()), tag.size()));
    return QByteArray(reinterpret_cast<const char *>(&size), 4) + tag + QByteArray(reinterpret_cast<const char *>(&crc), 4);
}

QByteArray fixture(const QByteArray &metadata = {}, QColor bg = Qt::white)
{
    QImage image(400, 300, QImage::Format_ARGB32);
    image.fill(bg);
    QBuffer buffer;
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "PNG");
    auto png = buffer.data();
    png.insert(png.size() - 12, metadata);
    return png;
}
}

class PageTests : public QObject {
    Q_OBJECT
private slots:
    void segmentEraserInterpolatesSparseInk()
    {
        Stroke ink;
        ink.pencil = true;
        ink.color = QColor(10, 20, 30, 128);
        ink.appendExact({0, 50}, 1);
        ink.appendExact({100, 50}, 5);
        const QPointF from(50, 0), to(50, 100);
        const auto pieces = ink.cut(from, to, 7);
        QVERIFY(pieces);
        QCOMPARE(pieces->size(), 2);
        const auto &left = pieces->first(), &right = pieces->last();
        QCOMPARE(left.samples.first().point, QPointF(0, 50));
        QCOMPARE(right.samples.last().point, QPointF(100, 50));
        QCOMPARE(left.bounds.right() + left.samples.last().radius, 43.);
        QCOMPARE(right.bounds.left() - right.samples.first().radius, 57.);
        for (const auto &part : *pieces) {
            QCOMPARE(part.samples.size(), 2);
            QCOMPARE(part.color, ink.color);
            QVERIFY(part.pencil);
            QCOMPARE(part.maxRadius, part.samples.last().radius);
            for (const auto &s : part.samples)
                QCOMPARE(s.radius, 1 + s.point.x() * 0.04);
            QVERIFY(!part.cut(from, to, 7));
        }
    }

    void segmentEraserHandlesDotsAndRepeatedCrossings()
    {
        Stroke ink;
        ink.appendExact({10, 10}, 2);
        QVERIFY(!ink.cut({15, 10}, {15, 10}, 3));
        const auto tap = ink.cut({10, 10}, {10, 10}, 3);
        QVERIFY(tap && tap->isEmpty());
        ink.appendExact({110, 10}, 2);
        const auto graze = ink.cut({60, 13}, {60, 25}, 3);
        QVERIFY(graze && graze->size() == 2);
        QCOMPARE(graze->first().bounds.right(), 56.);
        QCOMPARE(graze->last().bounds.left(), 64.);
        ink.appendExact({110, 30}, 2);
        ink.appendExact({10, 30}, 2);
        const auto stroke = ink.cut({60, 50}, {60, 0}, 3);
        QVERIFY(stroke && stroke->size() == 3);
        QCOMPARE(stroke->at(1).samples.size(), 4);
        QCOMPARE(stroke->at(1).bounds, QRectF(65, 10, 45, 20));
        const auto full = ink.cut({60, 20}, {60, 20}, 60);
        QVERIFY(full && full->isEmpty());
    }

    void replayChangesOnlyItsOwnChunks()
    {
        const auto extra = chunk("sXYZ", "opaque");
        const auto original = fixture(extra + chunk("sVec", "legacy"));
        auto png = original;
        auto metadata = extra;
        QVERIFY(replaceReplay(png, metadata, "first"));
        QVERIFY(replaceReplay(png, metadata, "second"));
        QCOMPARE(metadata, extra + chunk("sINK", "second"));
        QVERIFY(replaceReplay(png, metadata, {}));
        QCOMPARE(png, original);
        QCOMPARE(metadata, extra);
        png[20] ^= 1;
        QVERIFY(!replaceReplay(png, metadata, "third"));
        QCOMPARE(metadata, extra);
    }

    void defaultPaper()
    {
        const auto sheet = blankPage();
        QCOMPARE(sheet.background.size(), QSize(2500, 3235));
        QCOMPARE(sheet.background.pixelColor(20, 55), QColor("#b3dcfe"));
        QCOMPARE(sheet.background.pixelColor(119, 120), QColor("#c4728d"));
        const auto dark = blankPage({{"size", "a8"}, {"orientation", "landscape"}, {"template", "math10"},
                                     {"borderLines", false}, {"bg", "#ff101820"}});
        QCOMPARE(dark.background.size(), QSize(857, 602));
        QVERIFY(dark.background.pixelColor(27, 10).red() > dark.background.pixelColor(119, 10).red());
    }

    void largePreviewNeedsValidVectorsAndPixels()
    {
        const auto logical = paperSize({{"size", "a1"}});
        QByteArray header(13, 0);
        qToBigEndian<quint32>(logical.width(), header.data());
        qToBigEndian<quint32>(logical.height(), header.data() + 4);
        header[8] = 8;
        header[9] = 2;
        z_stream stream{};
        QCOMPARE(deflateInit(&stream, 1), Z_OK);
        QByteArray compressed(2 * 1024 * 1024, Qt::Uninitialized);
        stream.next_out = reinterpret_cast<Bytef *>(compressed.data());
        stream.avail_out = compressed.size();
        QByteArray row(1 + logical.width() * 3, 0);
        for (int y = 0; y < logical.height(); ++y) {
            stream.next_in = reinterpret_cast<Bytef *>(row.data());
            stream.avail_in = row.size();
            QCOMPARE(deflate(&stream, Z_NO_FLUSH), Z_OK);
        }
        QCOMPARE(deflate(&stream, Z_FINISH), Z_STREAM_END);
        compressed.resize(stream.total_out);
        QCOMPARE(deflateEnd(&stream), Z_OK);
        const auto image = fixture().left(8) + chunk("IHDR", header);
        const auto ink = chunk("sVec", R"({"v":3,"strokes":[]})") + chunk("IEND", {});
        const QJsonObject paper{{"size", "a1"}, {"template", "blank"}};
        Page page;
        QString error;
        QVERIFY2(readPage(image + chunk("IDAT", compressed) + ink, paper, page, error), qPrintable(error));
        QCOMPARE(page.documentSize(), logical);
        QVERIFY(!readPage(image + chunk("IDAT", compressed.chopped(1)) + ink, paper, page, error));
        QVERIFY(!readPage(image + chunk("IDAT", compressed) + chunk("IEND", {}), paper, page, error));
    }

    void largePaperPreservesDocumentCoordinates()
    {
        for (const auto &size : {QString("a0"), QString("a1")}) {
            const QJsonObject settings{{"size", size}, {"orientation", "landscape"}, {"template", "blank"}};
            const auto logical = size == "a0" ? QSize(13768, 9738) : QSize(9738, 6878);
            auto page = blankPage(settings);
            QCOMPARE(page.background.size(), logical / 2);
            QCOMPARE(page.documentSize(), logical);
            const QPoint center(logical.width() / 3, logical.height() / 3);
            page.strokes[1].color = Qt::red;
            page.strokes[1].appendExact(QPointF(center) * (2 * pageScale), 10);
            QString error;
            const auto png = writePage(page, error);
            QVERIFY2(!png.isEmpty(), qPrintable(error));
            QCOMPARE(QImage::fromData(png).pixelColor(center), QColor(Qt::red));
            Page reopened;
            QVERIFY2(readPage(exchangePng(png), {}, reopened, error), qPrintable(error));
            QCOMPARE(reopened.documentSize(), logical);
            QCOMPARE(reopened.background.pixelColor(center), QColor(Qt::white));
            QCOMPARE(reopened.strokes.first().bounds, page.strokes.first().bounds);
            QCOMPARE(reopened.paper["size"].toString(), size);
        }
    }

    void patternedPaperSurvivesExchange()
    {
        const QMap<QString, QPoint> samples{{"dotted10", {26, 26}}, {"dotted20", {56, 56}},
                                            {"isometric", {189, 10}}, {"music", {40, 263}},
                                            {"todo", {171, 280}}};
        for (auto it = samples.cbegin(); it != samples.cend(); ++it) {
            auto page = blankPage({{"size", "a8"}, {"template", it.key()}, {"borderLines", false}});
            QVERIFY2(!page.background.isNull(), qPrintable(it.key()));
            QVERIFY2(page.background.pixelColor(*it) != Qt::white, qPrintable(it.key()));
            QCOMPARE(page.background.pixelColor(13, 1), QColor(Qt::white));
            page.strokes[1].appendExact({30, 40}, 1);
            QString error;
            Page reopened;
            QVERIFY2(readPage(exchangePng(writePage(page, error)), {}, reopened, error), qPrintable(error));
            QCOMPARE(reopened.background, page.background);
            QCOMPARE(reopened.strokes.size(), 1);
            QVERIFY(!reopened.flattened);
        }
        QVERIFY(blankPage({{"template", "unknown"}}).background.isNull());
    }

    void customPaperCropsTheCenterAndKeepsInkEditable()
    {
        const QJsonObject settings{{"size", "a8"}, {"template", "custom"}, {"borderLines", false}};
        QVERIFY(blankPage(settings).background.isNull());
        QImage photo(300, 100, QImage::Format_RGB32);
        photo.fill(Qt::red);
        QPainter painter(&photo);
        painter.fillRect(100, 0, 100, 100, Qt::green);
        painter.end();
        auto page = blankPage(settings, photo);
        QVERIFY(!page.background.isNull());
        QCOMPARE(page.background.pixelColor(10, 10), QColor(Qt::green));
        QCOMPARE(page.background.pixelColor(590, 840), QColor(Qt::green));
        QVERIFY(!page.raster.isEmpty());
        QVERIFY(!page.metadata.contains("custom.png"));
        page.strokes[1].appendExact({30, 40}, 4);
        QString error;
        Page reopened;
        QVERIFY2(readPage(exchangePng(writePage(page, error)), {}, reopened, error), qPrintable(error));
        QCOMPARE(reopened.background, page.background);
        QCOMPARE(reopened.strokes.size(), 1);
        QVERIFY(!reopened.flattened);
    }

    void editableInkAndMetadataSurvive()
    {
        const QByteArray json = R"({"v":3,"strokes":[
            {"type":"marker","width":12,"color":"#ee0000","pts":[{"x":20,"y":80,"p":0.5},{"x":200,"y":80,"p":1}]},
            {"type":"calligraphy","width":12,"color":"#0000ff","pts":[{"x":20,"y":100,"p":0},{"x":200,"y":100,"p":1}]}
        ],"images":[],"texts":[]})";
        const auto metadata = chunk("sINK", "gif") + chunk("sXYZ", "opaque");
        const auto png = fixture(metadata + chunk("sVec", json));
        const QJsonObject paper{{"template", "blank"}, {"borderLines", false}};
        QString error;
        Page first;
        QVERIFY2(readPage(png, paper, first, error), qPrintable(error));
        QVERIFY(!first.flattened);
        QCOMPARE(first.strokes.size(), 2);
        QCOMPARE(first.strokes[1].samples.first().radius, 6 * pageScale);
        QCOMPARE(first.strokes[2].samples.first().radius, 2 * pageScale);
        QCOMPARE(first.strokes[2].samples.last().radius, 6 * pageScale);

        const auto saved = writePage(first, error);
        QVERIFY2(!saved.isEmpty(), qPrintable(error));
        QVERIFY(saved.contains(metadata));
        QCOMPARE(exchangePng(png), png);
        const auto exchange = exchangePng(saved);
        QVERIFY(exchange.contains("sVec"));
        QCOMPARE(exchange.size(), saved.size());
        Page imported;
        QVERIFY(readPage(exchange, paper, imported, error));
        QCOMPARE(imported.strokes.size(), 2);
        QCOMPARE(imported.strokes[2].samples.first().radius, first.strokes[2].samples.first().radius);
        const auto flat = QImage::fromData(saved);
        QCOMPARE(flat.pixelColor(90, 80), QColor("#ee0000"));
        QCOMPARE(flat.pixelColor(90, 100), QColor(Qt::blue));
        Page reopened;
        QVERIFY2(readPage(saved, paper, reopened, error), qPrintable(error));
        QCOMPARE(reopened.background.pixelColor(90, 80), QColor(Qt::white));
        for (int id : {1, 2}) {
            const auto &a = first.strokes[id], &b = reopened.strokes[id];
            QCOMPARE(b.color, a.color);
            QCOMPARE(b.samples.size(), a.samples.size());
            for (qsizetype i = 0; i < b.samples.size(); ++i) {
                QCOMPARE(b.samples.at(i).point, a.samples.at(i).point);
                QCOMPARE(b.samples.at(i).radius, a.samples.at(i).radius);
            }
        }
        reopened.strokes.remove(1);
        QCOMPARE(QImage::fromData(writePage(reopened, error)).pixelColor(90, 80), QColor(Qt::white));
    }

    void importedPageCanMixDiametersAndPressure()
    {
        const QByteArray json = R"({"v":3,"strokes":[
            {"type":"marker","wcIn":1,"width":10,"color":"black","pts":[{"x":20,"y":20,"p":0.2}]},
            {"type":"marker","width":10,"color":"black","pts":[{"x":20,"y":40,"p":0.2}]},
            {"type":"highlighter","wcIn":1,"width":10,"color":"yellow","pts":[{"x":20,"y":60,"p":0.5}]},
            {"type":"pencil","wcIn":1,"width":10,"color":"blue","pts":[{"x":20,"y":80,"p":0.5}]}
        ]})";
        Page page;
        QString error;
        QVERIFY(readPage(fixture(chunk("sVec", json)), {}, page, error));
        QVERIFY(!page.flattened);
        QCOMPARE(page.strokes.size(), 4);
        QCOMPARE(page.strokes[1].maxRadius, 1.65 * pageScale);
        QCOMPARE(page.strokes[2].maxRadius, 3.05 * pageScale);
        QCOMPARE(page.strokes[3].maxRadius, 10.5 * pageScale);
        QCOMPARE(page.strokes[4].maxRadius, 2.475 * pageScale);
        Page reopened;
        QVERIFY(readPage(exchangePng(writePage(page, error)), {}, reopened, error));
        QVERIFY(!reopened.flattened);
        for (int id = 1; id <= 4; ++id)
            QCOMPARE(reopened.strokes[id].maxRadius, page.strokes[id].maxRadius);
        for (const auto invalid : {R"("wcIn":"1")", R"("wcIn":2)", R"("wcIn":null)"}) {
            auto broken = json;
            broken.replace(R"("wcIn":1)", invalid);
            QVERIFY(readPage(fixture(chunk("sVec", broken), Qt::cyan), {}, page, error));
            QVERIFY(page.flattened);
            QCOMPARE(page.background.pixelColor(20, 40), QColor(Qt::cyan));
        }
    }

    void pencilStaysEditableOnMixedPages()
    {
        const QByteArray json = R"({"v":3,"strokes":[
            {"type":"pencil","width":10,"color":"black","pts":[
                {"x":40,"y":40,"p":0},{"x":120,"y":40,"p":0.25},{"x":200,"y":40,"p":1}]},
            {"type":"pencil","width":10,"color":"red","opacity":1,"pts":[{"x":60,"y":80}]},
            {"type":"marker","width":10,"color":"blue","pts":[{"x":60,"y":120}]}
        ],"texts":[{"txt":"Việt","x":40,"y":160,"size":24,"color":"black"}]})";
        const QJsonObject paper{{"template", "blank"}, {"borderLines", false}};
        const auto metadata = chunk("sINK", "gif");
        QString error;
        Page page;
        QVERIFY2(readPage(fixture(metadata + chunk("sVec", json)), paper, page, error), qPrintable(error));
        QVERIFY(!page.flattened);
        QCOMPARE(page.strokes.size(), 4);
        const auto &pencil = page.strokes[1];
        QVERIFY(pencil.pencil);
        QCOMPARE(pencil.color.alpha(), 128);
        QCOMPARE(pencil.samples.at(0).radius, 3 * pageScale);
        QCOMPARE(pencil.samples.at(1).radius, 3 * 0.675 * pageScale);
        QCOMPARE(pencil.samples.at(2).radius, 3 * 1.65 * pageScale);
        QVERIFY(pencil.hit(QPointF(120, 40) * pageScale, QPointF(120, 40) * pageScale, 1));
        QCOMPARE(page.strokes[2].samples.first().radius, 3 * pageScale);

        const auto saved = writePage(page, error);
        QVERIFY2(!saved.isEmpty(), qPrintable(error));
        for (const auto &png : {saved, exchangePng(saved)}) {
            Page loaded;
            QVERIFY2(readPage(png, paper, loaded, error), qPrintable(error));
            QVERIFY(!loaded.flattened);
            QCOMPARE(loaded.metadata, metadata);
            QCOMPARE(loaded.strokes.size(), 4);
            QVERIFY(loaded.strokes[1].pencil && loaded.strokes[2].pencil && !loaded.strokes[3].pencil);
            QVERIFY(loaded.strokes[4].isText());
            QCOMPARE(loaded.strokes[1].color, pencil.color);
            QCOMPARE(loaded.strokes[2].color, QColor(Qt::red));
            for (int i = 0; i < 3; ++i)
                QCOMPARE(loaded.strokes[1].samples.at(i).radius, pencil.samples.at(i).radius);
            loaded.strokes.remove(1);
            const auto flat = QImage::fromData(writePage(loaded, error));
            QCOMPARE(flat.pixelColor(120, 40), QColor(Qt::white));
            QCOMPARE(flat.pixelColor(60, 80), QColor(Qt::red));
            QCOMPARE(flat.pixelColor(60, 120), QColor(Qt::blue));
        }
    }

    void invalidPencilKeepsTheOriginalPicture()
    {
        const QByteArray json = R"({"v":3,"strokes":[
            {"type":"pencil","width":10,"color":"black","pts":[{"x":12,"y":34,"p":1.1}]}]})";
        Page page;
        QString error;
        QVERIFY(readPage(fixture(chunk("sVec", json), Qt::cyan), {}, page, error));
        QVERIFY(page.flattened);
        QVERIFY(page.strokes.isEmpty());
        QCOMPARE(page.background.pixelColor(12, 34), QColor(Qt::cyan));
    }

    void highlightersKeepTheirColorAndWidthThroughExchange()
    {
        const QByteArray json = R"({"v":3,"strokes":[
            {"type":"highlighter","width":6,"color":"#ffe600","pts":[
                {"x":30,"y":30,"p":0},{"x":230,"y":230,"p":1},{"x":230,"y":30},{"x":30,"y":230}]},
            {"type":"highlighterSquared","width":8,"color":"#00aacc","pts":[{"x":320,"y":40}]},
            {"type":"highlighter","width":5,"color":"#26e600","opacity":0.5,"pts":[{"x":320,"y":80}]}
        ]})";
        const QJsonObject paper{{"template", "blank"}, {"borderLines", false}};
        QString error;
        Page page;
        QVERIFY2(readPage(fixture(chunk("sVec", json)), paper, page, error), qPrintable(error));
        QCOMPARE(page.strokes.size(), 3);
        QCOMPARE(page.strokes[1].color.alpha(), 61);
        QCOMPARE(page.strokes[2].color.alpha(), 217);
        QCOMPARE(page.strokes[3].color.alpha(), 128);
        QCOMPARE(page.strokes[1].samples.first().radius, 6 * 4.2 * pageScale / 2);
        QCOMPARE(page.strokes[1].samples.last().radius, page.strokes[1].samples.first().radius);
        QCOMPARE(page.strokes[2].samples.first().radius, 8 * 2.8 * pageScale / 2);
        page.strokes[3].appendExact(QPointF(320, 150) * pageScale, 2);

        const auto saved = writePage(page, error);
        const auto flat = QImage::fromData(saved);
        QVERIFY2(!flat.isNull(), qPrintable(error));
        QCOMPARE(flat.pixelColor(130, 130), flat.pixelColor(80, 80));
        QVERIFY(qAbs(flat.pixelColor(130, 130).blue() - 194) <= 1);
        const auto exchange = exchangePng(saved);
        const auto pos = exchange.indexOf("sVec");
        QVERIFY(pos >= 4);
        const auto size = qFromBigEndian<quint32>(exchange.constData() + pos - 4);
        const auto strokes = QJsonDocument::fromJson(exchange.mid(pos + 4, size)).object()["strokes"].toArray();
        QCOMPARE(strokes.at(0)["type"].toString(), "highlighter");
        QCOMPARE(strokes.at(0)["width"].toDouble(), 6.0);
        QCOMPARE(strokes.at(2)["opacity"].toDouble(), double(page.strokes[3].color.alphaF()));
        for (const auto &png : {saved, exchange}) {
            Page loaded;
            QVERIFY2(readPage(png, paper, loaded, error), qPrintable(error));
            QCOMPARE(loaded.strokes.size(), 3);
            for (int id : {1, 2, 3}) {
                QCOMPARE(loaded.strokes[id].color, page.strokes[id].color);
                QCOMPARE(loaded.strokes[id].samples.first().radius, page.strokes[id].samples.first().radius);
                QCOMPARE(loaded.strokes[id].samples.last().radius, page.strokes[id].samples.last().radius);
            }
            QCOMPARE(QImage::fromData(writePage(loaded, error)), flat);
        }
    }

    void invalidHighlighterOpacityKeepsTheOriginalPicture()
    {
        for (const auto opacity : {"null", "\"0.5\"", "-0.5", "0", "1e-12", "1.1"}) {
            const auto json = QByteArray(R"({"v":3,"strokes":[
                {"type":"highlighter","width":5,"color":"green","pts":[{"x":1,"y":2}],"opacity":VALUE}
            ]})").replace("VALUE", opacity);
            Page page;
            QString error;
            QVERIFY(readPage(fixture(chunk("sVec", json), Qt::cyan), {}, page, error));
            QVERIFY(page.flattened);
            QCOMPARE(page.background.pixelColor(1, 2), QColor(Qt::cyan));
        }
    }

    void editableObjectsRespectLayersAndPositions()
    {
        const auto image = QString::fromLatin1("data:image/png;base64," + fixture({}, Qt::yellow).toBase64());
        const QJsonObject photo{{"x", 10}, {"y", 10}, {"w", 240}, {"h", 180}, {"data", image}};
        const QJsonObject text{{"txt", "Tiếng\nViệt"}, {"x", 50}, {"y", 45}, {"size", 32}, {"color", "#0000ff"},
                               {"bold", true}, {"italic", true}, {"underline", true}};
        const auto shapes = QJsonDocument::fromJson(R"([
            {"type":"shape","shape":{"kind":"rectangle","fill":true},"width":6,"color":"red",
             "pts":[{"x":30,"y":30},{"x":220,"y":30},{"x":220,"y":150},{"x":30,"y":150},{"x":30,"y":30}]},
            {"type":"shape","shape":{"kind":"line","fill":false},"width":8,"color":"green",
             "pts":[{"x":30,"y":170},{"x":200,"y":170}]}
        ])").array();
        const auto json = QJsonDocument(QJsonObject{{"v", 3}, {"strokes", shapes}, {"texts", QJsonArray{text}},
                                                     {"images", QJsonArray{photo}}}).toJson();
        Page page;
        QString error;
        const QJsonObject paper{{"template", "blank"}, {"borderLines", false}};
        QVERIFY(readPage(fixture(chunk("sVec", json)), paper, page, error));
        QVERIFY(!page.flattened);
        QCOMPARE(page.strokes.size(), 4);
        QVERIFY(page.strokes[1].isImage());
        QVERIFY(page.strokes[4].isText());
        QCOMPARE(page.strokes[4].object, text);
        QCOMPARE(page.strokes[3].maxRadius, 4 * pageScale);
        QCOMPARE(page.strokes[2].object["kind"].toString(), "rectangle");
        page.strokes[4].bounds.translate(QPointF(10, 5) * pageScale);
        page.strokes[1].bounds.translate(QPointF(8, 2) * pageScale);
        page.strokes[1].bounds.setWidth(260 * pageScale);
        // Insertion order must not cover the text or hide the ink behind the picture.
        page.strokes[5] = page.strokes.take(1);
        page.strokes[0] = page.strokes.take(4);
        const auto saved = writePage(page, error);
        QVERIFY2(!saved.isEmpty(), qPrintable(error));
        const auto flat = QImage::fromData(saved);
        QCOMPARE(flat.pixelColor(15, 20), QColor(Qt::white));
        QCOMPARE(flat.pixelColor(270, 20), QColor(Qt::yellow));
        QCOMPARE(flat.pixelColor(35, 40), QColor(Qt::red));
        QCOMPARE(flat.pixelColor(100, 170), QColor("green"));
        bool blue = false;
        for (int y = 50; y < 140 && !blue; ++y)
            for (int x = 60; x < 200 && !blue; ++x)
                blue = flat.pixelColor(x, y).blue() > 192;
        QVERIFY(blue);
        for (const auto &png : {saved, exchangePng(saved)}) {
            Page reopened;
            QVERIFY(readPage(png, paper, reopened, error));
            QVERIFY(!reopened.flattened);
            QCOMPARE(reopened.strokes.size(), 4);
            QCOMPARE(reopened.strokes[1].object["data"].toString(), image);
            QCOMPARE(reopened.strokes[1].bounds, page.strokes[5].bounds);
            QCOMPARE(reopened.strokes[2].object, page.strokes[2].object);
            QCOMPARE(reopened.strokes[3].maxRadius, 4 * pageScale);
            QCOMPARE(reopened.strokes[4].object["txt"], text["txt"]);
            QCOMPARE(reopened.strokes[4].bounds, page.strokes[0].bounds);
            QCOMPARE(QImage::fromData(writePage(reopened, error)), flat);
        }
    }

    void objectLimitsAndInvalidMetadata()
    {
        const QJsonObject image{{"x", 0}, {"y", 0}, {"w", 400}, {"h", 300},
                                {"data", QString::fromLatin1("data:image/png;base64," + fixture().toBase64())}};
        const QJsonObject text{{"txt", "A"}, {"x", 1}, {"y", 1}, {"size", 38}, {"color", "black"}};
        Stroke object;
        QVERIFY(makeObject(object, image));
        Page full;
        for (int i = 1; i <= 40; ++i)
            full.strokes[i] = object;
        QVERIFY(!makeObject(object, image, &full));
        QVERIFY(makeObject(object, image, &full, 7));
        QVERIFY(makeObject(object, text, &full));
        const QImage megapixel(1000, 1000, QImage::Format_RGB32);
        for (auto &item : full.strokes)
            item.picture = megapixel;
        QVERIFY(!makeObject(object, text, &full));
        auto bad = image;
        bad["data"] = "data:image/png;base64,not-a-png";
        QVERIFY(!makeObject(object, bad));
        auto huge = text;
        huge["size"] = 1e9;
        QVERIFY(!makeObject(object, huge));
        QCOMPARE(object.object, text);
        auto oversizedFill = QJsonObject{{"type", "shape"}, {"shape", QJsonObject{{"kind", "rectangle"}, {"fill", true}}},
                                         {"width", 4}, {"color", "blue"},
                                         {"pts", QJsonArray{QJsonObject{{"x", 0}, {"y", 0}},
                                                            QJsonObject{{"x", 100000}, {"y", 100000}}}}};
        const QJsonObject invalid{{"v", 3}, {"images", QJsonArray{image}},
                                  {"strokes", QJsonArray{}}, {"texts", QJsonArray{huge}}};
        const QJsonObject extra{{"v", 3}, {"strokes", QJsonArray{oversizedFill}}};
        Page loaded;
        QString error;
        for (const auto &data : {invalid, extra}) {
            QVERIFY(readPage(fixture(chunk("sVec", QJsonDocument(data).toJson()), Qt::cyan), {}, loaded, error));
            QVERIFY(loaded.flattened);
            QVERIFY(loaded.strokes.isEmpty());
            QCOMPARE(loaded.background.pixelColor(1, 2), QColor(Qt::cyan));
        }
    }

    void jpegKeepsOriginalBytes()
    {
        QBuffer jpeg;
        QVERIFY(jpeg.open(QIODevice::WriteOnly));
        QVERIFY(QImage::fromData(fixture({}, Qt::yellow)).save(&jpeg, "JPEG"));
        const auto url = QString::fromLatin1("data:image/jpeg;base64," + jpeg.data().toBase64());
        Page page;
        page.background = QImage::fromData(fixture());
        QVERIFY(makeObject(page.strokes[1], {{"x", 12}, {"y", 14}, {"w", 150}, {"h", 70}, {"data", url}}));
        QString error;
        const auto saved = writePage(page, error);
        QVERIFY(readPage(exchangePng(saved), {}, page, error));
        QVERIFY(!page.flattened);
        QCOMPARE(page.strokes[1].object["data"].toString(), url);
        QCOMPARE(page.strokes[1].picture.size(), QSize(400, 300));
        QCOMPARE(page.strokes[1].bounds.size(), QSizeF(150, 70) * pageScale);
    }

    void mixedPagesKeepVisibleInkWithoutBakingNewStrokes()
    {
        const QByteArray json = R"({"v":3,"strokes":[],"texts":[{"txt":"hello"}]})";
        const auto paper = chunk("sPNA", QByteArray("\0\0\0\x09music.png", 13));
        const auto png = fixture(paper + chunk("sVec", json) + chunk("sRST", fixture()), Qt::yellow);
        Page page;
        QString error;
        QVERIFY(readPage(png, {}, page, error));
        QVERIFY(page.flattened);
        QCOMPARE(page.background.pixelColor(50, 50), QColor(Qt::yellow));
        page.strokes[1].appendExact(QPointF(50, 50) * pageScale, 3);
        const auto saved = writePage(page, error);
        QVERIFY(saved.contains(chunk("wcOl", json)));
        QVERIFY(saved.contains(chunk("wcRs", fixture())));
        QVERIFY(QImage::fromData(saved).pixelColor(50, 50) != QColor(Qt::yellow));
        QVERIFY(readPage(saved, {}, page, error));
        QVERIFY(page.flattened);
        QCOMPARE(page.strokes.size(), 1);
        page.strokes.clear();
        const auto erased = writePage(page, error);
        QCOMPARE(QImage::fromData(erased).pixelColor(50, 50), QColor(Qt::yellow));
        QCOMPARE(erased.count("wcOl"), 1);
    }

    void invalidPageNeverOverwritesTheCurrentSheet()
    {
        Page page;
        QString error;
        const auto png = fixture(chunk("sVec", "not JSON"), Qt::red);
        QVERIFY(readPage(png, {}, page, error));
        QVERIFY(page.flattened);
        auto damaged = png;
        damaged[damaged.indexOf("not JSON")] = 'N';
        auto oversized = png;
        auto ihdr = oversized.sliced(16, 13);
        qToBigEndian<quint32>(1'000'000, ihdr.data());
        oversized.replace(8, 25, chunk("IHDR", ihdr));
        for (const auto &input : {QByteArray("not PNG"), png.chopped(1), damaged, oversized}) {
            QVERIFY(!readPage(input, {}, page, error));
            QVERIFY(!error.isEmpty());
            QCOMPARE(page.background.pixelColor(0, 0), QColor(Qt::red));
        }
    }
};

QTEST_MAIN(PageTests)
#include "page_tests.moc"
