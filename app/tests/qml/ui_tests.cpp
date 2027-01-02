#include "sheet/writingsheet.h"
#include "page/objects/objects.h"
#include "page/paper/paper.h"
#include "settings/settings.h"

#include <QClipboard>
#include <QFontMetrics>
#include <QTabletEvent>
#include <QLockFile>
#ifdef QT_PDF_LIB
#include <QPdfDocument>
#endif
#include <QSettings>
#include <QStandardPaths>
#include <QUuid>
#include <QQmlApplicationEngine>
#include <QQmlExpression>
#include <QQuickWindow>
#include <QTextBlock>
#include <QWheelEvent>
#include <QtTest>
#include <optional>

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

    static bool openPaper(WritingSheet *ink)
    {
        return ink->newDocument(true) && ink->closeTab(0);
    }

    static void penGesture(QQuickWindow *window, QPointF start, std::optional<QPointF> end = {})
    {
        QPointingDevice pen("Stylus", 42, QInputDevice::DeviceType::Stylus, QPointingDevice::PointerType::Pen,
                            QInputDevice::Capability::Position | QInputDevice::Capability::Pressure, 1, 1);
        for (auto type : {QEvent::TabletPress, QEvent::TabletMove, QEvent::TabletRelease}) {
            if (type == QEvent::TabletMove && !end)
                continue;
            const auto at = type == QEvent::TabletPress ? start : end.value_or(start);
            const bool down = type != QEvent::TabletRelease;
            QTabletEvent event(type, &pen, at, window->mapToGlobal(at), down ? 0.6 : 0.,
                               0, 0, 0, 0, 0, Qt::NoModifier, type == QEvent::TabletMove ? Qt::NoButton : Qt::LeftButton,
                               down ? Qt::LeftButton : Qt::NoButton);
            QCoreApplication::sendEvent(window, &event);
        }
    }

    static void verifyToolbar(const auto &rect, int width, bool standalone)
    {
        QCOMPARE(rect("secondInk").isValid(), width >= 1080);
        const bool overflow = width < 820;
        QCOMPARE(rect("moreTools").isValid(), overflow);
        qreal right = 0;
        for (auto *name : {"libraryButton", standalone ? "documentMenu" : "notes", standalone ? nullptr : "addNote",
                           "calligraphy", "pen", "highlighter", width >= 1080 ? "secondInk" : nullptr,
                           "colorButton", "penSize", "eraser", overflow ? nullptr : "selectInk",
                           overflow ? nullptr : "guidesButton", overflow ? nullptr : "insertButton",
                           "undo", "redo", overflow ? "moreTools" : nullptr, "saveButton",
                           standalone ? "exportButton" : nullptr}) {
            if (!name) continue;
            const auto box = rect(name);
            QVERIFY2(box.width() >= 36 && box.height() >= 36 && box.left() >= right,
                     qPrintable(QString("%1 %2×%3 starts at %4 after %5")
                                    .arg(name).arg(box.width()).arg(box.height()).arg(box.left()).arg(right)));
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
        QCoreApplication::setOrganizationName("Folio tests");
        Canvas::configureSurface();
    }

    void canvasNavigationAndPaperNotes()
    {
        QQmlApplicationEngine engine;
        engine.loadFromModule("Folio", "Main");
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
        QVERIFY(window && QTest::qWaitForWindowActive(window));
        auto *ink = window->findChild<WritingSheet *>("ink");
        auto *view = window->findChild<QQuickItem *>("pageView");
        const auto item = [&](const char *name) { return window->findChild<QQuickItem *>(name); };
        const auto click = [&](const char *name) {
            auto *target = item(name);
            QVERIFY(target && target->isVisible());
            QTest::mouseClick(window, Qt::LeftButton, {}, target->mapToScene(target->boundingRect().center()).toPoint());
        };
        QVERIFY(ink && view && ink->isCanvas() && ink->draft());
        QTRY_COMPARE(view->mapRectToScene(view->boundingRect()), QRectF({}, window->size()));
        QVERIFY(!item("addPage")->isVisible() && !item("pageActions")->isVisible());
        QVERIFY(item("fitCanvas")->isVisible());
        QCOMPARE(ink->mapToScene({0, 0}), QPointF());
        QCOMPARE(ink->scale(), 1.);
        for (auto *control : {item("pen"), item("resetZoom")})
            penGesture(window, control->mapToScene(control->boundingRect().center()));
        QVERIFY(!ink->modified() && ink->sheet().strokes.isEmpty());
        if (qEnvironmentVariableIsSet("FOLIO_SCREENSHOTS"))
            window->grabWindow().save(qEnvironmentVariable("FOLIO_SCREENSHOTS") + "/canvas.png");

        const auto drag = [&](Qt::MouseButton button, QPoint start, QPoint end) {
            QTest::mousePress(window, button, {}, start);
            QTest::mouseMove(window, end);
            QTest::mouseRelease(window, button, {}, end);
        };
        QTest::keyPress(window, Qt::Key_Space);
        drag(Qt::LeftButton, {160, 70}, {660, 470});
        QTest::keyRelease(window, Qt::Key_Space);
        QCOMPARE(ink->mapToScene({0, 0}), QPointF(500, 400));
        drag(Qt::MiddleButton, {610, 380}, {510, 340});
        QCOMPARE(ink->mapToScene({0, 0}), QPointF(400, 360));
        QVERIFY(ink->filePath().isEmpty() && !ink->canUndo() && !ink->modified());
        const QPointF pointer(210, 180);
        const auto world = ink->mapFromScene(pointer);
        QCOMPARE(world, QPointF(-190, -180));
        drag(Qt::LeftButton, pointer.toPoint(), {302, 217});
        QCOMPARE(ink->sheet().strokes.size(), 1);
        QCOMPARE(ink->sheet().strokes.first().samples.first().point, world);
        QWheelEvent wheel(pointer, window->mapToGlobal(pointer), {}, {0, 120},
                          Qt::NoButton, Qt::ControlModifier, Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(window, &wheel);
        QCOMPARE(ink->scale(), 1.25);
        QVERIFY(QLineF(ink->mapFromScene(pointer), world).length() < 1);
        QVERIFY(ink->save());
        const auto path = ink->filePath();
        QTest::keySequence(window, QKeySequence::New);
        QTRY_COMPARE(ink->tabIndex(), 1);
        QVERIFY(ink->isCanvas() && ink->sheet().strokes.isEmpty());
        QCOMPARE(ink->mapToItem(view, {0, 0}), QPointF());
        QTest::keyClick(window, Qt::Key_W, Qt::ControlModifier);
        QTRY_COMPARE(ink->tabIndex(), 0);
        QCOMPARE(ink->scale(), 1.25);
        QVERIFY(QLineF(ink->mapFromScene(pointer), world).length() < 1);
        QCOMPARE(ink->filePath(), path);
        QVERIFY(ink->putText(0, {1800, -500}, {{"txt", "Ngoài màn hình"}, {"size", 65}}).isEmpty());
        click("fitCanvas");
        QVERIFY(view->boundingRect().contains(ink->mapRectToItem(view, ink->contentBounds())));
        QTest::keyClick(window, Qt::Key_F11);
        QTRY_VERIFY(!item("toolbarSurface")->isVisible() && !item("fitCanvas")->isVisible());
        QTest::keyClick(window, Qt::Key_F11);
        // Let the pen row finish switching out of Focus before tapping the file menu.
        QVERIFY(resizeAndPresent(window, window->size()));
        auto *title = item("documentMenu");
        auto *tools = item("toolbarSurface");
        QTRY_VERIFY(title->isVisible() && tools->isVisible() && item("fitCanvas")->isVisible()
                    && (window->property("available").toReal() < 1000
                        ? tools->contains(title->mapToItem(tools, title->boundingRect().center()))
                        : title->mapRectToItem(tools, title->boundingRect()).right() < 0));
        click("documentMenu");
        if (qEnvironmentVariableIsSet("FOLIO_SCREENSHOTS"))
            window->grabWindow().save(qEnvironmentVariable("FOLIO_SCREENSHOTS") + "/menu.png");
        QTRY_VERIFY(item("newPaperNote")->isVisible());
        click("newPaperNote");
        QTRY_VERIFY(!ink->isCanvas() && item("addPage")->isVisible());
        QVERIFY(ink->addPage());
        QCOMPARE(ink->pageCount(), 2);
        QVERIFY(ink->closeTab(1));
        QVERIFY(ink->isCanvas());
        QCOMPARE(ink->sheet().strokes.size(), 2);
        QVERIFY(window->close());
    }

    void diagramSelectionAndFind()
    {
        QTemporaryDir tmp;
        QQmlApplicationEngine engine;
        engine.loadFromModule("Folio", "Main");
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
        QVERIFY(window && QTest::qWaitForWindowActive(window));
        auto *ink = window->findChild<WritingSheet *>("ink");
        const auto item = [&](const char *name) { return window->findChild<QQuickItem *>(name); };
        const auto shot = [&](const QString &name) {
            if (qEnvironmentVariableIsSet("FOLIO_SCREENSHOTS")) {
                QTest::qWait(420);
                window->grabWindow().save(qEnvironmentVariable("FOLIO_SCREENSHOTS") + "/" + name + ".png");
            }
        };
        const auto drag = [&](QPoint start, QPoint end) {
            QTest::mousePress(window, Qt::LeftButton, {}, start);
            QTest::mouseMove(window, end);
            QTest::mouseRelease(window, Qt::LeftButton, {}, end);
        };
        QVERIFY(ink && ink->isCanvas() && item("minimap") && item("minimap")->isVisible());
        const int x = window->width() / 2;
        const int y = window->height() / 3;
        const int dy = std::min(240, window->height() / 3);
        const int gap = std::min(315, x - 125);
        ink->setTool(Canvas::Rectangle);
        for (int center : {x - gap, x, x + gap})
            drag({center - 106, y - 48}, {center + 106, y + 48});
        ink->setTool(Canvas::Arrow);
        for (int start : {x - gap, x})
            drag({start + 110, y}, {start + gap - 110, y});
        QTest::keyClick(window, Qt::Key_T);
        QCOMPARE(ink->tool(), Canvas::Text);
        const QStringList names{"Ý tưởng", "Thử nghiệm", "Kết quả"};
        for (int i = 0; i < 3; ++i) {
            const QPoint center(x + (i - 1) * gap, y);
            if (i == 0)
                penGesture(window, center);
            else
                QTest::mouseClick(window, Qt::LeftButton, {}, center);
            auto *field = item("textInput");
            QTRY_VERIFY(field && field->hasActiveFocus());
            QVERIFY(!item("textWidthHandle")->isVisible());
            field->setProperty("text", names[i]);
            QTest::keyClick(window, Qt::Key_Return, Qt::ControlModifier);
            QTRY_VERIFY(!field->isVisible());
        }
        const auto &items = ink->sheet().strokes;
        QCOMPARE(items.size(), 8);
        QVERIFY(items[16].links.node && items[16].links.node == items[56].links.node);
        QTest::keyClick(window, Qt::Key_S);
        shot("before");
        QTest::mouseClick(window, Qt::LeftButton, {}, {x, y});
        QTRY_VERIFY(ink->hasSelection());
        drag({x, y}, {x, y + dy});
        QCOMPARE(items[56].bounds.center(), QPointF(x, y + dy));
        QCOMPARE(items[32].samples.at(1).point.y(), y + dy - 48);
        QTest::keyClick(window, Qt::Key_Escape);
        shot("diagram");
        // Erasing the outline leaves ordinary editable text at the same position.
        ink->setTool(Canvas::Eraser);
        ink->setSegmentEraser(false);
        penGesture(window, QPointF(x - 106, y + dy));
        QVERIFY(!items.contains(16) && !items[56].links.node && !items[32].links.end);
        ink->setTool(Canvas::Text);
        penGesture(window, QPointF(x, y + dy));
        auto *label = item("textInput");
        QTRY_VERIFY(label->hasActiveFocus());
        const auto cursor = label->mapToScene(label->property("cursorRectangle").toRectF().center());
        QVERIFY(qAbs(cursor.x() - x) < 106);
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!label->isVisible());
        ink->undo();
        QVERIFY(items[16].links.node && items[32].links.end == items[16].links.node);
        ink->setTool(Canvas::Select);
        drag({x - gap - 118, y - 68}, {x + gap + 118, y + dy + 64});
        QVERIFY(ink->canGroup() && item("groupSelection")->isVisible());
        QTest::keyClick(window, Qt::Key_G, Qt::ControlModifier);
        QTRY_VERIFY(ink->canUngroup());
        shot("group");
        QTest::keyClick(window, Qt::Key_L, Qt::ControlModifier | Qt::ShiftModifier);
        QTRY_VERIFY(ink->selectionLocked());
        QTest::keyClick(window, Qt::Key_Delete);
        QCOMPARE(items.size(), 8);
        QVERIFY(item("copySelection")->isVisible() && !item("cutSelection")->isVisible());
        shot("locked");
        const auto path = tmp.filePath("diagram.folio");
        QVERIFY(ink->saveAs(QUrl::fromLocalFile(path)));
        WritingSheet reader;
        QVERIFY2(reader.openDocument(path), qPrintable(reader.error()));
        const auto &saved = reader.sheet().strokes;
        QCOMPARE(saved.size(), items.size());
        for (const auto &[id, stroke] : saved.asKeyValueRange()) {
            QVERIFY(stroke.links.locked && stroke.links.group);
            QVERIFY(stroke.links == items[id].links);
        }
        QTest::keyClick(window, Qt::Key_L, Qt::ControlModifier | Qt::ShiftModifier);
        QTest::keyClick(window, Qt::Key_G, Qt::ControlModifier | Qt::ShiftModifier);
        QVERIFY(ink->canGroup() && !ink->canUngroup());
        QTest::keyClick(window, Qt::Key_Escape);
        QTest::mouseClick(window, Qt::LeftButton, {}, {x, y + dy});
        QVERIFY(item("fitSelection")->isVisible());
        QTest::keyClick(window, Qt::Key_2, Qt::ShiftModifier);
        QTRY_VERIFY(ink->scale() > 2);
        QVERIFY(qAbs(ink->mapToScene(items[16].bounds.center()).x() - x) < 2);
        shot("fit");
        QTest::keyClick(window, Qt::Key_1, Qt::ShiftModifier);
        QTRY_VERIFY(ink->scale() <= 1);
        QTest::keyClick(window, Qt::Key_Escape);
        QVERIFY(ink->putText(0, {-2600, -1820}, {{"txt", "THỬ NGHIỆM"}, {"size", 48}}).isEmpty());
        ink->clearSelection();
        const auto count = items.size();
        QTest::keySequence(window, QKeySequence::Find);
        auto *field = item("findText");
        QTRY_VERIFY(field && field->hasActiveFocus());
        field->setProperty("text", "thử nghiệm");
        QTRY_COMPARE(item("findCount")->property("text").toString(), "1 / 2");
        QTest::keySequence(window, QKeySequence::Find);
        QTRY_COMPARE(field->property("selectedText").toString(), "thử nghiệm");
        auto *highlight = item("findHighlight");
        QVERIFY(highlight->isVisible() && highlight->x() > 0);
        shot("find");
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_VERIFY(highlight->x() < 0 && ink->mapToScene({}).x() > window->width());
        shot("overview");
        QTest::keyClick(window, Qt::Key_Return, Qt::ShiftModifier);
        QTRY_VERIFY(highlight->x() > 0);
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!field->isVisible() && !highlight->isVisible());
        auto *map = item("minimap");
        auto *drawing = item("minimapDrawing");
        QTRY_VERIFY(drawing->property("area").toRectF().left() < -2500);
        ink->setTool(Canvas::Pen);
        const auto origin = ink->mapToScene({});
        const auto point = drawing->mapToScene(QPointF(1, 1)).toPoint();
        penGesture(window, point);
        QCOMPARE(items.size(), count);
        QVERIFY(ink->mapToScene({}).x() > origin.x() + 1000);
        const auto back = drawing->mapToScene(drawing->boundingRect().bottomRight() - QPointF(1, 1));
        QTest::mouseClick(window, Qt::LeftButton, {}, back.toPoint());
        QTRY_VERIFY(ink->mapToScene({}).x() < origin.x() + 500);
        auto *frame = item("minimapViewport");
        const auto frameCenter = [&] { return frame->mapToScene(frame->boundingRect().center()).toPoint(); };
        auto previous = ink->mapToScene({});
        drag(frameCenter(), frameCenter() - QPoint(25, 0));
        QVERIFY(ink->mapToScene({}).x() > previous.x() + 200);
        previous = ink->mapToScene({});
        penGesture(window, frameCenter(), frameCenter() - QPoint(20, 0));
        QVERIFY(ink->mapToScene({}).x() > previous.x() + 200);
        previous = ink->mapToScene({});
        auto *touch = QTest::createTouchDevice();
        const auto destination = drawing->mapToScene(drawing->boundingRect().bottomRight() - QPointF(1, 1)).toPoint();
        QTest::touchEvent(window, touch).press(0, destination, window);
        QTest::touchEvent(window, touch).release(0, destination, window);
        QTRY_VERIFY(ink->mapToScene({}).x() < previous.x() - 200);
        previous = ink->mapToScene({});
        map->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_Left);
        QVERIFY(ink->mapToScene({}).x() > previous.x() + 200);
        QVERIFY(!map->property("dragging").toBool() && !ink->writing());
        QCOMPARE(items.size(), count);
        auto *toggle = item("toggleMinimap");
        const auto button = toggle->mapToScene(toggle->boundingRect().center()).toPoint();
        QTest::mouseClick(window, Qt::LeftButton, {}, button);
        QTRY_VERIFY(!map->isVisible());
        QTest::mouseClick(window, Qt::LeftButton, {}, button);
        QTRY_VERIFY(map->isVisible());
        QTest::keyClick(window, Qt::Key_F11);
        QTRY_VERIFY(!map->isVisible());
        QTest::keyClick(window, Qt::Key_F11);
        QTRY_VERIFY(map->isVisible());
        QVERIFY(ink->newDocument(true));
        QTRY_VERIFY(!map->isVisible());
        QVERIFY(ink->putText(0, {100, 100}, {{"txt", "Bản giấy"}, {"size", 36}}).isEmpty());
        QTest::keySequence(window, QKeySequence::Find);
        QTRY_VERIFY(field->hasActiveFocus());
        QCOMPARE(field->property("text").toString(), "");
        field->setProperty("text", "thử nghiệm");
        QTRY_COMPARE(item("findCount")->property("text").toString(), "No matches");
        field->setProperty("text", "GIẤY");
        QTRY_COMPARE(item("findCount")->property("text").toString(), "1 / 1");
        QVERIFY(highlight->isVisible());
        QTest::keyClick(window, Qt::Key_Escape);
        QVERIFY(window->close());
    }

    void canvasOpensAtWritingAndRemembersPan()
    {
        QTemporaryDir tmp;
        const auto path = tmp.filePath("shared.folio");
        WritingSheet author;
        QVERIFY(author.putText(0, {-7500, -4600}, {{"txt", "Đề cương"}, {"size", 55}}).isEmpty());
        Document::File file;
        QString error;
        QVERIFY2(Document::create(file, path, author.sheet(), error), qPrintable(error));

        QQmlApplicationEngine engine;
        engine.loadFromModule("Folio", "Main");
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
        QVERIFY(window && QTest::qWaitForWindowActive(window));
        auto *ink = window->findChild<WritingSheet *>("ink");
        auto *view = window->findChild<QQuickItem *>("pageView");
        QVERIFY(ink && view && ink->openDocument(path));
        QVERIFY(view->boundingRect().contains(ink->mapRectToItem(view, ink->contentBounds())));
        QTest::mouseClick(window, Qt::LeftButton, {}, {4, 35});
        QCOMPARE(ink->sheet().strokes.size(), 2);
        const auto dot = ink->sheet().strokes.last().bounds.center();
        QTest::keyClick(window, Qt::Key_T);
        QTest::mouseClick(window, Qt::LeftButton, {}, {210, 180});
        auto *input = window->findChild<QQuickItem *>("textInput");
        QTRY_VERIFY(input && input->hasActiveFocus());
        for (auto key : {Qt::Key_A, Qt::Key_Space, Qt::Key_B})
            QTest::keyClick(window, key);
        QTest::keyClick(window, Qt::Key_Return, Qt::ControlModifier);
        QTRY_COMPARE(ink->sheet().strokes.size(), 3);
        QCOMPARE(ink->sheet().strokes.last().object["txt"].toString(), "a b");
        QCOMPARE(ink->sheet().strokes.last().bounds.topLeft(), ink->mapFromScene({210, 180}));
        QTest::mousePress(window, Qt::MiddleButton, {}, {300, 170});
        QTest::mouseMove(window, {480, 310});
        QTest::mouseRelease(window, Qt::MiddleButton, {}, {480, 310});
        const auto origin = ink->mapToScene({});
        QVERIFY(ink->closeTab(0) && ink->openDocument(path));
        QCOMPARE(ink->mapToScene({}), origin);
        QTest::keyClick(window, Qt::Key_S);
        const auto at = ink->mapToScene(dot).toPoint();
        QTest::mousePress(window, Qt::LeftButton, {}, at - QPoint(15, 15));
        QTest::mouseMove(window, at + QPoint(15, 15));
        QTest::mouseRelease(window, Qt::LeftButton, {}, at + QPoint(15, 15));
        QVERIFY(ink->hasSelection() && ink->canRotate());
        QTest::keySequence(window, QKeySequence::Copy);
        QTest::keySequence(window, QKeySequence::Paste);
        QCOMPARE(ink->sheet().strokes.size(), 4);
        const auto center = ink->mapFromItem(view, view->boundingRect().center());
        QCOMPARE(ink->selectionRect().center(), center);
        QVERIFY(ink->rotateSelection(90).isEmpty());
        QVERIFY(ink->resizeSelection(1.25).isEmpty());
        QCOMPARE(ink->selectionRect().center(), center);
        QTest::keyClick(window, Qt::Key_Escape);
        for (auto y : {-330000., 330000.})
            QVERIFY(ink->putText(0, {0, y}, {{"txt", "Biên"}, {"size", 55}}).isEmpty());
        QTest::keyClick(window, Qt::Key_1, Qt::ShiftModifier);
        const auto top = view->property("controlsTop").toReal();
        const auto bottom = view->property("controlsBottom").toReal();
        const auto visible = view->boundingRect().adjusted(0, top, 0, -bottom);
        QVERIFY(visible.contains(ink->mapRectToItem(view, ink->contentBounds())));
        QVERIFY(window->close());
    }

    void zoomDoesNotSweepTheEraser()
    {
        QQmlApplicationEngine engine;
        engine.loadFromModule("Folio", "Main");
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
        QVERIFY(window && QTest::qWaitForWindowActive(window));
        auto *ink = window->findChild<WritingSheet *>("ink");
        QVERIFY(ink);
        for (qreal x : {106., 126.}) {
            const auto top = ink->mapToScene({x, 126}).toPoint();
            const auto end = ink->mapToScene({x, 251}).toPoint();
            QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, top);
            QTest::mouseMove(window, end);
            QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, end);
        }
        QCOMPARE(ink->sheet().strokes.size(), 2);
        QTest::keyClick(window, Qt::Key_E);
        const auto blank = ink->mapToScene({80, 173}).toPoint();
        QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, blank);
        QVERIFY(ink->writing());
        QTest::keyClick(window, Qt::Key_Equal, Qt::ControlModifier);
        QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, blank);
        QCOMPARE(ink->scale(), 1.25);
        QCOMPARE(ink->sheet().strokes.size(), 2);
        QVERIFY(ink->save());
        const auto path = ink->filePath();
        QVERIFY(window->close());
        WritingSheet restored;
        QVERIFY(restored.openDocument(path));
        QCOMPARE(restored.sheet().strokes.size(), 2);
    }

    void pageSelectionAndMixedPaper()
    {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        QSettings preferences;
        const auto previous = preferences.value("export");
        const auto restore = qScopeGuard([&] {
            if (previous.isValid()) preferences.setValue("export", previous);
            else preferences.remove("export");
        });
        preferences.setValue("export", QVariantMap{{"format", "pdf"}});
        QQmlApplicationEngine engine;
        engine.loadFromModule("Folio", "Main");
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
        QVERIFY(window && QTest::qWaitForWindowActive(window));
        auto *ink = window->findChild<WritingSheet *>("ink");
        auto *view = window->findChild<QQuickItem *>("pageView");
        auto *panel = window->findChild<QObject *>("pagesPanel");
        auto *grid = window->findChild<QQuickItem *>("pageGrid");
        auto *paper = window->findChild<QQuickItem *>("selectedPagePaper");
        auto *exportPages = window->findChild<QQuickItem *>("exportPages");
        auto *remove = window->findChild<QQuickItem *>("deletePages");
        auto *confirm = window->findChild<QQuickItem *>("confirmExport");
        auto *progress = window->findChild<QQuickItem *>("exportProgress");
        QVERIFY(ink && view && panel && grid && paper && exportPages && remove && confirm && progress);
        QVERIFY(openPaper(ink));
        QVERIFY(ink->saveAs(QUrl::fromLocalFile(tmp.filePath("Notes.folio"))));
        QVERIFY(ink->setPaper({{"size", "a8"}, {"orientation", "portrait"}}, {}).isEmpty());
        for (int i = 0; i < 3; ++i)
            QVERIFY(ink->addPage());
        QVERIFY(ink->setPaper({{"size", "letter"}, {"orientation", "landscape"}}, {}).isEmpty());
        QVERIFY(ink->save());
        QVERIFY(view->setProperty("zoom", 3.));
        QVERIFY(view->setProperty("contentX", 0.));
        QVERIFY(ink->goTo(0));
        QVERIFY(view->contains(view->mapFromItem(ink, {10, 10})));
        QVERIFY(ink->goTo(3));

        const auto cell = [&](int index) {
            QQuickItem *item = nullptr;
            QMetaObject::invokeMethod(grid, "itemAtIndex", qReturnArg(item), index);
            return item;
        };
        QVERIFY(QMetaObject::invokeMethod(panel, "open"));
        QTRY_VERIFY(panel->property("opened").toBool() && cell(3) && cell(1) && cell(0));
        QQmlExpression selected(qmlContext(panel), panel, "selection.join(',')");
        for (int index : {1, 0}) {
            auto *item = cell(index);
            QTest::mouseClick(window, Qt::LeftButton, Qt::ShiftModifier,
                              item->mapToScene(item->boundingRect().center()).toPoint());
        }
        QCOMPARE(selected.evaluate().toString(), "0,1,2,3");
        QVERIFY(!paper->isEnabled());
        QVERIFY(ink->editPages({3}, "move", 0));
        QTRY_VERIFY(cell(0) && cell(0)->findChild<QQuickItem *>("pageThumbnail"));
        auto *thumb = cell(0)->findChild<QQuickItem *>("pageThumbnail");
        QTRY_VERIFY(thumb->width() > thumb->height());
        QVERIFY(QMetaObject::invokeMethod(panel, "close"));
        const auto selectFirst = [&](bool uncheckFirst) {
            QVERIFY(ink->goTo(3));
            QVERIFY(QMetaObject::invokeMethod(panel, "open"));
            QTRY_VERIFY(panel->property("opened").toBool() && cell(3) && cell(0));
            auto *last = cell(3)->findChild<QQuickItem *>("selectPage");
            auto *first = cell(0)->findChild<QQuickItem *>("selectPage");
            QVERIFY(first && last && last->property("checked").toBool());
            QVERIFY(QMetaObject::invokeMethod(uncheckFirst ? last : first, "click"));
            if (uncheckFirst)
                QVERIFY(!exportPages->isEnabled() && !remove->isEnabled() && !paper->isEnabled());
            QVERIFY(QMetaObject::invokeMethod(uncheckFirst ? first : last, "click"));
            QVERIFY(first->property("checked").toBool() && !last->property("checked").toBool());
            QCOMPARE(selected.evaluate().toString(), "0");
            QVERIFY(exportPages->isEnabled() && remove->isEnabled() && paper->isEnabled());
        };
        for (bool uncheckFirst : {true, false}) {
            selectFirst(uncheckFirst);
            QVERIFY(QMetaObject::invokeMethod(exportPages, "click"));
            QTRY_VERIFY(confirm->isVisible() && confirm->isEnabled());
            QTemporaryDir output;
            QVERIFY(output.isValid());
            auto *dialog = progress->parentItem();
            QVERIFY(dialog->setProperty("folder", QUrl::fromLocalFile(output.path())));
            QVERIFY(QMetaObject::invokeMethod(confirm, "click"));
            QTRY_VERIFY(progress->isVisible() && !dialog->property("running").toBool());
            const auto files = QDir(output.path()).entryList({"*.pdf"}, QDir::Files);
            QCOMPARE(files.size(), 1);
#ifdef QT_PDF_LIB
            QPdfDocument pdf(nullptr);
            QCOMPARE(pdf.load(output.filePath(files.first())), QPdfDocument::Error::None);
            QCOMPARE(pdf.pageCount(), 1);
            const auto size = pdf.pagePointSize(0);
            QVERIFY(size.width() > size.height());
#endif
        }
        selectFirst(true);
        QVERIFY(QMetaObject::invokeMethod(remove, "click"));
        QCOMPARE(ink->pageCount(), 3);
        QVERIFY(ink->pageSize(0).width() < ink->pageSize(0).height());
        QVERIFY(QMetaObject::invokeMethod(panel, "close"));
        ink->undo();
        selectFirst(false);
        QVERIFY(QMetaObject::invokeMethod(paper, "click"));
        QCOMPARE(ink->pageIndex(), 0);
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
        QCOMPARE(ink->inkColor(), QColor("#172f49"));
        QCOMPARE(ink->widthMm(), 0.6);
        QCOMPARE(ink->guide(), Canvas::NoGuide);
        const auto point = ink->mapToScene({100, 100}).toPoint();
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, point);
        QVERIFY(ink->canUndo());
        QCOMPARE(ink->sheet().strokes.first().color, QColor("#172f49"));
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
        QVERIFY(openPaper(ink));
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
        QTest::keyClick(window, Qt::Key_H);
        QTest::keyClick(window, Qt::Key_E);
        QTest::keyClick(window, Qt::Key_N, Qt::ControlModifier);
        QTRY_VERIFY(tabs->isVisible());
        QCOMPARE(ink->tabIndex(), 1);
        ink->setTool(Canvas::Pen);
        QTest::keyClick(window, Qt::Key_Tab, Qt::ControlModifier);
        QTRY_COMPARE(ink->tabIndex(), 0);
        QCOMPARE(ink->tool(), Canvas::Eraser);
        QTest::keyClick(window, Qt::Key_E);
        QCOMPARE(ink->tool(), Canvas::Highlighter);
        QTest::keyClick(window, Qt::Key_W, Qt::ControlModifier);
        QTRY_VERIFY(!tabs->isVisible());
        QVERIFY(ink->isCanvas());
        QVERIFY(openPaper(ink));
        QVERIFY(ink->setPaper({{"size", "a8"}, {"orientation", "portrait"}}, {}).isEmpty());
        QVERIFY2(ink->addPage(), qPrintable(ink->error()));
        QVERIFY(ink->goTo(0));
        QTRY_COMPARE(view->property("contentY").toReal(), 0.);
        const auto revision = ink->file().revision;
        const auto first = ink->mapToScene({100, 75}).toPoint();
        QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, first);
        QTest::qWait(60);
        QVERIFY(ink->writing() && !ink->saving());
        QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, first);
        QTRY_VERIFY_WITH_TIMEOUT(ink->saving() || ink->file().revision > revision, 200);
        // Waiting for disk here can put the second stroke outside the same burst.
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, first + QPoint(12, 0));
        QTest::qWait(80);
        QTRY_VERIFY(!ink->saving());
        QVERIFY(ink->modified());
        QCOMPARE(ink->file().revision, revision + 1);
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
        QVERIFY(restored.goTo(0));
        QCOMPARE(restored.sheet().strokes.size(), 2);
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

    void explorerMenuSkipsHiddenDraftActions()
    {
        QQmlApplicationEngine engine;
        engine.loadFromModule("Folio", "Main");
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
        QVERIFY(window && QTest::qWaitForWindowActive(window));
        auto *explorer = window->findChild<QObject *>("explorer");
        QVERIFY(explorer);
        QTest::keyClick(window, Qt::Key_B, Qt::ControlModifier);
        const QVariant draft = QVariantMap{{"path", "draft.folio"}, {"draft", true}};
        QVERIFY(QMetaObject::invokeMethod(explorer, "actions", Q_ARG(QVariant, draft)));
        for (auto *label : {"Select for export", "Copy to…"}) {
            QTest::keyClick(window, Qt::Key_Down);
            QTRY_VERIFY(window->activeFocusItem());
            const auto *entry = window->activeFocusItem();
            QCOMPARE(entry->property("text").toString(), QString::fromUtf8(label));
            QVERIFY(entry->isVisible() && entry->width() >= entry->implicitWidth() && entry->height() >= 36);
        }
    }

    void tooltipsLeaveWritingShortcutsActive()
    {
        QQmlApplicationEngine engine;
        engine.loadFromModule("Folio", "Main");
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
        QVERIFY(window && QTest::qWaitForWindowActive(window));
        auto *ink = window->findChild<Canvas *>("ink");
        auto *zoom = window->findChild<QQuickItem *>("zoomIn");
        QVERIFY(ink && zoom);
        const auto point = zoom->mapToScene(zoom->boundingRect().center()).toPoint();
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, point);
        QCOMPARE(ink->scale(), 1.25);
        QTest::mouseMove(window, point);
        QQmlExpression tooltip(qmlContext(zoom), zoom, "ToolTip.visible");
        QTRY_VERIFY(tooltip.evaluate().toBool());
        QTest::keyClick(window, Qt::Key_0, Qt::ControlModifier);
        QCOMPARE(ink->scale(), 1.0);
        QTest::keyClick(window, Qt::Key_H);
        QCOMPARE(ink->tool(), Canvas::Highlighter);
    }

    void settingsAndPinnedSearchOwnTheirShortcuts()
    {
        QQmlApplicationEngine engine;
        engine.loadFromModule("Folio", "Main");
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
        QVERIFY(window && QTest::qWaitForWindowActive(window));
        QVERIFY(resizeAndPresent(window, {750, 480}));
        auto *ink = window->findChild<WritingSheet *>("ink");
        auto *explorer = window->findChild<QObject *>("explorer");
        auto *search = window->findChild<QQuickItem *>("explorerSearch");
        QVERIFY(ink && explorer && search);
        QVERIFY(!window->findChild<QObject *>("settingsDialog"));
        QTest::keyClick(window, Qt::Key_K, Qt::ControlModifier);
        QTRY_VERIFY(search->hasActiveFocus());
        QVERIFY(explorer->setProperty("pinned", true));
        const auto type = [&] {
            for (const auto key : {Qt::Key_E, Qt::Key_H, Qt::Key_S, Qt::Key_P, Qt::Key_T, Qt::Key_L, Qt::Key_R, Qt::Key_O})
                QTest::keyClick(window, key);
        };
        type();
        QCOMPARE(search->property("text").toString().toLower(), "ehsptlro");
        QCOMPARE(ink->tool(), Canvas::Calligraphy);
        QTest::keyClick(window, Qt::Key_Comma, Qt::ControlModifier);
        QTRY_VERIFY(window->findChild<QObject *>("settingsDialog"));
        auto *dialog = window->findChild<QObject *>("settingsDialog");
        auto *field = window->findChild<QQuickItem *>("settingsSearch");
        QVERIFY(field);
        QTRY_VERIFY(field->hasActiveFocus() && !ink->isEnabled());
        type();
        QCOMPARE(field->property("text").toString().toLower(), "ehsptlro");
        QTest::keyClick(window, Qt::Key_B, Qt::ControlModifier);
        QTest::keyClick(window, Qt::Key_K, Qt::ControlModifier);
        QVERIFY(explorer->property("shown").toBool());
        QCOMPARE(search->property("text").toString().toLower(), "ehsptlro");
        QVERIFY(QMetaObject::invokeMethod(dialog, "selectSection", Q_ARG(QString, QStringLiteral("Storage & Recovery"))));
        QTRY_VERIFY(window->findChild<QQuickItem *>("backupDialog"));
        QVERIFY(QMetaObject::invokeMethod(dialog, "showTrial"));
        QTRY_VERIFY(window->findChild<Canvas *>("trialCanvas"));
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!window->findChild<QObject *>("settingsDialog"));
        QVERIFY(!window->findChild<Canvas *>("trialCanvas"));
        QTRY_VERIFY(search->hasActiveFocus());
        QCOMPARE(ink->tool(), Canvas::Calligraphy);
        QVERIFY(!ink->canUndo() && !ink->modified());
    }

    void settingsSearchRevealsFirstResult()
    {
        QQmlApplicationEngine engine;
        engine.loadFromModule("Folio", "Main");
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
        QVERIFY(window && QTest::qWaitForWindowActive(window));
        QVERIFY(resizeAndPresent(window, {750, 480}));
        QVERIFY(QMetaObject::invokeMethod(window, "openSettings"));
        auto *settings = window->findChild<Settings *>("settings");
        auto *dialog = window->findChild<QObject *>("settingsDialog");
        auto *search = window->findChild<QQuickItem *>("settingsSearch");
        auto *results = window->findChild<QQuickItem *>("settingsResults");
        auto *changed = window->findChild<QQuickItem *>("settingsChangedOnly");
        QVERIFY(settings && dialog && search && results && changed);
        auto *viewport = dialog->property("viewport").value<QQuickItem *>();
        QVERIFY(viewport);
        const auto openResult = [&](const QString &key) {
            QTRY_COMPARE(results->property("count").toInt(), 1);
            search->forceActiveFocus();
            QTest::keyClick(window, Qt::Key_Return);
            QTRY_COMPARE(dialog->property("highlightKey").toString(), key);
            QVERIFY(resizeAndPresent(window, {750, 480}));
            QQuickItem *row = nullptr;
            QVERIFY(QMetaObject::invokeMethod(dialog, "fieldFor", qReturnArg(row), key));
            QVERIFY(row && row->isVisible() && row->height() > 0);
            QTRY_VERIFY(row->isAncestorOf(window->activeFocusItem()));
            const auto bounds = row->mapRectToItem(viewport, row->boundingRect());
            QVERIFY(bounds.top() >= 0 && bounds.bottom() <= viewport->height());
        };
        QTRY_VERIFY(search->hasActiveFocus());
        QCOMPARE(dialog->property("section").toString(), QStringLiteral("General"));
        QVERIFY(search->setProperty("text", QStringLiteral("tỷ lệ")));
        openResult("scale");
        QVERIFY(settings->preview({{"hiddenGroups", QStringList{"Writing"}}}));
        QVERIFY(settings->keep());
        QVERIFY(search->property("text").toString().isEmpty());
        QVERIFY(QMetaObject::invokeMethod(changed, "click"));
        openResult("toolbarOrder");
    }

    void buttonTrial()
    {
        QQmlApplicationEngine engine;
        engine.loadFromModule("Folio", "Main");
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
        QVERIFY(window && QTest::qWaitForWindowActive(window));
        auto *ink = window->findChild<WritingSheet *>("ink");
        auto *settings = window->findChild<Settings *>("settings");
        QVERIFY(ink && settings);
        const auto tools = ink->toolState();
        QVERIFY(QMetaObject::invokeMethod(window, "openSettings"));
        auto *dialog = window->findChild<QObject *>("settingsDialog");
        QVERIFY(dialog && QMetaObject::invokeMethod(dialog, "showTrial"));
        QVERIFY(dialog->setProperty("pen", "Pen buttons"));
        auto *pad = window->findChild<Canvas *>("trialCanvas");
        auto *status = window->findChild<QQuickItem *>("penButtonStatus");
        auto *detect = window->findChild<QQuickItem *>("detectButtons");
        QVERIFY(pad && status && detect);
        QTRY_VERIFY(status->isVisible() && pad->height() > 70);
        const auto center = [](QQuickItem *item) { return item->mapToScene(item->boundingRect().center()).toPoint(); };
        QTest::mouseClick(window, Qt::LeftButton, {}, center(detect));
        QVERIFY(status->property("text").toString().contains("over the pad"));
        QTest::mouseClick(window, Qt::RightButton, {}, center(pad));
        QVERIFY(!status->property("text").toString().contains("released"));
        QVERIFY(settings->setValues({{"button1Action", "undo"}, {"button2Action", "redo"}}));
        QTest::mouseClick(window, Qt::LeftButton, {}, center(pad));
        QCOMPARE(pad->sheet().strokes.size(), 1);
        QPointingDevice pen("Stylus", 42, QInputDevice::DeviceType::Stylus, QPointingDevice::PointerType::Pen,
                            QInputDevice::Capability::Position | QInputDevice::Capability::Pressure, 1, 3);
        for (const auto key : {Qt::RightButton, Qt::MiddleButton}) {
            for (bool down : {true, false}) {
                const auto at = center(pad);
                QTabletEvent e(down ? QEvent::TabletPress : QEvent::TabletRelease, &pen, at, window->mapToGlobal(at),
                               0, 0, 0, 0, 0, 0, Qt::NoModifier, key, down ? key : Qt::NoButton);
                QCoreApplication::sendEvent(window, &e);
                QVERIFY(status->property("text").toString().contains(down ? "pressed" : "released"));
            }
            QCOMPARE(pad->sheet().strokes.size(), key == Qt::RightButton ? 0 : 1);
        }
        QCOMPARE(ink->toolState(), tools);
        QVERIFY(ink->sheet().strokes.isEmpty() && !ink->canUndo() && !ink->modified());
    }

    void settingsSectionsAndTrial()
    {
        QQmlApplicationEngine engine;
        engine.loadFromModule("Folio", "Main");
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
        QVERIFY(window && QTest::qWaitForWindowActive(window));
        auto *ink = window->findChild<WritingSheet *>("ink");
        QVERIFY(ink && QMetaObject::invokeMethod(window, "openSettings"));
        auto *dialog = window->findChild<QObject *>("settingsDialog");
        auto *field = window->findChild<QQuickItem *>("settingsSearch");
        auto *results = window->findChild<QQuickItem *>("settingsResults");
        auto *done = window->findChild<QQuickItem *>("settingsDone");
        QVERIFY(dialog && field && results && done);
        auto *settings = window->findChild<Settings *>("settings");
        QVERIFY(settings);
        const auto screenshots = qEnvironmentVariable("FOLIO_SCREENSHOTS");
        for (const QSize size : {QSize(750, 480), QSize(1180, 800)}) {
            QImage footer;
            for (const QString section : {"General", "Appearance", "Writing", "Cursor", "Paper", "Storage & Recovery"}) {
                QVERIFY(QMetaObject::invokeMethod(dialog, "selectSection", Q_ARG(QString, section)));
                QVERIFY(resizeAndPresent(window, size));
                QCOMPARE(dialog->property("section").toString(), section);
                QVERIFY(dialog->property("width").toReal() <= size.width());
                QVERIFY(dialog->property("height").toReal() <= size.height());
                if (section == "Storage & Recovery") {
                    auto *backup = window->findChild<QQuickItem *>("backupDialog");
                    QVERIFY(backup && backup->width() > dialog->property("width").toReal() / 2);
                }
                if (size.width() == 750 && (section == "General" || section == "Writing")) {
                    // Offscreen reset glyphs must not paint over Done in a short window.
                    done->forceActiveFocus(Qt::TabFocusReason);
                    const auto image = window->grabWindow();
                    const auto dpr = image.devicePixelRatio();
                    const auto button = image.copy(QRectF(done->mapToScene({0, 0}) * dpr, done->size() * dpr).toRect());
                    QVERIFY(!button.isNull());
                    if (section == "General") {
                        footer = button;
                    } else if (window->rendererInterface()->graphicsApi() == QSGRendererInterface::OpenGL) {
                        // Antialiased glyph edges can round one RGB level differently on the GPU.
                        QCOMPARE(button.size(), footer.size());
                        for (int y = 0; y < button.height(); ++y) {
                            for (int x = 0; x < button.width(); ++x) {
                                const auto a = button.pixel(x, y), b = footer.pixel(x, y);
                                if (a != b)
                                    QVERIFY(qAlpha(a) == qAlpha(b) && std::abs(qRed(a) - qRed(b)) <= 1 &&
                                            std::abs(qGreen(a) - qGreen(b)) <= 1 && std::abs(qBlue(a) - qBlue(b)) <= 1);
                            }
                        }
                    } else {
                        QCOMPARE(button, footer);
                    }
                }
                if (!screenshots.isEmpty()) {
                    const auto path = QString("%1/settings-%2-%3.png").arg(screenshots).arg(size.width()).arg(section);
                    QVERIFY(window->grabWindow().save(path));
                }
            }
        }
        QTest::keyClick(window, Qt::Key_F, Qt::ControlModifier);
        QTRY_VERIFY(field->hasActiveFocus());
        for (const QString term : {"do day", "độ dày", "width", "thickness"}) {
            QVERIFY(field->setProperty("text", term));
            QTRY_VERIFY(results->isVisible() && results->property("count").toInt() >= 3);
        }
        for (int width : {783, 784}) {
            QVERIFY(resizeAndPresent(window, {width, 860}));
            QVERIFY(results->width() > dialog->property("width").toReal() / 2);
        }
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_COMPARE(dialog->property("highlightKey").toString(), QStringLiteral("calligraphyWidth"));
        QVERIFY(QMetaObject::invokeMethod(dialog, "showTrial"));
        QVERIFY(resizeAndPresent(window, {1180, 800}));
        auto *sample = window->findChild<Canvas *>("trialCanvas");
        auto *clear = window->findChild<QQuickItem *>("clearTrial");
        QVERIFY(sample && clear);
        const auto click = [&](QQuickItem *item) {
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                              item->mapToScene(item->boundingRect().center()).toPoint());
        };
        click(sample);
        QTRY_COMPARE(sample->sheet().strokes.size(), 1);
        click(clear);
        QTRY_VERIFY(sample->sheet().strokes.isEmpty());
        QVERIFY(!ink->modified() && !ink->canUndo() && ink->sheet().strokes.isEmpty());
        // Repeater delegates can only be reached through the visual tree.
        const auto findField = [](const auto &self, QQuickItem *item, const QString &name) -> QQuickItem * {
            if (item->objectName() == name)
                return item;
            for (auto *child : item->childItems())
                if (auto *match = self(self, child, name))
                    return match;
            return nullptr;
        };
        const auto option = [&](const QString &key) {
            return findField(findField, window->contentItem(), "field-" + key);
        };
        auto *smooth = option("calligraphySmoothing");
        auto *trail = option("calligraphyTrail");
        auto *settle = option("calligraphySettle");
        auto *midpoint = option("calligraphyMidpoint");
        QVERIFY(smooth && trail && settle && midpoint);
        QVERIFY(settings->setValues({{"calligraphyPreset", "responsive"}, {"calligraphyCurve", "soft"}}));
        QCOMPARE(smooth->property("current").toInt(), 3);
        QCOMPARE(trail->property("current").toInt(), 2);
        QCOMPARE(settle->property("current").toInt(), 8);
        QCOMPARE(midpoint->property("current").toInt(), 75);
        QVERIFY(QMetaObject::invokeMethod(smooth, "save", Q_ARG(QVariant, QVariant(5))));
        QCOMPARE(settings->value("calligraphyPreset").toString(), "custom");
        QCOMPARE(settings->value("calligraphySmoothing").toInt(), 5);
        QCOMPARE(settings->value("calligraphyTrail").toInt(), 2);
        QCOMPARE(settings->value("calligraphySettle").toInt(), 8);
        QVERIFY(settings->setValues({{"calligraphyPreset", "smooth"}, {"calligraphyCurve", "firm"}}));
        QCOMPARE(smooth->property("current").toInt(), 15);
        QCOMPARE(trail->property("current").toInt(), 6);
        QCOMPARE(settle->property("current").toInt(), 25);
        QCOMPARE(midpoint->property("current").toInt(), 25);
        QVERIFY(QMetaObject::invokeMethod(dialog, "selectSection", Q_ARG(QString, QStringLiteral("General"))));
        auto *motion = option("reduceMotion");
        QVERIFY(motion);
        QVERIFY(QMetaObject::invokeMethod(motion, "save", Q_ARG(QVariant, QVariant(true))));
        QCOMPARE(settings->value("reduceMotion").toBool(), true);
    }

    void deferLayoutAndThemeUntilLift()
    {
        QQmlApplicationEngine engine;
        engine.loadFromModule("Folio", "Main");
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
        QVERIFY(window && QTest::qWaitForWindowActive(window));
        auto *settings = window->findChild<Settings *>("settings");
        auto *ink = window->findChild<WritingSheet *>("ink");
        auto *handle = window->findChild<QQuickItem *>("focusControls");
        auto *pen = window->findChild<QQuickItem *>("pen");
        QVERIFY(settings && ink && handle && pen);
        QVERIFY(!handle->isVisible() && pen->isVisible());
        QVERIFY(settings->setValue("theme", "Light"));
        const auto point = ink->mapToScene({70, 85}).toPoint();
        const auto desk = window->color();
        QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, point);
        QVERIFY(ink->writing());
        QVERIFY(settings->setValues({{"theme", "Dark"}, {"adaptivePaper", true}}));
        QTest::keyClick(window, Qt::Key_F11);
        QCOMPARE(window->color(), desk);
        QVERIFY(!handle->isVisible() && !ink->adaptivePaper());
        QCOMPARE(ink->mapToScene({70, 85}).toPoint(), point);
        QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, point);
        QTRY_VERIFY(window->color() != desk && handle->isVisible() && !pen->isVisible());
        QVERIFY(ink->adaptivePaper());
        QCOMPARE(ink->sheet().strokes.size(), 1);
        const auto center = handle->mapToScene(handle->boundingRect().center()).toPoint();
        QTest::mouseMove(window, center);
        QVERIFY(!pen->isVisible());
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, center);
        QTRY_VERIFY(pen->isVisible());
        QTRY_VERIFY_WITH_TIMEOUT(!pen->isVisible(), 4200);
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!handle->isVisible());
        QCOMPARE(ink->sheet().strokes.size(), 1);
        ink->undo();
        QVERIFY(!ink->canUndo());

        QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, point);
        QTest::keyClick(window, Qt::Key_Comma, Qt::ControlModifier);
        QVERIFY(!window->findChild<QObject *>("settingsDialog"));
        QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, point);
        QTRY_VERIFY(window->findChild<QObject *>("settingsDialog"));
        QCOMPARE(ink->sheet().strokes.size(), 1);
    }

    void previewPreservesLocalFocusAndPinnedSidebar()
    {
        QQmlApplicationEngine engine;
        engine.loadFromModule("Folio", "Main");
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
        QVERIFY(window && QTest::qWaitForWindowActive(window));
        auto *settings = window->findChild<Settings *>("settings");
        auto *sidebar = window->findChild<QQuickItem *>("explorer");
        QVERIFY(settings && sidebar);
        QTest::keyClick(window, Qt::Key_F11);
        QTRY_VERIFY(window->property("focusMode").toBool());
        QVERIFY(settings->preview({{"layout", "Minimal"}}));
        QVERIFY(!window->property("focusMode").toBool());
        QCOMPARE(window->property("sessionLayout").toString(), "Focus");
        settings->revert();
        QVERIFY(window->property("focusMode").toBool());
        QVERIFY(settings->setValue("layout", "Minimal"));
        QVERIFY(window->property("focusMode").toBool());
        QTest::keyClick(window, Qt::Key_F11);
        QTRY_VERIFY(!window->property("focusMode").toBool());
        QTest::keyClick(window, Qt::Key_B, Qt::ControlModifier);
        QTRY_VERIFY(sidebar->property("shown").toBool());
        QVERIFY(sidebar->setProperty("pinned", true));
        const auto inset = sidebar->property("inset").toReal();
        QVERIFY(inset > 0);
        QVERIFY(settings->preview({{"layout", "Focus"}}));
        QVERIFY(!sidebar->isVisible());
        QCOMPARE(sidebar->property("inset").toReal(), 0.);
        settings->revert();
        QVERIFY(sidebar->isVisible());
        QCOMPARE(sidebar->property("inset").toReal(), inset);
        QVERIFY(settings->setValue("layout", "Focus"));
        QVERIFY(!window->property("focusMode").toBool());
    }

    void layoutPreviewAndReordering()
    {
        QQmlApplicationEngine engine;
        engine.loadFromModule("Folio", "Main");
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
        QVERIFY(window && QTest::qWaitForWindowActive(window));
        auto *settings = window->findChild<Settings *>("settings");
        auto *view = window->findChild<QQuickItem *>("pageView");
        QVERIFY(settings && view);
        QVERIFY(view->setProperty("zoom", 1.25));
        const auto rect = [&](const char *name) {
            const auto *item = window->findChild<QQuickItem *>(name);
            return item && item->isVisible() ? item->mapRectToScene(item->boundingRect()) : QRectF{};
        };
        QVERIFY(resizeAndPresent(window, {750, 480}));
        QVERIFY(settings->preview({{"scale", 150}, {"layout", "Minimal"}, {"pageSide", "Left"}}));
        QVERIFY(resizeAndPresent(window, {750, 480}));
        QTRY_VERIFY(rect("keepLayout").isValid() && rect("revertLayout").isValid());
        QVERIFY(rect("keepLayout").right() <= 750 && rect("revertLayout").bottom() <= 480);
        QVERIFY(rect("moreTools").right() <= 750);
        QVERIFY(rect("pageActions").right() <= rect("pageView").left());
        QVERIFY(!rect("exportButton").isValid() && rect("pen").isValid());
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, rect("revertLayout").center().toPoint());
        QTRY_VERIFY(!settings->previewing() && rect("exportButton").isValid());
        QCOMPARE(settings->value("scale").toInt(), 100);
        QCOMPARE(view->property("zoom").toReal(), 1.25);
        QVERIFY(settings->preview({{"toolbarOrder", QStringList{"History", "Writing", "Editing"}},
                                  {"hiddenGroups", QStringList{"Editing"}}, {"density", "Compact"}}));
        QVERIFY(resizeAndPresent(window, {750, 480}));
        QTRY_VERIFY(rect("keepLayout").isValid());
        QVERIFY(!rect("moreTools").isValid());
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, rect("keepLayout").center().toPoint());
        QTRY_VERIFY(!settings->previewing());
        QVERIFY(resizeAndPresent(window, {1180, 800}));
        QTRY_VERIFY(rect("redo").right() <= rect("calligraphy").left());
        QVERIFY(rect("calligraphy").width() >= 32 && !rect("eraser").isValid());
        QCOMPARE(view->property("zoom").toReal(), 1.25);
    }

    void scaledToolbarFitsSmallWindow()
    {
        QQmlApplicationEngine engine;
        engine.loadFromModule("Folio", "Main");
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
        QVERIFY(window && QTest::qWaitForWindowActive(window));
        auto *settings = window->findChild<Settings *>("settings");
        QVERIFY(settings);
        for (int scale : {85, 90, 100, 110, 125, 150}) {
            QVERIFY(settings->setValues({{"scale", scale}, {"iconSize", "Large"}}));
            QVERIFY(resizeAndPresent(window, {750, 480}));
            qreal end = 0;
            for (const auto name : {"calligraphy", "pen", "highlighter", "colorButton", "penSize", "eraser",
                                    "undo", "redo", "moreTools", "saveButton", "exportButton"}) {
                const auto *item = window->findChild<QQuickItem *>(name);
                QVERIFY(item);
                if (scale > 100 && (qstrcmp(name, "saveButton") == 0 || qstrcmp(name, "exportButton") == 0))
                    continue;
                QVERIFY2(item->isVisible(), name);
                const auto box = item->mapRectToScene(item->boundingRect());
                QVERIFY2(box.width() >= 36 && box.height() >= 36 && box.left() >= end - 0.01
                         && box.right() <= window->width(),
                         qPrintable(QString("%1 at %2%, x=%3 w=%4 after %5")
                                        .arg(name).arg(scale).arg(box.x()).arg(box.width()).arg(end)));
                end = box.right();
            }
        }
        const auto click = [&](const char *name) {
            auto *item = window->findChild<QQuickItem *>(name);
            QVERIFY(item);
            QTRY_VERIFY(item->isVisible() && item->width() > 0);
            const auto point = item->mapToScene(item->boundingRect().center()).toPoint();
            QVERIFY(window->contentItem()->contains(point));
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, point);
        };
        click("moreTools");
        QVERIFY(resizeAndPresent(window, {750, 480}));
        click("overflowDocument");
        auto *copy = window->findChild<QQuickItem *>("copyPage");
        QVERIFY(copy);
        QTRY_VERIFY(copy->isVisible() && copy->isEnabled());
        QVERIFY(window->contentItem()->contains(copy->mapToScene(copy->boundingRect().center())));
        click("shareCopy");
        auto *dialog = window->findChild<QObject *>("exportDialog");
        QVERIFY(dialog);
        QTRY_VERIFY(dialog->property("visible").toBool());
        QCOMPARE(dialog->property("title").toString(), "Share editable copy");
    }

    void keyboardKeepsFocusToolsVisible()
    {
        QQmlApplicationEngine engine;
        engine.loadFromModule("Folio", "Main");
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
        QVERIFY(window && QTest::qWaitForWindowActive(window));
        QVERIFY(resizeAndPresent(window, {750, 480}));
        auto *handle = window->findChild<QQuickItem *>("focusControls");
        auto *color = window->findChild<QQuickItem *>("colorButton");
        auto *timer = window->findChild<QObject *>("focusHideTimer");
        QVERIFY(handle && color && timer);
        QCOMPARE(timer->property("interval").toInt(), 3000);
        QVERIFY(timer->setProperty("interval", 800));
        QTest::mouseMove(window, {20, 300});
        QTest::keyClick(window, Qt::Key_F11);
        QTRY_VERIFY(handle->isVisible() && !color->isVisible());
        handle->forceActiveFocus(Qt::TabFocusReason);
        QTest::keyClick(window, Qt::Key_Space);
        QTRY_VERIFY(color->isVisible());
        for (int i = 0; i < 4; ++i) {
            QTest::qWait(250);
            QTest::keyClick(window, Qt::Key_Tab);
        }
        QVERIFY(color->isVisible() && color->hasActiveFocus());
        QTRY_VERIFY(!color->isVisible() && handle->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_Space);
        QTRY_VERIFY(color->isVisible());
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
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, ink->mapToScene({145, 160}).toPoint());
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

    void highlightedChoicesUseTheAccentPair()
    {
        QQmlApplicationEngine engine;
        engine.loadFromModule("Folio", "Main");
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
        QVERIFY(window && QTest::qWaitForWindowActive(window));
        auto *dialog = window->findChild<QObject *>("paperDialog");
        auto *size = window->findChild<QQuickItem *>("sheetSize");
        QVERIFY(dialog && size && QMetaObject::invokeMethod(dialog, "choose"));
        QTRY_VERIFY(size->isVisible() && size->width() > 0);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          size->mapToScene(size->boundingRect().center()).toPoint());
        QQmlExpression pair(qmlContext(size), size,
            "popup.contentItem.currentItem?.background.color === palette.highlight && "
            "popup.contentItem.currentItem.contentItem.color === palette.highlightedText");
        QTRY_VERIFY(pair.evaluate().toBool());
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
        QVERIFY(openPaper(ink));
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
        QTRY_VERIFY(!ink->modified());
        QJsonObject paper;
        QString reason;
        QVERIFY2(Document::paper(ink->file(), 0, paper, reason), qPrintable(reason));
        QCOMPARE(paper, ink->sheet().paper);

        QVERIFY(QMetaObject::invokeMethod(dialog, "choose"));
        auto *pattern = window->findChild<QObject *>("paperPattern");
        auto *issue = window->findChild<QQuickItem *>("paperIssue");
        QVERIFY(pattern && issue);
        QVERIFY(pattern->setProperty("currentIndex", pattern->property("count").toInt() - 1));
        QVERIFY(QMetaObject::invokeMethod(button, "click"));
        QTRY_VERIFY(issue->isVisible());
        QTemporaryDir pictures;
        const auto path = pictures.filePath("background.png");
        QVERIFY(pictures.isValid() && ink->sheet().background.save(path));
        QVERIFY(dialog->setProperty("photo", QUrl::fromLocalFile(path)));
        QVERIFY(!issue->isVisible());
        QVERIFY(QMetaObject::invokeMethod(button, "click"));
        QTRY_VERIFY(!dialog->property("visible").toBool());
        QCOMPARE(ink->sheet().paper["template"].toString(), "custom");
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
        QVERIFY(openPaper(ink));
        const auto click = [&](const QString &name) {
            auto *item = window->findChild<QQuickItem *>(name);
            QVERIFY(item && item->isVisible());
            // Wait for the floating actions to follow the new selection.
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
        if (QGuiApplication::platformName() == "offscreen") {
            const auto cost = ink->historyBytes();
            click("copySelection");
            QCOMPARE(ink->copiedSelection().keys(), original.keys());
            QCOMPARE(ink->historyBytes(), cost);
            QTest::keyClick(window, Qt::Key_X, Qt::ControlModifier);
            QVERIFY2(strokes.isEmpty(), qPrintable(ink->error()));
            QVERIFY(!ink->hasSelection());
            ink->undo();
            QCOMPARE(strokes.keys(), original.keys());
            ink->redo();
            QVERIFY(strokes.isEmpty());
            ink->undo();
            drag({50, 50}, {275, 150});
            QVERIFY(ink->hasSelection());
        }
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

    void rotateControls()
    {
        QQmlApplicationEngine engine;
        engine.loadFromModule("Folio", "Main");
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
        QVERIFY(window && QTest::qWaitForWindowActive(window));
        auto *ink = window->findChild<WritingSheet *>("ink");
        auto *handle = window->findChild<QQuickItem *>("rotationHandle");
        auto *bar = window->findChild<QQuickItem *>("selectionBar");
        QVERIFY(ink && handle && bar);
        const auto center = [&](const char *name) {
            auto *item = window->findChild<QQuickItem *>(name);
            return item->mapToScene(item->boundingRect().center()).toPoint();
        };
        QTest::keyClick(window, Qt::Key_R);
        QCOMPARE(ink->tool(), Canvas::Rectangle);
        const auto pivot = ink->mapToScene({270, 245}).toPoint();
        QTest::mouseClick(window, Qt::LeftButton, {}, pivot);
        QTest::keyClick(window, Qt::Key_S);
        QTest::mousePress(window, Qt::LeftButton, {}, pivot - QPoint(90, 60));
        QTest::mouseRelease(window, Qt::LeftButton, {}, pivot + QPoint(90, 60));
        QTRY_VERIFY(handle->isVisible() && bar->isVisible());
        QSignalSpy edits(ink, &Canvas::edited);
        const auto box = ink->selectionRect();
        QTest::keyClick(window, Qt::Key_R, Qt::ControlModifier);
        QCOMPARE(ink->selectionRect().height(), box.width());
        QTest::keyClick(window, Qt::Key_R, Qt::ControlModifier | Qt::ShiftModifier);
        QCOMPARE(ink->selectionRect(), box);
        QTest::mouseClick(window, Qt::LeftButton, {}, center("rotateRight"));
        QTest::mouseClick(window, Qt::LeftButton, {}, center("rotateLeft"));
        QCOMPARE(edits.size(), 4);
        QCOMPARE(ink->selectionRect(), box);
        QTest::mouseClick(window, Qt::LeftButton, {}, center("snapRotation"));
        const auto to = pivot + QPoint(72, 29);
        for (bool cancel : {true, false}) {
            QTest::mousePress(window, Qt::LeftButton, {}, center("rotationHandle"));
            QVERIFY(ink->rotating());
            QTest::mouseMove(window, to);
            QVERIFY(!bar->isVisible());
            QCOMPARE(ink->selectionAngle(), -75.);
            if (cancel)
                QTest::keyClick(window, Qt::Key_Escape);
            QTest::mouseRelease(window, Qt::LeftButton, {}, to);
            QVERIFY(!ink->writing() && ink->hasSelection());
            QCOMPARE(edits.size(), cancel ? 4 : 5);
        }
        ink->undo();
        QCOMPARE(ink->sheet().strokes.first().bounds.size(), QSizeF(110, 68));
    }

    void pasteControls()
    {
        if (QGuiApplication::platformName() != "offscreen" && !qEnvironmentVariableIsSet("FOLIO_TEST_CLIPBOARD"))
            QSKIP("Requires an isolated clipboard.");
        QQmlApplicationEngine engine;
        engine.loadFromModule("Folio", "Main");
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
        QVERIFY(window && QTest::qWaitForWindowActive(window));
        auto *ink = window->findChild<WritingSheet *>("ink");
        auto *view = window->findChild<QQuickItem *>("pageView");
        auto *bar = window->findChild<QQuickItem *>("selectionBar");
        auto *paste = window->findChild<QQuickItem *>("pasteSelection");
        auto *settings = window->findChild<Settings *>("settings");
        QVERIFY(ink && view && bar && paste && settings);
        const auto click = [&](QQuickItem *item) {
            QVERIFY(item && item->isVisible() && item->isEnabled());
            QTest::mouseClick(window, Qt::LeftButton, {}, item->mapToScene(item->boundingRect().center()).toPoint());
        };
        const auto source = ink->mapToScene({110, 120}).toPoint();
        ink->setTool(Canvas::Pen);
        QTest::mouseClick(window, Qt::LeftButton, {}, source);
        ink->setTool(Canvas::Select);
        QTest::mouseClick(window, Qt::LeftButton, {}, source);
        QTRY_VERIFY(bar->isVisible());
        QTest::keyClick(window, Qt::Key_C, Qt::ControlModifier);
        QTRY_VERIFY(paste->isVisible());
        const auto cost = ink->historyBytes();
        click(paste);
        QVERIFY(QMetaObject::invokeMethod(QGuiApplication::clipboard(), "dataChanged"));
        QVERIFY(view->property("placing").toBool() && !bar->isVisible());
        QTest::keyClick(window, Qt::Key_Escape);
        QVERIFY(!view->property("placing").toBool() && bar->isVisible());
        QCOMPARE(ink->historyBytes(), cost);
        QVERIFY(view->setProperty("zoom", 1.5));
        QVERIFY(view->setProperty("contentX", 120));
        QVERIFY(view->setProperty("contentY", 210));
        const auto visible = ink->mapRectFromItem(view, view->boundingRect()).intersected(ink->boundingRect());
        QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
        QCOMPARE(ink->sheet().strokes.size(), 2);
        QCOMPARE(ink->selectionRect().center(), visible.center());
        const auto point = ink->mapToScene(visible.center()).toPoint();
        QTest::mousePress(window, Qt::LeftButton, {}, point);
        QTest::mouseMove(window, point + QPoint(40, 30));
        QVERIFY(!bar->isVisible() && ink->writing());
        QTest::keyClick(window, Qt::Key_Escape);
        QTest::mouseRelease(window, Qt::LeftButton, {}, point + QPoint(40, 30));
        QVERIFY(!ink->writing());
        QCOMPARE(ink->sheet().strokes.last().bounds.center(), visible.center());
        ink->undo();
        QCOMPARE(ink->sheet().strokes.size(), 1);
        QVERIFY(ink->historyBytes() > cost);
        QVERIFY(ink->newDocument(true));
        QTRY_VERIFY(paste->isVisible());
        click(window->findChild<QQuickItem *>("insertButton"));
        auto *entry = window->findChild<QQuickItem *>("insertPaste");
        QTRY_VERIFY(entry && entry->isVisible() && entry->isEnabled());
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(ink->isEnabled());
        QVERIFY(!view->property("placing").toBool());
        click(window->findChild<QQuickItem *>("insertButton"));
        QTRY_VERIFY(entry->isVisible());
        click(entry);
        QTRY_VERIFY(view->property("placing").toBool() && ink->isEnabled());
        const auto tap = ink->mapToScene({205, 275}).toPoint();
        QTest::mouseClick(window, Qt::LeftButton, {}, tap);
        QCOMPARE(ink->sheet().strokes.size(), 1);
        QCOMPARE(ink->selectionRect().center(), ink->mapFromScene(tap));
        QVERIFY(ink->hasSelection() && !view->property("placing").toBool());
        const auto moved = tap + QPoint(45, -20);
        QTest::mousePress(window, Qt::LeftButton, {}, tap);
        QTest::mouseMove(window, moved);
        QTest::mouseRelease(window, Qt::LeftButton, {}, moved);
        QCOMPARE(ink->selectionRect().center(), ink->mapFromScene(moved));
        QTest::keyClick(window, Qt::Key_Backspace);
        QVERIFY(ink->sheet().strokes.isEmpty());
        QTest::keyClick(window, Qt::Key_F11);
        QTRY_VERIFY(window->property("focusMode").toBool());
        click(paste);
        QTest::keyClick(window, Qt::Key_Escape);
        QVERIFY(window->property("focusMode").toBool() && !view->property("placing").toBool());
        click(paste);
        penGesture(window, ink->mapToScene({125, 135}));
        QCOMPARE(ink->sheet().strokes.size(), 1);
        QCOMPARE(ink->selectionRect().center(), QPointF(125, 135));
        QVERIFY(bar->isVisible() && !ink->writing());
        QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
        QCOMPARE(ink->sheet().strokes.size(), 2);
        QTest::keyClick(window, Qt::Key_Delete);
        QCOMPARE(ink->sheet().strokes.size(), 1);
        const auto checkCorners = [&] {
            for (const auto &corner : {QPointF(4, 4), QPointF(ink->width() - 4, 4),
                                       QPointF(4, view->height() - 4), QPointF(ink->width() - 4, view->height() - 4)}) {
                QVERIFY(ink->pasteAt(corner).isEmpty());
                QTRY_VERIFY(bar->isVisible());
                const auto area = bar->mapRectToItem(view, bar->boundingRect());
                QVERIFY(view->boundingRect().contains(area));
                QVERIFY(!area.intersects(paste->mapRectToItem(view, paste->boundingRect())));
                auto *handle = window->findChild<QQuickItem *>("rotationHandle");
                QVERIFY(handle && handle->isVisible());
                const auto target = handle->mapRectToItem(view, handle->boundingRect());
                QVERIFY(view->boundingRect().contains(target));
                QVERIFY(!target.intersects(area));
                QVERIFY(!target.intersects(paste->mapRectToItem(view, paste->boundingRect())));
            }
        };
        checkCorners();
        QTest::keyClick(window, Qt::Key_F11);
        QTRY_VERIFY(!window->property("focusMode").toBool());
        checkCorners();
        QVERIFY(settings->setValues({{"hiddenGroups", QStringList{"Writing"}}, {"layout", "Minimal"}}));
        QTRY_VERIFY(!window->findChild<QQuickItem *>("pen")->isVisible());
        checkCorners();
        click(paste);
        QGuiApplication::clipboard()->setText("new clipboard");
        QTRY_VERIFY(!paste->isVisible() && !view->property("placing").toBool());
    }

    void pasteIntoVisibleNeighborAndReturnAfterFailure()
    {
        if (QGuiApplication::platformName() != "offscreen" && !qEnvironmentVariableIsSet("FOLIO_TEST_CLIPBOARD"))
            QSKIP("Requires an isolated clipboard.");
        QQmlApplicationEngine engine;
        engine.loadFromModule("Folio", "Main");
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
        QVERIFY(window && QTest::qWaitForWindowActive(window));
        auto *ink = window->findChild<WritingSheet *>("ink");
        auto *view = window->findChild<QQuickItem *>("pageView");
        auto *paste = window->findChild<QQuickItem *>("pasteSelection");
        auto *back = window->findChild<QQuickItem *>("returnToCut");
        QVERIFY(ink && view && paste && back);
        QVERIFY(openPaper(ink));
        QVERIFY(ink->setPaper({{"size", "a8"}, {"orientation", "portrait"}}, {}).isEmpty());
        QVERIFY(ink->addPage());
        QVERIFY(ink->goTo(0));
        const auto at = ink->mapToScene({100, 75}).toPoint();
        ink->setTool(Canvas::Pen);
        QTest::mouseClick(window, Qt::LeftButton, {}, at);
        ink->setTool(Canvas::Select);
        QTest::mouseClick(window, Qt::LeftButton, {}, at);
        QTest::keyClick(window, Qt::Key_X, Qt::ControlModifier);
        QVERIFY(ink->sheet().strokes.isEmpty() && ink->hasCutSource());
        QTRY_VERIFY(paste->isVisible());
        QTest::mouseClick(window, Qt::LeftButton, {}, paste->mapToScene(paste->boundingRect().center()).toPoint());
        const auto next = view->mapToScene({view->width() / 2, ink->height() * ink->scale() + 80}).toPoint();
        QTest::mouseClick(window, Qt::LeftButton, {}, next);
        QCOMPARE(ink->pageIndex(), 1);
        QCOMPARE(ink->sheet().strokes.size(), 1);
        QCOMPARE(ink->selectionRect().center(), ink->mapFromScene(next));
        QVERIFY(ink->putText(0, {10, 10}, {{"txt", "Newer"}, {"size", 20}}).isEmpty());
        QVERIFY(ink->newDocument());
        auto full = blankPage({{"size", "a8"}});
        full.strokes[1'000'000'000].appendExact({10, 10}, 1);
        ink->loadPage(full);
        const auto cost = ink->historyBytes();
        QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
        QTRY_VERIFY(back->isVisible());
        QCOMPARE(ink->sheet().strokes.keys(), full.strokes.keys());
        QTest::mouseClick(window, Qt::LeftButton, {}, back->mapToScene(back->boundingRect().center()).toPoint());
        QTRY_COMPARE(ink->tabIndex(), 0);
        QCOMPARE(ink->pageIndex(), 0);
        QCOMPARE(ink->historyBytes(), cost);
        QVERIFY(ink->goTo(1));
        QCOMPARE(ink->sheet().strokes.last().object["txt"].toString(), "Newer");
    }

    void clipboardKeysStayInEditors()
    {
        if (QGuiApplication::platformName() != "offscreen" && qgetenv("FOLIO_TEST_CLIPBOARD") != "1")
            QSKIP("Requires an isolated clipboard.");
        QQmlApplicationEngine engine;
        engine.loadFromModule("Folio", "Main");
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
        QVERIFY(window && QTest::qWaitForWindowActive(window));
        auto *ink = window->findChild<WritingSheet *>("ink");
        auto *search = window->findChild<QQuickItem *>("explorerSearch");
        auto *words = window->findChild<QQuickItem *>("textInput");
        auto *size = window->findChild<QQuickItem *>("textSize");
        QVERIFY(ink && words && size && search);
        const auto check = [&](QQuickItem *input, const QString &text) {
            input->forceActiveFocus();
            QTRY_VERIFY(input->hasActiveFocus());
            auto *clipboard = QGuiApplication::clipboard();
            clipboard->setText(text);
            QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
            QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
            QTRY_COMPARE(input->property("text").toString(), text);
            QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
            QTest::keyClick(window, Qt::Key_C, Qt::ControlModifier);
            QCOMPARE(clipboard->text(), text);
            QTest::keyClick(window, Qt::Key_X, Qt::ControlModifier);
            QCOMPARE(input->property("text").toString(), "");
            QVERIFY(ink->sheet().strokes.empty() && !ink->canUndo());
        };
        QTest::keyClick(window, Qt::Key_R);
        QCOMPARE(ink->tool(), Canvas::Rectangle);
        QTest::keyClick(window, Qt::Key_T);
        QTest::mouseClick(window, Qt::LeftButton, {}, ink->mapToScene({160, 150}).toPoint());
        QTRY_VERIFY(words->hasActiveFocus());
        check(words, "Tiếng Việt");
        check(size->property("contentItem").value<QQuickItem *>(), "42");
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(ink->isEnabled());
        QTest::keyClick(window, Qt::Key_K, Qt::ControlModifier);
        QTRY_VERIFY(search->hasActiveFocus());
        check(search, "tìm kiếm");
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

    void textOnPage()
    {
        QQmlApplicationEngine engine;
        engine.loadFromModule("Folio", "Main");
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window && QTest::qWaitForWindowActive(window));
        auto *ink = window->findChild<WritingSheet *>("ink");
        auto *input = window->findChild<QQuickItem *>("textInput");
        auto *apply = window->findChild<QQuickItem *>("applyText");
        QVERIFY(ink && input && apply);
        QVERIFY(openPaper(ink));
        QTest::keyClick(window, Qt::Key_R);
        QCOMPARE(ink->tool(), Canvas::Rectangle);
        QTest::keyClick(window, Qt::Key_T);
        QCOMPARE(ink->tool(), Canvas::Text);
        const auto point = ink->mapToScene({100, 80}).toPoint();
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, point);
        QTRY_VERIFY(input->hasActiveFocus());
        QVERIFY(input->setProperty("text", "Ghi chú"));
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, point);
        QVERIFY(input->isVisible() && !ink->isEnabled());
        QCOMPARE(input->property("text").toString(), "Ghi chú");
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          apply->mapToScene(apply->boundingRect().center()).toPoint());
        QTRY_VERIFY(ink->isEnabled());
        QCOMPARE(ink->sheet().strokes.size(), 1);
        QCOMPARE(ink->sheet().strokes.first().object["txt"].toString(), "Ghi chú");
        // Resized text can have a fractional size and omit the optional formatting flags.
        const auto &items = ink->sheet().strokes;
        QVERIFY(ink->putText(items.firstKey(), items.first().bounds.topLeft(),
                             {{"txt", "Ghi chú"}, {"size", 55.5}}).isEmpty());
        ink->setTool(Canvas::Pen);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, point + QPoint(0, 50));
        ink->undo();
        QVERIFY(ink->canRedo());
        QTest::keyClick(window, Qt::Key_T);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, point + QPoint(4, 4));
        QTRY_VERIFY(input->hasActiveFocus());
        QCOMPARE(input->property("text").toString(), "Ghi chú");
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          apply->mapToScene(apply->boundingRect().center()).toPoint());
        QTRY_VERIFY(ink->isEnabled());
        QVERIFY(ink->canRedo());
        ink->redo();
        QCOMPARE(ink->sheet().strokes.size(), 2);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, point + QPoint(4, 4));
        QTRY_VERIFY(input->hasActiveFocus());
        QVERIFY(input->setProperty("text", "Ghi chú\n" + QString(200, 'W')));
        auto *editor = window->findChild<QQuickItem *>("textBox");
        QVERIFY(editor && editor->property("fitIssue").toString().isEmpty());
        QVERIFY(apply->isEnabled());
        const QString tall = QString("Chữ\n").repeated(200);
        QVERIFY(input->setProperty("text", tall));
        QVERIFY(editor->property("fitIssue").toString().contains("too tall"));
        QVERIFY(!apply->isEnabled());
        QCOMPARE(input->property("text").toString(), tall);
        QVERIFY(input->setProperty("cursorPosition", tall.size()));
        const auto caret = [&] {
            return input->mapRectToItem(editor, input->property("cursorRectangle").toRectF());
        };
        QTRY_VERIFY(editor->boundingRect().contains(caret().center()));
        QVERIFY(input->setProperty("cursorPosition", 0));
        QTRY_VERIFY(editor->boundingRect().contains(caret().center()));
        const auto tooLong = QString(20000, 'W');
        QVERIFY(input->setProperty("text", tooLong));
        QVERIFY(editor->property("fitIssue").toString().contains("20,000"));
        QCOMPARE(input->property("text").toString(), tooLong);
        QVERIFY(!apply->isEnabled());
        QVERIFY(input->setProperty("text", "Ghi chú\nDòng 2"));
        QVERIFY(apply->isEnabled());
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(ink->isEnabled());
        QCOMPARE(items.first().object["txt"].toString(), "Ghi chú");
        auto *edge = window->findChild<QQuickItem *>("textWidthHandle");
        auto *tools = window->findChild<QQuickItem *>("textTools");
        auto *view = window->findChild<QQuickItem *>("pageView");
        QVERIFY(edge && tools && view);
        QVERIFY(view->setProperty("contentY", 0));
        for (int corner = 0; corner < 4; ++corner) {
            const auto page = ink->mapRectToItem(view, ink->boundingRect()).intersected(view->boundingRect());
            const QPointF at(corner & 1 ? page.right() - 14 : page.left() + 14,
                             corner & 2 ? page.bottom() - 14 : page.top() + 14);
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, view->mapToScene(at).toPoint());
            QTRY_VERIFY(input->hasActiveFocus());
            QVERIFY(input->setProperty("text", "Chữ"));
            QVERIFY(input->setProperty("cursorPosition", 3));
            QTRY_VERIFY(editor->boundingRect().contains(caret().center()));
            const auto handle = edge->mapRectToItem(editor, edge->boundingRect());
            const auto commands = tools->mapRectToItem(editor, tools->boundingRect());
            QVERIFY(!commands.intersects(handle));
            QVERIFY(!commands.contains(caret().center()) && !handle.contains(caret().center()));
            QTest::keyClick(window, Qt::Key_Escape);
            QTRY_VERIFY(ink->isEnabled());
        }
    }

    void textFrameAndComposition()
    {
        QQmlApplicationEngine engine;
        engine.loadFromModule("Folio", "Main");
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window && QTest::qWaitForWindowActive(window));
        auto *ink = window->findChild<WritingSheet *>("ink");
        const auto item = [window](const char *name) { return window->findChild<QQuickItem *>(name); };
        auto *input = item("textInput");
        auto *editor = item("textBox");
        auto *handle = item("textWidthHandle");
        auto *frame = item("textFrame");
        QVERIFY(ink && input && editor && handle && frame);
        const auto start = ink->mapToScene({70, 100}).toPoint();
        QTest::keyClick(window, Qt::Key_T);
        const auto drag = [window](QPoint from, QPoint to) {
            QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, from);
            QTest::mouseMove(window, to);
            QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, to);
        };
        drag(start, start + QPoint(160, 20));
        QTRY_VERIFY(input->hasActiveFocus());
        QVERIFY(qAbs(frame->width() - 160) < 1);
        QVERIFY(QLineF(input->mapToScene({}), start).length() < 1);
        QTest::keyClick(window, Qt::Key_R);
        QCOMPARE(input->property("text").toString(), "r");
        QCOMPARE(ink->tool(), Canvas::Text);
        QTest::keyClick(window, Qt::Key_Backspace);
        QInputMethodEvent preedit("Tie", {});
        QCoreApplication::sendEvent(input, &preedit);
        QVERIFY(input->property("inputMethodComposing").toBool());
        QVERIFY(!ink->canUndo());
        QTest::keyClick(window, Qt::Key_Escape);
        QVERIFY(input->isVisible());
        QInputMethodEvent commit;
        commit.setCommitString("Tiếng Việt");
        QCoreApplication::sendEvent(input, &commit);
        QTest::keyClick(window, Qt::Key_Escape);
        QVERIFY(input->isVisible());
        QCOMPARE(input->property("text").toString(), "Tiếng Việt");
        QTest::keyClick(window, Qt::Key_Return);
        commit.setCommitString("Dòng thứ hai có dấu và nhiều từ.");
        QCoreApplication::sendEvent(input, &commit);
        const QString text = "Tiếng Việt\nDòng thứ hai có dấu và nhiều từ.";
        QCOMPARE(input->property("text").toString(), text);
        QTest::keyClick(window, Qt::Key_Tab);
        QTRY_VERIFY(handle->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_Backtab, Qt::ShiftModifier);
        QTRY_VERIFY(input->hasActiveFocus());
        QCOMPARE(input->property("text").toString(), text);
        const auto center = [](QQuickItem *button) { return button->mapToScene(button->boundingRect().center()).toPoint(); };
        for (auto name : {"textBold", "textItalic", "textUnderline"}) {
            QVERIFY(item(name));
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, center(item(name)));
            QVERIFY(item(name)->property("checked").toBool());
        }
        QVERIFY(item("textSize")->setProperty("value", 48));
        QVERIFY(editor->setProperty("tint", QColor("#267167")));
        const auto initialHeight = frame->height();
        drag(center(handle), center(handle) - QPoint(75, 0));
        QTRY_VERIFY(frame->height() > initialHeight);
        QVERIFY(qAbs(frame->width() - 85) < 1);
        auto *quickDocument = input->property("textDocument").value<QQuickTextDocument *>();
        QVERIFY(quickDocument && quickDocument->textDocument());
        auto *document = quickDocument->textDocument();
        QStringList layout;
        for (auto block = document->begin(); block.isValid(); block = block.next()) {
            for (int i = 0; i < block.layout()->lineCount(); ++i) {
                const auto line = block.layout()->lineAt(i);
                layout << block.text().mid(line.textStart(), line.textLength());
            }
        }
        QVERIFY(layout.size() > 2);
        const auto oldScale = ink->scale();
        QTest::keyClick(window, Qt::Key_Equal, Qt::ControlModifier);
        QTRY_VERIFY(ink->scale() > oldScale);
        QVERIFY(QLineF(ink->mapToScene(editor->property("at").toPointF()), input->mapToScene({})).length() < 1);
        QTest::keyClick(window, Qt::Key_Return, Qt::ControlModifier);
        QTRY_VERIFY(ink->isEnabled());
        const auto &items = ink->sheet().strokes;
        QCOMPARE(items.size(), 1);
        const auto saved = items.first().object;
        QCOMPARE(saved["txt"].toString(), layout.join('\n'));
        QCOMPARE(textForEditing(saved)["txt"].toString(), text);
        QCOMPARE(saved["size"].toInt(), 48);
        QCOMPARE(saved["color"].toString(), "#267167");
        for (auto key : {"bold", "italic", "underline"})
            QVERIFY(saved[key].toBool());
        ink->undo();
        QVERIFY(items.isEmpty() && !ink->canUndo());
        ink->redo();
        QCOMPARE(items.first().object, saved);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          ink->mapToScene(items.first().bounds.center()).toPoint());
        QTRY_VERIFY(input->hasActiveFocus());
        QCOMPARE(input->property("text").toString(), text);
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(ink->isEnabled());
        QCOMPARE(items.first().object, saved);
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
            QVERIFY(openPaper(ink));
            const auto tap = [&](int y) {
                QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, ink->mapToScene({100, qreal(y)}).toPoint());
            };
            tap(100);
            // The first draft can finish while mouseClick processes events.
            QVERIFY(ink->saving() || !ink->filePath().isEmpty());
            QVERIFY(!ink->openLibrary(QUrl::fromLocalFile(tmp.path())));
            QCOMPARE(ink->sheet().strokes.size(), 1);
            QVERIFY(ink->draft());
            Page restored;
            QString reason;
            QVERIFY2(Document::load(ink->file(), 0, restored, reason), qPrintable(reason));
            QCOMPARE(restored.strokes.size(), 1);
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

    void closingRetriesUnsavedPreferences()
    {
        QStandardPaths::setTestModeEnabled(true);
        QCoreApplication::setApplicationName("folio-test-" + QUuid::createUuid().toString(QUuid::Id128));
        const auto root = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
        QVERIFY(root.endsWith(QCoreApplication::applicationName()));
        const auto cleanup = qScopeGuard([&] { QDir(root).removeRecursively(); });
        Settings::enablePersistence();
        QQmlApplicationEngine engine;
        engine.loadFromModule("Folio", "Main");
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
        QVERIFY(window && QTest::qWaitForWindowActive(window));
        auto *profile = window->findChild<Settings *>("settings");
        auto *dialog = window->findChild<QObject *>("unsavedSettings");
        QVERIFY(profile && dialog);
        QLockFile lock(root + "/Settings/settings.lock");
        QVERIFY(lock.tryLock());
        QVERIFY(profile->setValue("reduceMotion", true));
        QVERIFY(!window->close());
        QTRY_VERIFY(dialog->property("visible").toBool());
        QVERIFY(!profile->error().isEmpty());
        lock.unlock();
        QVERIFY(QMetaObject::invokeMethod(dialog, "accept"));
        QTRY_VERIFY(!window->isVisible());
        Settings reopened(root + "/Settings", false);
        QVERIFY(reopened.value("reduceMotion").toBool());
    }
};

QTEST_MAIN(UiTests)
#include "ui_tests.moc"
