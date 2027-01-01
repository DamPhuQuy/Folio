#include "sheet/writingsheet.h"

#include <QQuickWindow>
#include <QtTest>

class OrganizationTests : public QObject {
    Q_OBJECT
private slots:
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
        QVERIFY(sheet.newDocument(true));
        QVERIFY(sheet.draft());
        QVERIFY(sheet.duplicatePage());
        QCOMPARE(sheet.pageCount(), 2);
        QVERIFY(sheet.movePage(0));
        QVERIFY(sheet.removePage());
        QCOMPARE(sheet.pageCount(), 1);
        QVERIFY(!sheet.movePage(1));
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
