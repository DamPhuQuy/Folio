#include "sheet/output/exporter.h"
#include "sheet/writingsheet.h"
#include "page/paper/paper.h"

#include <QFileDialog>
#include <QFileSystemModel>
#include <QListView>
#include <QPainter>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QSettings>
#include <QtTest>

class ExporterTests : public QObject {
    Q_OBJECT
    QTemporaryDir tmp;
private slots:
    void initTestCase()
    {
        QVERIFY(tmp.isValid());
        QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
        Canvas::configureSurface();
        QCoreApplication::setOrganizationName("Folio tests");
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QStandardPaths::setTestModeEnabled(true);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, tmp.path());
    }

    void paperDraftAtMinimumSize()
    {
        QQmlEngine engine;
        QQmlComponent scene(&engine);
        scene.setData(R"(
            import QtQuick
            import QtQuick.Controls.Basic
            import Folio
            ApplicationWindow {
                width: 750
                height: 480
                minimumWidth: 750
                maximumWidth: 750
                minimumHeight: 480
                maximumHeight: 480
                visible: true
                WritingSheet { id: sheet }
                ExportDialog { id: dialog; ink: sheet; objectName: "dialog" }
                Component.onCompleted: {
                    sheet.newDocument(true)
                    sheet.closeTab(0)
                    dialog.choose()
                }
            }
        )", {});
        QVERIFY2(scene.isReady(), qPrintable(scene.errorString()));
        QScopedPointer<QObject> object(scene.create());
        auto *window = qobject_cast<QQuickWindow *>(object.data());
        QVERIFY(window && QTest::qWaitForWindowActive(window));
        QTRY_COMPARE(window->size(), QSize(750, 480));
        auto *dialog = window->findChild<QObject *>("dialog");
        auto *panel = window->findChild<QObject *>("exportDialog");
        auto *ink = window->findChild<WritingSheet *>();
        auto *exporter = window->findChild<Exporter *>();
        QVERIFY(dialog && panel && ink && exporter);
        QTRY_VERIFY(panel->property("visible").toBool());
        QVERIFY(dialog->setProperty("folder", QUrl::fromLocalFile(tmp.path())));
        auto *button = window->findChild<QQuickItem *>("confirmExport");
        QVERIFY(button && button->isEnabled());
        auto *scope = window->findChild<QQuickItem *>("exportScope");
        auto *range = window->findChild<QQuickItem *>("exportRange");
        auto *issue = window->findChild<QQuickItem *>("exportIssue");
        QVERIFY(scope && range && issue);
        QVERIFY(scope->isVisible());
        QVERIFY(scope->setProperty("currentIndex", 2));
        QVERIFY(range->setProperty("text", "1,4"));
        QVERIFY(QMetaObject::invokeMethod(range, "textEdited"));
        QTRY_VERIFY(issue->isVisible() && issue->height() > 0 && !button->isEnabled());
        QVERIFY(issue->property("text").toString().contains("between 1 and 1"));
        QTRY_VERIFY(QRectF(0, 0, 750, 480).contains(issue->mapRectToScene(issue->boundingRect())));
        QVERIFY(range->setProperty("text", "1"));
        QVERIFY(QMetaObject::invokeMethod(range, "textEdited"));
        QTRY_VERIFY(!issue->isVisible() && button->isEnabled());
        const auto rect = button->mapRectToScene(button->boundingRect());
        QVERIFY(QRectF(0, 0, 750, 480).contains(rect));
        QSignalSpy completed(exporter, &Exporter::finished);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, rect.center().toPoint());
        QTRY_COMPARE(completed.size(), 1);
        QVERIFY(!ink->busy());
        QVERIFY(ink->filePath().isEmpty());
        QVERIFY(QFileInfo::exists(tmp.filePath("Untitled.pdf")));
        const auto written = dialog->property("written").value<QList<QUrl>>();
        QCOMPARE(written, QList{QUrl::fromLocalFile(tmp.filePath("Untitled.pdf"))});
        QCOMPARE(exporter->defaults().value("destination").toUrl(), QUrl::fromLocalFile(tmp.path()));
        Document::File file;
        QString error;
        const auto page = blankPage({{"size", "a8"}});
        QVERIFY(Document::create(file, tmp.filePath("Two.folio"), page, error));
        QVERIFY(Document::insert(file, 1, page, error));
        QVERIFY(ink->openDocument(file.path));
        QVERIFY(QMetaObject::invokeMethod(dialog, "shareCopy"));
        QTRY_VERIFY(panel->property("visible").toBool());
        QVERIFY(QMetaObject::invokeMethod(dialog, "flip", Q_ARG(QVariant, QVariant(1))));
        auto *name = window->findChild<QQuickItem *>("exportName");
        QVERIFY(name);
        name->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_End);
        QTest::keyClick(window, Qt::Key_X);
        QVERIFY(name->property("text").toString().endsWith('x', Qt::CaseInsensitive));
        QCOMPARE(dialog->property("index").toInt(), 1);
        QTest::keyClick(window, Qt::Key_Slash);
        QVERIFY(!button->isEnabled());
        QTest::keyClick(window, Qt::Key_Backspace);
        QVERIFY(button->isEnabled());
        QCOMPARE(dialog->property("index").toInt(), 1);
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!panel->property("visible").toBool());
    }

    void chooseMultipleDocuments()
    {
        QTemporaryDir folder;
        QVERIFY(folder.isValid());
        const auto page = blankPage({{"size", "a8"}});
        for (const auto *name : {"Alpha.folio", "Beta.folio"}) {
            Document::File file;
            QString error;
            QVERIFY(Document::create(file, folder.filePath(name), page, error));
            QVERIFY(Document::insert(file, 1, page, error));
        }

        QQmlApplicationEngine engine;
        engine.loadFromModule("Folio", "Main");
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
        QVERIFY(window && QTest::qWaitForWindowActive(window));
        QTest::keyClick(window, Qt::Key_E, Qt::ControlModifier);
        auto *exporter = window->findChild<Exporter *>();
        QVERIFY(exporter);
        exporter->chooseDocuments();
        auto *picker = qobject_cast<QFileDialog *>(QApplication::activeModalWidget());
        QVERIFY(picker);
        QCOMPARE(picker->windowHandle()->transientParent(), window);
        picker->setDirectory(folder.path());
        picker->setViewMode(QFileDialog::List);
        for (auto *view : picker->findChildren<QListView *>()) {
            if (!qobject_cast<QFileSystemModel *>(view->model()))
                continue;
            QTRY_COMPARE(view->model()->rowCount(view->rootIndex()), 2);
            QTest::keyClick(view, Qt::Key_A, Qt::ControlModifier);
        }
        QCOMPARE(picker->selectedFiles().size(), 2);
        QVERIFY(QMetaObject::invokeMethod(picker, "accept"));
        const auto plan = exporter->plan(1, {}, "pdf", "Collected", true, true, true);
        QCOMPARE(plan.value("pages").toInt(), 4);
        QCOMPARE(plan.value("order").toStringList().size(), 2);
    }

    void previewFollowsContentOnly()
    {
        WritingSheet sheet;
        Exporter exporter;
        QSignalSpy ready(&exporter, &Exporter::previewReady);
        auto page = blankPage({{"size", "a8"}, {"bg", "red"}});
        page.strokes[1].append({20, 20}, 3);
        sheet.loadPage(page);
        exporter.prepare(&sheet, {}, {});
        auto rename = [&](const QString &name, bool paper) {
            exporter.plan(0, {}, "png", name, false, paper, paper);
            return exporter.preview(0);
        };
        QCOMPARE(rename("First", false), "First • Page 1");
        ready.clear();
        QCOMPARE(rename("Second", true), "Second • Page 1");
        QCOMPARE(rename("Third", true), "Third • Page 1");
        QTRY_COMPARE(ready.size(), 1);
        QVERIFY(ready.first().first().toString().isEmpty());
        const auto expected = Output::flatten(page).scaled(650, 780, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        exporter.setSize(expected.size());
        auto painted = [&] {
            QImage image(expected.size(), QImage::Format_RGB32);
            image.fill(Qt::black);
            QPainter painter(&image);
            exporter.paint(&painter);
            painter.end();
            return image;
        };
        QCOMPARE(painted(), expected);
        QCOMPARE(rename("Fourth", true), "Fourth • Page 1");
        QCOMPARE(painted(), expected);
        QCOMPARE(rename("Fourth", false), "Fourth • Page 1");
        QTRY_COMPARE(ready.size(), 2);
        QCOMPARE(painted().pixelColor(5, 5), QColor(Qt::white));
    }

    void livePageAndSelection()
    {
        WritingSheet sheet;
        Exporter exporter;
        QString error;
        const auto path = tmp.filePath("Example.folio");
        Document::File file;
        auto page = blankPage({{"size", "a8"}});
        QVERIFY(Document::create(file, path, page, error));
        for (int i = 1; i < 3; ++i)
            QVERIFY(Document::insert(file, i, page, error));
        QVERIFY(sheet.openDocument(path));
        QCOMPARE(exporter.prepare(&sheet, {0, 2}, {}), QString("Example"));
        const auto plan = exporter.plan(2, {}, "png", "Writing", false, false, false);
        QCOMPARE(plan.value("pages").toInt(), 2);
        QCOMPARE(exporter.preview(1), QString("Writing • Page 3"));
        page.strokes[1].append({20, 20}, 3);
        sheet.loadPage(page);
        QSignalSpy completed(&exporter, &Exporter::finished);
        QCOMPARE(exporter.start(&sheet, QUrl::fromLocalFile(tmp.path()), Output::KeepBoth), QString());
        QVERIFY(exporter.running());
        QVERIFY(!sheet.busy());
        sheet.loadPage(blankPage({{"size", "a8"}}));
        QTRY_COMPARE(completed.size(), 1);
        QVERIFY(!exporter.running());
        QCOMPARE(QImage(tmp.filePath("Writing/Writing-001.png")).pixelColor(58, 58), page.strokes[1].color);
        QVERIFY(!QFileInfo::exists(tmp.filePath("Writing/Writing-002.png")));
        QVERIFY(QFileInfo::exists(tmp.filePath("Writing/Writing-003.png")));
    }

    void plannedNamesMatchPublishedFiles()
    {
        QTemporaryDir output;
        QVERIFY(output.isValid());
        const auto folder = QUrl::fromLocalFile(output.path());
        WritingSheet sheet;
        Document::File file;
        QString error;
        const auto page = blankPage({{"size", "a8"}});
        QVERIFY(Document::create(file, output.filePath("Notes.folio"), page, error));
        QVERIFY(Document::insert(file, 1, page, error));
        QVERIFY(Document::insert(file, 2, page, error));
        QVERIFY(sheet.openDocument(file.path));
        Exporter exporter;
        exporter.prepare(&sheet, {0, 2}, {});
        const auto plan = [&](const QString &name) {
            return exporter.plan(2, {}, "png", name, false, true, true, folder);
        };
        QVERIFY(plan(QString(248, 'A'))["error"].toString().contains("1 UTF-8 byte"));
        QVERIFY(!exporter.start(&sheet, folder, Output::KeepBoth).isEmpty());
        QCOMPARE(plan(QString(247, 'A'))["pages"].toInt(), 2);
        QVERIFY(QDir(output.path()).mkdir("Notes"));
        QFile original(output.filePath("Notes/Notes-001.png"));
        QVERIFY(original.open(QIODevice::WriteOnly));
        QCOMPARE(original.write("old"), 3);
        original.close();
        const auto result = plan("Notes");
        const QStringList names{"Notes/Notes-001 (1).png", "Notes/Notes-003.png"};
        QVERIFY(result["renamed"].toBool());
        QCOMPARE(result["files"].toStringList(), names);
        QSignalSpy done(&exporter, &Exporter::finished);
        QCOMPARE(exporter.start(&sheet, folder, Output::KeepBoth), QString());
        QTRY_COMPARE(done.size(), 1);
        const auto written = done.first().at(2).value<QList<QUrl>>();
        QCOMPARE(written.size(), 2);
        for (int i = 0; i < names.size(); ++i) {
            QCOMPARE(written[i].toLocalFile(), output.filePath(names[i]));
            QVERIFY(!QImage(written[i].toLocalFile()).isNull());
        }
        QVERIFY(original.open(QIODevice::ReadOnly));
        QCOMPARE(original.readAll(), "old");
    }

    void previewAfterLocalAndExternalSaves()
    {
        Document::File file;
        const auto blank = blankPage({{"size", "a8"}});
        QString error;
        QVERIFY(Document::create(file, tmp.filePath("Preview.folio"), blank, error));
        QVERIFY(Document::insert(file, 1, blank, error));
        QVERIFY(Document::insert(file, 2, blank, error));
        WritingSheet sheet;
        QVERIFY(sheet.openDocument(file.path));
        QVERIFY(sheet.putText(0, {20, 20}, {{"txt", "Edit"}, {"size", 20}}).isEmpty());
        Exporter exporter;
        exporter.prepare(&sheet, {}, {});
        exporter.plan(1, {}, "pdf", "Preview", false, true, true);
        QSignalSpy ready(&exporter, &Exporter::previewReady);
        connect(&sheet, &WritingSheet::statusChanged, &exporter, [&] {
            if (sheet.saving()) exporter.preview(1);
        });
        QTRY_VERIFY(sheet.file().revision > file.revision);
        QTRY_COMPARE(ready.size(), 1);
        QCOMPARE(ready.first().first().toString(), QString());
        exporter.preview(2);
        QTRY_COMPARE(ready.size(), 2);
        QCOMPARE(ready.last().first().toString(), QString());
        auto external = sheet.file();
        QVERIFY(Document::save(external, 1, blank, error));
        exporter.preview(1);
        QTRY_COMPARE(ready.size(), 3);
        QVERIFY(!ready.last().first().toString().isEmpty());
    }

    void retryKeepsConfirmedVersion()
    {
        const auto path = tmp.filePath("External.folio");
        const auto target = tmp.filePath("Shared.png");
        const auto folder = QUrl::fromLocalFile(tmp.path());
        const auto red = blankPage({{"size", "a8"}, {"bg", "red"}});
        const auto blue = blankPage({{"size", "a8"}, {"bg", "blue"}});
        QString error;
        Document::File file;
        QVERIFY(Document::create(file, path, red, error));
        QVERIFY(red.background.save(target));

        WritingSheet sheet;
        Exporter exporter;
        QSignalSpy done(&exporter, &Exporter::finished);
        const auto plan = [&] {
            exporter.prepare(&sheet, {}, {path});
            return exporter.plan(1, {}, "png", "Shared", false, true, true);
        };
        QCOMPARE(plan()["pages"].toInt(), 1);
        // A different tab changes the source between preview and the snapshot.
        QVERIFY(Document::save(file, 0, blue, error));
        QCOMPARE(exporter.start(&sheet, folder, Output::Replace), QString());
        QTRY_COMPARE(done.size(), 1);
        QVERIFY(done.last().last().toBool());
        QCOMPARE(QImage(target).pixelColor(10, 10), QColor(Qt::red));
        exporter.retry();
        QTRY_COMPARE(done.size(), 2);
        QCOMPARE(QImage(target).pixelColor(10, 10), QColor(Qt::red));
        QVERIFY(done.last().at(2).value<QList<QUrl>>().isEmpty());
        QVERIFY(done.last().at(1).toStringList().join(' ').contains("reopen Export"));

        QCOMPARE(plan()["pages"].toInt(), 1);
        QCOMPARE(exporter.start(&sheet, folder, Output::Replace), QString());
        QTRY_COMPARE(done.size(), 3);
        QVERIFY(!done.last().last().toBool());
        QCOMPARE(QImage(target).pixelColor(10, 10), QColor(Qt::blue));
    }

    void confirmDuringAutosave()
    {
        Document::File file;
        const auto blank = blankPage({{"size", "a8"}});
        QString error;
        QVERIFY(Document::create(file, tmp.filePath("Autosave.folio"), blank, error));
        QVERIFY(Document::insert(file, 1, blank, error));
        WritingSheet sheet;
        QVERIFY(sheet.openDocument(file.path));
        Exporter exporter;
        QSignalSpy completed(&exporter, &Exporter::finished);
        bool started = false;
        connect(&sheet, &WritingSheet::statusChanged, this, [&] {
            if (started || !sheet.saving())
                return;
            started = true;
            exporter.prepare(&sheet, {}, {});
            const auto plan = exporter.plan(1, {}, "folio", "Copy", false, true, true);
            QCOMPARE(plan.value("pages").toInt(), 2);
            QCOMPARE(exporter.start(&sheet, QUrl::fromLocalFile(tmp.path()), Output::KeepBoth), QString());
            QVERIFY(exporter.running());
        });
        QCOMPARE(sheet.putText(0, {20, 20}, {{"txt", "Just written"}, {"size", 20}}), QString());
        QTRY_VERIFY(started);
        QTRY_COMPARE(completed.size(), 1);
        QVERIFY2(!completed.first().last().toBool(), qPrintable(completed.first().at(1).toStringList().join(' ')));
        Document::File copy;
        QVERIFY(Document::open(copy, tmp.filePath("Copy.folio"), error));
        QCOMPARE(copy.pages.size(), 2);
        Page out;
        QVERIFY(Document::load(copy, 0, out, error));
        QCOMPARE(out.strokes.first().object["txt"].toString(), "Just written");
    }
};

QTEST_MAIN(ExporterTests)
#include "exporter_tests.moc"
