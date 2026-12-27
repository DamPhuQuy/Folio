#include "library/pages/page_store.h"
#include "library/pages/pages.h"
#include "page/paper/paper.h"

#include <QtTest>

class PageStoreTests : public QObject {
    Q_OBJECT

private slots:
    void invalidChangesKeepTheIndexAndCurrentPage()
    {
        QTemporaryDir directory;
        Library::Book book;
        QString error;
        QVERIFY(Library::create(directory.path(), book, error));
        QVERIFY(Library::appendBlank(book, 1, "Note", 1, error));
        const auto original = book.index;
        Page page;
        page.strokes[1].append({20, 30}, 1);
        int number = 0;
        QVERIFY(!Library::appendBlank(book, 0, {}, 1, error));
        QVERIFY(!Library::savePage(book, 1, -1, page).error.isEmpty());
        QVERIFY(!Library::movePage(book, 1, 0, 1, error));
        QVERIFY(!Library::duplicatePage(book, 1, 1, page, error));
        QVERIFY(!Library::removePage(book, 1, number, page, error));
        QCOMPARE(number, 0);
        QCOMPARE(page.strokes.size(), 1);
        QCOMPARE(book.index, original);
        Library::Book reopened;
        QVERIFY(Library::open(book.root, reopened, error));
        QCOMPARE(reopened.index, original);
    }

    void loadsTheSavedPageWithoutAWindow()
    {
        QTemporaryDir directory;
        Library::Book book;
        QString error;
        QVERIFY(Library::create(directory.path(), book, error));
        QVERIFY(Library::appendBlank(book, 1, "Note", 1, error));
        QVERIFY(Library::appendBlank(book, 1, {}, 1, error));

        auto page = blankPage({{"size", "a8"}});
        page.strokes[1].append({20, 30}, 1);
        const auto result = Library::savePage(book, 1, 1, page);
        QVERIFY2(result.error.isEmpty(), qPrintable(result.error));
        Library::Book reopened;
        QVERIFY(Library::open(book.root, reopened, error));
        QCOMPARE(reopened.index, result.index);
        Page loaded;
        int number = -1;
        QVERIFY2(Library::loadPage(reopened, 1, number, loaded, error), qPrintable(error));
        QCOMPARE(number, 1);
        QCOMPARE(loaded.strokes.size(), 1);
        number = 2;
        QVERIFY(!Library::loadPage(reopened, 1, number, loaded, error));
        QCOMPARE(loaded.strokes.size(), 1);
        number = 0;
        QVERIFY(Library::loadPage(reopened, 1, number, loaded, error));
        QVERIFY(loaded.strokes.isEmpty());
        QVERIFY(!loaded.background.isNull());
    }
};

QTEST_MAIN(PageStoreTests)
#include "page_store_tests.moc"
