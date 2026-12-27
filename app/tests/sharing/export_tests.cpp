#include "sharing/output/batch.h"
#include "page/format/png.h"
#include "sharing/output/export.h"
#include "page/objects/objects.h"
#include "page/paper/paper.h"

#include <QBuffer>
#include <QTemporaryDir>
#include <QtTest>
#ifdef Q_OS_LINUX
#include <csignal>
#include <sys/resource.h>
#endif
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
    void rangesAndDraft()
    {
        QCOMPARE(Output::range("1–3, 5, 3, 8-9", 9), QList<int>({0, 1, 2, 4, 7, 8}));
        for (const auto text : {"", "0", "-1", "1,", "1-2-3", "2-1", "4–", "9, 10"})
            QVERIFY(Output::range(text, 9).isEmpty());

        QTemporaryDir tmp;
        Output::Source draft;
        draft.current = 0;
        draft.live = blankPage({{"size", "a8"}});
        draft.name = "Draft";
        draft.pages = {0};
        Output::Batch job{{draft}, tmp.path(), "jpg"};
        QCOMPARE(Output::run(job).written, QStringList{tmp.filePath("Draft.jpg")});
        QCOMPARE(Output::run(job).written, QStringList{tmp.filePath("Draft (1).jpg")});
        job.collision = Output::Skip;
        QCOMPARE(Output::run(job).skipped, QStringList{tmp.filePath("Draft.jpg")});
        job.collision = Output::Replace;
        job.sources[0].live = blankPage({{"size", "a8"}, {"bg", "red"}});
        QCOMPARE(Output::run(job).written, QStringList{tmp.filePath("Draft.jpg")});
        QVERIFY(QImage(tmp.filePath("Draft.jpg")).pixelColor(10, 10).green() < 10);
        job.format = "pdf";
        QCOMPARE(Output::run(job).written, QStringList{tmp.filePath("Draft.pdf")});
    }

    void snapshotAndCancel()
    {
        QTemporaryDir tmp;
        QString error;
        Document::File source;
        const auto red = blankPage({{"size", "a8"}, {"bg", "red"}});
        const auto blue = blankPage({{"size", "a8"}, {"bg", "blue"}});
        QVERIFY(Document::create(source, tmp.filePath("Bài 3.folio"), red, error));
        for (int i = 1; i < 3; ++i)
            QVERIFY(Document::insert(source, i, red, error));
        Output::Batch job{Output::collect({source.path}), tmp.path(), "png"};
        job.sources[0].pages = {0, 2};
        job.sources[0].live = blue;
        job.sources[0].current = 0;
        bool changed = false;
        const auto report = Output::run(job, [&](int done, const QString &) {
            if (!changed && done == 1)
                changed = Document::save(source, 2, blue, error);
            return true;
        });
        QVERIFY2(changed, qPrintable(error));
        QCOMPARE(report.errors, QStringList());
        QCOMPARE(report.written.size(), 2);
        const auto first = tmp.filePath("Bài 3/Bài 3-001.png");
        const auto last = tmp.filePath("Bài 3/Bài 3-003.png");
        QCOMPARE(report.written, QStringList({first, last}));
        QCOMPARE(QImage(first).pixelColor(10, 10), QColor(Qt::blue));
        QCOMPARE(QImage(last).pixelColor(10, 10), QColor(Qt::red));

        job.sources[0].file = source;
        job.collision = Output::Replace;
        const auto canceled = Output::run(job, [](int done, const QString &) { return done < 2; });
        QVERIFY(canceled.canceled);
        QCOMPARE(canceled.written, QStringList{first});
        QCOMPARE(QImage(last).pixelColor(10, 10), QColor(Qt::red));
        QVERIFY(QDir(tmp.filePath("Bài 3")).entryList({".folio-*"}, QDir::Dirs | QDir::Hidden).isEmpty());
    }

#ifdef Q_OS_LINUX
    void failedWritePreservesOriginal()
    {
        QTemporaryDir tmp;
        QFile old(tmp.filePath("Existing.pdf"));
        QVERIFY(old.open(QFile::WriteOnly));
        QCOMPARE(old.write("old PDF"), 7);
        old.close();
        Output::Source draft;
        draft.current = 0;
        draft.live = blankPage({{"size", "a8"}});
        draft.name = "Existing";
        draft.pages = {0};
        Output::Batch job{{draft}, tmp.path()};
        job.collision = Output::Replace;
        // Reproduce a short write in this test process without filling the host drive.
        rlimit limit;
        QCOMPARE(getrlimit(RLIMIT_FSIZE, &limit), 0);
        const auto handler = std::signal(SIGXFSZ, SIG_IGN);
        const auto restore = qScopeGuard([&] {
            setrlimit(RLIMIT_FSIZE, &limit);
            std::signal(SIGXFSZ, handler);
        });
        const rlimit small{1024, limit.rlim_max};
        QCOMPARE(setrlimit(RLIMIT_FSIZE, &small), 0);
        const auto report = Output::run(job);
        QCOMPARE(report.errors.size(), 1);
        QVERIFY(report.written.isEmpty());
        QVERIFY(old.open(QFile::ReadOnly));
        QCOMPARE(old.readAll(), QByteArray("old PDF"));
        QVERIFY(QDir(tmp.path()).entryList({".folio-*"}, QDir::Dirs | QDir::Hidden).isEmpty());
    }
#endif

    void partialBatchAndMergedFailure()
    {
        QTemporaryDir tmp;
        QDir root(tmp.path());
        QVERIFY(root.mkpath("One/Week"));
        QVERIFY(root.mkpath("Two/Week"));
        const auto page = blankPage({{"size", "a8"}});
        Document::File file;
        QString error;
        for (const auto dir : {"One", "Two"})
            QVERIFY(Document::create(file, tmp.filePath(QString(dir) + "/Week/Lesson.folio"), page, error));
        const auto broken = tmp.filePath("Missing.folio");
        QVERIFY(QFile(broken).open(QFile::WriteOnly));
        Output::Batch job{Output::collect({tmp.path()}), tmp.path()};
        const auto report = Output::run(job);
        QCOMPARE(report.written, QStringList({tmp.filePath("One/Week/Lesson.pdf"), tmp.filePath("Two/Week/Lesson.pdf")}));
        QCOMPARE(report.errors.size(), 1);
        QCOMPARE(report.failed.size(), 1);

        job.mergedName = "All";
        job.collision = Output::Replace;
        QFile old(tmp.filePath("All.pdf"));
        QVERIFY(old.open(QFile::WriteOnly));
        QCOMPARE(old.write("original"), 8);
        old.close();
        auto merge = Output::run(job);
        QCOMPARE(merge.failed.size(), 3);
        QVERIFY(merge.written.isEmpty());
        QVERIFY(old.open(QFile::ReadOnly));
        QCOMPARE(old.readAll(), QByteArray("original"));
        old.close();
        QVERIFY(QFile::remove(broken));
        QVERIFY(Document::create(file, broken, page, error));
        for (auto &item : merge.failed)
            item.refresh();
        job.sources = merge.failed;
        QCOMPARE(Output::run(job).written, QStringList{old.fileName()});
#ifdef QT_PDF_LIB
        QPdfDocument pdf(nullptr);
        QCOMPARE(pdf.load(old.fileName()), QPdfDocument::Error::None);
        QCOMPARE(pdf.pageCount(), 3);
#endif
        job.sources = report.failed;
        job.sources.first().refresh();
        job.mergedName.clear();
        QCOMPARE(Output::run(job).written, QStringList{tmp.filePath("Missing.pdf")});
    }

    void editableCopyRebuildsCurrentAssets()
    {
        QTemporaryDir tmp;
        auto page = blankPage({{"size", "a8"}, {"private", "old content"}});
        page.metadata += Png::chunk("sINK", "old content") + Png::chunk("wcOl", "old content") + Png::chunk("wcRs", "old content");
        auto bytes = solidPng(Qt::red);
        bytes.insert(bytes.size() - 12, Png::chunk("sINK", "old content"));
        const auto photo = QString::fromLatin1("data:image/png;base64," + bytes.toBase64());
        QVERIFY(makeObject(page.strokes[1], {{"x", 10}, {"y", 10}, {"w", 210}, {"h", 160}, {"data", photo}}));
        QVERIFY(makeObject(page.strokes[2], {{"txt", "Việt"}, {"x", 20}, {"y", 70}, {"size", 36}, {"color", "blue"},
                                             {"unknown", "old content"}}));
        page.strokes[3].append({20, 20}, 2);
        page.strokes[3].append({100, 20}, 2);
        Document::File source;
        source.metadata["name"] = "old content";
        QString error;
        QVERIFY(Document::create(source, tmp.filePath("Original.folio"), page, error));
        QVERIFY(Document::insert(source, 1, page, error));
        Output::Batch job{Output::collect({source.path}), tmp.path(), "folio"};
        job.sources[0].name = "Shared";
        const auto result = Output::run(job);
        QCOMPARE(result.errors, QStringList());
        QCOMPARE(result.written.size(), 1);
        QFile file(result.written.first());
        QVERIFY(file.open(QFile::ReadOnly));
        QVERIFY(!file.readAll().contains("old content"));
        file.close();
        Document::File clean;
        QVERIFY(Document::open(clean, file.fileName(), error));
        QVERIFY(clean.id != source.id);
        QCOMPARE(clean.pages.size(), 2);
        Page out;
        QVERIFY(Document::load(clean, 1, out, error));
        QCOMPARE(Output::flatten(out), Output::flatten(page));
        QVERIFY(out.metadata.isEmpty());
        QCOMPARE(out.strokes[2].object["txt"].toString(), "Việt");
        QCOMPARE(out.strokes[3].samples.size(), 2);
        const auto data = out.strokes[1].object["data"].toString().section(',', 1).toLatin1();
        QVERIFY(!QByteArray::fromBase64(data).contains("old content"));
        out.strokes.remove(3);
        QVERIFY(Document::save(clean, 1, out, error));
        QVERIFY(Document::load(source, 1, out, error));
        QCOMPARE(out.strokes.size(), 3);
        QVERIFY(out.metadata.contains("old content"));
    }

    void paperOptions()
    {
        const auto page = blankPage({{"size", "a8"}, {"bg", "yellow"}});
        QCOMPARE(Output::flatten(page), page.background.convertToFormat(QImage::Format_RGB32));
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
        QVERIFY(makeObject(page.strokes[7], {{"txt", "invisible"}, {"x", 50}, {"y", 710}, {"size", 48}, {"color", "white"}}));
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
        QVERIFY(!text.contains("invisible"));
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

    void pdfReusesOnlyMatchingRuleColors()
    {
        QTemporaryDir tmp;
        const auto path = tmp.filePath("rules.pdf");
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        const QStringList colors{"#fff2dd", "#fff2dd", "#223344"};
        QCOMPARE(Output::pdf(file, colors.size(), [&](int i, Page &page) {
            page = blankPage({{"size", "a8"}, {"template", "blank"}, {"borderLines", false}, {"bg", colors[i]}});
            return QString{};
        }), QString());
        file.close();
#ifdef QT_PDF_LIB
        QPdfDocument pdf(nullptr);
        QCOMPARE(pdf.load(path), QPdfDocument::Error::None);
        QCOMPARE(pdf.pageCount(), colors.size());
        for (int i = 0; i < colors.size(); ++i)
            QCOMPARE(pdf.render(i, {100, 100}).pixelColor(50, 50), QColor(colors[i]));
#endif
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
