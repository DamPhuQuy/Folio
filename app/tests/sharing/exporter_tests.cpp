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

    void draftAtMinimumSize()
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
                visible: true
                WritingSheet { id: sheet }
                ExportDialog { id: dialog; ink: sheet; objectName: "dialog" }
                Component.onCompleted: dialog.choose()
            }
        )", {});
        QVERIFY2(scene.isReady(), qPrintable(scene.errorString()));
        QScopedPointer<QObject> object(scene.create());
        auto *window = qobject_cast<QQuickWindow *>(object.data());
        QVERIFY(window && QTest::qWaitForWindowActive(window));
        auto *dialog = window->findChild<QObject *>("dialog");
        auto *panel = window->findChild<QObject *>("exportDialog");
        auto *ink = window->findChild<WritingSheet *>();
        auto *exporter = window->findChild<Exporter *>();
        QVERIFY(dialog && panel && ink && exporter);
        QTRY_VERIFY(panel->property("visible").toBool());
        QVERIFY(dialog->setProperty("folder", QUrl::fromLocalFile(tmp.path())));
        auto *button = window->findChild<QQuickItem *>("confirmExport");
        QVERIFY(button && button->isEnabled());
        const auto rect = button->mapRectToScene(button->boundingRect());
        QVERIFY(QRectF(0, 0, 750, 480).contains(rect));
        QSignalSpy completed(exporter, &Exporter::finished);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, rect.center().toPoint());
        QTRY_COMPARE(completed.size(), 1);
        QVERIFY(!ink->busy());
        QVERIFY(ink->filePath().isEmpty());
        QVERIFY(QFileInfo::exists(tmp.filePath("Untitled.pdf")));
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
