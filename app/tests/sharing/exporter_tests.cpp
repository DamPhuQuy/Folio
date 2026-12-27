#include "sheet/exporter.h"
#include "sheet/writingsheet.h"
#include "page/paper.h"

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
        QVERIFY(QMetaObject::invokeMethod(dialog, "shareCopy"));
        QTRY_VERIFY(panel->property("visible").toBool());
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!panel->property("visible").toBool());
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
