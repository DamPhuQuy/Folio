#include "sharing/export.h"
#include "page/objects.h"
#include "page/paper.h"

#include <QBuffer>
#include <QTemporaryDir>
#include <QtTest>
#ifdef QT_PDF_LIB
#include <QPageSize>
#include <QPdfDocument>
#endif

class ExportTests : public QObject {
    Q_OBJECT

    static QByteArray solidPng(QColor color)
    {
        QImage image(60, 40, QImage::Format_RGB32);
        image.fill(color);
        QBuffer data;
        data.open(QIODevice::WriteOnly);
        image.save(&data, "PNG");
        return data.data();
    }

private slots:
    void paperOptions()
    {
        const auto page = blankPage({{"size", "a8"}, {"bg", "yellow"}});
        QCOMPARE(Output::flatten(page), page.background);
        const auto plain = Output::flatten(page, {true, false});
        QCOMPARE(plain.pixelColor(120, 55), QColor(Qt::yellow));
        const auto lines = Output::flatten(page, {false, true});
        QCOMPARE(lines.pixelColor(10, 10), QColor(Qt::white));
        QVERIFY(lines.pixelColor(120, 55) != QColor(Qt::white));
        QCOMPARE(Output::flatten(page, {false, false}).pixelColor(120, 55), QColor(Qt::white));
    }

#ifdef QT_PDF_LIB
    void pdfKeepsOnlyVisibleContent()
    {
        QTemporaryDir tmp;
        auto page = blankPage({{"size", "a8"}, {"template", "blank"}, {"borderLines", false}});
        page.metadata = "private recording";
        const auto photo = QString::fromLatin1("data:image/png;base64," + solidPng(Qt::magenta).toBase64());
        QVERIFY(makeObject(page.strokes[1], {{"x", 100}, {"y", 100}, {"w", 100}, {"h", 100}, {"data", photo}}));
        auto &cover = page.strokes[2];
        cover.object = {{"kind", "rectangle"}, {"fill", true}};
        cover.color = Qt::blue;
        for (auto pt : {QPointF(80, 80), QPointF(220, 80), QPointF(220, 220), QPointF(80, 220), QPointF(80, 80)})
            cover.append(pt * pageScale, 1);
        auto &ink = page.strokes[3];
        ink.color = QColor(255, 0, 0, 128);
        for (auto pt : {QPointF(100, 300), QPointF(300, 500), QPointF(100, 500), QPointF(300, 300)})
            ink.append(pt * pageScale, 6);
        QVERIFY(makeObject(page.strokes[4], {{"txt", "hidden"}, {"x", 50}, {"y", 600}, {"size", 48}, {"color", "blue"}}));
        QVERIFY(makeObject(page.strokes[5], {{"txt", "Tiếng Việt"}, {"x", 50}, {"y", 600}, {"size", 48}, {"color", "black"}}));
        QVERIFY(makeObject(page.strokes[6], {{"txt", "off page"}, {"x", 600}, {"y", 710}, {"size", 48}, {"color", "red"}}));
        QFile file(tmp.filePath("visible.pdf"));
        QVERIFY(file.open(QFile::WriteOnly));
        QCOMPARE(Output::pdf(file, 1, [&](int, Page &out) { out = page; return QString(); }), QString());
        file.close();
        QPdfDocument doc(nullptr);
        QCOMPARE(doc.load(file.fileName()), QPdfDocument::Error::None);
        const auto text = doc.getAllText(0).text();
        QVERIFY2(text.contains("Tiếng Việt"), qPrintable(text));
        QVERIFY(!text.contains("hidden"));
        QVERIFY(!text.contains("off page"));
        const auto flat = doc.render(0, page.background.size());
        QCOMPARE(flat.pixelColor(150, 150), QColor(Qt::blue));
        const auto green = flat.pixelColor(200, 400).green();
        QVERIFY(green > 120 && green < 136);
        if (!QStandardPaths::findExecutable("pdfimages").isEmpty()) {
            QCOMPARE(QProcess::execute("pdfimages", {"-png", file.fileName(), tmp.filePath("pic")}), 0);
            const auto images = QDir(tmp.path()).entryList({"pic-*.png"});
            QCOMPARE(images.size(), 1);
            const QImage base(tmp.filePath(images.first()));
            QCOMPARE(base.pixelColor(150, 150), QColor(Qt::blue));
            QCOMPARE(base.pixelColor(200, 400), QColor(Qt::white));
        }
    }
#endif

    void imagesShowAllLayersWithoutPrivateData()
    {
        QTemporaryDir tmp;
        const auto path = tmp.filePath("Trang viết.png");
        Page page;
        page.background = QImage(240, 180, QImage::Format_RGB32);
        page.background.fill(Qt::white);
        page.background.setText("Comment", "private");
        page.metadata = "sINK-private";
        page.raster = "private";
        const auto photo = QString::fromLatin1("data:image/png;base64," + solidPng(Qt::yellow).toBase64());
        QVERIFY(makeObject(page.strokes[4], {{"x", 10}, {"y", 10}, {"w", 210}, {"h", 160}, {"data", photo}}));
        QVERIFY(makeObject(page.strokes[1], {{"txt", "Việt"}, {"x", 20}, {"y", 70}, {"size", 36}, {"color", "blue"}}));
        auto &ink = page.strokes[2];
        ink.color = Qt::red;
        ink.append({10, 10}, 2);
        ink.append({50, 10}, 2);
        auto &line = page.strokes[3];
        line.object = {{"kind", "line"}};
        line.color = Qt::green;
        line.append({10, 20}, 2);
        line.append({50, 20}, 2);

        QCOMPARE(Output::image(page, path), QString());
        const QImage flat(path);
        QCOMPARE(flat.size(), page.background.size());
        QCOMPARE(flat.pixelColor(0, 0), QColor(Qt::white));
        QCOMPARE(flat.pixelColor(15, 15), QColor(Qt::yellow));
        QCOMPARE(flat.pixelColor(80, 29), QColor(Qt::red));
        QCOMPARE(flat.pixelColor(80, 58), QColor(Qt::green));
        bool blue = false;
        for (int y = 70; y < 145 && !blue; ++y)
            for (int x = 20; x < 180 && !blue; ++x)
                blue = flat.pixelColor(x, y).blue() > 192;
        QVERIFY(blue);
        QVERIFY(flat.textKeys().isEmpty());
        QFile file(path);
        QVERIFY(file.open(QIODevice::ReadOnly));
        const auto bytes = file.readAll();
        for (const auto tag : {"wcVe", "wcIn", "sVec", "sINK", "sRST", "private"})
            QVERIFY(!bytes.contains(tag));
        for (const auto suffix : {"jpg", "JPEG"}) {
            const auto name = tmp.filePath(QString("Trang.%1").arg(suffix));
            QCOMPARE(Output::image(page, name), QString());
            const QImage jpeg(name);
            QCOMPARE(jpeg.size(), flat.size());
            QVERIFY(jpeg.textKeys().isEmpty());
            const auto red = jpeg.pixelColor(80, 29);
            QVERIFY(red.red() > 210 && red.green() < 70 && red.blue() < 70);
            QFile encoded(name);
            QVERIFY(encoded.open(QIODevice::ReadOnly));
            const auto data = encoded.readAll();
            QVERIFY(data.startsWith("\xff\xd8\xff"));
            QVERIFY(!data.contains("private"));
            QVERIFY(!Output::image(page, name).isEmpty());
        }
        page.strokes.clear();
        QVERIFY(!Output::image(page, path).isEmpty());
        QCOMPARE(QImage(path), flat);
        const auto invalid = tmp.filePath("empty.png");
        QVERIFY(!Output::image({}, invalid).isEmpty());
        QVERIFY(!QFileInfo::exists(invalid));
        QVERIFY(!Output::image(page, tmp.filePath("image.txt")).isEmpty());
    }

    void pdfFollowsPageOrderAndPaper()
    {
        QTemporaryDir tmp;
        Library::Book book;
        QString error;
        QVERIFY2(Library::create(tmp.path(), book, error), qPrintable(error));
        const auto path = tmp.filePath("Ghi chú.pdf");
        const QJsonObject landscape{{"size", "a4"}, {"orientation", "landscape"}};
        const QJsonObject blank{{"size", "a8"}, {"template", "blank"}, {"borderLines", false}};
        const QJsonArray pages{QJsonObject{{"file", "2-3.png"}, {"paper", landscape}},
                               QJsonObject{{"file", "2-1.png"}, {"paper", QJsonObject{{"size", "letter"}, {"orientation", "portrait"}}}},
                               QJsonObject{{"file", "2-2.png"}, {"blank", true}, {"paper", blank}}};
        auto items = book.index["items"].toArray();
        items.append(QJsonObject{{"id", 2}, {"parent", 1}, {"type", "note"}, {"name", "Ghi chú"},
                                 {"note", QJsonObject{{"pages", pages}}}});
        book.index["items"] = items;
        book.index["nextId"] = 3;
        QVERIFY(Library::savePng(book, "2-3.png", solidPng(Qt::red), error));
        QVERIFY(!Output::pdf(book, 0, path).isEmpty());
        QVERIFY(!Output::pdf(book, 1, path).isEmpty());
        QVERIFY(!QFileInfo::exists(path));
        QVERIFY(Library::savePng(book, "2-1.png", solidPng(Qt::blue).chopped(12), error));
        QVERIFY(!Output::pdf(book, 1, path).isEmpty());
        QVERIFY(!QFileInfo::exists(path));
        QVERIFY(QDir(tmp.path()).entryList({".writecanvas-*"}, QDir::Files | QDir::Hidden).isEmpty());

        QVERIFY(Library::savePng(book, "2-1.png", solidPng(Qt::blue), error));
        QCOMPARE(Output::pdf(book, 1, path), QString());
        QVERIFY(!Output::pdf(book, 1, path).isEmpty());
        QFile file(path);
        QVERIFY(file.open(QIODevice::ReadOnly));
        const auto bytes = file.readAll();
        QVERIFY(bytes.startsWith("%PDF-"));
        QVERIFY(bytes.trimmed().endsWith("%%EOF"));
#ifdef QT_PDF_LIB
        QPdfDocument doc(nullptr);
        QCOMPARE(doc.load(path), QPdfDocument::Error::None);
        QCOMPARE(doc.pageCount(), 3);
        QCOMPARE(doc.pagePointSize(0).toSize(), QSize(842, 595));
        QCOMPARE(doc.pagePointSize(1).toSize(), QSize(612, 792));
        QCOMPARE(doc.pagePointSize(2).toSize(), QPageSize(QPageSize::A8).sizePoints());
        QCOMPARE(doc.render(0, {100, 100}).pixelColor(50, 50), QColor(Qt::red));
        QCOMPARE(doc.render(1, {100, 100}).pixelColor(50, 50), QColor(Qt::blue));
        QCOMPARE(doc.render(2, {100, 100}).pixelColor(50, 50), QColor(Qt::white));
#endif
    }
};

QTEST_MAIN(ExportTests)
#include "export_tests.moc"
