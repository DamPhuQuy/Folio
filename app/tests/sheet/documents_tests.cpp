#include "sheet/writingsheet.h"
#include "page/paper.h"
#include <QQuickWindow>
#include <QtTest>

class DocumentsTests : public QObject {
    Q_OBJECT
    QTemporaryDir temp;
    static QString text(WritingSheet &sheet, const QString &value)
    {
        return sheet.putText(0, {55, 42}, {{"txt", value}, {"size", 32}});
    }
    QUrl path(const QString &name) const { return QUrl::fromLocalFile(temp.filePath(name + ".folio")); }

private slots:
    void initTestCase()
    {
        QVERIFY(temp.isValid());
        QCoreApplication::setOrganizationName("Folio tests");
        Canvas::configureSurface();
    }

    void firstStrokeRecoveryAndSaveAs()
    {
        WritingSheet ink;
        QVERIFY(ink.draft() && ink.filePath().isEmpty());
        QVERIFY(text(ink, "Tờ thứ nhất").isEmpty());
        QVERIFY(ink.saving());
        QVERIFY(text(ink, "Sửa khi đang ghi").isEmpty());
        QTRY_VERIFY(!ink.saving());
        QVERIFY(ink.modified());
        QTRY_VERIFY(!ink.modified());
        const auto draft = ink.filePath();
        QVERIFY(ink.drafts().contains(draft));
        QVERIFY(ink.newDocument());
        QVERIFY(ink.openDocument(draft));
        QCOMPARE(ink.sheet().strokes.size(), 2);
        QVERIFY(!ink.saveAs(path("con")));
        QVERIFY(QFileInfo::exists(draft));
        QVERIFY2(ink.saveAs(path("Bài học")), qPrintable(ink.error()));
        QVERIFY(!ink.draft() && !QFileInfo::exists(draft));
        QVERIFY(!ink.saveAs(path("BÀI HỌC")));
        QVERIFY(ink.saveAs(path("Copy")));
        QVERIFY(text(ink, "Tách riêng").isEmpty());
        QVERIFY(ink.save());
        QVERIFY(ink.openDocument(path("Bài học").toLocalFile()));
        QCOMPARE(ink.sheet().strokes.size(), 2);
        QVERIFY(ink.openDocument(path("Copy").toLocalFile()));
        QCOMPARE(ink.sheet().strokes.size(), 3);
    }

    void conflictingWriterAndMissingDrive()
    {
        WritingSheet ink;
        const auto original = path("conflict");
        QVERIFY(ink.saveAs(original));
        WritingSheet second;
        QVERIFY(second.openDocument(original.toLocalFile()));
        QVERIFY(second.readOnly());
        QVERIFY(!second.addPage());
        QVERIFY(!text(second, "locked").isEmpty());
        QVERIFY(second.saveAs(path("unlocked")));
        QVERIFY(!second.readOnly());
        QVERIFY(text(ink, "Mực mới").isEmpty());
        const auto offline = temp.filePath("offline");
        QVERIFY(QFile::rename(ink.filePath(), offline));
        QVERIFY(!ink.save());
        QVERIFY(ink.modified() && !QFileInfo::exists(ink.filePath()));
        QVERIFY(ink.drafts().contains(ink.recovery()));
        QVERIFY(QFile::rename(offline, ink.filePath()));
        QVERIFY2(ink.save(), qPrintable(ink.error()));
        QVERIFY(!ink.modified());
        QVERIFY(text(ink, "Xung đột").isEmpty());
        QVERIFY(QFile::rename(ink.filePath(), offline));
        QVERIFY(QFile::copy(second.filePath(), ink.filePath()));
        QVERIFY(!ink.save());
        const auto rescue = ink.recovery();
        QVERIFY(ink.reload());
        QCOMPARE(ink.sheet().strokes.size(), 0);
        QVERIFY(ink.openDocument(rescue));
        QCOMPARE(ink.sheet().strokes.size(), 2);
        QVERIFY(ink.discardDraft(rescue));
    }

    void pagesAndHistoryAcrossTenTabs()
    {
        WritingSheet ink;
        QVERIFY(ink.saveAs(path("tab0")));
        QVERIFY(text(ink, "A").isEmpty());
        QVERIFY(ink.addPage());
        QVERIFY(text(ink, "B").isEmpty());
        QVERIFY(ink.goTo(0));
        ink.undo();
        QCOMPARE(ink.pageIndex(), 1);
        QVERIFY(ink.sheet().strokes.isEmpty());
        ink.undo();
        QCOMPARE(ink.pageCount(), 1);
        ink.redo();
        ink.redo();
        QCOMPARE(ink.sheet().strokes.first().object["txt"].toString(), "B");
        ink.setTool(Canvas::Highlighter);
        ink.setInkColor(Qt::green);
        ink.captureView(1.5, 100, 200);
        for (int i = 1; i < 10; ++i) {
            QVERIFY(ink.newDocument());
            QVERIFY(ink.saveAs(path("tab" + QString::number(i))));
        }
        QCOMPARE(ink.tabs().size(), 10);
        QSignalSpy view(&ink, &WritingSheet::restoreView);
        QVERIFY(ink.openDocument(path("tab0").toLocalFile()));
        QCOMPARE(ink.tabIndex(), 0);
        QCOMPARE(ink.pageIndex(), 1);
        QCOMPARE(ink.tool(), Canvas::Highlighter);
        QCOMPARE(ink.inkColor(), QColor(Qt::green));
        QCOMPARE(view.first().first().toDouble(), 1.5);
        QVERIFY(ink.movePage(0));
        QCOMPARE(ink.pageIndex(), 0);
        QVERIFY(ink.editPages({0, 1}, "duplicate"));
        QCOMPARE(ink.pageCount(), 4);
        QVERIFY(ink.editPages({0, 3}, "remove"));
        QCOMPARE(ink.pageCount(), 2);
        ink.undo();
        ink.undo();
        ink.undo();
        QCOMPARE(ink.pageCount(), 2);
        QCOMPARE(ink.pageIndex(), 1);
        QVERIFY(ink.historyBytes() > 0);
        QVERIFY(ink.closeTab(0));
        QVERIFY(ink.reopenTab());
        QCOMPARE(ink.pageIndex(), 1);
    }

    void transferVerifiesDestinationBeforeRemovingSource()
    {
        WritingSheet ink;
        QVERIFY(ink.saveAs(path("from")));
        QVERIFY(text(ink, "Giữ lại").isEmpty());
        QVERIFY(ink.addPage());
        QVERIFY(ink.newDocument());
        QVERIFY(ink.saveAs(path("to")));
        QVERIFY(ink.activateTab(0));
        QVERIFY(!ink.transferPages({0, 1}, path("missing").toLocalFile()));
        QCOMPARE(ink.pageCount(), 2);
        QVERIFY2(ink.transferPages({1, 0}, path("to").toLocalFile()), qPrintable(ink.error()));
        QCOMPARE(ink.pageCount(), 1);
        QVERIFY(ink.sheet().strokes.isEmpty());
        QVERIFY(ink.activateTab(1));
        QCOMPARE(ink.pageCount(), 3);
        QVERIFY(ink.goTo(1));
        QCOMPARE(ink.sheet().strokes.size(), 1);
        QVERIFY(text(ink, "Sau khi chuyển").isEmpty());
        QVERIFY(ink.activateTab(0));
        ink.undo();
        QCOMPARE(ink.pageCount(), 2);
        QVERIFY(ink.activateTab(1));
        QCOMPARE(ink.sheet().strokes.size(), 2);
    }
};
QTEST_MAIN(DocumentsTests)
#include "documents_tests.moc"
