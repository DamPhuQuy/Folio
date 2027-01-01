#include "workspace/workspace.h"
#include "workspace/recovery/migration.h"
#include "workspace/recovery/backup.h"
#include "document/document.h"
#include "document/names.h"
#include "library/library.h"
#include "sharing/archive/exchange.h"
#include "page/format/codec.h"
#include "page/paper/paper.h"
#include "page/format/png.h"
#include "sheet/pages/preview.h"

#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QQuickItem>
#include <QScopeGuard>
#include <QtTest>

class WorkspaceTests : public QObject {
    Q_OBJECT

    QTemporaryDir settings;
    const QDateTime now = QDateTime::fromString("2026-10-10T12:00:00Z", Qt::ISODate);
    QString error;

    static void write(const QString &path, const QByteArray &data)
    {
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write(data), data.size());
    }

    static QByteArray read(const QString &path)
    {
        QFile file(path);
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray{};
    }

    static Page sheet()
    {
        auto page = blankPage({{"size", "a8"}, {"template", "blank"}});
        page.strokes[1].appendExact({12, 9}, 0.73);
        page.metadata += Png::chunk("sINK", "GIF89a");
        return page;
    }

private slots:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        QSettings::setPath(QSettings::NativeFormat, QSettings::UserScope, settings.path());
    }

    void portableNames()
    {
        QTemporaryDir tmp;
        write(tmp.filePath("Đồ Án.folio"), "original");
        QCOMPARE(Files::uniquePath(tmp.path(), "đồ án.folio"), tmp.filePath("đồ án (1).folio"));
        QVERIFY(Files::exists(tmp.path(), QString("Đồ Án.folio").normalized(QString::NormalizationForm_D)));
        for (const QString name : {"con", "PRN.doc", "COM1", "LPT²", "a/", "b\\", "e:", "x?", "ok.", ".."}) {
            QVERIFY(!Files::nameError(name).isEmpty());
            QVERIFY(Files::nameError(Files::safeName(name)).isEmpty());
        }
        const auto longName = QString("Việt").repeated(200);
        QVERIFY(!Files::nameError(longName).isEmpty());
        QVERIFY(Files::nameError(Files::safeName(longName) + ".folio").isEmpty());
    }

    void nativeAndArchive()
    {
        QTemporaryDir tmp;
        Library::Book book;
        QVERIFY(Library::create(tmp.path(), book, error));
        auto pages = QJsonArray{QJsonObject{{"file", "2-3.png"}, {"blank", true}},
                                QJsonObject{{"file", "2-1.png"}, {"blank", true}, {"paper", QJsonObject{{"size","a8"}}}}};
        const QJsonObject note{{"id", 2}, {"parent", 1}, {"type", "note"}, {"name", "Đề / 1"},
                               {"note", QJsonObject{{"pages", pages}, {"currentPage", 1}}}};
        book.index["items"] = QJsonArray{book.index["items"].toArray().at(0), note};
        book.index["nextId"] = 3;
        QVERIFY(Library::saveIndex(book, error));
        auto input = sheet();
        input.strokes[2].appendExact({22, 15}, 0.8);
        const auto png = writePage(input, error);
        QVERIFY(Library::savePng(book, "2-3.png", png, error));
        QVERIFY(Library::savePng(book, "2-2.png", png, error));
        auto archive = tmp.filePath("note.wcanvas");
        QVERIFY2(Exchange::exportNote(book, note, archive, error), qPrintable(error));
        const auto original = read(archive);
        QVERIFY(!Migration::convert(book.root, book.root + "/Scribble").error.isEmpty());
        for (const auto &source : {book.root, archive}) {
            const auto result = Migration::convert(source, tmp.path());
            QVERIFY2(result.paths.size() == 1, qPrintable(result.error + result.report.join('\n')));
            Document::File file;
            QVERIFY(Document::open(file, result.paths.first(), error));
            QCOMPARE(file.pages.size(), 2);
            Page page;
            QVERIFY(Document::load(file, 0, page, error));
            QCOMPARE(page.strokes.keys(), QList<int>({Page::idStride, 2 * Page::idStride}));
            QCOMPARE(page.strokes.first().samples.first().point, QPointF(12, 9));
            QCOMPARE(page.strokes.last().samples.first().point, QPointF(22, 15));
            QCOMPARE(page.metadata, input.metadata);
            QVERIFY(Document::load(file, 1, page, error));
            QVERIFY(page.strokes.isEmpty());
        }
        QCOMPARE(read(archive), original);
        QCOMPARE(read(book.root + "/Scribble/2-3.png"), png);
        auto broken = original;
        const auto offset = broken.indexOf(Png::signature);
        QVERIFY(offset > 0);
        broken[offset] = '!';
        write(archive, broken);
        const auto result = Migration::convert(archive, tmp.path());
        QVERIFY2(result.report.join(' ').contains("1/2 pages"), qPrintable(result.error + result.report.join(' ')));
        QCOMPARE(read(archive), broken);
    }

    void damagedLegacyAndFolio()
    {
        QTemporaryDir tmp;
        const auto root = tmp.filePath("legacy");
        QVERIFY(QDir().mkpath(root + "/Scribble"));
        QJsonArray pages;
        for (int i = 0; i < 100; ++i) {
            QJsonObject page{{"paper", QJsonObject{{"size", "a8"}, {"number", i + 1}}}};
            if (i == 51)
                page["file"] = "missing.png";
            pages.append(page);
        }
        const QJsonObject note{{"id", 3}, {"type", "note"}, {"parent", 2}, {"name", "CON"},
                               {"note", QJsonObject{{"pages", pages}}}};
        const QJsonArray items{QJsonObject{{"id", 1}, {"type", "folder"}, {"parent", 0}, {"name", "Book"}},
                               QJsonObject{{"id", 2}, {"type", "folder"}, {"parent", 1}, {"name", "Ghi chú"}}, note};
        const auto json = QJsonDocument(QJsonObject{{"version", 1}, {"nextId", 4}, {"items", items}}).toJson();
        write(root + "/index.json", "{");
        write(root + "/index.json.bak", json);
        auto result = Migration::convert(root, tmp.path());
        QVERIFY2(result.paths.size() == 1, qPrintable(result.error + result.report.join('\n')));
        QVERIFY(result.paths.first().endsWith("Ghi chú/_CON.folio"));
        QCOMPARE(read(root + "/index.json.bak"), json);
        QCOMPARE(read(root + "/index.json"), "{");
        for (int pass = 0; pass < 2; ++pass) {
            Document::File file;
            QVERIFY2(result.report.join('\n').contains("99/100"), qPrintable(result.report.join('\n')));
            QVERIFY(Document::open(file, result.paths.first(), error));
            QCOMPARE(file.pages.size(), 100);
            Page page;
            QVERIFY(Document::load(file, 51, page, error));
            QVERIFY(page.paper["recovery"].toString().contains("52"));
            QVERIFY(Document::load(file, 52, page, error));
            QCOMPARE(page.paper["number"].toInt(), 53);
            if (pass == 0) {
                auto damaged = read(file.path);
                const auto index = damaged.indexOf("{\"recovery\"");
                QVERIFY(index > 0);
                damaged[index] = '!';
                write(file.path, damaged);
                result = Migration::convert(file.path, tmp.path());
                QCOMPARE(read(file.path), damaged);
            }
        }
    }

    void futureVersionAndCancellation()
    {
        QTemporaryDir tmp;
        Document::File file;
        QVERIFY(Document::create(file, tmp.filePath("future.folio"), sheet(), error));
        auto data = read(file.path);
        data[63] = 2; // SQLite user_version, big endian at offset 60.
        write(file.path, data);
        QVERIFY(!Document::open(file, file.path, error));
        std::stop_source canceled;
        canceled.request_stop();
        QVERIFY(Migration::convert(file.path, tmp.path(), canceled.get_token()).paths.isEmpty());
        const auto result = Migration::convert(file.path, tmp.path());
        QVERIFY2(result.paths.size() == 1, qPrintable(result.error + result.report.join(' ')));
        QCOMPARE(read(file.path), data);
        Document::File copy;
        QVERIFY(Document::open(copy, result.paths.first(), error));
    }

    void versions()
    {
        QTemporaryDir tmp;
        const auto root = tmp.filePath("History");
        Document::File file;
        auto page = sheet();
        QVERIFY(Document::create(file, tmp.filePath("x.folio"), page, error));
        const auto budget = 2LL << 30;
        for (const int offset : {-31*86400, -30*86400, -8*86400, -8*86400+900, -7*86400, -7*86400+900, -899, 0}) {
            QVERIFY(Document::save(file, 0, page, error));
            QCOMPARE(Backup::checkpoint(root, file.path, budget, now.addSecs(offset)), QString());
        }
        auto versions = Backup::history(root, file.path);
        QCOMPARE(versions.size(), 5);
        write(root + "/draft.folio", "pending");
        QCOMPARE(Backup::prune(root, QFileInfo(versions.first()).size(), now), QString());
        QCOMPARE(Backup::history(root, file.path), QStringList{versions.first()});
        QCOMPARE(read(root + "/draft.folio"), "pending");
    }

    void privateCutPages()
    {
        QTemporaryDir tmp;
        const auto root = tmp.filePath("History");
        const auto page = sheet();
        Document::File file;
        QVERIFY(Document::create(file, tmp.filePath("Source.folio"), page, error));
        const auto size = file.size;
        QVERIFY(Backup::checkpoint(root, file.path, size, now).isEmpty());
        const auto versions = Backup::history(root, {});
        QCOMPARE(versions.size(), 1);
        QVERIFY(!Backup::checkpointCut(root, "A p1", page, size, now).isEmpty());
        QVERIFY(Backup::cutPages(root).isEmpty());
        QCOMPARE(Backup::history(root, {}), versions);
        QVERIFY(Backup::checkpointCut(root, "A p1", page, 2 * size, now).isEmpty());
        const auto cuts = Backup::cutPages(root);
        QCOMPARE(cuts.size(), 1);
        QVERIFY(!Backup::checkpointCut(root, "B p1", page, 2 * size, now.addSecs(1)).isEmpty());
        QCOMPARE(Backup::cutPages(root), cuts);
        QCOMPARE(Backup::history(root, {}), versions);
#ifdef Q_OS_UNIX
        const auto folder = root + "/Cuts";
        const auto owner = QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner;
        QVERIFY(QFile::setPermissions(folder, owner | QFile::ReadGroup));
        QVERIFY(!Backup::checkpointCut(root, "A p1", page, 3 * size, now.addSecs(2)).isEmpty());
        QVERIFY(QFile::setPermissions(folder, owner));
#endif
        QVERIFY(Document::save(file, 0, page, error));
        QVERIFY(Backup::checkpoint(root, file.path, size, now.addDays(8)).isEmpty());
        QVERIFY(Backup::cutPages(root).isEmpty());
        QCOMPARE(Backup::history(root, {}).size(), 1);
        QVERIFY(!QFileInfo::exists(versions.first()));
    }

    void incrementalBackup()
    {
        QTemporaryDir tmp;
        auto root = tmp.filePath("Book");
        const auto destination = root + "/USB";
        QVERIFY(QDir().mkpath(destination));
        Document::File first, second;
        auto page = sheet();
        const auto metadata = page.metadata;
        QVERIFY(Document::create(first, root + "/first.folio", page, error));
        QVERIFY(Document::create(second, root + "/second.folio", page, error));
        Backup::Sources sources{{root}, {}, tmp.filePath("History")};
        QVERIFY(Backup::checkpoint(sources.history, first.path, 1 << 25, now).isEmpty());
        QVERIFY(Backup::checkpointCut(sources.history, "Private p1", page, 1 << 25, now).isEmpty());
        const Backup::Policy policy{1, 2, 2};
        for (int days : {-45, -20, -18, -7, 0}) {
            QVERIFY(Document::save(first, 0, page, error));
            if (days == 0)
                QVERIFY(QFile::rename(second.path, root + "/renamed.folio"));
            QCOMPARE(Backup::save(destination, sources, policy, now.addDays(days)), QString());
        }
        auto points = Backup::snapshots(destination);
        QCOMPARE(points.size(), 3);
        QCOMPARE(Backup::save(destination, sources, policy, now.addDays(1)), QString());
        QCOMPARE(Backup::snapshots(destination), points);
        for (const auto &point : points) {
            QCOMPARE(Backup::contents(point).size(), 3); // Two documents and a whole-document version.
            const auto folder = Backup::restore(point, {}, tmp.path(), error);
            QVERIFY2(!folder.isEmpty(), qPrintable(error));
            QVERIFY(QFileInfo::exists(folder + "/Book/first.folio"));
            QVERIFY(QFileInfo::exists(folder + "/Version history"));
            const auto entry = point == points.first() ? "Book/renamed.folio" : "Book/second.folio";
            const auto copy = Backup::restore(point, entry, tmp.path(), error);
            Document::File file;
            QVERIFY(Document::open(file, copy, error));
            QVERIFY(Document::load(file, 0, page, error));
            QCOMPARE(page.metadata, metadata);
        }
        const auto store = QFileInfo(points.first()).absolutePath();
        const auto before = Backup::bytes(store);
        QVERIFY(!Backup::save(destination + "/offline", sources, policy, now).isEmpty());
        QVERIFY(Document::save(first, 0, page, error));
        const auto bad = tmp.filePath("invalid.folio");
        write(bad, "broken");
        sources.files << bad;
        QVERIFY(!Backup::save(destination, sources, policy, now.addDays(1)).isEmpty());
        QCOMPARE(Backup::bytes(store), before);
        QCOMPARE(Backup::snapshots(destination), points);
        const auto fake = store + "/unsafe.json";
        const auto record = QJsonDocument::fromJson(read(points.first())).object().value("Book/first.folio");
        write(fake, QJsonDocument(QJsonObject{{"../bad.folio", record}}).toJson());
        QVERIFY(Backup::restore(fake, {}, tmp.path(), error).isEmpty());
        QVERIFY(!QFileInfo::exists(tmp.filePath("bad.folio")));
    }

    void namedDocumentsDefaultToCanvas()
    {
        QTemporaryDir tmp;
        Workspace workspace;
        workspace.setDefaultPaper({{"size", "a5"}});
        const auto canvas = workspace.create(tmp.path(), "Ideas", false);
        const auto paper = workspace.create(tmp.path(), "Pages", false, true);
        QString error;
        Document::File file;
        Page page;
        QVERIFY(Document::open(file, canvas, error) && Document::load(file, 0, page, error));
        QVERIFY(page.isCanvas());
        QVERIFY(Document::open(file, paper, error) && Document::load(file, 0, page, error));
        QVERIFY(!page.isCanvas());
        QCOMPARE(page.paper["size"].toString(), "a5");
    }

    void externalMoveBeforeOpeningSidebar()
    {
        QTemporaryDir tmp;
        Workspace workspace;
        QSignalSpy moved(&workspace, &Workspace::moved);
        QSignalSpy missing(&workspace, &Workspace::unavailable);
        const auto path = workspace.create(tmp.path(), "File", false);
        const auto target = tmp.filePath("Renamed.folio");
        QVERIFY(workspace.setProperty("current", path));
        QVERIFY(QFile::rename(path, target));
        QTRY_COMPARE(moved.size(), 1);
        QCOMPARE(moved.first().at(1).toString(), target);
        QVERIFY(workspace.setProperty("current", target));
        QVERIFY(QFile::remove(target));
        QTRY_COMPARE(missing.size(), 1);
    }

    void backupDestinationChangedDuringRun()
    {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        QDir dir(tmp.path());
        QVERIFY(dir.mkdir("A") && dir.mkdir("B"));
        Workspace first;
        Workspace second;
        first.configure({{"destination", dir.filePath("A")}, {"hours", 6}});
        second.configure({{"weekly", 3}});
        QCOMPARE(second.preferences()["hours"].toInt(), 6);
        const auto file = first.create(tmp.path(), "note", false);
        QVERIFY(!file.isEmpty());
        first.recordOpen(file);
        first.backup();
        first.configure({{"destination", dir.filePath("B")}});
        QCOMPARE(first.preferences()["weekly"].toInt(), 3);
        QTRY_VERIFY(!first.property("backingUp").toBool());
        QCOMPARE(first.details()["last"].toString(), "Never");
        QVERIFY(!Backup::snapshots(dir.filePath("A")).isEmpty());
        first.backup();
        QTRY_VERIFY(!first.property("backingUp").toBool());
        QVERIFY2(first.details()["last"].toString() != "Never", qPrintable(first.status()));
    }

    void independentWorkspaceLists()
    {
        QTemporaryDir tmp;
        Workspace first, second;
        const auto directory = QFileInfo(tmp.path()).canonicalFilePath();
        const auto note = first.create(directory, "Note", false);
        QVERIFY(!note.isEmpty());
        first.pin(QUrl::fromLocalFile(directory));
        second.recordOpen(note);
        first.favorite(note);
        QSettings saved("Folio", QCoreApplication::applicationName());
        saved.beginGroup("workspace");
        QVERIFY(saved.value("pins").toStringList().contains(directory));
        QCOMPARE(saved.value("recent").toStringList().value(0), note);
        QCOMPARE(saved.value("favorites").toStringList().value(0), note);
        second.unpin(directory);
        first.favorite(note);
        QVERIFY(!saved.value("pins").toStringList().contains(directory));
        QVERIFY(!saved.value("favorites").toStringList().contains(note));
    }

    void sidebarAndSettings()
    {
        QQmlApplicationEngine engine;
        engine.loadFromModule("Folio", "Main");
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window && QTest::qWaitForWindowActive(window));
        auto *explorer = window->findChild<QObject *>("explorer");
        auto *panel = window->findChild<QQuickItem *>("explorerPanel");
        QVERIFY(!window->findChild<QObject *>("settingsDialog"));
        auto *workspace = window->findChild<Workspace *>("workspace");
        auto *search = window->findChild<QQuickItem *>("explorerSearch");
        QVERIFY(explorer && panel && workspace && search);
        window->resize(750, 480);
        QTest::keyClick(window, Qt::Key_B, Qt::ControlModifier);
        QTRY_VERIFY(panel->isVisible());
        QVERIFY(explorer->property("blockingInput").toBool());
        QVERIFY(explorer->setProperty("pinned", true));
        QVERIFY(explorer->property("inset").toReal() >= 264);
        QVERIFY(!explorer->property("blockingInput").toBool());
        QTRY_VERIFY(!workspace->entries().isEmpty());
        QTest::keyClick(window, Qt::Key_X);
        QVERIFY(!search->property("text").toString().isEmpty());
        auto *clear = window->findChild<QQuickItem *>("clearSearch");
        QVERIFY(clear && clear->isVisible());
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          clear->mapToScene(clear->boundingRect().center()).toPoint());
        QVERIFY(search->property("text").toString().isEmpty());
        QVERIFY(search->hasActiveFocus());
        QTRY_VERIFY(!workspace->entries().isEmpty());
        QTest::keyClick(window, Qt::Key_X);
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!panel->isVisible());
        QVERIFY(workspace->entries().isEmpty());
        QSignalSpy changes(workspace, &Workspace::entriesChanged);
        QVERIFY(!changes.wait(250)); // Esc was pressed before the 120 ms search delay.
        QVERIFY(QMetaObject::invokeMethod(explorer, "settings"));
        QTRY_VERIFY(window->findChild<QObject *>("settingsDialog"));
        QPointer<QObject> settingsDialog = window->findChild<QObject *>("settingsDialog");
        QTRY_VERIFY(settingsDialog && settingsDialog->property("visible").toBool());
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!settingsDialog);
    }

    void quickFindAndReadOnlyRecovery()
    {
        QTemporaryDir tmp;
        QQmlApplicationEngine engine;
        engine.loadFromModule("Folio", "Main");
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
        QVERIFY(window && QTest::qWaitForWindowActive(window));
        auto *workspace = window->findChild<Workspace *>("workspace");
        auto *search = window->findChild<QQuickItem *>("explorerSearch");
        auto *explorer = window->findChild<QObject *>("explorer");
        auto *dialog = window->findChild<QObject *>("draftPreview");
        auto *ink = window->findChild<WritingSheet *>("ink");
        QVERIFY(workspace && search && explorer && dialog && ink);
        const auto root = QFileInfo(tmp.path()).canonicalFilePath();
        workspace->pin(QUrl::fromLocalFile(root));
        const auto old = workspace->create(root, "QuickFind1", false);
        const auto match = workspace->create(root, "QuickFind2", false);
        QVERIFY(!old.isEmpty() && !match.isEmpty());
        QTest::keyClick(window, Qt::Key_B, Qt::ControlModifier);
        QTRY_VERIFY(search->hasActiveFocus());
        QVERIFY(search->setProperty("text", "QuickFind"));
        QTest::keyClick(window, Qt::Key_1);
        QTRY_COMPARE(workspace->entries().value(0).toMap()["path"].toString(), old);
        QSignalSpy opened(ink, &WritingSheet::fileOpened);
        QTest::keyClick(window, Qt::Key_Backspace);
        QTest::keyClick(window, Qt::Key_2);
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_COMPARE(ink->filePath(), match);
        QCOMPARE(opened.size(), 1);
        workspace->unpin(root);

        QVERIFY(ink->putText(0, {55, 42}, {{"txt", "Unsaved"}, {"size", 32}}).isEmpty());
        const auto offline = tmp.filePath("offline");
        QVERIFY(QFile::rename(match, offline));
        QVERIFY(!ink->save());
        const auto recovery = ink->recovery();
        QVERIFY(QFileInfo::exists(recovery));
        const auto cleanup = qScopeGuard([&] { QFile::remove(recovery); });
        QVERIFY(QFile::rename(offline, match));
        const auto decoded = PagePreview::decodedCount();
        QVERIFY(QMetaObject::invokeMethod(explorer, "choose", Q_ARG(QVariant, recovery)));
        QTRY_VERIFY(dialog->property("visible").toBool());
        QVERIFY(!dialog->property("deleting").toBool());
        auto *preview = dialog->findChild<PagePreview *>();
        QVERIFY(preview && preview->isVisible());
        QCOMPARE(preview->property("draftPath").toString(), recovery);
        QCOMPARE(preview->property("index").toInt(), 0);
        QTRY_VERIFY(PagePreview::decodedCount() > decoded);
        QCOMPARE(ink->filePath(), match);
        QCOMPARE(opened.size(), 1);
        QVERIFY(ink->modified() && ink->canUndo());
        QVERIFY(QMetaObject::invokeMethod(dialog, "reject"));
        QVERIFY(ink->save());
    }

    void stopSearchKeepsCurrentFileWatch()
    {
        QTemporaryDir tmp;
        Workspace workspace;
        const auto root = QFileInfo(tmp.path()).canonicalFilePath();
        workspace.pin(QUrl::fromLocalFile(root));
        const auto path = workspace.create(root, "Original", false);
        QVERIFY(!path.isEmpty());
        QVERIFY(workspace.setProperty("current", path));
        workspace.browse("Original.folio");
        QTRY_COMPARE(workspace.entries().size(), 1);
        workspace.browse("");
        workspace.stopBrowsing();
        QSignalSpy changes(&workspace, &Workspace::entriesChanged);
        QSignalSpy moved(&workspace, &Workspace::moved);
        const auto target = root + "/Moved.folio";
        QVERIFY(QFile::rename(path, target));
        QTRY_COMPARE(moved.size(), 1);
        QCOMPARE(moved.first().at(1).toString(), target);
        QVERIFY(workspace.entries().isEmpty());
        QVERIFY(changes.isEmpty());
        workspace.browse("Moved.folio");
        QTRY_COMPARE(workspace.entries().size(), 1);
        QCOMPARE(workspace.entries().first().toMap()["path"].toString(), target);
        workspace.unpin(root);
    }

    void explorer()
    {
        QTemporaryDir tmp;
        Workspace workspace;
        const auto root = QFileInfo(tmp.path()).canonicalFilePath();
        workspace.pin(QUrl::fromLocalFile(root));
        const auto folder = workspace.create(root, "Việt", true);
        const auto path = workspace.create(folder, "Đề", false);
        QVERIFY(!path.isEmpty());
        QVERIFY(!workspace.nameError(folder, "đề", false).isEmpty());
        QSignalSpy copied(&workspace, &Workspace::copied);
        workspace.duplicate(path);
        QCOMPARE(copied.size(), 1);
        QCOMPARE(copied.takeFirst(), QVariantList({folder + "/Đề (1).folio", false}));
        QVERIFY(QFileInfo::exists(folder + "/Đề (1).folio"));
        workspace.duplicate(folder);
        QCOMPARE(copied.size(), 1);
        QCOMPARE(copied.takeFirst(), QVariantList({folder + " (1)", true}));
        QVERIFY(QFileInfo::exists(folder + " (1)/Đề.folio"));
        workspace.recordOpen(path);
        workspace.browse("việt/");
        QTRY_COMPARE(workspace.entries().size(), 2);
        QCOMPARE(workspace.entries().first().toMap()["path"].toString(), path);
        QSignalSpy moved(&workspace, &Workspace::moved);
        QVERIFY(QFile::rename(path, folder + "/new.folio"));
        QTRY_COMPARE(moved.size(), 1);
        write(folder + "/other.txt", "keep");
        const auto warning = workspace.confirmTrash(folder);
        QVERIFY(warning.contains("3 items") && warning.contains("outside Folio"));
        write(folder + "/other2", "keep");
        workspace.trash(folder, warning);
        workspace.unpin(root);
        QCOMPARE(read(folder + "/other.txt"), "keep");
    }
};

QTEST_MAIN(WorkspaceTests)
#include "workspace_tests.moc"
