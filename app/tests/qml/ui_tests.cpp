#include "sheet/writingsheet.h"
#include "page/paper.h"

#include <QFontMetrics>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QWheelEvent>
#include <QtTest>

class UiTests : public QObject {
    Q_OBJECT

    static bool resizeAndPresent(QQuickWindow *window, QSize size)
    {
        // A pending Wayland configure can restore the previous size before the next frame.
        return QTest::qWaitFor([&] {
            QSignalSpy frame(window, &QQuickWindow::frameSwapped);
            window->resize(size);
            window->update();
            return frame.wait() && window->size() == size;
        });
    }

    static void verifyToolbar(const auto &rect, int width, bool standalone)
    {
        QCOMPARE(rect("secondInk").isValid(), width >= 1080);
        const int minimum = standalone ? 30 : 32;
        qreal right = 0;
        for (auto *name : {"libraryButton", standalone ? "documentMenu" : "notes", standalone ? nullptr : "addNote",
                           "calligraphy", "pen", "highlighter", width >= 1080 ? "secondInk" : nullptr,
                           "colorButton", "penSize", "eraser", "selectInk", "guidesButton", "insertButton",
                           "undo", "redo", "replayButton", "saveButton", standalone ? "exportButton" : nullptr}) {
            if (!name) continue;
            const auto box = rect(name);
            QVERIFY2(box.width() >= minimum && box.height() >= minimum && box.left() >= right, name);
            right = box.right();
        }
        QVERIFY(rect("penSize").width() >= 60);
    }

    static void verifyEraserSettings(const auto &rect)
    {
        QTRY_VERIFY(rect("wholeEraser").left() >= rect("highlighter").right()
                    && rect("segmentEraser").left() >= rect("wholeEraser").right()
                    && rect("segmentEraser").right() <= rect("eraser").left());
        QVERIFY(!rect("colorButton").isValid() && !rect("penSize").isValid());
    }

private slots:
    void initTestCase()
    {
        Canvas::configureSurface();
    }

    void writingWindow()
    {
        QQmlApplicationEngine engine;
        engine.loadFromModule("Folio", "Main");
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window && QTest::qWaitForWindowActive(window));
        QCOMPARE(window->title(), QStringLiteral("Folio"));
        const auto font = window->property("font").value<QFont>();
        QVERIFY(font.family().startsWith("Nunito"));
        QVERIFY(QFontMetrics(font).inFont(u'ổ'));
        auto *ink = window->findChild<Canvas *>("ink");
        QVERIFY(ink);
        QCOMPARE(ink->tool(), Canvas::Calligraphy);
        QCOMPARE(ink->widthMm(), 0.6);
        QCOMPARE(ink->guide(), Canvas::NoGuide);
        const auto point = ink->mapToScene({100, 100}).toPoint();
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, point);
        QVERIFY(ink->canUndo());
        QTest::keyClick(window, Qt::Key_E);
        QCOMPARE(ink->tool(), 2);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, point);
        QTest::keySequence(window, QKeySequence::Undo);
        QVERIFY(ink->canRedo());
        QVERIFY(ink->canUndo());
        QTest::keySequence(window, QKeySequence::Save);
        QTRY_VERIFY(!ink->isEnabled());
        QTest::keyClick(window, Qt::Key_E);
        QCOMPARE(ink->tool(), 2);
        auto *saveDialog = window->findChild<QObject *>("saveDocumentDialog");
        QVERIFY(saveDialog && saveDialog->property("visible").toBool());
        QVERIFY(QMetaObject::invokeMethod(saveDialog, "reject"));
        QTRY_VERIFY(ink->isEnabled());
        auto *menu = window->findChild<QQuickItem *>("libraryButton");
        QVERIFY(menu);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          menu->mapToScene(menu->boundingRect().center()).toPoint());
        QTRY_VERIFY(!ink->isEnabled());
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(ink->isEnabled());
    }

    void standaloneWindowAndContinuousPages()
    {
        QQmlApplicationEngine engine;
        engine.loadFromModule("Folio", "Main");
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window && QTest::qWaitForWindowActive(window));
        auto *ink = window->findChild<WritingSheet *>("ink");
        auto *view = window->findChild<QQuickItem *>("pageView");
        auto *tabs = window->findChild<QQuickItem *>("tabs");
        auto *panel = window->findChild<QObject *>("pagesPanel");
        QVERIFY(ink && view && tabs && panel && !tabs->isVisible());
        auto rect = [&](const char *name) {
            auto *item = window->findChild<QQuickItem *>(name);
            return item && item->isVisible() ? item->mapRectToScene(item->boundingRect()) : QRectF{};
        };
        for (int width : {750, 900, 1000, 1079, 1080, 1180, 1700}) {
            QVERIFY(resizeAndPresent(window, {width, 480}));
            QTRY_VERIFY(rect("exportButton").right() <= width && rect("exportButton").right() > width - 32);
            verifyToolbar(rect, width, true);
            if (qEnvironmentVariableIsSet("FOLIO_SCREENSHOTS"))
                window->grabWindow().save(qEnvironmentVariable("FOLIO_SCREENSHOTS") + "/" + QString::number(width) + ".png");
            const auto pen = rect("pen");
            const auto eraser = rect("eraser");
            QTest::keyClick(window, Qt::Key_E);
            verifyEraserSettings(rect);
            QCOMPARE(rect("pen"), pen);
            QCOMPARE(rect("eraser"), eraser);
            QTest::keyClick(window, Qt::Key_E);
            QTRY_VERIFY(rect("colorButton").isValid() && rect("penSize").left() >= rect("colorButton").right());
            QCOMPARE(rect("pen"), pen);
            QCOMPARE(rect("eraser"), eraser);
        }
        QVERIFY(resizeAndPresent(window, {1180, 800}));
        QTest::keyClick(window, Qt::Key_N, Qt::ControlModifier);
        QTRY_VERIFY(tabs->isVisible());
        QCOMPARE(ink->tabIndex(), 1);
        QTest::keyClick(window, Qt::Key_Tab, Qt::ControlModifier);
        QTRY_COMPARE(ink->tabIndex(), 0);
        QTest::keyClick(window, Qt::Key_W, Qt::ControlModifier);
        QTRY_VERIFY(!tabs->isVisible());
        QVERIFY(ink->setPaper({{"size", "a8"}, {"orientation", "portrait"}}, {}).isEmpty());
        QVERIFY2(ink->addPage(), qPrintable(ink->error()));
        QVERIFY(ink->goTo(0));
        QTRY_COMPARE(view->property("contentY").toReal(), 0.);
        const auto next = view->mapToScene({view->width() / 2, ink->height() * ink->scale() + 80}).toPoint();
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, next);
        QCOMPARE(ink->pageIndex(), 1);
        QCOMPARE(ink->sheet().strokes.size(), 1);
        QVERIFY(QLineF(ink->mapToScene(ink->sheet().strokes.first().samples.first().point), next).length() < 2);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, rect("pageActions").center().toPoint());
        QTRY_VERIFY(panel->property("visible").toBool());
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!panel->property("visible").toBool());
        const auto path = ink->filePath();
        QVERIFY(window->close());
        WritingSheet restored;
        QVERIFY(restored.openDocument(path));
        QCOMPARE(restored.pageIndex(), 1);
        QCOMPARE(restored.sheet().strokes.size(), 1);
    }

    void quickColorsFollowTheActivePen()
    {
        QQmlApplicationEngine engine;
        engine.loadFromModule("Folio", "Main");
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
        QVERIFY(window && QTest::qWaitForWindowActive(window));
        auto *ink = window->findChild<Canvas *>("ink");
        auto *swatch = window->findChild<QQuickItem *>("secondInk");
        auto *slider = window->findChild<QQuickItem *>("penSize");
        QVERIFY(ink && swatch && swatch->isVisible() && slider && slider->isVisible());
        const auto at = swatch->mapToScene(swatch->boundingRect().center()).toPoint();
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, at);
        QCOMPARE(ink->inkColor(), QColor("#004de6"));
        const auto initialWidth = ink->widthMm();
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          slider->mapToScene(slider->boundingRect().center()).toPoint());
        const auto width = ink->widthMm();
        QVERIFY(width > initialWidth);
        QVERIFY(ink->isEnabled());
        QTest::keyClick(window, Qt::Key_H);
        QCOMPARE(ink->inkColor(), QColor("#ffe600"));
        QCOMPARE(ink->widthMm(), 4.0);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, at);
        QCOMPARE(ink->inkColor(), QColor("#2ef0ff"));
        ink->setTool(Canvas::Calligraphy);
        QCOMPARE(ink->inkColor(), QColor("#004de6"));
        QCOMPARE(ink->widthMm(), width);
        QVERIFY(ink->sheet().strokes.isEmpty());
    }

    void exportProgressDoesNotSuspendThePen()
    {
        QTemporaryDir tmp;
        QQmlApplicationEngine engine;
        engine.loadFromModule("Folio", "Main");
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
        QVERIFY(window && QTest::qWaitForWindowActive(window));
        auto *ink = window->findChild<WritingSheet *>("ink");
        auto *button = window->findChild<QQuickItem *>("confirmExport");
        auto *panel = window->findChild<QQuickItem *>("exportProgress");
        QVERIFY(ink && button && panel);
        QTest::keyClick(window, Qt::Key_E, Qt::ControlModifier);
        QTRY_VERIFY(button->isVisible() && button->isEnabled());
        QVERIFY(panel->parentItem()->setProperty("folder", QUrl::fromLocalFile(tmp.path())));
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          button->mapToScene(button->boundingRect().center()).toPoint());
        QTRY_VERIFY(panel->isVisible() && ink->isEnabled());
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, ink->mapToScene({45, 60}).toPoint());
        QCOMPARE(ink->sheet().strokes.size(), 1);
        QTRY_VERIFY(!ink->modified());
        QTRY_VERIFY(!QDir(tmp.path()).entryList({"*.pdf", "*.jpg", "*.png"}, QDir::Files).isEmpty());
    }

    void workspaceControlsStayReachable()
    {
        QTemporaryDir tmp;
        QQmlApplicationEngine engine;
        engine.loadFromModule("Folio", "Main");
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window && QTest::qWaitForWindowActive(window));
        auto *ink = window->findChild<WritingSheet *>("ink");
        auto *view = window->findChild<QQuickItem *>("pageView");
        auto *notes = window->findChild<QQuickItem *>("notes");
        QVERIFY(ink && view && notes);
        QVERIFY(!notes->isVisible());
        QVERIFY(ink->createLibrary(QUrl::fromLocalFile(tmp.path()), QString(96, 'W')));

        const auto rect = [window](const char *name) {
            const auto *item = window->findChild<QQuickItem *>(name);
            return item && item->isVisible() ? item->mapRectToScene(item->boundingRect()) : QRectF{};
        };
        const auto click = [&](const char *name) {
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, rect(name).center().toPoint());
        };
        for (int width : {1700, 1180, 1150, 1120, 1080, 1000, 900, 750}) {
            QVERIFY(resizeAndPresent(window, {width, 480}));
            QTRY_VERIFY2(rect("saveButton").right() <= width && rect("saveButton").right() > width - 32,
                         qPrintable(QString("Requested %1, got %2. Save ends at %3")
                                        .arg(width).arg(window->width()).arg(rect("saveButton").right())));
            verifyToolbar(rect, width, false);
            QVERIFY(rect("pageActions").left() >= rect("pageView").right());
            QVERIFY(rect("zoomOut").bottom() <= window->height());
        }

        const auto highlighter = rect("highlighter");
        const auto pen = rect("pen");
        const auto eraser = rect("eraser");
        click("eraser");
        verifyEraserSettings(rect);
        QCOMPARE(rect("highlighter"), highlighter);
        QCOMPARE(rect("pen"), pen);
        QCOMPARE(rect("eraser"), eraser);
        click("highlighter");
        QCOMPARE(ink->tool(), Canvas::Highlighter);
        QTRY_VERIFY(rect("colorButton").left() >= highlighter.right());
        QCOMPARE(rect("pen"), pen);
        QCOMPARE(rect("eraser"), eraser);
        click("colorButton");
        QTRY_VERIFY(!ink->isEnabled());
        click("pageView");
        QTRY_VERIFY(ink->isEnabled());
        QVERIFY(ink->sheet().strokes.isEmpty());
        click("addPage");
        QTRY_COMPARE(ink->pageCount(), 2);
        click("notes");
        QTRY_VERIFY(!ink->isEnabled());
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(ink->isEnabled());
        QCOMPARE(ink->tool(), Canvas::Highlighter);
    }

    void paperDialogAppliesToTemporarySheet()
    {
        QQmlApplicationEngine engine;
        engine.loadFromModule("Folio", "Main");
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window && QTest::qWaitForWindowActive(window));
        auto *ink = window->findChild<WritingSheet *>("ink");
        auto *dialog = window->findChild<QObject *>("paperDialog");
        QVERIFY(ink && dialog);
        QVERIFY(QMetaObject::invokeMethod(dialog, "choose"));
        QTRY_VERIFY(dialog->property("visible").toBool());
        for (const auto &[name, index] : QList<QPair<QString, int>>{{"sheetSize", 11}, {"orientation", 1}, {"paperPattern", 17}}) {
            auto *box = window->findChild<QObject *>(name);
            QVERIFY(box && box->setProperty("currentIndex", index));
        }
        auto *button = window->findChild<QQuickItem *>("applyPaper");
        QVERIFY(button);
        QTRY_VERIFY(button->isVisible() && button->width() > 0);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          button->mapToScene(button->boundingRect().center()).toPoint());
        QTRY_VERIFY(!dialog->property("visible").toBool());
        QCOMPARE(ink->sheet().paper["template"].toString(), "music");
        QCOMPARE(ink->sheet().background.size(), QSize(857, 602));
        QVERIFY(ink->modified());
    }

    void cutAndResizeThroughTheToolbar()
    {
        QTemporaryDir tmp;
        QQmlApplicationEngine engine;
        engine.loadFromModule("Folio", "Main");
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window && QTest::qWaitForWindowActive(window));
        auto *ink = window->findChild<WritingSheet *>("ink");
        QVERIFY(ink);
        const auto click = [&](const QString &name) {
            auto *item = window->findChild<QQuickItem *>(name);
            QVERIFY(item && item->isVisible());
            // The selection buttons replace Box and Lasso on the next layout pass.
            QSignalSpy frame(window, &QQuickWindow::frameSwapped);
            window->update();
            QVERIFY(frame.wait());
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                              item->mapToScene(item->boundingRect().center()).toPoint());
        };
        const auto drag = [&](QPointF from, QPointF to) {
            QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, ink->mapToScene(from).toPoint());
            QTest::mouseMove(window, ink->mapToScene(to).toPoint());
            QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, ink->mapToScene(to).toPoint());
        };
        const auto &strokes = ink->sheet().strokes;
        drag({80, 80}, {250, 80});
        QTest::keyClick(window, Qt::Key_H);
        drag({80, 120}, {250, 120});
        QTest::keyClick(window, Qt::Key_E);
        QVERIFY(!ink->property("segmentEraser").toBool());
        click("segmentEraser");
        QVERIFY(ink->property("segmentEraser").toBool());
        drag({165, 40}, {165, 150});
        QCOMPARE(strokes.size(), 4);
        click("wholeEraser");
        QVERIFY(!ink->property("segmentEraser").toBool());
        QTest::keyClick(window, Qt::Key_S);
        drag({50, 50}, {275, 150});
        QVERIFY(ink->hasSelection());
        const auto box = ink->selectionRect();
        const auto original = strokes;
        click("enlargeSelection");
        QCOMPARE(ink->tool(), Canvas::Select);
        QVERIFY(ink->hasSelection());
        QVERIFY(ink->selectionRect().width() > box.width());
        for (auto it = strokes.cbegin(); it != strokes.cend(); ++it)
            QCOMPARE(it->maxRadius, original[it.key()].maxRadius * 1.25);
        click("shrinkSelection");
        QCOMPARE(ink->selectionRect(), box);
        ink->undo();
        QCOMPARE(strokes.first().maxRadius, original.first().maxRadius * 1.25);
        ink->undo();
        QCOMPARE(strokes.first().bounds, original.first().bounds);
        ink->undo();
        QCOMPARE(strokes.size(), 2);
        ink->redo();
        ink->redo();
        QVERIFY(ink->createLibrary(QUrl::fromLocalFile(tmp.path()), "Resize"));
        QVERIFY(ink->addPage());
        QVERIFY(ink->select(0, 0));
        QVERIFY(!ink->flattened());
        QCOMPARE(strokes.size(), 4);
        QCOMPARE(strokes.first().maxRadius, original.first().maxRadius * 1.25);
    }

    void zoomKeepsInkUnderPointer()
    {
        QQmlApplicationEngine engine;
        engine.loadFromModule("Folio", "Main");
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window && QTest::qWaitForWindowActive(window));
        auto *ink = window->findChild<Canvas *>("ink");
        QVERIFY(ink);
        const auto initial = ink->scale();
        const QPointF pointer(window->width() / 2, window->height() / 3);
        const auto paper = ink->mapFromScene(pointer);
        for (int i = 0; i < 3; ++i) {
            QWheelEvent event(pointer, window->mapToGlobal(pointer), {}, {0, 120},
                              Qt::NoButton, Qt::ControlModifier, Qt::NoScrollPhase, false);
            QCoreApplication::sendEvent(window, &event);
            QTest::qWait(10);
            QVERIFY(ink->scale() > initial);
            QVERIFY(QLineF(paper, ink->mapFromScene(pointer)).length() < 1);
        }
        QTest::keyClick(window, Qt::Key_H);
        QCOMPARE(ink->tool(), Canvas::Highlighter);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, pointer.toPoint());
        QCOMPARE(ink->sheet().strokes.size(), 1);
        QVERIFY(QLineF(paper, ink->sheet().strokes.first().samples.first().point).length() < 1);
        QTest::keyClick(window, Qt::Key_0, Qt::ControlModifier);
        QCOMPARE(ink->scale(), initial);
        QTest::keyClick(window, Qt::Key_S);
        QCOMPARE(ink->tool(), Canvas::Select);
        auto *lasso = window->findChild<QQuickItem *>("lassoMode");
        QVERIFY(lasso);
        QTRY_VERIFY(lasso->isVisible() && lasso->width() > 0);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          lasso->mapToScene(lasso->boundingRect().center()).toPoint());
        QVERIFY(ink->property("lassoMode").toBool());
        const auto center = ink->mapToScene(paper).toPoint();
        const auto start = center - QPoint(20, 20);
        QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, start);
        QTest::mouseMove(window, center + QPoint(20, -20));
        QTest::mouseMove(window, center + QPoint(20, 20));
        auto *path = window->findChild<QObject *>("lassoPath");
        QVERIFY(path);
        QTRY_VERIFY(QLineF(path->property("start").toPointF(), ink->mapFromScene(start)).length() < 1);
        QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, center + QPoint(-20, 20));
        QVERIFY(ink->hasSelection());
        ink->clearSelection();
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, center);
        QVERIFY(ink->hasSelection());
        QTest::keyClick(window, Qt::Key_Delete);
        QVERIFY(ink->sheet().strokes.isEmpty());
    }

    void guidesThroughToolbar()
    {
        QQmlApplicationEngine engine;
        engine.loadFromModule("Folio", "Main");
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window && QTest::qWaitForWindowActive(window));
        auto *sheet = window->findChild<WritingSheet *>("ink");
        QVERIFY(sheet);
        const auto click = [&](const QString &name) {
            auto *item = window->findChild<QQuickItem *>(name);
            QVERIFY(item);
            QTRY_VERIFY(item->isVisible() && item->width() > 0);
            const auto point = item->mapToScene(item->boundingRect().center()).toPoint();
            QVERIFY(window->contentItem()->contains(point));
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, point);
        };
        click("guidesButton");
        click("showRuler");
        QTRY_COMPARE(sheet->guide(), Canvas::Ruler);
        QTRY_VERIFY(sheet->isEnabled());
        QTest::keyClick(window, Qt::Key_Escape);
        QCOMPARE(sheet->guide(), Canvas::NoGuide);
        QTest::keyClick(window, Qt::Key_P);
        QCOMPARE(sheet->tool(), Canvas::Laser);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, sheet->mapToScene({100, 100}).toPoint());
        QVERIFY(!sheet->modified());
        QTest::keyClick(window, Qt::Key_Escape);
        QCOMPARE(sheet->tool(), Canvas::Calligraphy);

        auto *view = window->findChild<QQuickItem *>("pageView");
        QVERIFY(view);
        sheet->loadPage(blankPage({{"size", "a8"}}));
        QVERIFY(view->setProperty("zoom", 0.25));
        QCOMPARE(sheet->scale(), 0.25);
        click("guidesButton");
        click("showProtractor");
        QTRY_COMPARE(sheet->guide(), Canvas::Protractor);
        QTRY_VERIFY(sheet->isEnabled());
        auto *arc = sheet->findChild<QQuickItem *>("stencil");
        QVERIFY(arc);
        const QPointF top(arc->width() / 2, 4);
        QVERIFY(sheet->contains(sheet->mapFromItem(arc, top)));
        QVERIFY(view->contains(view->mapFromItem(arc, top)));
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, arc->mapToScene(top).toPoint());
        QCOMPARE(sheet->sheet().strokes.size(), 1);
        QVERIFY(QLineF(sheet->sheet().strokes.first().samples.first().point, sheet->mapFromItem(arc, top)).length() < 1);
        sheet->loadPage(blankPage({{"size", "a0"}}));
        click("guidesButton");
        click("showProtractor");
        QTRY_COMPARE(sheet->guide(), Canvas::Protractor);
        arc = sheet->findChild<QQuickItem *>("stencil");
        QVERIFY(arc);
        QVERIFY(view->contains(view->mapFromItem(arc, {arc->width() / 2, 4})));
    }

    void textDialogAndReplay()
    {
        QQmlApplicationEngine engine;
        engine.loadFromModule("Folio", "Main");
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window && QTest::qWaitForWindowActive(window));
        auto *ink = window->findChild<WritingSheet *>("ink");
        auto *input = window->findChild<QQuickItem *>("textInput");
        auto *apply = window->findChild<QQuickItem *>("applyText");
        auto *play = window->findChild<QQuickItem *>("replayButton");
        auto *replay = window->findChild<QQuickItem *>("replay");
        QVERIFY(ink && input && apply && play && replay);
        QVERIFY(play->mapToScene(play->boundingRect().topRight()).x() <= window->width());
        const auto click = [&](QQuickItem *item) {
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                              item->mapToScene(item->boundingRect().center()).toPoint());
        };
        QTest::keyClick(window, Qt::Key_R);
        QCOMPARE(ink->tool(), Canvas::Rectangle);
        QTest::keyClick(window, Qt::Key_T);
        QCOMPARE(ink->tool(), Canvas::Text);
        const auto point = ink->mapToScene({100, 80}).toPoint();
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, point);
        QTRY_VERIFY(input->hasActiveFocus());
        QVERIFY(input->setProperty("text", "Ghi chú"));
        click(apply);
        QTRY_VERIFY(ink->isEnabled());
        QCOMPARE(ink->sheet().strokes.size(), 1);
        QCOMPARE(ink->sheet().strokes.first().object["txt"].toString(), "Ghi chú");
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, point + QPoint(4, 4));
        QTRY_VERIFY(input->hasActiveFocus());
        QCOMPARE(input->property("text").toString(), "Ghi chú");
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(ink->isEnabled());
        QVERIFY(play->isEnabled());
        click(play);
        QTRY_VERIFY(replay->isVisible());
        auto *store = window->findChild<QQuickItem *>("storeReplay");
        auto *confirm = window->findChild<QObject *>("confirmReplay");
        QVERIFY(store && confirm && ink->draft());
        QTRY_VERIFY(store->isVisible() && store->isEnabled());
        click(store);
        QTRY_VERIFY(confirm->property("visible").toBool());
        QVERIFY(!replay->property("hasRecording").toBool());
        QVERIFY(QMetaObject::invokeMethod(confirm, "accept"));
        QTRY_VERIFY(ink->isEnabled());
        QVERIFY2(replay->property("hasOriginal").toBool(), qPrintable(ink->error()));
        QTemporaryDir tmp;
        QVERIFY(ink->saveAs(QUrl::fromLocalFile(tmp.filePath("Replay.folio"))));
        QVERIFY(ink->newDocument());
        QVERIFY(ink->activateTab(0));
        QVERIFY(replay->property("hasOriginal").toBool());
    }

    void writingSurvivesAutosaveAndPageChanges()
    {
        QTemporaryDir tmp;
        QUrl root;
        {
            QQmlApplicationEngine engine;
            engine.loadFromModule("Folio", "Main");
            QVERIFY(!engine.rootObjects().isEmpty());
            auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
            QVERIFY(window && QTest::qWaitForWindowActive(window));
            auto *ink = window->findChild<WritingSheet *>("ink");
            QVERIFY(ink);
            const auto tap = [&](int y) {
                QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, ink->mapToScene({100, qreal(y)}).toPoint());
            };
            tap(100);
            QVERIFY(ink->modified());
            QVERIFY(!ink->openLibrary(QUrl::fromLocalFile(tmp.path())));
            QCOMPARE(ink->sheet().strokes.size(), 1);
            QVERIFY(!ink->filePath().isEmpty());
            QVERIFY(QFileInfo::exists(ink->filePath()));
            QVERIFY(ink->draft());
            QVERIFY2(ink->createLibrary(QUrl::fromLocalFile(tmp.path()), "Tập viết"), qPrintable(ink->error()));
            root = QUrl::fromLocalFile(ink->folder());
            QVERIFY(!ink->modified());
            QCOMPARE(ink->titles(), QStringList{"Tập viết"});
            QTRY_COMPARE(window->title(), QStringLiteral("Tập viết — Folio"));
            WritingSheet other;
            QVERIFY(!other.openLibrary(root));
            tap(120);
            QTRY_VERIFY_WITH_TIMEOUT(ink->saving() || !ink->modified(), 3000);
            ink->setTool(Canvas::Highlighter);
            ink->setInkColor(QColor("#008055"));
            tap(140);
            ink->setTool(Canvas::Select);
            tap(140);
            QVERIFY(ink->hasSelection());
            const auto start = ink->mapToScene({100, 140}).toPoint();
            const auto end = ink->mapToScene({150, 210}).toPoint();
            QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, start);
            QTest::mouseMove(window, end);
            QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, end);
            QVERIFY2(ink->addPage(), qPrintable(ink->error()));
            QCOMPARE(ink->pageCount(), 2);
            QCOMPARE(ink->sheet().strokes.size(), 0);
            QVERIFY(!ink->canUndo());
            QVERIFY(!ink->hasSelection());
            ink->setTool(Canvas::Pen);
            tap(180);
            QVERIFY(ink->modified());
            QTRY_VERIFY_WITH_TIMEOUT(!ink->modified(), 5000);
            QVERIFY2(ink->select(0, 0), qPrintable(ink->error()));
            QCOMPARE(ink->sheet().strokes.size(), 3);
            ink->setTool(2);
            tap(120);
            QCOMPARE(ink->sheet().strokes.size(), 2);
            ink->undo();
            QCOMPARE(ink->sheet().strokes.size(), 3);
            QVERIFY(ink->addNote("New note"));
            QCOMPARE(ink->noteIndex(), 1);
            QTRY_COMPARE(window->title(), QStringLiteral("New note — Folio"));
            QVERIFY(ink->renameNote("Revised"));
            QTRY_COMPARE(window->title(), QStringLiteral("Revised — Folio"));
            QVERIFY(window->close());
        }
        WritingSheet reopened;
        QVERIFY2(reopened.openLibrary(root), qPrintable(reopened.error()));
        QCOMPARE(reopened.titles().size(), 2);
        QCOMPARE(reopened.noteIndex(), 1);
        QVERIFY(reopened.select(0, 0));
        QCOMPARE(reopened.sheet().strokes.size(), 3);
        QVERIFY(reopened.select(0, 1));
        QCOMPARE(reopened.sheet().strokes.size(), 1);
        const auto archive = QUrl::fromLocalFile(tmp.filePath("test.wcanvas"));
        QVERIFY2(reopened.exportNote(archive), qPrintable(reopened.error()));
        QVERIFY2(reopened.importNote(archive), qPrintable(reopened.error()));
        QCOMPARE(reopened.noteIndex(), 2);
        QCOMPARE(reopened.pageCount(), 2);
        QCOMPARE(reopened.sheet().strokes.size(), 3);
        const auto &moved = reopened.sheet().strokes.last();
        QCOMPARE(moved.color.name(), "#008055");
        QCOMPARE(moved.color.alpha(), 61);
        QVERIFY(QLineF(moved.samples.first().point, {150, 210}).length() < 1);
    }
};

QTEST_MAIN(UiTests)
#include "ui_tests.moc"
