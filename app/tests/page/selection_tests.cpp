#include "page/format/codec.h"
#include "page/objects/objects.h"
#include "page/editing/selection.h"

#include <QBitmap>
#include <QBuffer>
#include <QtTest>

class SelectionTests : public QObject {
    Q_OBJECT

private slots:
    void findTextMatchesWordsAcrossSoftBreaks()
    {
        Page page;
        auto words = QString("Thử nghiệm, thử nghiệm\nKết quả");
        QJsonObject entry{{"x", -240}, {"y", -100}, {"txt", words.normalized(QString::NormalizationForm_D)},
                          {"size", 35}, {"color", "#123456"}, {"frameWidth", 117}};
        QVERIFY(wrapText(entry, 400).isEmpty());
        QVERIFY(entry["txt"].toString().count('\n') > 1);
        QVERIFY(makeObject(page.strokes[1], entry));
        const auto hits = findText(page, "THỬ NGHIỆM");
        QCOMPARE(hits.size(), 2);
        QVERIFY(hits.first().x() < 0);
        QVERIFY(hits.last().top() > hits.first().top());
        QVERIFY(hits.first().height() > 35 * pageScale);
        QCOMPARE(findText(page, "kết quả").size(), 1);
        QVERIFY(findText(page, "nghiệmKết").isEmpty());
        QVERIFY(findText(page, "  ").isEmpty());
        QVERIFY(findText(page, "khác").isEmpty());
    }

    void shortLabelLinesAndTheirSearchResultsStayCentered()
    {
        Page page;
        const QJsonObject label{{"x", 10}, {"y", 10}, {"size", 40}, {"color", "black"},
                                {"txt", "Kiểm tra liên kết\nI"}, {"centered", true}};
        auto &text = page.strokes[1];
        QVERIFY(makeObject(text, label));
        const auto hits = findText(page, "I");
        QVERIFY(!hits.isEmpty());
        QVERIFY(std::abs(hits.last().center().x() - text.bounds.center().x()) < 2);
        const auto last = text.picture.copy(0, 55, text.picture.width(), 45);
        const auto bounds = QRegion(QBitmap::fromImage(last.createAlphaMask())).boundingRect();
        QVERIFY(!bounds.isEmpty() && std::abs(bounds.center().x() - last.width() / 2) < 3);
    }

    void softBreaksSurviveResizeButNeverOverrideOlderEdits()
    {
        const QString text = QString::fromUtf8("Nét bút tiếng Việt 👋  giữa dòng\n\nDòng sau\n");
        QJsonObject entry{{"x", 50}, {"y", 20}, {"txt", text}, {"size", 24}, {"color", "#123456"}, {"frameWidth", 115}};
        QVERIFY(wrapText(entry, 800).isEmpty());
        QVERIFY(entry["txt"].toString().size() > text.size());
        QVERIFY(validTextFrame(entry));
        QCOMPARE(textForEditing(entry)["txt"].toString(), text);
        Page page;
        page.background = QImage(850, 1100, QImage::Format_RGB32);
        QVERIFY(makeObject(page.strokes[1], entry));
        QMap<int, Stroke> scaled;
        QVERIFY(scaleSelection(page, {1}, 1.25, scaled).isEmpty());
        const auto style = textForEditing(scaled[1].object);
        QCOMPARE(style["frameWidth"].toDouble(), 143.75);
        QCOMPARE(style["size"].toDouble(), 30.);
        QCOMPARE(style["txt"].toString(), text);
        auto stale = entry;
        stale["txt"] = "Đã sửa\nKhông khôi phục";
        Stroke reopened;
        QVERIFY(makeObject(reopened, stale));
        QVERIFY(!reopened.object.contains("frame"));
        QCOMPARE(textForEditing(reopened.object)["txt"], stale["txt"]);
        auto frame = entry["frame"].toObject();
        frame["soft"] = QJsonArray{0, 1, 2};
        entry["frame"] = frame;
        QVERIFY(!validTextFrame(entry));
        QCOMPARE(textForEditing(entry)["txt"], entry["txt"]);
    }

    void frameCountsBreaksTowardsTheStorageLimit()
    {
        QJsonObject entry{{"txt", QString(20000, 'a')}, {"size", 18}, {"frameWidth", 300}};
        QVERIFY(wrapText(entry, 1000).contains("20,000"));
        QCOMPARE(entry["txt"].toString().size(), 20000);
        entry["txt"] = "Tiếng Việt";
        entry["frameWidth"] = 1;
        QVERIFY(!wrapText(entry, 1000).isEmpty());
        entry["frameWidth"] = 0;
        QVERIFY(wrapText(entry, 60).isEmpty());
        QCOMPARE(textForEditing(entry)["txt"].toString(), "Tiếng Việt");
        QVERIFY(textFitError(entry, QSize(100, 16)).contains("tall"));
    }

    void resizeMixedSelection()
    {
        Page page;
        page.background = QImage(700, 600, QImage::Format_RGB32);
        page.background.fill(Qt::white);
        QBuffer image;
        QVERIFY(image.open(QIODevice::WriteOnly));
        QVERIFY(page.background.copy(0, 0, 8, 8).save(&image, "PNG"));
        const auto photo = QString::fromLatin1("data:image/png;base64," + image.data().toBase64());
        QVERIFY(makeObject(page.strokes[1], {{"x", 200}, {"y", 200}, {"w", 100}, {"h", 80}, {"data", photo}}));
        auto &pen = page.strokes[2];
        pen.pencil = true;
        pen.appendExact(QPointF(300, 220) * pageScale, pageScale);
        pen.appendExact(QPointF(400, 250) * pageScale, 3 * pageScale);
        auto &shape = page.strokes[3];
        shape.object = {{"kind", "rectangle"}, {"fill", true}};
        for (QPointF p : {QPointF(410, 250), QPointF(450, 250), QPointF(450, 275), QPointF(410, 275)})
            shape.appendExact(p * pageScale, pageScale);
        QVERIFY(makeObject(page.strokes[4], {{"txt", "Việt"}, {"x", 220}, {"y", 300}, {"size", 24},
                                              {"bold", true}, {"color", "black"}}));

        QMap<int, Stroke> scaled;
        const auto issue = scaleSelection(page, {1, 2, 3, 4}, 1.25, scaled);
        QVERIFY2(issue.isEmpty(), qPrintable(issue));
        QCOMPARE(scaled.size(), 4);
        QCOMPARE(scaled[1].bounds.size(), page.strokes[1].bounds.size() * 1.25);
        QCOMPARE(scaled[1].picture.cacheKey(), page.strokes[1].picture.cacheKey());
        QCOMPARE(scaled[2].samples.first().point - scaled[1].bounds.topLeft(), QPointF(125, 25) * pageScale);
        QCOMPARE(scaled[2].samples.first().radius, 1.25 * pageScale);
        QCOMPARE(scaled[2].maxRadius, 3.75 * pageScale);
        QCOMPARE(scaled[3].object, shape.object);
        QCOMPARE(scaled[4].object["size"].toDouble(), 30.);
        QVERIFY(scaled[4].picture.height() > page.strokes[4].picture.height());
        QCOMPARE(page.strokes[4].object["size"].toDouble(), 24.);
        QCOMPARE(pen.samples.first().radius, pageScale);
        for (auto it = scaled.cbegin(); it != scaled.cend(); ++it)
            page.strokes[it.key()] = it.value();
        Page reopened;
        QString error;
        QVERIFY(readPage(exchangePng(writePage(page, error)), {}, reopened, error));
        QVERIFY(!reopened.flattened);
        QCOMPARE(reopened.strokes.size(), 4);
        QCOMPARE(reopened.strokes[1].bounds, scaled[1].bounds);
        QVERIFY(reopened.strokes[2].pencil);
        QCOMPARE(reopened.strokes[2].maxRadius, scaled[2].maxRadius);
        QCOMPARE(reopened.strokes[3].object, scaled[3].object);
        QCOMPARE(reopened.strokes[4].bounds, scaled[4].bounds);
        QVERIFY(reopened.strokes[4].object["bold"].toBool());
    }

    void pasteChecksTheWholeGroup()
    {
        Page page;
        page.background = QImage(400, 300, QImage::Format_RGB32);
        Stroke image;
        image.object["data"] = "image";
        image.picture = QImage(4, 4, QImage::Format_RGB32);
        image.bounds = {0, 0, 30, 30};
        for (int i = 1; i <= 40; ++i)
            page.strokes.insert(i, image);
        Stroke dot;
        dot.appendExact({50, 50}, 1);
        QMap<int, Stroke> group{{1, dot}, {2, image}}, result;
        qreal factor;
        QVERIFY(!placeSelection(page, group, 40, {}, factor, result).isEmpty());
        QVERIFY(result.isEmpty());
        page.strokes.remove(40);
        QVERIFY(placeSelection(page, group, 40, {400, 300}, factor, result).isEmpty());
        QCOMPARE(result.keys(), QList<int>({48, 56}));
        QCOMPARE(factor, 1.);
        QCOMPARE(result[48].samples.first().point, QPointF(400, 300) * pageScale - QPointF(1, 1));
        QVERIFY(!placeSelection(page, group, 40, {qQNaN(), 0}, factor, result).isEmpty());
        group[1].appendExact({10000, 10000}, 1);
        QVERIFY(!placeSelection(page, group, 40, {}, factor, result).isEmpty());
        QCOMPARE(result[56].bounds.size(), image.bounds.size());
    }

    void resizeFitsThePageAndChecksOtherObjects()
    {
        Page page;
        page.background = QImage(400, 300, QImage::Format_RGB32);
        page.strokes[1].appendExact(QPointF(380, 280) * pageScale, 20 * pageScale);
        page.strokes[2].appendExact(QPointF(10, 10), 1);
        QMap<int, Stroke> scaled;
        QVERIFY(scaleSelection(page, {1}, 10, scaled).isEmpty());
        QCOMPARE(scaled.size(), 1);
        QCOMPARE(scaled[1].maxRadius, 150 * pageScale);
        QCOMPARE(scaled[1].samples.first().point, QPointF(250, 150) * pageScale);
        QVERIFY(!scaleSelection(page, {1, 3}, 2, scaled).isEmpty());
        QVERIFY(!scaleSelection(page, {1}, 0, scaled).isEmpty());

        Page dense;
        for (int id : {1, 2}) {
            auto &fill = dense.strokes[id];
            fill.object = {{"kind", "rectangle"}, {"fill", true}};
            fill.appendExact({10, 10}, 1);
            fill.appendExact({2010, 2010}, 1);
        }
        // One shape grows to 25 MP while the other keeps its 16 MP.
        QVERIFY(!scaleSelection(dense, {1}, 1.25, scaled).isEmpty());
        QCOMPARE(scaled[1].maxRadius, 150 * pageScale);
        QVERIFY(scaleSelection(dense, {1}, 1.1, scaled).isEmpty());
    }
};

QTEST_MAIN(SelectionTests)
#include "selection_tests.moc"
