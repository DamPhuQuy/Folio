#include "sheet/writingsheet.h"
#include "sheet/pages/preview.h"
#include "page/format/codec.h"
#include "page/objects/objects.h"
#include "page/paper/paper.h"
#include "sharing/output/export.h"

#include <QBuffer>
#include <QClipboard>
#include <QGuiApplication>
#include <QMimeData>
#include <QQuickWindow>
#include <QtTest>
#include <new>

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
        sheet.loadPage(blankPage());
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
        const auto board = QUrl::fromLocalFile(tmp.filePath("board.pdf"));
        QVERIFY(sheet.putText(0, {-2500, 3700}, {{"txt", "Biểu đồ"}, {"size", 52}}).isEmpty());
        QVERIFY(sheet.exportFile(board, "pdf"));
        QTRY_VERIFY(!sheet.busy());
        QVERIFY2(sheet.error().isEmpty(), qPrintable(sheet.error()));
        QVERIFY(QFileInfo(board.toLocalFile()).size() > 0);
        QVERIFY(sheet.newDocument(true));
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

    void selectionClipboard()
    {
        if (QGuiApplication::platformName() != "offscreen" && qgetenv("FOLIO_TEST_CLIPBOARD") != "1")
            QSKIP("Requires an isolated clipboard.");
        QTemporaryDir tmp;
        QQuickWindow window;
        WritingSheet ink(window.contentItem());
        auto page = blankPage({{"size", "a7"}});
        page.strokes[8].appendExact({50, 60}, 2, 0.25);
        page.strokes[8].appendExact({110, 70}, 3, 0.8);
        page.strokes[8].color = QColor(200, 100, 20, 64);
        QVERIFY(makeObject(page.strokes[16], {{"txt", "Tiếng Việt"}, {"x", 80}, {"y", 240},
                                              {"size", 28}, {"color", "#102030"}}));
        ink.loadPage(page);
        QVERIFY(ink.saveAs(QUrl::fromLocalFile(tmp.filePath("source.folio"))));
        window.resize(400, 400);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        ink.setTool(Canvas::Select);
        QTest::mousePress(&window, Qt::LeftButton, {}, {10, 10});
        QTest::mouseRelease(&window, Qt::LeftButton, {}, {250, 200});
        QVERIFY(ink.copySelection());
        QVERIFY(!ink.modified() && !ink.canUndo());
        const auto copy = ink.copiedSelection();
        QCOMPARE(copy.keys(), page.strokes.keys());
        QCOMPARE(copy[8].color, page.strokes[8].color);
        QCOMPARE(copy[8].samples.last().pressure, 0.8);
        QCOMPARE(copy[8].samples.last().radius, 3.);
        QCOMPARE(copy[16].object, page.strokes[16].object);
        QCOMPARE(copy[16].picture, page.strokes[16].picture);
        auto *clipboard = QGuiApplication::clipboard();
        QCOMPARE(clipboard->mimeData()->formats(), QStringList{"image/png"});
        const auto png = clipboard->mimeData()->data("image/png");
        QVERIFY(!QImage::fromData(png, "PNG").isNull());
        auto *same = new QMimeData;
        same->setData("image/png", png);
        clipboard->setMimeData(same);
        QVERIFY(ink.copiedSelection().isEmpty());
        QVERIFY(ink.copySelection());
        QVERIFY(ink.copyPage());
        QTRY_VERIFY(!ink.busy());
        QVERIFY(ink.copiedSelection().isEmpty());
        const auto full = Output::flatten(page);
        QCOMPARE(QImage::fromData(clipboard->mimeData()->data("image/png"), "PNG").convertToFormat(full.format()), full);
        if (QGuiApplication::platformName().startsWith("wayland"))
            QCOMPARE(clipboard->mimeData()->formats(), QStringList{"image/png"});
        else
            QCOMPARE(clipboard->image(), full);
        QVERIFY(ink.copySelection());
        QVERIFY(ink.newDocument());
        QCOMPARE(ink.copiedSelection().keys(), copy.keys());
        auto *external = new QMimeData;
        external->setData("image/png", png);
        clipboard->setMimeData(external);
        QVERIFY(ink.pasteAt({100, 100}).isEmpty());
        QCOMPARE(ink.sheet().strokes.size(), 1);
        QVERIFY(ink.sheet().strokes.first().isImage());
        clipboard->setText("outside");
        QVERIFY(ink.copiedSelection().isEmpty());
        QVERIFY(!ink.pasteAt({100, 100}).isEmpty());
        ink.setVisible(false);
        WritingSheet other(window.contentItem());
        QVERIFY(other.openDocument(tmp.filePath("source.folio")));
        QVERIFY(other.readOnly());
        other.setTool(Canvas::Select);
        QTest::mouseClick(&window, Qt::LeftButton, {}, {50, 60});
        QVERIFY(other.copySelection());
        QCOMPARE(other.copiedSelection().keys(), QList<int>{8});
        QVERIFY(!other.cutSelection());
        QVERIFY(!other.deleteSelection());
        QVERIFY(!other.insertPicture({}, {100, 100}).isEmpty());
        QVERIFY(!other.pasteAt({100, 100}).isEmpty());
        QCOMPARE(other.sheet().strokes.keys(), copy.keys());
        QVERIFY(!other.modified() && !other.canUndo());
    }

    void failedPasteAllocationKeepsPageAndHistory()
    {
        if (QGuiApplication::platformName() != "offscreen" && !qEnvironmentVariableIsSet("FOLIO_TEST_CLIPBOARD"))
            QSKIP("Requires an isolated clipboard.");
        struct NoMemory : WritingSheet {
            QString record(const PageEdit &) override { throw std::bad_alloc(); }
        } ink;
        auto page = blankPage({{"size", "a8"}});
        page.strokes[8].appendExact({27, 50}, 2);
        ink.loadPage(page);
        QImage external(16, 16, QImage::Format_RGB32);
        external.fill(Qt::red);
        QGuiApplication::clipboard()->setImage(external);
        const auto cost = ink.historyBytes();
        QSignalSpy edits(&ink, &Canvas::editApplied);
        QVERIFY(ink.pasteAt({50, 50}).contains("memory"));
        QCOMPARE(ink.sheet().strokes.keys(), page.strokes.keys());
        QCOMPARE(ink.historyBytes(), cost);
        QVERIFY(!ink.canUndo() && !ink.modified() && !ink.hasSelection());
        QVERIFY(edits.isEmpty());
    }

    void editableGroupPaste()
    {
        if (QGuiApplication::platformName() != "offscreen" && !qEnvironmentVariableIsSet("FOLIO_TEST_CLIPBOARD"))
            QSKIP("Requires an isolated clipboard.");
        QTemporaryDir tmp;
        QQuickWindow window;
        WritingSheet ink(window.contentItem());
        auto page = blankPage({{"size", "a7"}});
        QBuffer png;
        QVERIFY(png.open(QIODevice::WriteOnly));
        QVERIFY(page.background.copy(0, 0, 8, 8).save(&png, "PNG"));
        const auto image = QString::fromLatin1("data:image/png;base64," + png.data().toBase64());
        QVERIFY(makeObject(page.strokes[8], {{"x", 60}, {"y", 60}, {"w", 90}, {"h", 80}, {"data", image}}));
        page.strokes[16].appendExact({50, 60}, 2, 0.25);
        page.strokes[16].appendExact({270, 70}, 3, 0.8);
        page.strokes[16].pencil = true;
        page.strokes[24].appendExact({70, 80}, 5);
        page.strokes[24].appendExact({120, 80}, 5);
        page.strokes[24].color = QColor(200, 100, 20, 64);
        page.strokes[32].object = {{"kind", "line"}, {"fill", false}};
        page.strokes[32].appendExact({100, 130}, 1);
        page.strokes[32].appendExact({125, 150}, 1);
        QVERIFY(makeObject(page.strokes[40], {{"txt", "Tiếng Việt"}, {"x", 80}, {"y", 260},
                                              {"size", 28}, {"color", "#102030"}}));
        ink.loadPage(page);
        QVERIFY(ink.saveAs(QUrl::fromLocalFile(tmp.filePath("source.folio"))));
        window.resize(400, 400);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        ink.setTool(Canvas::Select);
        QTest::mousePress(&window, Qt::LeftButton, {}, {10, 10});
        QTest::mouseRelease(&window, Qt::LeftButton, {}, {285, 170});
        QVERIFY2(ink.copySelection(), qPrintable(ink.error()));
        QCOMPARE(ink.copiedSelection().keys(), page.strokes.keys());
        QSignalSpy scaled(&ink, &WritingSheet::pasteScaled);
        QSignalSpy edits(&ink, &Canvas::editApplied);
        QVERIFY(ink.pasteAt({1, 1}).isEmpty());
        QCOMPARE(edits.size(), 1);
        QCOMPARE(scaled.size(), 0);
        QCOMPARE(ink.sheet().strokes.size(), 10);
        QCOMPARE(ink.selectionRect().topLeft(), QPointF(-3, -3));
        QCOMPARE(ink.sheet().strokes[56].samples.last().radius, 3.);
        QCOMPARE(ink.sheet().strokes[56].bounds.size(), page.strokes[16].bounds.size());
        QCOMPARE(ink.sheet().strokes[16].bounds, page.strokes[16].bounds);
        ink.undo();
        QCOMPARE(ink.sheet().strokes.keys(), page.strokes.keys());
        QVERIFY(!ink.canUndo());
        QTest::mousePress(&window, Qt::LeftButton, {}, {10, 10});
        QTest::mouseRelease(&window, Qt::LeftButton, {}, {285, 170});
        QVERIFY(ink.groupSelection(true).isEmpty());
        QVERIFY(ink.lockSelection(true).isEmpty());
        ink.clearSelection();
        QTest::mouseClick(&window, Qt::LeftButton, {}, {35, 35});
        QVERIFY(ink.selectionLocked());
        QGuiApplication::clipboard()->setText("keep");
        QVERIFY(!ink.cutSelection());
        QCOMPARE(QGuiApplication::clipboard()->text(), "keep");
        QVERIFY(ink.copySelection());
        QCOMPARE(ink.copiedSelection().size(), 5);
        QVERIFY(ink.pasteAt({170, 230}).isEmpty());
        QVERIFY(ink.selectionLocked() && ink.canUngroup());
        const auto &all = ink.sheet().strokes;
        QCOMPARE(all.size(), 10);
        QVERIFY(all[8].links.group != all[48].links.group);
        QVERIFY(ink.lockSelection(false).isEmpty());
        for (const auto &[id, s] : all.asKeyValueRange())
            QCOMPARE(s.links.locked, id <= 40);
        for (int i = 0; i < 4; ++i)
            ink.undo();
        QVERIFY(!ink.canUndo());
        ink.setLassoMode(true);
        QTest::mousePress(&window, Qt::LeftButton, {}, {10, 10});
        for (auto pos : {QPoint(285, 10), QPoint(285, 170), QPoint(10, 170)})
            QTest::mouseMove(&window, pos);
        QTest::mouseRelease(&window, Qt::LeftButton, {}, {10, 10});
        QVERIFY(ink.copySelection());
        QCOMPARE(ink.copiedSelection().keys(), page.strokes.keys());
        QVERIFY(ink.newDocument());
        auto small = blankPage({{"size", "a8"}});
        small.strokes[17].appendExact({10, 10}, 1);
        ink.loadPage(small);
        QVERIFY(ink.saveAs(QUrl::fromLocalFile(tmp.filePath("target.folio"))));
        const auto issue = ink.pasteAt({200, 140});
        QVERIFY2(issue.isEmpty(), qPrintable(issue));
        QCOMPARE(scaled.size(), 1);
        const auto factor = scaled.first().first().toDouble();
        QVERIFY(factor > 0 && factor < 1);
        QVERIFY(ink.hasSelection() && ink.tool() == Canvas::Select);
        const auto pasted = ink.sheet().strokes;
        QCOMPARE(pasted.keys(), QList<int>({17, 25, 33, 41, 49, 57}));
        QCOMPARE(pasted[25].picture, page.strokes[8].picture);
        QCOMPARE(pasted[33].samples.last().pressure, 0.8);
        QCOMPARE(pasted[33].samples.last().radius, 3 * factor);
        QVERIFY(pasted[33].pencil);
        QCOMPARE(pasted[41].color, page.strokes[24].color);
        QCOMPARE(pasted[49].object, page.strokes[32].object);
        QCOMPARE(pasted[57].object["txt"], page.strokes[40].object["txt"]);
        QCOMPARE(pasted[57].object["size"].toDouble(), 28 * factor);
        QCOMPARE(ink.selectionRect().width(), ink.width() + 6);
        ink.undo();
        QCOMPARE(ink.sheet().strokes.keys(), small.strokes.keys());
        QVERIFY(!ink.canUndo());
        ink.redo();
        QCOMPARE(ink.sheet().strokes.keys(), pasted.keys());
        ink.setTool(Canvas::Eraser);
        const auto at = pasted[33].samples.last().point - QPointF(8, 0);
        QTest::mouseClick(&window, Qt::LeftButton, {}, at.toPoint());
        QCOMPARE(ink.sheet().strokes.size(), 5);
        QVERIFY(!ink.sheet().strokes.contains(33));
        auto text = pasted[57].object;
        text["txt"] = "Đã sửa";
        QVERIFY(ink.putText(57, pasted[57].bounds.topLeft(), text).isEmpty());
        QVERIFY(ink.activateTab(0));
        QCOMPARE(ink.sheet().strokes[40].object["txt"].toString(), "Tiếng Việt");
        QCOMPARE(ink.sheet().strokes.keys(), page.strokes.keys());
        QCOMPARE(ink.sheet().strokes[16].samples.last().pressure, 0.8);
        QVERIFY(ink.activateTab(1));
        QVERIFY(ink.reload());
        QCOMPARE(ink.sheet().strokes.keys(), QList<int>({17, 25, 41, 49, 57}));
        QCOMPARE(ink.sheet().strokes[25].bounds, pasted[25].bounds);
        QCOMPARE(ink.sheet().strokes[57].bounds.topLeft(), pasted[57].bounds.topLeft());
        QCOMPARE(ink.sheet().strokes[57].object["txt"].toString(), "Đã sửa");
        QCOMPARE(ink.copiedSelection()[40].object["txt"].toString(), "Tiếng Việt");
        QCOMPARE(ink.copiedSelection()[16].samples.last().point, QPointF(270, 70));
    }

    void cutAcrossPagesAndFailedPaste()
    {
        if (QGuiApplication::platformName() != "offscreen")
            QSKIP("Requires an isolated clipboard.");
        QTemporaryDir tmp;
        QQuickWindow window;
        WritingSheet ink(window.contentItem());
        auto page = blankPage({{"size", "a7"}});
        page.strokes[8].appendExact({80, 90}, 2);
        ink.loadPage(page);
        QVERIFY(ink.saveAs(QUrl::fromLocalFile(tmp.filePath("source.folio"))));
        QVERIFY(ink.addPage());
        QVERIFY(ink.goTo(0));
        window.resize(400, 400);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        ink.setTool(Canvas::Select);
        QTest::mouseClick(&window, Qt::LeftButton, {}, {80, 90});
        QVERIFY(ink.cutSelection());
        QVERIFY(ink.goTo(1));
        QVERIFY(ink.pasteAt({60, 75}).isEmpty());
        ink.undo();
        QVERIFY(ink.sheet().strokes.isEmpty());
        ink.undo();
        QCOMPARE(ink.pageIndex(), 0);
        QCOMPARE(ink.sheet().strokes.keys(), page.strokes.keys());
        ink.redo();
        QVERIFY(ink.sheet().strokes.isEmpty());
        ink.redo();
        QCOMPARE(ink.pageIndex(), 1);
        QCOMPARE(ink.sheet().strokes.first().samples.first().point, QPointF(60, 75));
        QTest::mouseClick(&window, Qt::LeftButton, {}, {60, 75});
        QVERIFY(ink.cutSelection());
        QVERIFY(ink.putText(0, {30, 30}, {{"txt", "Newer"}, {"size", 20}}).isEmpty());
        QVERIFY(ink.movePage(0));
        QVERIFY(ink.newDocument());
        page.strokes[1'000'000'000].appendExact({50, 50}, 2);
        ink.loadPage(page);
        const auto cost = ink.historyBytes();
        QVERIFY(!ink.pasteAt({50, 50}).isEmpty());
        QCOMPARE(ink.historyBytes(), cost);
        QCOMPARE(ink.sheet().strokes.keys(), page.strokes.keys());
        QVERIFY(!ink.modified() && !ink.canUndo() && ink.hasCutSource());
        QVERIFY(ink.returnToCut());
        QCOMPARE(ink.tabIndex(), 0);
        QCOMPARE(ink.pageIndex(), 0);
        QCOMPARE(ink.sheet().strokes.size(), 1);
        QCOMPARE(ink.sheet().strokes.first().object["txt"].toString(), "Newer");
        QCOMPARE(ink.historyBytes(), cost);
        QGuiApplication::clipboard()->setText("external");
        QVERIFY(!ink.hasCutSource());
    }

    void pasteInLibraryKeepsEditableInk()
    {
        if (QGuiApplication::platformName() != "offscreen")
            QSKIP("Requires an isolated clipboard.");
        QTemporaryDir tmp;
        QQuickWindow window;
        WritingSheet ink(window.contentItem());
        QVERIFY(ink.createLibrary(QUrl::fromLocalFile(tmp.path()), "Library paste"));
        window.resize(400, 400);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        ink.setTool(Canvas::Pen);
        QTest::mouseClick(&window, Qt::LeftButton, {}, {80, 90});
        ink.setTool(Canvas::Select);
        QTest::mouseClick(&window, Qt::LeftButton, {}, {80, 90});
        QVERIFY(ink.cutSelection());
        QVERIFY(ink.addPage());
        QVERIFY(ink.pasteAt({130, 145}).isEmpty());
        QVERIFY(ink.hasSelection());
        ink.undo();
        QVERIFY(ink.sheet().strokes.isEmpty());
        ink.redo();
        QVERIFY(ink.returnToCut());
        QCOMPARE(ink.pageIndex(), 0);
        QVERIFY(ink.sheet().strokes.isEmpty());
        QVERIFY(ink.select(0, 1));
        QCOMPARE(ink.sheet().strokes.size(), 1);
        QVERIFY(!ink.sheet().strokes.first().isImage());
        QCOMPARE(ink.sheet().strokes.first().samples.first().point, QPointF(130, 145));
    }

    void cutKeepsSourceOnFailure()
    {
        if (QGuiApplication::platformName() != "offscreen")
            QSKIP("Only exercise the isolated offscreen clipboard.");
        QQuickWindow window;
        struct NoUndo : WritingSheet {
            using WritingSheet::WritingSheet;
            bool attempted = false;
            QString record(const PageEdit &) override { attempted = true; return "History full"; }
        } ink(window.contentItem());
        auto page = blankPage({{"size", "a7"}});
        page.strokes[8].appendExact({80, 90}, 2);
        ink.loadPage(page);
        window.resize(400, 400);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        ink.setTool(Canvas::Select);
        QTest::mouseClick(&window, Qt::LeftButton, {}, {80, 90});
        const auto cost = ink.historyBytes();
        auto *clipboard = QGuiApplication::clipboard();
        connect(clipboard, &QClipboard::dataChanged, &ink, [clipboard] {
            clipboard->setText("replacement");
        }, Qt::SingleShotConnection);
        QVERIFY(!ink.cutSelection());
        QCOMPARE(clipboard->text(), "replacement");
        QVERIFY(ink.hasSelection());
        connect(clipboard, &QClipboard::dataChanged, &ink, &Canvas::clearSelection, Qt::SingleShotConnection);
        QVERIFY(!ink.cutSelection());
        QVERIFY(!ink.hasSelection());
        QVERIFY(!ink.attempted);
        QTest::mouseClick(&window, Qt::LeftButton, {}, {80, 90});
        QVERIFY(!ink.cutSelection());
        QVERIFY(ink.attempted && ink.hasSelection());
        QVERIFY(!ink.hasCutSource());
        QCOMPARE(ink.pasteAt({180, 160}), "History full");
        QVERIFY(ink.hasSelection());
        QVERIFY(!ink.modified() && !ink.canUndo());
        QCOMPARE(ink.historyBytes(), cost);
        QCOMPARE(ink.sheet().strokes.size(), 1);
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
        const auto png = clipboard->mimeData()->data("image/png");
        QCOMPARE(QImage::fromData(png, "PNG").convertToFormat(expected.format()), expected);
        QVERIFY(!png.contains("sINK-private") && !png.contains("Comment"));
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
        sheet.loadPage(blankPage());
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
