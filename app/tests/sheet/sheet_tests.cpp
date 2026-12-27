#include "sheet/writingsheet.h"
#include "sheet/pages/preview.h"
#include "page/format/codec.h"
#include "page/paper/paper.h"
#include "sharing/output/export.h"

#include <QClipboard>
#include <QGuiApplication>
#include <QMimeData>
#include <QQuickWindow>
#include <QtTest>

class SheetTests : public QObject {
    Q_OBJECT

private slots:
    void initTestCase()
    {
        Canvas::configureSurface();
    }

    void savingOnlyInvalidatesTheEditedPage()
    {
        QTemporaryDir tmp;
        Document::File file;
        QString reason;
        auto page = blankPage({{"size", "a8"}});
        QVERIFY(Document::create(file, tmp.filePath("pages.folio"), page, reason));
        QVERIFY(Document::insert(file, 1, page, reason));
        WritingSheet ink;
        QVERIFY(ink.openDocument(file.path));
        QVERIFY(PagePreview::load(ink.file(), 1, page, reason));
        const auto decoded = PagePreview::decodedCount();
        QVERIFY(ink.putText(0, {10, 10}, {{"txt", "saved"}, {"size", 18}}).isEmpty());
        QVERIFY(ink.goTo(1));
        QCOMPARE(PagePreview::decodedCount(), decoded);
        QVERIFY(ink.sheet().strokes.empty());
        QVERIFY(ink.goTo(0));
        QCOMPARE(PagePreview::decodedCount(), decoded);
        QCOMPARE(ink.sheet().strokes.size(), 1);
        QCOMPARE(ink.sheet().strokes.first().object["txt"].toString(), "saved");

        // An external transaction cannot inherit our cached second page.
        auto other = ink.file();
        QVERIFY(Document::save(other, 1, ink.sheet(), reason));
        QVERIFY(!ink.goTo(1));
        QCOMPARE(ink.pageIndex(), 0);
        QVERIFY(ink.reload());
        QVERIFY(ink.goTo(1));
        QCOMPARE(ink.sheet().strokes.size(), 1);
    }

    void retryIncludesInkFromBothSidesOfAFailedSave()
    {
        QTemporaryDir tmp;
        QQuickWindow window;
        WritingSheet ink(window.contentItem());
        window.resize(400, 400);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        const auto path = tmp.filePath("retry.folio");
        const auto offline = path + ".offline";
        QVERIFY(ink.saveAs(QUrl::fromLocalFile(path)));
        auto dot = [&](int x) { QTest::mouseClick(&window, Qt::LeftButton, {}, {x, 100}); };
        dot(80);
        QVERIFY(ink.save());
        dot(100);
        QVERIFY(QFile::rename(path, offline));
        QVERIFY(!ink.save());
        dot(120);
        QVERIFY(QFile::rename(offline, path));
        QVERIFY2(ink.save(), qPrintable(ink.error()));
        Page page;
        QString error;
        QVERIFY(Document::load(ink.file(), 0, page, error));
        QCOMPARE(page.strokes.size(), 3);
        ink.undo();
        QVERIFY(ink.save());
        QVERIFY(Document::load(ink.file(), 0, page, error));
        QCOMPARE(page.strokes.size(), 2);
        ink.redo();
        QVERIFY(ink.save());
        QVERIFY(Document::load(ink.file(), 0, page, error));
        QCOMPARE(page.strokes.keys(), ink.sheet().strokes.keys());
        QCOMPARE(page.strokes.last().samples.first().point, QPointF(120, 100));
    }

    void untrackedReplacementUsesAFullSnapshot()
    {
        QTemporaryDir tmp;
        auto page = blankPage({{"size", "a8"}});
        page.strokes[8].appendExact({22, 40}, 1);
        Document::File file;
        QString reason;
        QVERIFY(Document::create(file, tmp.filePath("replace.folio"), page, reason));
        WritingSheet ink;
        QVERIFY(ink.openDocument(file.path));
        page.strokes[8].color = Qt::red;
        ink.loadPage(page);
        QVERIFY(ink.putText(0, {50, 50}, {{"txt", "update"}, {"size", 16}}).isEmpty());
        QVERIFY(ink.save());
        QVERIFY(Document::load(ink.file(), 0, page, reason));
        QCOMPARE(page.strokes[8].color, QColor(Qt::red));
    }

    void mixedPageSurvivesEditingAndExchange()
    {
        QTemporaryDir tmp;
        WritingSheet sheet;
        sheet.setTool(Canvas::Text);
        const QJsonObject style{{"txt", "Tiếng Việt"}, {"size", 55}, {"italic", true}};
        QVERIFY(sheet.putText(0, {80, 60}, style).isEmpty());
        QVERIFY(sheet.modified());
        const auto &items = sheet.sheet().strokes;
        auto edit = style;
        edit["txt"] = "Đã sửa";
        QVERIFY(sheet.putText(items.firstKey(), {80, 60}, edit).isEmpty());
        sheet.undo();
        QCOMPARE(items.first().object["txt"].toString(), "Tiếng Việt");
        sheet.redo();
        QCOMPARE(items.first().object["txt"].toString(), "Đã sửa");
        const auto path = tmp.filePath("picture.png");
        const auto url = QUrl::fromLocalFile(path);
        QVERIFY(!sheet.insertPicture(url, {130, 74}).isEmpty());
        QImage image(600, 300, QImage::Format_RGB32);
        image.fill(Qt::yellow);
        QVERIFY(image.save(path));
        QVERIFY(sheet.insertPicture(url, {130, 74}).isEmpty());
        QVERIFY(sheet.hasSelection());
        const auto old = items.last().bounds;
        QVERIFY(sheet.resizeSelection(0.8).isEmpty());
        const auto smaller = items.last().bounds;
        QCOMPARE(smaller.size(), old.size() * 0.8);
        sheet.undo();
        QCOMPARE(items.last().bounds, old);
        sheet.redo();
        QVERIFY(sheet.createLibrary(QUrl::fromLocalFile(tmp.path()), "Mixed"));
        const auto archive = QUrl::fromLocalFile(tmp.filePath("mixed.wcanvas"));
        QVERIFY(sheet.exportNote(archive));
        QVERIFY(sheet.importNote(archive));
        QVERIFY(!sheet.flattened());
        QCOMPARE(items.size(), 2);
        QCOMPARE(items.first().bounds, smaller);
        QCOMPARE(items.first().picture.pixelColor(1, 1), QColor(Qt::yellow));
        QCOMPARE(items.last().object["txt"].toString(), "Đã sửa");
    }

    void exportFromTemporaryAndSavedSheets()
    {
        QTemporaryDir tmp;
        WritingSheet sheet;
        const auto png = QUrl::fromLocalFile(tmp.filePath("page.png"));
        const auto pdf = QUrl::fromLocalFile(tmp.filePath("note.pdf"));
        QVERIFY(!sheet.exportFile(pdf, "pdf"));
        QVERIFY(sheet.exportFile(png, "png"));
        QTRY_VERIFY(!sheet.busy());
        QVERIFY(!QImage(png.toLocalFile()).isNull());
        QVERIFY(sheet.createLibrary(QUrl::fromLocalFile(tmp.path()), "Demo"));
        const auto reserved = QUrl::fromLocalFile(sheet.folder() + "/Scribble/2-1.png");
        QVERIFY(!sheet.exportFile(reserved, "png"));
        QVERIFY(!sheet.exportNote(reserved));
        sheet.setTool(Canvas::Text);
        QVERIFY(sheet.putText(0, {80, 60}, {{"txt", "Ghi chú"}, {"size", 55}}).isEmpty());
        const auto wrong = QUrl::fromLocalFile(tmp.filePath("wrong.jpg"));
        QVERIFY(!sheet.exportFile(wrong, "pdf"));
        QVERIFY(!QFileInfo::exists(wrong.toLocalFile()));
        QVERIFY(!sheet.busy());
        QVERIFY(sheet.exportFile(pdf, "pdf"));
        QTRY_VERIFY(!sheet.busy());
        QVERIFY2(sheet.error().isEmpty(), qPrintable(sheet.error()));
        QVERIFY(!sheet.modified());
        QVERIFY(QFileInfo(pdf.toLocalFile()).size() > 0);
    }

    void shareUnsavedPage()
    {
        if (QGuiApplication::platformName() != "offscreen")
            QSKIP("Only exercise the isolated offscreen clipboard.");
        WritingSheet sheet;
        auto page = blankPage({{"size", "a8"}, {"template", "blank"}});
        page.background.setText("Comment", "private");
        page.metadata = "sINK-private";
        sheet.loadPage(page);
        sheet.setTool(Canvas::Text);
        QVERIFY(sheet.putText(0, {20, 30}, {{"txt", "Việt"}, {"size", 40}}).isEmpty());
        QVERIFY(sheet.modified());
        const auto expected = Output::flatten(sheet.sheet());
        QVERIFY(expected != page.background);
        QTemporaryDir tmp;
        const auto jpeg = tmp.filePath("page.JpEg");
        QSignalSpy done(&sheet, &WritingSheet::outputFinished);
        QVERIFY(!sheet.exportFile(QUrl::fromLocalFile(jpeg), "png"));
        QVERIFY(!sheet.exportFile(QUrl::fromLocalFile(tmp.filePath("other.png")), "jpg"));
        QVERIFY(!sheet.busy());
        QVERIFY(!QFileInfo::exists(jpeg));
        QVERIFY(!QFileInfo::exists(tmp.filePath("other.png")));
        QVERIFY(sheet.exportFile(QUrl::fromLocalFile(jpeg), "jpg"));
        QVERIFY(!sheet.copyPage());
        QTRY_COMPARE(done.size(), 1);
        QVERIFY2(sheet.error().isEmpty(), qPrintable(sheet.error()));
        QCOMPARE(QImage(jpeg).size(), expected.size());
        auto *clipboard = QGuiApplication::clipboard();
        clipboard->setText("old");
        QVERIFY(sheet.copyPage());
        QTRY_COMPARE(done.size(), 2);
        QVERIFY(done.last().at(1).toBool());
        QCOMPARE(clipboard->image(), expected);
        QVERIFY(clipboard->image().textKeys().isEmpty());
        QVERIFY(!clipboard->mimeData()->hasText());
        QVERIFY(sheet.modified() && sheet.canUndo());
        sheet.loadPage({});
        QVERIFY(sheet.copyPage());
        QTRY_COMPARE(done.size(), 3);
        QVERIFY(!done.last().at(1).toBool());
        QVERIFY(!sheet.error().isEmpty());
        QCOMPARE(clipboard->image(), expected);
    }

    void importOnlyEditsTheNativeCopy()
    {
        QTemporaryDir tmp;
        const auto old = tmp.filePath("Older library");
        QVERIFY(QDir().mkpath(old + "/Scribble"));
        const QByteArray index = R"({"version":1,"nextId":4,"items":[
            {"id":1,"name":"My Notes","type":"folder","parent":0},
            {"id":2,"name":"Đại học","type":"folder","parent":1},
            {"id":3,"name":"Vở","type":"note","parent":2,
             "note":{"pages":[{"file":"Vở#01.png"},{}],"currentPage":0}}]})";
        auto page = blankPage({{"size", "a8"}});
        page.strokes[1].append({100, 100}, 1.0);
        QString error;
        const auto png = exchangePng(writePage(page, error));
        QVERIFY2(!png.isEmpty(), qPrintable(error));
        QFile original(old + "/Scribble/Vở#01.png"), tree(old + "/index.json");
        QVERIFY(tree.open(QIODevice::WriteOnly));
        QCOMPARE(tree.write(index), index.size());
        tree.close();
        QVERIFY(original.open(QIODevice::WriteOnly));
        QCOMPARE(original.write(png), png.size());
        original.close();

        QQuickWindow window;
        WritingSheet ink(window.contentItem());
        window.resize(400, 400);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QVERIFY2(ink.importLibrary(QUrl::fromLocalFile(old), QUrl::fromLocalFile(tmp.path())), qPrintable(ink.error()));
        QCOMPARE(ink.titles(), QStringList{"Đại học / Vở"});
        QCOMPARE(ink.sheet().strokes.size(), 1);
        ink.setTool(2);
        QTest::mouseClick(&window, Qt::LeftButton, Qt::NoModifier, {100, 100});
        QCOMPARE(ink.sheet().strokes.size(), 0);
        QVERIFY(ink.select(0, 1));
        QVERIFY(ink.select(0, 0));
        QCOMPARE(ink.sheet().strokes.size(), 0);
        QVERIFY(tree.open(QIODevice::ReadOnly));
        QCOMPARE(tree.readAll(), index);
        QVERIFY(original.open(QIODevice::ReadOnly));
        QCOMPARE(original.readAll(), png);
    }

    void failedWriteRetainsThePageAndCanRetry()
    {
        QTemporaryDir tmp;
        QQuickWindow window;
        WritingSheet ink(window.contentItem());
        window.resize(400, 400);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QVERIFY(ink.createLibrary(QUrl::fromLocalFile(tmp.path()), "A"));
        QTest::mouseClick(&window, Qt::LeftButton, Qt::NoModifier, {80, 120});
        QVERIFY(ink.modified());
        const auto folder = ink.folder() + "/Scribble";
        QVERIFY(QDir().rename(folder, folder + ".offline"));
        QVERIFY(!ink.addPage());
        QVERIFY(ink.modified());
        QVERIFY(!ink.error().isEmpty());
        QCOMPARE(ink.sheet().strokes.size(), 1);
        QCOMPARE(ink.pageCount(), 1);
        QVERIFY(QDir().rename(folder + ".offline", folder));
        QVERIFY2(ink.save(), qPrintable(ink.error()));
        QVERIFY(!ink.modified());
        QVERIFY(ink.error().isEmpty());
        QVERIFY(!QImage(folder + "/2-1.png").isNull());
    }

    void paperChangesSurviveSwitchingAndProtectInk()
    {
        QTemporaryDir dir;
        WritingSheet sheet;
        QJsonObject paper{{"template", "music"}, {"orientation", "landscape"}, {"size", "a5"},
                          {"borderLines", false}, {"bg", "#FF223344"}};
        QVERIFY(sheet.setPaper(paper, {}).isEmpty());
        QVERIFY(sheet.modified());
        QCOMPARE(sheet.sheet().background.size(), QSize(2432, 1714));
        const auto original = sheet.sheet().background.cacheKey();
        QVERIFY(sheet.setPaper(paper, {}).isEmpty());
        QCOMPARE(sheet.sheet().background.cacheKey(), original);
        QVERIFY(sheet.putText(0, {455, 60}, {{"txt", "Trang"}, {"size", 45}}).isEmpty());
        auto small = paper;
        small["size"] = "a8";
        QVERIFY(!sheet.setPaper(small, {}).isEmpty());
        QCOMPARE(sheet.sheet().paper, paper);
        sheet.undo();
        QVERIFY(sheet.setPaper(small, {}).isEmpty());
        QVERIFY(!sheet.canRedo());
        sheet.undo();
        QCOMPARE(sheet.sheet().paper, paper);
        sheet.undo();
        QVERIFY(sheet.sheet().paper.isEmpty());
        sheet.redo();
        QVERIFY(sheet.putText(0, {455, 60}, {{"txt", "Trang"}, {"size", 45}}).isEmpty());
        QVERIFY(sheet.createLibrary(QUrl::fromLocalFile(dir.path()), "Bài học"));
        QVERIFY(sheet.addPage());
        QVERIFY(sheet.select(0, 0));
        QCOMPARE(sheet.sheet().paper, paper);
        QCOMPARE(sheet.sheet().background.pixelColor(12, 13), QColor("#223344"));
        QCOMPARE(sheet.sheet().strokes.first().object["txt"].toString(), "Trang");
        auto changed = paper;
        changed["template"] = "custom";
        QVERIFY(!sheet.setPaper(changed, QUrl::fromLocalFile(dir.filePath("missing.png"))).isEmpty());
        QCOMPARE(sheet.sheet().paper, paper);
        const auto path = dir.filePath("custom.png");
        QImage picture(100, 100, QImage::Format_RGB32);
        picture.fill(Qt::blue);
        QVERIFY(picture.save(path));
        QVERIFY(sheet.setPaper(changed, QUrl::fromLocalFile(path)).isEmpty());
        QVERIFY(sheet.select(0, 1));
        QVERIFY(sheet.select(0, 0));
        QCOMPARE(sheet.sheet().background.pixelColor(20, 20), QColor(Qt::blue));
        QCOMPARE(sheet.sheet().strokes.size(), 1);
        QVERIFY(sheet.setPaper(paper, {}).isEmpty());
        QVERIFY(sheet.sheet().raster.isEmpty());
        sheet.undo();
        QCOMPARE(sheet.sheet().background.pixelColor(20, 20), QColor(Qt::blue));
        sheet.redo();
        QCOMPARE(sheet.sheet().background.pixelColor(20, 20), QColor("#223344"));
    }
};

QTEST_MAIN(SheetTests)
#include "sheet_tests.moc"
