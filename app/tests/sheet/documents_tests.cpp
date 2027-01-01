#include "sheet/writingsheet.h"
#include "page/paper/paper.h"
#include "sheet/pages/preview.h"
#include "workspace/workspace.h"
#include <QProcess>
#include <QScopeGuard>
#include <QSettings>
#include <QStandardPaths>
#include <QPainter>
#include <QQuickWindow>
#include <QtTest>
#include <cstdlib>
#include <sqlite3.h>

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
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, temp.filePath("settings"));
        Canvas::configureSurface();
    }

    void canvasDraftSurvivesPaperTabsAndRecovery()
    {
        const auto saved = path("board");
        {
            WritingSheet ink;
            QVERIFY(ink.isCanvas() && ink.filePath().isEmpty());
            QVERIFY(!ink.addPage());
            QVERIFY(ink.filePath().isEmpty());
            QVERIFY(!ink.setPaper({{"size", "a4"}}, {}).isEmpty());
            QVERIFY(ink.putText(0, {-2400, -1320}, {{"txt", "Ý tưởng"}, {"size", 55}}).isEmpty());
            QVERIFY2(ink.save(), qPrintable(ink.error()));
            QVERIFY(ink.draft() && ink.file().canvas);
            QVERIFY(ink.saveAs(saved));
            ink.captureView(1.5, -3620, -2050);
            QVERIFY(ink.newDocument(true));
            QVERIFY(!ink.isCanvas());
            QVERIFY(!ink.transferPages({0}, saved.toLocalFile()));
            QCOMPARE(ink.pageCount(), 1);
            QSignalSpy views(&ink, &WritingSheet::restoreView);
            QVERIFY(ink.activateTab(0));
            QCOMPARE(views.last().at(1).toReal(), -3620.);
            QCOMPARE(views.last().at(2).toReal(), -2050.);
            QCOMPARE(ink.sheet().strokes.first().bounds.topLeft(), QPointF(-2400, -1320));
            ink.undo();
            QVERIFY(ink.sheet().strokes.isEmpty());
            ink.redo();
            QVERIFY(ink.closeTab(1) && ink.closeTab(0));
            QVERIFY(ink.isCanvas() && ink.sheet().strokes.isEmpty() && ink.filePath().isEmpty());
        }
        WritingSheet restored;
        QVERIFY(restored.openUrl(saved));
        QVERIFY(restored.isCanvas());
        QCOMPARE(restored.sheet().strokes.first().object["txt"].toString(), "Ý tưởng");
    }

    void defaultsPreserveOldPaperAndTabTools()
    {
        WritingSheet ink;
        const QJsonObject a8{{"size", "a8"}, {"template", "ruled10"}, {"borderLines", false}};
        const QJsonObject a7{{"size", "a7"}, {"template", "math15"}};
        ink.setDefaults(a8, false, {{"penWidth", 1.2}, {"defaultTool", int(Canvas::Pen)}}, true);
        QVERIFY(ink.isCanvas());
        QVERIFY(ink.newDocument(true) && ink.closeTab(0));
        QCOMPARE(ink.sheet().paper, a8);
        QCOMPARE(ink.widthMm(), 1.2);
        ink.setWidthMm(2.);
        ink.setDefaults(a7, false, {{"penWidth", 1.5}});
        QVERIFY(ink.newDocument(true));
        QCOMPARE(ink.sheet().paper, a7);
        QCOMPARE(ink.widthMm(), 1.5);
        QVERIFY(ink.activateTab(0));
        QCOMPARE(ink.sheet().paper, a8);
        QCOMPARE(ink.widthMm(), 2.);
        QVERIFY(ink.addPage());
        QCOMPARE(ink.sheet().paper, a8);
        ink.setDefaults(a7, true, {});
        QVERIFY(ink.addPage());
        QCOMPARE(ink.sheet().paper, a7);
        ink.applyDefaults({{"penWidth", 0.4}});
        QVERIFY(ink.activateTab(1));
        QCOMPARE(ink.widthMm(), 0.4);
        QVERIFY(ink.activateTab(0));
        QCOMPARE(ink.widthMm(), 0.4);
        QCOMPARE(ink.pageCount(), 3);
        QVERIFY(ink.discardDraft(ink.filePath()));
    }

    void thumbnailsFollowAdaptivePaperWithoutTouchingTheFile()
    {
        WritingSheet ink;
        ink.setDefaults({{"size", "a8"}, {"template", "blank"}}, false, {}, true);
        QVERIFY(ink.newDocument(true));
        QVERIFY(ink.saveAs(path("thumbnail")));
        const auto rev = ink.file().revision;
        PagePreview preview;
        preview.setSize({100, 100});
        QVERIFY(preview.setProperty("source", QVariant::fromValue(&ink)));
        QVERIFY(preview.setProperty("thumbnail", true));
        QVERIFY(preview.setProperty("index", 0));
        const auto pixel = [&] {
            QImage surface(100, 100, QImage::Format_RGB32);
            QPainter painter(&surface);
            preview.paint(&painter);
            return surface.pixelColor(50, 50);
        };
        ink.setAdaptivePaper(true);
        QTRY_VERIFY(pixel().lightness() < 108);
        ink.setAdaptivePaper(false);
        QTRY_COMPARE(pixel(), QColor(Qt::white));
        ink.setAdaptivePaper(true);
        QTRY_VERIFY(pixel().lightness() < 108);
        QCOMPARE(ink.file().revision, rev);
        QVERIFY(!ink.modified() && !ink.canUndo());
        QCOMPARE(ink.sheet().background.pixelColor(100, 100), QColor(Qt::white));
    }

    void preserveUnreadableSession()
    {
        const auto path = temp.filePath("oversize-session.json");
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        constexpr auto size = 4 * 1024 * 1024 + 1;
        QVERIFY(file.resize(size));
        file.close();
        WritingSheet ink;
        QVERIFY(!ink.beginSession(path, "restore", nullptr));
        QVERIFY(ink.storeSession(nullptr));
        QCOMPARE(QFileInfo(path).size(), size);
    }

    void unchangedViewDoesNotRewriteSettings()
    {
        WritingSheet ink;
        QVERIFY(ink.beginSession(temp.filePath("unchanged.json"), "blank", nullptr));
        QVERIFY(ink.saveAs(path("unchanged")));
        ink.captureView(1.25, 40, 60);
        QVERIFY(ink.finishSession());
        QFile file(QSettings().fileName());
        QVERIFY(file.fileName().startsWith(temp.path() + '/'));
        QVERIFY(file.open(QIODevice::ReadWrite));
        QVERIFY(file.setFileTime(QDateTime::fromSecsSinceEpoch(1600000000), QFileDevice::FileModificationTime));
        file.close();
        const auto before = QFileInfo(file).lastModified();
        QVERIFY(ink.finishSession());
        QCOMPARE(QFileInfo(file).lastModified(), before);
        ink.captureView(1.25, 40, 61);
        QVERIFY(ink.finishSession());
        const auto key = "view/" + QString::fromLatin1(QUrl::toPercentEncoding(ink.filePath()));
        QCOMPARE(QSettings().value(key).toList().value(3).toDouble(), 61.);
        QCOMPARE(QSettings().value("lastDocument").toString(), ink.filePath());
    }

    void switchingTabsSavesEditsAndRecordsTheFinalVisit()
    {
        WritingSheet ink;
        QVERIFY(ink.beginSession(temp.filePath("cycling.json"), "blank", nullptr));
        const auto a = path("cycling-a"), b = path("cycling-b"), c = path("cycling-c");
        QVERIFY(ink.saveAs(a));
        QVERIFY(ink.newDocument());
        QVERIFY(ink.saveAs(b));
        QVERIFY(ink.newDocument());
        QVERIFY(ink.saveAs(c));
        QVERIFY(text(ink, "Giữ lại").isEmpty());
        const auto viewKey = [](const QUrl &url) {
            return "view/" + QString::fromLatin1(QUrl::toPercentEncoding(url.toLocalFile()));
        };
        const auto original = QSettings().value(viewKey(c));
        ink.captureView(1.25, 40, 60);
        QSignalSpy visits(&ink, &WritingSheet::fileOpened);
        QVERIFY(ink.activateTab(0));
        QVERIFY(ink.activateTab(1));
        QCOMPARE(visits.size(), 0);
        QCOMPARE(QSettings().value(viewKey(c)), original);
        Document::File file;
        QString error;
        Page page;
        QVERIFY(Document::open(file, c.toLocalFile(), error));
        QVERIFY(Document::load(file, 0, page, error));
        QCOMPARE(page.strokes.size(), 1);
        QCOMPARE(page.strokes.first().object["txt"].toString(), "Giữ lại");
        QTRY_COMPARE(visits.size(), 1);
        QCOMPARE(visits.first().first().toString(), b.toLocalFile());
        QCOMPARE(QSettings().value(viewKey(c)).toList().value(3).toFloat(), 60.f);
        QCOMPARE(QSettings().value("lastDocument").toString(), b.toLocalFile());
        ink.captureView(1.5, 40, 80);
        QVERIFY(ink.activateTab(0));
        QVERIFY(ink.finishSession());
        QCOMPARE(QSettings().value(viewKey(b)).toList().value(3).toFloat(), 80.f);
        QCOMPARE(visits.size(), 2);
        QCOMPARE(QSettings().value("lastDocument").toString(), a.toLocalFile());
        QVERIFY(ink.activateTab(1));
        QVERIFY(ink.saveAs(path("cycling-copy")));
        QTest::qWait(320);
        QCOMPARE(visits.size(), 3);
        QCOMPARE(visits.last().first().toString(), ink.filePath());
        ink.captureView(2, 10, 100);
        QVERIFY(ink.closeTab(1));
        QCOMPARE(QSettings().value(viewKey(path("cycling-copy"))).toList().value(3).toFloat(), 100.f);
    }

    void restoreOnlyActiveTab()
    {
        const auto file = temp.filePath("session.json");
        const auto a = path("first-tab"), b = path("second-tab");
        {
            WritingSheet ink;
            QVERIFY(ink.beginSession(file, "blank", nullptr));
            ink.setDefaults({{"size", "a8"}}, false, {}, true);
            QVERIFY(ink.newDocument(true) && ink.closeTab(0));
            QVERIFY(ink.saveAs(a));
            QVERIFY(ink.addPage());
            ink.setTool(Canvas::Highlighter);
            ink.setWidthMm(13.5);
            QVERIFY(ink.newDocument());
            QVERIFY(ink.saveAs(b));
            ink.setTool(Canvas::Pen);
            ink.setWidthMm(1.2);
            QVERIFY(ink.newDocument());
            QVERIFY(ink.activateTab(0));
            ink.captureView(1.25, 40, 60);
            QVERIFY(ink.storeSession(nullptr));
            WritingSheet secondary;
            QVERIFY(secondary.beginSession(file, "blank", nullptr));
            QVERIFY(secondary.openUrl(b));
            QVERIFY(secondary.readOnly());
            const auto viewKey = "view/" + QString::fromLatin1(QUrl::toPercentEncoding(secondary.filePath()));
            const auto before = QSettings().value(viewKey);
            secondary.captureView(3, 100, 100);
            QVERIFY(secondary.finishSession());
            QCOMPARE(QSettings().value(viewKey), before);
            QVERIFY(secondary.storeSession(nullptr));
            QCOMPARE(QSettings().value("lastDocument").toString(), a.toLocalFile());
        }
        const auto moved = path("second-moved");
        QVERIFY(QFile::rename(b.toLocalFile(), moved.toLocalFile()));
        PagePreview::clear();
        const auto before = PagePreview::decodedCount();
        WritingSheet reopened;
        QSignalSpy views(&reopened, &WritingSheet::restoreView);
        QSignalSpy opened(&reopened, &WritingSheet::fileOpened);
        QSignalSpy missing(&reopened, &WritingSheet::missingTab);
        QVERIFY(reopened.beginSession(file, "restore", nullptr));
        QCOMPARE(reopened.tabs().size(), 2);
        QCOMPARE(opened.count(), 1);
        QCOMPARE(PagePreview::decodedCount() - before, 1);
        QCOMPARE(reopened.pageIndex(), 1);
        QCOMPARE(reopened.widthMm(), 13.5);
        QCOMPARE(views.first().first().toDouble(), 1.25);
        QVERIFY(!reopened.activateTab(1));
        QCOMPARE(missing.size(), 1);
        QCOMPARE(reopened.tabIndex(), 0);
        QVERIFY(reopened.locateTab(1, moved));
        QCOMPARE(reopened.widthMm(), 1.2);
        QCOMPARE(reopened.tool(), Canvas::Pen);
        QCOMPARE(reopened.filePath(), QFileInfo(moved.toLocalFile()).canonicalFilePath());
    }

    void reopeningRenamedTabKeepsHistoryAndChecksIdentity()
    {
        WritingSheet ink;
        const auto first = path("before-rename"), next = path("after-rename"), other = path("other-tab");
        QVERIFY(ink.saveAs(first));
        QVERIFY(text(ink, "Original").isEmpty());
        QVERIFY(ink.newDocument());
        QVERIFY(ink.saveAs(other));
        QVERIFY(QFile::rename(first.toLocalFile(), next.toLocalFile()));
        QSignalSpy missing(&ink, &WritingSheet::missingTab);
        QVERIFY(!ink.activateTab(0));
        QCOMPARE(missing.size(), 1);
        QCOMPARE(missing.first().at(1).toString(), first.toLocalFile());
        QVERIFY(!ink.locateTab(0, other));
        QVERIFY(ink.error().isEmpty());
        QCOMPARE(ink.filePath(), other.toLocalFile());
        QVERIFY(ink.openUrl(next));
        QCOMPARE(ink.tabs().size(), 2);
        QCOMPARE(ink.tabIndex(), 0);
        QCOMPARE(ink.filePath(), QFileInfo(next.toLocalFile()).canonicalFilePath());
        QVERIFY(ink.canUndo());
        ink.undo();
        QVERIFY(ink.sheet().strokes.isEmpty());
        QVERIFY(ink.save());
        QVERIFY(ink.activateTab(1));
        QVERIFY(QFile::rename(next.toLocalFile(), first.toLocalFile()));
        QVERIFY(ink.locateTab(0, first));
        QVERIFY(ink.canRedo());
    }

    void discardedLastDraftDoesNotReopen()
    {
        const auto session = temp.filePath("discard-session.json");
        {
            WritingSheet ink;
            QVERIFY(ink.beginSession(session, "blank", nullptr));
            QVERIFY(text(ink, "Draft").isEmpty());
            QVERIFY(ink.save());
            const auto draft = ink.filePath();
            QCOMPARE(QSettings().value("lastDocument").toString(), draft);
            QVERIFY(!ink.canReopenTab());
            QVERIFY(!ink.reopenTab());
            QVERIFY(ink.error().isEmpty());
            QVERIFY(ink.canUndo());
            QVERIFY(ink.discardDraft(draft));
            QVERIFY(!ink.canReopenTab());
            QVERIFY(ink.storeSession(nullptr));
        }
        WritingSheet reopened;
        QVERIFY(reopened.beginSession(session, "continue", nullptr));
        QVERIFY(reopened.draft() && reopened.filePath().isEmpty() && reopened.error().isEmpty());
    }

    void firstStrokeRecoveryAndSaveAs()
    {
        bool pendingAfterCreate = false;
        WritingSheet ink;
        QVERIFY(ink.draft() && ink.filePath().isEmpty());
        QVERIFY(text(ink, "Tờ thứ nhất").isEmpty());
        QVERIFY(ink.saving());
        QVERIFY(text(ink, "Sửa khi đang ghi").isEmpty());
        // The next autosave can finish between two polls of saving().
        connect(&ink, &WritingSheet::documentChanged, &ink, [&] {
            pendingAfterCreate = !ink.saving() && ink.modified();
        }, Qt::SingleShotConnection);
        QTRY_VERIFY(pendingAfterCreate);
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
        QSignalSpy rejected(&ink, &WritingSheet::saveAsFailed);
        QVERIFY(!ink.saveAs(path("BÀI HỌC")));
        QCOMPARE(rejected.size(), 1);
        QVERIFY(rejected.first().first().toString().contains("BÀI HỌC (1).folio"));
        QVERIFY(!ink.saveAs(path("Bài học")));
        QCOMPARE(rejected.size(), 2);
        QVERIFY(rejected.last().first().toString().contains("Bài học (1).folio"));
        QVERIFY(ink.error().isEmpty() && ink.canUndo());
        QVERIFY(ink.saveAs(path("Copy")));
        QVERIFY(text(ink, "Tách riêng").isEmpty());
        QVERIFY(ink.save());
        QVERIFY(ink.openDocument(path("Bài học").toLocalFile()));
        QCOMPARE(ink.sheet().strokes.size(), 2);
        QVERIFY(ink.openDocument(path("Copy").toLocalFile()));
        QCOMPARE(ink.sheet().strokes.size(), 3);
    }

    void launchersShareDocumentLocks()
    {
        const auto name = QCoreApplication::applicationName();
        const auto restore = qScopeGuard([&] { QCoreApplication::setApplicationName(name); });
        const auto original = path("launchers");
        QCoreApplication::setApplicationName("folio");
        WritingSheet native;
        QVERIFY(native.saveAs(original));
        QVERIFY(!native.readOnly());

        QCoreApplication::setApplicationName("AppRun.wrapped");
        WritingSheet packaged;
        QVERIFY(packaged.openDocument(original.toLocalFile()));
        QVERIFY(packaged.readOnly());
#ifdef Q_OS_LINUX
        QLockFile legacy(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)
                         + "/Locks/" + native.file().identity.toHex() + ".lock");
        QVERIFY(!legacy.tryLock());
#endif
        QCoreApplication::setApplicationName("folio");
        QVERIFY(native.closeTab(0));
#ifdef Q_OS_LINUX
        QVERIFY(legacy.tryLock());
        QVERIFY(packaged.reload());
        QVERIFY(packaged.readOnly());
        legacy.unlock();
#endif
        QVERIFY(packaged.reload());
        QVERIFY(!packaged.readOnly());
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
        QVERIFY(!ink.openDocument(ink.recovery()));
        QVERIFY(ink.error().contains("Save As"));
        QVERIFY(ink.modified());
        QCOMPARE(ink.sheet().strokes.size(), 1);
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

    void failedSaveKeepsOriginalAndRecoversLatestText_data()
    {
        QTest::addColumn<bool>("full");
        QTest::newRow("full") << true;
#ifdef Q_OS_LINUX
        QTest::newRow("permission-revoked") << false;
#endif
    }

    void failedSaveKeepsOriginalAndRecoversLatestText()
    {
        QFETCH(bool, full);
        WritingSheet ink;
        const auto original = path(full ? "full-volume" : "revoked");
        QVERIFY(ink.saveAs(original));
        const QString content(18000, 'w');
        QVERIFY(ink.putText(0, {15, 15}, {{"txt", content}, {"frameWidth", 1250}, {"size", 4}}).isEmpty());
        const auto rendered = ink.sheet().strokes.first().object["txt"].toString();
        // Force SQLITE_FULL only on the original, leaving the recovery directory writable.
        const auto noGrowth = +[](sqlite3 *db, char **, const sqlite3_api_routines *) {
            if (QString::fromUtf8(sqlite3_db_filename(db, "main")).endsWith("full-volume.folio"))
                return sqlite3_exec(db, "PRAGMA max_page_count=1", nullptr, nullptr, nullptr);
            return SQLITE_OK;
        };
        const auto hook = reinterpret_cast<void (*)()>(noGrowth);
        if (full) {
            QCOMPARE(sqlite3_auto_extension(hook), SQLITE_OK);
            const auto reset = qScopeGuard([&] { sqlite3_cancel_auto_extension(hook); });
            QVERIFY(!ink.save());
            QVERIFY2(ink.error().contains("full"), qPrintable(ink.error()));
        } else {
            const auto name = original.toLocalFile();
            const auto permissions = QFile::permissions(name);
            const auto reset = qScopeGuard([&] { QFile::setPermissions(name, permissions); });
            QVERIFY(QFile::setPermissions(name, QFile::ReadOwner));
            if (QFileInfo(name).isWritable())
                QSKIP("This account can still write to read-only files.");
            QVERIFY(!ink.save());
        }
        QVERIFY2(ink.modified() && !ink.recovery().isEmpty(), qPrintable(ink.error()));
        QCOMPARE(ink.sheet().strokes.first().object["txt"].toString(), rendered);
        Document::File file;
        Page page;
        QString reason;
        QVERIFY(Document::open(file, original.toLocalFile(), reason));
        QVERIFY(Document::load(file, 0, page, reason));
        QVERIFY(page.strokes.isEmpty());
        QVERIFY(Document::open(file, ink.recovery(), reason));
        QVERIFY(Document::load(file, 0, page, reason));
        QCOMPARE(page.strokes.size(), 1);
        QCOMPARE(page.strokes.first().object["txt"].toString(), rendered);
        QVERIFY2(ink.save(), qPrintable(ink.error()));
        QVERIFY(!ink.modified());
        QVERIFY(Document::load(ink.file(), 0, page, reason));
        QCOMPARE(page.strokes.first().object["txt"].toString(), rendered);
    }

    void savePageSeparatelyWhenOtherPagesAreUnavailable()
    {
        WritingSheet ink;
        ink.loadPage(blankPage());
        QVERIFY(ink.saveAs(path("removable")));
        QVERIFY(ink.addPage());
        QVERIFY(text(ink, "Chỉ trang này").isEmpty());
        const auto offline = path("disconnected").toLocalFile();
        QVERIFY(QFile::rename(ink.filePath(), offline));
        QVERIFY(!ink.save());
        const auto first = ink.recovery();
        QVERIFY(!first.isEmpty());
        QVERIFY(!ink.openDocument(first));
        QVERIFY(ink.error().contains("Save page"));
        WritingSheet rescue;
        QVERIFY(rescue.openDocument(first));
        QVERIFY(text(ink, "Sau khi mất ổ").isEmpty());
        QVERIFY(!ink.save());
        QVERIFY(ink.recovery() != first);
        const auto warning = ink.error();
        QVERIFY(!ink.saveAs(path("missing pages")));
        QCOMPARE(ink.error(), warning);
        QVERIFY(!QFileInfo::exists(path("missing pages").toLocalFile()));
        QVERIFY(ink.modified());
        QVERIFY(ink.saveAs(path("page only"), true));
        QCOMPARE(ink.pageCount(), 1);
        QCOMPARE(ink.pageIndex(), 0);
        QCOMPARE(ink.sheet().strokes.size(), 2);
        QCOMPARE(rescue.sheet().strokes.size(), 1);
        QVERIFY(QFileInfo::exists(offline));
    }

    void cutsKeepTheirIdsAcrossPagesOfAnOlderConversion()
    {
        Document::File file;
        QString error;
        auto page = blankPage({{"size", "a8"}});
        for (int id = 1; id < 127; ++id)
            page.strokes[id].appendExact({28, 100}, 1);
        page.strokes[127].appendExact({32, 42}, 1);
        page.strokes[127].appendExact({176, 42}, 1);
        QVERIFY(Document::create(file, path("packed").toLocalFile(), page, error));
        page.strokes[128].appendExact({60, 110}, 1);
        QVERIFY(Document::insert(file, 1, page, error));

        QQuickWindow window;
        WritingSheet ink(window.contentItem());
        window.resize(440, 420);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QVERIFY(ink.openDocument(file.path));
        ink.setTool(Canvas::Eraser);
        QVERIFY(ink.setProperty("segmentEraser", true));
        const auto cut = [&] { QTest::mouseClick(&window, Qt::LeftButton, {}, {100, 42}); };
        // The first split reaches the spacing threshold with a live undo entry.
        cut();
        QCOMPARE(ink.sheet().strokes.lastKey(), 128);
        QVERIFY(ink.goTo(1));
        QCOMPARE(ink.sheet().packedCount, 128);
        ink.undo();
        QCOMPARE(ink.pageIndex(), 0);
        QCOMPARE(ink.sheet().strokes.size(), 127);
        QCOMPARE(ink.sheet().strokes.last().bounds, page.strokes[127].bounds);
        ink.redo();
        QCOMPARE(ink.sheet().strokes.lastKey(), 128);
        QVERIFY(ink.goTo(1));
        cut();
        QCOMPARE(ink.sheet().strokes.size(), 129);
        QVERIFY(ink.goTo(0));
        ink.undo();
        QCOMPARE(ink.pageIndex(), 1);
        QCOMPARE(ink.sheet().strokes.size(), 128);
        QCOMPARE(ink.sheet().strokes[127 * Page::idStride].bounds, page.strokes[127].bounds);
        ink.redo();
        QCOMPARE(ink.sheet().strokes.size(), 129);
    }

    void appendingToPackedInkKeepsExistingRowsUntilACut()
    {
        auto page = blankPage({{"size", "a8"}});
        page.strokes[1].appendExact({32, 42}, 1);
        page.strokes[1].appendExact({176, 42}, 1);
        for (int id = 2; id <= 128; ++id)
            page.strokes[id].appendExact({28, 100}, 1);
        Document::File file;
        QString error;
        QVERIFY(Document::create(file, path("append").toLocalFile(), page, error));
        QVERIFY(Document::insert(file, 1, blankPage({{"size", "a8"}}), error));
        QQuickWindow window;
        WritingSheet ink(window.contentItem());
        window.resize(440, 420);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QVERIFY(ink.openDocument(file.path));
        QTest::mouseClick(&window, Qt::LeftButton, {}, {80, 145});
        QVERIFY(ink.goTo(1));
        Page disk;
        QVERIFY(Document::load(ink.file(), 0, disk, error));
        QCOMPARE(disk.strokes.size(), 129);
        QCOMPARE(disk.strokes.firstKey(), 1);
        QVERIFY(disk.strokes.contains(128));
        QCOMPARE(disk.strokes.lastKey(), 129 * Page::idStride);
        ink.undo();
        QCOMPARE(ink.pageIndex(), 0);
        QCOMPARE(ink.sheet().packedCount, 128);
        QCOMPARE(ink.sheet().strokes.size(), 128);
        ink.redo();
        ink.setTool(Canvas::Eraser);
        QVERIFY(ink.setProperty("segmentEraser", true));
        QTest::mouseClick(&window, Qt::LeftButton, {}, {100, 42});
        QCOMPARE(ink.sheet().packedCount, 0);
        QVERIFY(ink.goTo(1));
        QVERIFY(Document::load(ink.file(), 0, disk, error));
        QCOMPARE(disk.strokes.size(), 130);
        QCOMPARE(disk.strokes.firstKey(), Page::idStride);
        ink.undo();
        QCOMPARE(ink.sheet().strokes.size(), 129);
        QCOMPARE(ink.sheet().strokes.first().bounds, page.strokes.first().bounds);
    }

    void continuousInputNeverPersistsHalfAStroke()
    {
        QQuickWindow window;
        WritingSheet ink(window.contentItem());
        window.resize(440, 420);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QVERIFY(ink.saveAs(path("continuous")));
        const auto revision = ink.file().revision;
        QSignalSpy status(&ink, &WritingSheet::statusChanged);
        QTest::mouseClick(&window, Qt::LeftButton, Qt::NoModifier, {75, 85});
        QTest::mouseClick(&window, Qt::LeftButton, Qt::NoModifier, {77, 86});
        QVERIFY(ink.modified());
        QCOMPARE(status.count(), 1);
        QElapsedTimer elapsed;
        elapsed.start();
        while (elapsed.elapsed() < 6700 && revision == ink.file().revision) {
            QTest::mouseClick(&window, Qt::LeftButton, Qt::NoModifier, {80, 90});
            QTest::qWait(150);
        }
        QVERIFY(ink.file().revision > revision);
        QTest::mouseClick(&window, Qt::LeftButton, Qt::NoModifier, {125, 130});
        const auto before = ink.file().revision;
        QTest::mousePress(&window, Qt::LeftButton, Qt::NoModifier, {90, 140});
        QTest::qWait(900);
        QCOMPARE(ink.file().revision, before);
        QTest::mouseRelease(&window, Qt::LeftButton, Qt::NoModifier, {180, 145});
        QTRY_VERIFY(!ink.modified());
        QCOMPARE(ink.file().revision, before + 1);
        Page check;
        QString reason;
        QVERIFY(Document::load(ink.file(), 0, check, reason));
        QCOMPARE(check.strokes.size(), ink.sheet().strokes.size());
    }

    void cutRecovery_data()
    {
        QTest::addColumn<bool>("draft");
        QTest::addColumn<QString>("stage");
        for (bool draft : {false, true}) {
            for (QString stage : {"during", "autosaved", "paste", "write"}) {
                const auto name = (draft ? "draft-" : "saved-") + stage;
                QTest::newRow(qPrintable(name)) << draft << stage;
            }
        }
    }

    void cutRecovery()
    {
        QFETCH(bool, draft);
        QFETCH(QString, stage);
        const bool during = stage == "during";
        const auto profile = qEnvironmentVariable("FOLIO_TEST_CUT_PROFILE");
        const auto previous = QCoreApplication::applicationName();
        const auto reset = qScopeGuard([&] { QCoreApplication::setApplicationName(previous); });
        QCoreApplication::setApplicationName(profile.isEmpty() ? QUuid::createUuid().toString(QUuid::Id128) : profile);
        const auto root = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
        const auto source = root + "/Source.folio";
        const auto target = root + "/Target.folio";
        if (!profile.isEmpty()) {
            QQuickWindow window;
            WritingSheet ink(window.contentItem());
            window.resize(440, 420);
            window.show();
            QVERIFY(QTest::qWaitForWindowExposed(&window));
            QVERIFY(text(ink, "Original").isEmpty());
            QVERIFY(draft ? ink.save() : ink.saveAs(QUrl::fromLocalFile(source)));
            QCOMPARE(ink.draft(), draft);
            QTest::mouseClick(&window, Qt::LeftButton, {}, {150, 160});
            ink.setTool(Canvas::Select);
            QTest::mouseClick(&window, Qt::LeftButton, {}, {150, 160});
            QVERIFY(ink.hasSelection() && ink.modified());
            const auto cost = ink.historyBytes();
            QFile block(root + "/History");
            QVERIFY(block.open(QIODevice::WriteOnly | QIODevice::NewOnly));
            QVERIFY(!ink.cutSelection());
            QVERIFY(ink.error().contains("recovery"));
            QCOMPARE(ink.historyBytes(), cost);
            QCOMPARE(ink.sheet().strokes.size(), 2);
            QVERIFY(block.remove());
            if (during)
                connect(&ink, &Canvas::editApplied, &ink, [] { std::_Exit(47); });
            QVERIFY2(ink.cutSelection(), qPrintable(ink.error()));
            QVERIFY(!during);
            QVERIFY(text(ink, "Newer").isEmpty());
            QTRY_VERIFY(!ink.modified());
            if (stage == "autosaved")
                std::_Exit(47);
            QVERIFY(ink.newDocument());
            QVERIFY(text(ink, "Destination").isEmpty());
            QVERIFY(ink.saveAs(QUrl::fromLocalFile(target)));
            if (stage == "paste")
                connect(&ink, &Canvas::editApplied, &ink, [] { std::_Exit(47); });
            QVERIFY(ink.pasteAt({250, 260}).isEmpty());
            QCOMPARE(ink.sheet().strokes.size(), 2);
            // Interrupt the real destination transaction after writing the pasted objects.
            const auto stop = +[](sqlite3 *db, char **, const sqlite3_api_routines *) {
                return sqlite3_trace_v2(db, SQLITE_TRACE_STMT, [](unsigned, void *, void *, void *sql) {
                    if (QByteArrayView(static_cast<const char *>(sql)).startsWith("UPDATE document SET revision"))
                        std::_Exit(47);
                    return 0;
                }, nullptr);
            };
            QCOMPARE(sqlite3_auto_extension(reinterpret_cast<void (*)()>(stop)), SQLITE_OK);
            ink.save();
            QFAIL("The destination save did not reach the interruption point.");
        }
        QVERIFY(root.endsWith('/' + QCoreApplication::applicationName()) && !QFileInfo::exists(root));
        QVERIFY(QDir().mkpath(root));
        const auto cleanup = qScopeGuard([&] { QDir(root).removeRecursively(); });
        QProcess child;
        auto env = QProcessEnvironment::systemEnvironment();
        env.insert("FOLIO_TEST_CUT_PROFILE", QCoreApplication::applicationName());
        env.insert("TMPDIR", root);
        env.insert("TEMP", root);
        env.insert("QT_QPA_PLATFORM", "offscreen");
        env.insert("QT_QUICK_BACKEND", "software");
        child.setProcessEnvironment(env);
        child.setProcessChannelMode(QProcess::MergedChannels);
        child.start(QCoreApplication::applicationFilePath(), {QString("cutRecovery:") + QTest::currentDataTag()});
        QVERIFY(child.waitForFinished());
        QVERIFY2(child.exitCode() == 47, child.readAll().constData());

        Workspace workspace;
        const auto cuts = workspace.details()["cuts"].toList();
        QCOMPARE(cuts.size(), 1);
        QSignalSpy restored(&workspace, &Workspace::restored);
        workspace.restore(cuts.first().toMap()["path"].toString(), {}, QUrl::fromLocalFile(temp.path()));
        QTRY_COMPARE(restored.size(), 1);
        WritingSheet reopened;
        QVERIFY(reopened.openDocument(restored.first().first().toString()));
        QCOMPARE(reopened.sheet().strokes.size(), 2);
        QCOMPARE(reopened.sheet().strokes.last().samples.first().point, QPointF(150, 160));
        QVERIFY(reopened.openDocument(draft ? reopened.drafts().value(0) : source));
        QVERIFY(!reopened.canUndo());
        QCOMPARE(reopened.sheet().strokes.size(), during ? 1 : 2);
        QCOMPARE(reopened.sheet().strokes.last().object["txt"].toString(), during ? "Original" : "Newer");
        if (stage == "paste" || stage == "write") {
            if (stage == "write")
                QVERIFY(QFileInfo::exists(target + "-journal"));
            QVERIFY2(reopened.openDocument(target), qPrintable(reopened.error()));
            QCOMPARE(reopened.sheet().strokes.size(), 1);
            QCOMPARE(reopened.sheet().strokes.first().object["txt"].toString(), "Destination");
        }
    }

#ifdef Q_OS_UNIX
    void reopenThroughLinkedFolderRestoresPage()
    {
        QTemporaryDir folder;
        QVERIFY(folder.isValid());
        QVERIFY(QFile::link(folder.path(), temp.filePath("alias")));
        WritingSheet ink;
        ink.loadPage(blankPage());
        QVERIFY(ink.saveAs(path("alias/linked")));
        QVERIFY(ink.addPage());
        QVERIFY(ink.closeTab(0));
        QVERIFY(ink.reopenTab());
        QCOMPARE(ink.pageIndex(), 1);
    }
#endif

    void pagesAndHistoryAcrossTenTabs()
    {
        WritingSheet ink;
        ink.loadPage(blankPage());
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
        ink.setTool(Canvas::Pen);
        ink.setInkColor(Qt::red);
        ink.setWidthMm(1.75);
        ink.setTool(Canvas::Highlighter);
        ink.setInkColor(Qt::green);
        ink.captureView(1.5, 100, 200);
        for (int i = 1; i < 10; ++i) {
            QVERIFY(ink.newDocument());
            ink.setTool(Canvas::Pen);
            QCOMPARE(ink.widthMm(), 0.6);
            ink.setInkColor(Qt::blue);
            QVERIFY(ink.saveAs(path("tab" + QString::number(i))));
        }
        QCOMPARE(ink.tabs().size(), 10);
        QSignalSpy view(&ink, &WritingSheet::restoreView);
        QVERIFY(ink.openDocument(path("tab0").toLocalFile()));
        QCOMPARE(ink.tabIndex(), 0);
        QCOMPARE(ink.pageIndex(), 1);
        QCOMPARE(ink.tool(), Canvas::Highlighter);
        QCOMPARE(ink.inkColor(), QColor(Qt::green));
        ink.setTool(Canvas::Pen);
        QCOMPARE(ink.widthMm(), 1.75);
        QCOMPARE(ink.inkColor(), QColor(Qt::red));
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

    void rejectedEditRestoresCanvasBeforeNotifyingObservers()
    {
        struct FullHistory : WritingSheet {
            QString record(const PageEdit &) override { return "Full"; }
        } ink;
        QSignalSpy applied(&ink, &Canvas::editApplied);
        QCOMPARE(text(ink, "Rejected"), "Full");
        QVERIFY(ink.sheet().strokes.isEmpty());
        QVERIFY(!ink.modified());
        QVERIFY(applied.isEmpty());
    }

    void resizeKeepsSharedPictureUndoable()
    {
        Document::File file;
        QString reason;
        QVERIFY(Document::create(file, path("picture").toLocalFile(), blankPage({{"size", "a0"}}), reason));
        WritingSheet ink;
        QVERIFY(ink.openDocument(file.path));
        const auto source = temp.filePath("solid.png");
        {
            QImage image(6000, 6000, QImage::Format_RGB32);
            image.fill(Qt::blue);
            QVERIFY(image.save(source));
        }
        QVERIFY(ink.insertPicture(QUrl::fromLocalFile(source), {1500, 1500}).isEmpty());
        const auto original = ink.sheet().strokes.first().bounds;
        QVERIFY(ink.resizeSelection(0.8).isEmpty());
        const auto resized = ink.sheet().strokes.first().bounds;
        QVERIFY(resized.width() < original.width());
        QVERIFY(ink.canUndo());
        QVERIFY(ink.historyBytes() <= Change::limit);
        ink.undo();
        QCOMPARE(ink.sheet().strokes.first().bounds, original);
        ink.redo();
        QCOMPARE(ink.sheet().strokes.first().bounds, resized);
    }

    void moveAndTrashFolderWithTwoOpenDocuments()
    {
        WritingSheet ink;
        const auto folder = temp.filePath("source");
        const auto next = temp.filePath("renamed");
        QVERIFY(QDir().mkdir(folder));
        QVERIFY(ink.saveAs(path("source/A")));
        QVERIFY(ink.newDocument());
        QVERIFY(ink.saveAs(path("source/B")));
        QVERIFY(text(ink, "Before moving").isEmpty());
        QVERIFY(ink.prepareFileOperation(folder));
        QVERIFY(QDir().rename(folder, next));
        ink.filesMoved(folder, next);
        QCOMPARE(ink.filePath(), path("renamed/B").toLocalFile());
        QVERIFY(ink.activateTab(0));
        QVERIFY(ink.activateTab(1));
        QCOMPARE(ink.sheet().strokes.size(), 1);
        QVERIFY(ink.prepareFileOperation(next));
        QVERIFY(QDir().rename(next, temp.filePath("mock trash")));
        ink.filesTrashed(next);
        QCOMPARE(ink.tabs().size(), 1);
        QVERIFY(ink.filePath().isEmpty() && ink.draft());
    }

    void rejectOversizedRemovalBeforeWritingEitherFile()
    {
        Document::File source;
        QString reason;
        QList<int> indexes;
        for (int i = 0; i < 8; ++i) {
            // Seven full-color surfaces fit. Eight plus the replacement page exceed the 256 MiB budget.
            auto page = blankPage({{"size", "a4"}, {"template", "math"}, {"bg", QString("#f%1efdf").arg(i)}});
            if (i == 0)
                QVERIFY(Document::create(source, path("large").toLocalFile(), page, reason));
            else
                QVERIFY(Document::insert(source, i, page, reason));
            indexes << i;
        }

        WritingSheet ink;
        ink.loadPage(blankPage());
        QVERIFY(ink.saveAs(path("other")));
        QVERIFY(text(ink, "Other tab").isEmpty());
        QVERIFY(ink.save());
        const auto other = ink.file();
        QVERIFY(ink.openDocument(source.path));
        QVERIFY(text(ink, "Keep me").isEmpty());
        QVERIFY(ink.save());
        const auto revision = ink.file().revision;
        const auto cost = ink.historyBytes();
        QVERIFY(!ink.editPages(indexes, "remove"));
        QVERIFY(ink.error().contains("undo"));
        QVERIFY(!ink.transferPages(indexes, other.path));
        QVERIFY(ink.error().contains("undo"));
        Document::File disk;
        QVERIFY(Document::open(disk, source.path, reason));
        QCOMPARE(disk.revision, revision);
        QCOMPARE(disk.pages, source.pages);
        QVERIFY(Document::open(disk, other.path, reason));
        QCOMPARE(disk.revision, other.revision);
        QCOMPARE(ink.historyBytes(), cost);
        QVERIFY(ink.canUndo());
        QVERIFY(ink.activateTab(0));
        QVERIFY(ink.canUndo());
        QVERIFY(ink.activateTab(1));
        indexes.removeLast();
        QVERIFY2(ink.editPages(indexes, "remove"), qPrintable(ink.error()));
        ink.undo();
        QCOMPARE(ink.file().pages, source.pages);
        QCOMPARE(ink.sheet().strokes.first().object["txt"].toString(), "Keep me");
    }

    void transferVerifiesDestinationBeforeRemovingSource()
    {
        WritingSheet ink;
        ink.loadPage(blankPage());
        QVERIFY(ink.saveAs(path("from")));
        QVERIFY(text(ink, "Giữ lại").isEmpty());
        QVERIFY(ink.addPage());
        QVERIFY(ink.newDocument(true));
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
