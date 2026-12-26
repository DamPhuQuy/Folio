#include "sheet/writingsheet.h"
#include "page/objects.h"
#include "page/codec.h"
#include "page/selection.h"

#include <QBuffer>
#include <QQuickWindow>
#include <QtTest>

class OrganizationTests : public QObject {
    Q_OBJECT
private slots:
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

        QHash<int, Stroke> scaled;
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
        QHash<int, Stroke> scaled;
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

    void organizeWithoutLosingInk()
    {
        QTemporaryDir temp;
        QUrl root;
        {
            QQuickWindow window;
            WritingSheet sheet(window.contentItem());
            window.resize(400, 400);
            window.show();
            QVERIFY(QTest::qWaitForWindowExposed(&window));
            QVERIFY(sheet.createLibrary(QUrl::fromLocalFile(temp.path()), "Draft"));
            root = QUrl::fromLocalFile(sheet.folder());
            QVERIFY(sheet.addPage());
            QTest::mouseClick(&window, Qt::LeftButton, Qt::NoModifier, {120, 100});
            QVERIFY(sheet.modified());
            QVERIFY(sheet.renameNote("  Tập viết  "));
            QVERIFY(!sheet.modified());
            QCOMPARE(sheet.noteTitle(), "Tập viết");
            const auto image = sheet.folder() + "/Scribble/2-2.png";
            QVERIFY(QFileInfo::exists(image));

            QVERIFY(sheet.addFolder("School", 0));
            QVERIFY(sheet.addFolder("Tiếng Việt", 1));
            QVERIFY(sheet.moveNote(2));
            QVERIFY(sheet.addFolder("Art", 0));
            QCOMPARE(sheet.folders(), QStringList({"My Notes", "My Notes / Art", "My Notes / School",
                                                  "My Notes / School / Tiếng Việt"}));
            QCOMPARE(sheet.folderIndex(), 3);
            QCOMPARE(sheet.titles(), QStringList{"School / Tiếng Việt / Tập viết"});
            QCOMPARE(sheet.pageIndex(), 1);
            QVERIFY(sheet.canUndo());
            sheet.undo();
            QVERIFY(sheet.sheet().strokes.isEmpty());
            sheet.redo();
            QVERIFY(sheet.addNote("Another"));
            QCOMPARE(sheet.folderIndex(), 3);
            QVERIFY(sheet.select(0));
            QVERIFY(sheet.renameNote("Tập Viết"));
            QVERIFY(QFileInfo::exists(image));
        }

        WritingSheet reopened;
        QVERIFY2(reopened.openLibrary(root), qPrintable(reopened.error()));
        QCOMPARE(reopened.folderIndex(), 3);
        QCOMPARE(reopened.noteTitle(), "Tập Viết");
        QCOMPARE(reopened.pageIndex(), 1);
        QCOMPARE(reopened.pageCount(), 2);
        QCOMPARE(reopened.sheet().strokes.size(), 1);
        QVERIFY(reopened.moveNote(0));
        QCOMPARE(reopened.titles(), QStringList({"Tập Viết", "School / Tiếng Việt / Another"}));
    }

    void invalidChangesKeepTheOriginalIndex()
    {
        QTemporaryDir temp;
        WritingSheet sheet;
        QCOMPARE(sheet.folderIndex(), -1);
        QVERIFY(!sheet.addFolder("X", 0));
        QVERIFY(sheet.createLibrary(QUrl::fromLocalFile(temp.path()), "Note"));
        QVERIFY(sheet.addFolder("X", 0));
        QVERIFY(sheet.moveNote(1));
        QVERIFY(sheet.addNote("Other"));
        QVERIFY(!sheet.addNote(" note "));
        QVERIFY(!sheet.renameNote("NOTE"));
        QVERIFY(!sheet.renameNote("   "));
        QVERIFY(!sheet.addFolder(" x ", 0));
        QVERIFY(!sheet.addFolder("  ", 1));
        QVERIFY(!sheet.addFolder("Y", 2));
        QVERIFY(!sheet.moveNote(-1));
        QCOMPARE(sheet.noteTitle(), "Other");
        QVERIFY(sheet.moveNote(0));
        QVERIFY(sheet.addNote("Note"));
        QVERIFY(!sheet.moveNote(1));

        const auto path = sheet.folder() + "/native.json";
        QVERIFY(QFile::rename(path, path + ".offline"));
        QVERIFY(!sheet.addFolder("Y", 1));
        QVERIFY(!sheet.renameNote("Draft"));
        QVERIFY(!sheet.moveNote(0));
        QVERIFY(!sheet.error().isEmpty());
        QCOMPARE(sheet.folderIndex(), 0);
        QCOMPARE(sheet.folders().size(), 2);
        QCOMPARE(sheet.titles(), QStringList({"X / Note", "Other", "Note"}));
        QVERIFY(QFile::rename(path + ".offline", path));
        QVERIFY(sheet.renameNote("Draft"));
        QVERIFY(sheet.error().isEmpty());
    }

    void pagesKeepTheirInkAcrossCopiesMovesAndExport()
    {
        QTemporaryDir temp;
        QUrl root;
        {
            QQuickWindow window;
            WritingSheet sheet(window.contentItem());
            window.resize(400, 400);
            window.show();
            QVERIFY(QTest::qWaitForWindowExposed(&window));
            QVERIFY(sheet.createLibrary(QUrl::fromLocalFile(temp.path()), "Pages"));
            root = QUrl::fromLocalFile(sheet.folder());
            QVERIFY(sheet.duplicatePage());
            QCOMPARE(sheet.pageIndex(), 1);
            QVERIFY(sheet.sheet().strokes.isEmpty());
            QTest::mouseClick(&window, Qt::LeftButton, Qt::NoModifier, {100, 100});
            QVERIFY2(sheet.duplicatePage(), qPrintable(sheet.error()));
            QCOMPARE(sheet.pageIndex(), 2);
            QCOMPARE(sheet.sheet().strokes.size(), 1);
            QVERIFY(!sheet.canUndo());
            QTest::mouseClick(&window, Qt::LeftButton, Qt::NoModifier, {150, 120});
            QVERIFY(sheet.movePage(0));
            QCOMPARE(sheet.pageIndex(), 0);
            QVERIFY(sheet.canUndo());
            QCOMPARE(sheet.sheet().strokes.size(), 2);
            QVERIFY(sheet.select(0, 2));
            QCOMPARE(sheet.sheet().strokes.size(), 1);
            QVERIFY(sheet.removePage());
            QCOMPARE(sheet.pageIndex(), 1);
            QVERIFY(sheet.sheet().strokes.isEmpty());
            QVERIFY(QFileInfo::exists(sheet.folder() + "/Scribble/2-2.png"));
            QVERIFY(sheet.addPage());
            QVERIFY(sheet.sheet().strokes.isEmpty());
            QTest::mouseClick(&window, Qt::LeftButton, Qt::NoModifier, {210, 180});
            QVERIFY(sheet.movePage(1));
            QCOMPARE(sheet.pageCount(), 3);
            QVERIFY(QFileInfo::exists(sheet.folder() + "/Scribble/2-4.png"));
        }

        WritingSheet reopened;
        QVERIFY2(reopened.openLibrary(root), qPrintable(reopened.error()));
        QCOMPARE(reopened.pageIndex(), 1);
        QCOMPARE(reopened.sheet().strokes.size(), 1);
        const auto archive = QUrl::fromLocalFile(temp.filePath("pages.wcanvas"));
        QVERIFY2(reopened.exportNote(archive), qPrintable(reopened.error()));
        QVERIFY2(reopened.importNote(archive), qPrintable(reopened.error()));
        QCOMPARE(reopened.pageCount(), 3);
        QCOMPARE(reopened.sheet().strokes.size(), 2);
        QVERIFY(reopened.removePage());
        QCOMPARE(reopened.pageIndex(), 0);
        QCOMPARE(reopened.sheet().strokes.size(), 1);
        QVERIFY(reopened.select(1, 1));
        QVERIFY(reopened.sheet().strokes.isEmpty());
    }

    void failedPageChangesKeepTheOpenSheet()
    {
        QTemporaryDir temp;
        WritingSheet sheet;
        QVERIFY(!sheet.duplicatePage());
        QVERIFY(!sheet.removePage());
        QVERIFY(!sheet.movePage(0));
        QVERIFY(sheet.createLibrary(QUrl::fromLocalFile(temp.path()), "Pages"));
        QVERIFY(!sheet.removePage());
        QVERIFY(sheet.addPage());
        QVERIFY(!sheet.movePage(-1));
        QVERIFY(!sheet.movePage(2));
        const auto index = sheet.folder() + "/native.json";
        QVERIFY(QFile::rename(index, index + ".offline"));
        QVERIFY(!sheet.movePage(0));
        QVERIFY(!sheet.duplicatePage());
        QVERIFY(!sheet.removePage());
        QCOMPARE(sheet.pageIndex(), 1);
        QCOMPARE(sheet.pageCount(), 2);
        QVERIFY(QFile::rename(index + ".offline", index));
        QVERIFY(sheet.movePage(0));
        QVERIFY(sheet.error().isEmpty());

        const auto files = sheet.folder() + "/Scribble/2-";
        for (const auto *name : {"1.png", "2.png"}) {
            QFile corrupt(files + name);
            QVERIFY(corrupt.open(QIODevice::WriteOnly | QIODevice::NewOnly));
            QCOMPARE(corrupt.write("\x89PNG\r\n\x1a\n"), 8);
        }
        QVERIFY(!sheet.removePage());
        QVERIFY(!sheet.duplicatePage());
        QVERIFY(!QFileInfo::exists(files + "3.png"));
        QCOMPARE(sheet.pageIndex(), 0);
        QCOMPARE(sheet.pageCount(), 2);
    }
};

QTEST_MAIN(OrganizationTests)
#include "organization_tests.moc"
