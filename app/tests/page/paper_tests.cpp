#include "page/codec.h"
#include "page/paper.h"

#include <QPainter>
#include <QtTest>

class PaperTests : public QObject {
    Q_OBJECT

private slots:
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
};

QTEST_MAIN(PaperTests)
#include "paper_tests.moc"
