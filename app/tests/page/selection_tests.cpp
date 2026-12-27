#include "page/format/codec.h"
#include "page/objects/objects.h"
#include "page/editing/selection.h"

#include <QBuffer>
#include <QtTest>

class SelectionTests : public QObject {
    Q_OBJECT

private slots:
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
