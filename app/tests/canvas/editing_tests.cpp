#include "surface.h"
#include "canvas/tools/laser_trail.h"
#include "page/editing/selection.h"
#include "page/format/vectors.h"
#include <QtTest>

class EditingTests : public QObject {
    Q_OBJECT

private slots:
    void initTestCase()
    {
        Canvas::configureSurface();
    }

    void labelAndArrowsFollowTheMiddleShape()
    {
        Surface s;
        auto &canvas = s.canvas;
        Page page;
        page.background = QImage(1200, 1200, QImage::Format_RGB32);
        canvas.loadPage(page);
        canvas.setTool(Canvas::Rectangle);
        s.stroke({10, 60}, {90, 120});
        s.stroke({140, 60}, {260, 120});
        canvas.setTool(Canvas::Ellipse);
        s.stroke({310, 60}, {390, 120});
        canvas.setTool(Canvas::Arrow);
        s.stroke({93, 90}, {138, 90});
        s.stroke({263, 90}, {307, 90});
        const auto &items = canvas.sheet().strokes;
        QCOMPARE(items.size(), 5);
        const auto middle = items[16].links.node;
        QVERIFY(middle && items[32].links.start && items[40].links.end);
        QCOMPARE(items[32].links.end, middle);
        QCOMPARE(items[40].links.start, middle);
        QCOMPARE(items[40].samples[1].point, QPointF(310, 90));

        canvas.setTool(Canvas::Text);
        QSignalSpy request(&canvas, &Canvas::textRequested);
        s.stroke({158, 75}, {158, 75});
        QCOMPARE(request.size(), 1);
        const auto args = request.takeFirst();
        auto style = args[2].toJsonObject();
        QCOMPARE(style["containerId"].toInt(), 16);
        style["txt"] = "Thử nghiệm";
        style["size"] = 40;
        QVERIFY(canvas.putText(0, args[1].toPointF(), style).isEmpty());
        QCOMPARE(items[48].bounds.center(), items[16].bounds.center());
        QCOMPARE(items[48].links.node, middle);
        s.stroke({150, 65}, {150, 65});
        QCOMPARE(request.takeFirst()[0].toInt(), 48);
        canvas.setTool(Canvas::Select);
        s.stroke({200, 90}, {200, 90});
        QVERIFY(canvas.hasSelection() && !canvas.canGroup());
        s.tablet(QEvent::TabletPress, {200, 90}, 0.5);
        s.tablet(QEvent::TabletMove, {200, 330}, 0.5);
        canvas.cancelTransform();
        QCOMPARE(items[16].bounds.center(), QPointF(200, 90));
        s.stroke({200, 90}, {200, 330});
        QCOMPARE(items[16].bounds.center(), QPointF(200, 330));
        QCOMPARE(items[48].bounds.center(), items[16].bounds.center());
        QCOMPARE(items[32].samples[1].point.y(), 300);
        QCOMPARE(items[40].samples[0].point.y(), 300);
        QVERIFY(items[40].samples[1].point.y() > 90);
        QVERIFY(canvas.selectionRect().width() < 140);
        canvas.undo();
        QCOMPARE(items[32].samples[1].point, QPointF(140, 90));
        QCOMPARE(items[48].bounds.center(), QPointF(200, 90));
        canvas.redo();
        QCOMPARE(items[40].samples[0].point.y(), 300);
        s.stroke({200, 330}, {200, 330});
        QVERIFY(canvas.resizeSelection(0.8).isEmpty());
        QCOMPARE(items[48].bounds.center(), items[16].bounds.center());
        QCOMPARE(items[32].samples[1].point.y(), items[16].bounds.top());
        QVERIFY(canvas.deleteSelection());
        QCOMPARE(items.size(), 4);
        QCOMPARE(items[32].links.end, 0);
        QCOMPARE(items[40].links.start, 0);
        canvas.undo();
        QCOMPARE(items[40].links.start, middle);

        Page copy;
        QVERIFY(readVectors(vectorBytes(canvas.sheet()), true, copy, false));
        QCOMPARE(copy.strokes.size(), 6);
        QCOMPARE(copy.strokes[4].links.end, copy.strokes[2].links.node);
        QCOMPARE(copy.strokes[6].links.node, middle);
        QMap<int, Stroke> result;
        qreal factor;
        QVERIFY(placeSelection(canvas.sheet(), items, 48, {190, 184}, factor, result).isEmpty());
        QVERIFY(result[64].links.node != middle);
        QCOMPARE(result[80].links.end, result[64].links.node);
        QCOMPARE(result[96].links.node, result[64].links.node);
        QVERIFY(placeSelection(canvas.sheet(), {{32, items[32]}}, 48, {190, 184}, factor, result).isEmpty());
        QCOMPARE(result.first().links.start, 0);
        QCOMPARE(result.first().links.end, 0);
    }

    void cuttingInkRenumbersShapesWithoutBreakingConnections()
    {
        Surface s;
        auto &canvas = s.canvas;
        s.stroke({30, 35}, {230, 35});
        canvas.setTool(Canvas::Rectangle);
        s.stroke({50, 90}, {150, 150});
        canvas.setTool(Canvas::Arrow);
        s.stroke({150, 120}, {275, 120});
        Page packed;
        QVERIFY(readVectors(vectorBytes(canvas.sheet()), true, packed, false));
        packed.strokes[1].links.group = 5;
        const auto node = packed.strokes[2].links.node;
        QVERIFY(node && packed.strokes[3].links.start == node);
        canvas.loadPage(packed);
        canvas.setTool(Canvas::Eraser);
        canvas.setSegmentEraser(true);
        s.stroke({120, 10}, {120, 60});
        const auto &items = canvas.sheet().strokes;
        QCOMPARE(items.size(), 4);
        QCOMPARE(items[1].links.group, 5);
        QCOMPARE(items[2].links.group, 5);
        QCOMPARE(items[3].links.node, node);
        QCOMPARE(items[4].links.start, node);
        canvas.setTool(Canvas::Select);
        s.stroke({100, 120}, {100, 120});
        QVERIFY(canvas.hasSelection());
        s.stroke({100, 120}, {100, 225});
        QCOMPARE(items[3].bounds.center(), QPointF(100, 225));
        QCOMPARE(items[4].samples.first().point.y(), 195.);
        canvas.setTool(Canvas::Eraser);
        canvas.setSegmentEraser(false);
        s.stroke({80, 255}, {80, 255});
        QVERIFY(!items.contains(3));
        QCOMPARE(items[4].links.start, 0);
        canvas.undo();
        QCOMPARE(items[4].links.start, node);
        canvas.undo();
        canvas.undo();
        QCOMPARE(items.size(), 3);
        QCOMPARE(items[2].links.node, node);
        QCOMPARE(items[3].links.start, node);
    }

    void groupAndLockProtectInkAndShapes()
    {
        Surface s;
        auto &canvas = s.canvas;
        s.stroke({40, 40}, {140, 40});
        canvas.setTool(Canvas::Rectangle);
        s.stroke({40, 90}, {150, 140});
        const auto &items = canvas.sheet().strokes;
        canvas.setTool(Canvas::Select);
        s.stroke({10, 10}, {190, 160});
        QVERIFY(canvas.canGroup());
        QVERIFY(canvas.groupSelection(true).isEmpty());
        QVERIFY(!canvas.canGroup() && canvas.canUngroup());
        canvas.clearSelection();
        s.stroke({80, 40}, {80, 40});
        QVERIFY(canvas.selectionRect().contains(items[16].bounds));
        s.stroke({80, 40}, {90, 50});
        QCOMPARE(items[16].bounds.topLeft(), QPointF(50, 100));
        QVERIFY(canvas.lockSelection(true).isEmpty());
        QVERIFY(canvas.selectionLocked());
        QVERIFY(!canvas.beginRotation());
        QVERIFY(!canvas.resizeSelection(1.25).isEmpty());
        QVERIFY(!canvas.deleteSelection());
        QVERIFY(!canvas.groupSelection(false).isEmpty());
        s.stroke({90, 50}, {190, 255});
        canvas.setTool(Canvas::Eraser);
        s.stroke({80, 10}, {80, 210});
        canvas.setSegmentEraser(true);
        s.stroke({80, 10}, {80, 210});
        QCOMPARE(items.size(), 2);
        QCOMPARE(items[16].bounds.topLeft(), QPointF(50, 100));
        canvas.setTool(Canvas::Select);
        s.stroke({50, 120}, {50, 120});
        QVERIFY(canvas.selectionLocked() && canvas.canUngroup());
        QVERIFY(canvas.lockSelection(false).isEmpty());
        QVERIFY(canvas.groupSelection(false).isEmpty());
        canvas.clearSelection();
        s.stroke({90, 50}, {90, 50});
        QVERIFY(!canvas.selectionRect().contains(items[16].bounds));
        canvas.undo();
        QVERIFY(items[8].links.group);
        canvas.undo();
        QVERIFY(items[8].links.locked && items[16].links.locked);
    }

    void editRemainsValidWhenAnEarlierListenerResetsThePage()
    {
        Surface s;
        connect(&s.canvas, &Canvas::editApplied, &s.canvas, [&] { s.canvas.loadPage({}); });
        QSignalSpy edits(&s.canvas, &Canvas::editApplied);
        s.stroke({100, 100}, {200, 100});
        QCOMPARE(edits.size(), 1);
        const auto after = edits.first().at(1).value<QMap<int, Stroke>>();
        QCOMPARE(after.size(), 1);
        QVERIFY(!s.canvas.canUndo());
    }

    void selectMoveCancelDelete()
    {
        Surface s;
        s.stroke({100, 100}, {200, 100});
        s.canvas.setTool(Canvas::Highlighter);
        s.stroke({100, 130}, {200, 130});
        s.stroke({300, 100}, {340, 100});
        QSignalSpy changed(&s.canvas, &Canvas::edited);
        s.canvas.setTool(Canvas::Select);
        s.stroke({215, 150}, {85, 85});
        QVERIFY(s.canvas.hasSelection());
        QCOMPARE(changed.count(), 0);
        s.stroke({150, 115}, {170, 165});
        QCOMPARE(changed.count(), 1);
        const auto &page = s.canvas.sheet().strokes;
        const int middle = std::next(page.cbegin()).key(), outside = page.lastKey();
        QCOMPARE(page.first().samples.first().point, QPointF(120, 150));
        QCOMPARE(page[middle].samples.last().point, QPointF(220, 180));
        QCOMPARE(page.last().samples.last().point, QPointF(340, 100));
        s.canvas.undo();
        QCOMPARE(page[middle].samples.last().point, QPointF(200, 130));
        QVERIFY(!s.canvas.hasSelection());
        s.canvas.redo();
        QVERIFY(page[middle].hit({140, 180}, {140, 180}, 1));
        s.stroke({140, 180}, {140, 180});
        s.tablet(QEvent::TabletPress, {140, 180}, 0.4);
        s.tablet(QEvent::TabletMove, {250, 280}, 0.4);
        s.canvas.clearSelection();
        s.tablet(QEvent::TabletRelease, {250, 280}, 0);
        QCOMPARE(changed.count(), 3);
        QCOMPARE(page[middle].samples.last().point, QPointF(220, 180));
        s.stroke({100, 130}, {250, 200});
        s.canvas.deleteSelection();
        QCOMPARE(page.keys(), QList<int>{outside});
        s.canvas.undo();
        QCOMPARE(page.size(), 3);
        s.canvas.redo();
        QCOMPARE(page.keys(), QList<int>{outside});
    }

    void readOnlyAllowsBoxAndLassoButNotEdits()
    {
        Surface s;
        s.stroke({100, 100}, {200, 100});
        s.canvas.setParentItem(nullptr);
        struct LockableCanvas : Canvas {
            using Canvas::Canvas;
            bool writable = false;
            bool editable() const override { return writable; }
        } canvas(s.window.contentItem());
        canvas.setSize(s.window.size());
        canvas.loadPage(s.canvas.sheet());
        canvas.setTool(Canvas::Select);
        QSignalSpy edits(&canvas, &Canvas::edited);
        s.window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&s.window));
        QTest::mousePress(&s.window, Qt::LeftButton, {}, {80, 80});
        QTest::mouseRelease(&s.window, Qt::LeftButton, {}, {220, 120});
        QVERIFY(canvas.hasSelection());
        const auto box = canvas.selectionRect();
        s.stroke({150, 100}, {250, 200});
        QCOMPARE(canvas.selectionRect(), box);
        QPointingDevice eraser("Eraser", 43, QInputDevice::DeviceType::Stylus,
                               QPointingDevice::PointerType::Eraser, QInputDevice::Capability::Position, 1, 1);
        QTabletEvent press(QEvent::TabletPress, &eraser, {100, 100}, {100, 100}, 0.5, 0, 0, 0, 0, 0,
                           Qt::NoModifier, Qt::LeftButton, Qt::LeftButton);
        QCoreApplication::sendEvent(&s.window, &press);
        QVERIFY(!canvas.writing());
        QVERIFY(!canvas.deleteSelection());
        QVERIFY(!canvas.resizeSelection(1.25).isEmpty());
        QVERIFY(!canvas.beginRotation());
        QVERIFY(!canvas.rotateSelection(90).isEmpty());
        QVERIFY(canvas.hasSelection());

        canvas.clearSelection();
        canvas.setLassoMode(true);
        s.tablet(QEvent::TabletPress, {80, 80}, 0.5);
        for (auto p : QPolygonF{{220, 80}, {220, 120}, {80, 120}, {80, 80}})
            s.tablet(QEvent::TabletMove, p, 0.5);
        s.tablet(QEvent::TabletRelease, {80, 80}, 0);
        QCOMPARE(canvas.selectionRect(), box);
        canvas.writable = true;
        s.tablet(QEvent::TabletPress, {150, 100}, 0.5);
        s.tablet(QEvent::TabletMove, {250, 200}, 0.5);
        QVERIFY(canvas.selectionRect() != box);
        canvas.writable = false;
        s.tablet(QEvent::TabletRelease, {250, 200}, 0);
        QCOMPARE(canvas.selectionRect(), box);
        QCOMPARE(canvas.sheet().strokes.first().samples.first().point, QPointF(100, 100));
        QVERIFY(edits.isEmpty());
        QVERIFY(!canvas.canUndo());
    }

    void rotationPreservesInputAndCommitsOnce()
    {
        Surface s;
        Page page;
        auto &pen = page.strokes[1];
        pen.pencil = true;
        pen.appendExact({20, 12}, 1.3, 0.4);
        pen.appendExact({100, 12}, 3, 0.9);
        auto &highlight = page.strokes[2];
        highlight.color = QColor(0, 80, 240, 90);
        highlight.appendExact({20, 30}, 5);
        highlight.appendExact({100, 30}, 5);
        auto &line = page.strokes[3];
        line.object = {{"kind", "line"}, {"fill", false}};
        line.appendExact({30, 18}, 1);
        line.appendExact({50, 24}, 1);
        s.canvas.loadPage(page);
        s.canvas.setTool(Canvas::Select);
        s.stroke({4, 4}, {120, 48});
        const auto before = s.canvas.selectionRect();
        const auto &objects = s.canvas.sheet().strokes;
        QSignalSpy changes(&s.canvas, &Canvas::edited);
        QVERIFY(s.canvas.canRotate() && s.canvas.beginRotation());
        s.canvas.previewRotation(41, true);
        QCOMPARE(s.canvas.selectionAngle(), 45.);
        s.canvas.previewRotation(-112.5, false);
        QCOMPARE(s.canvas.selectionAngle(), -112.5);
        QCOMPARE(objects[1].bounds, pen.bounds);
        s.canvas.cancelTransform();
        QCOMPARE(s.canvas.selectionRect(), before);
        QVERIFY(!s.canvas.writing() && !s.canvas.canUndo());
        QVERIFY(s.canvas.beginRotation());
        s.canvas.previewRotation(88, true);
        QCOMPARE(s.canvas.selectionRect().center().y(), 45.);
        QVERIFY(s.canvas.rotateSelection(s.canvas.selectionAngle()).isEmpty());
        QCOMPARE(changes.size(), 1);
        QCOMPARE(s.canvas.selectionRect().top(), -3.);
        QCOMPARE(objects[1].samples.first().point, QPointF(70, 5));
        QCOMPARE(objects[1].samples.last().point, QPointF(70, 85));
        QCOMPARE(objects[1].samples.last().pressure, 0.9);
        QCOMPARE(objects[1].samples.first().radius, 1.3);
        QVERIFY(objects[1].pencil);
        QCOMPARE(objects[2].color, highlight.color);
        QCOMPARE(objects[3].object, line.object);
        QCOMPARE(objects[3].bounds, QRectF(58, 15, 6, 20));
        QVERIFY(s.canvas.rotateSelection(360).isEmpty());
        QCOMPARE(changes.size(), 1);
        s.canvas.undo();
        QVERIFY(!s.canvas.canUndo());
        QCOMPARE(objects[1].bounds, pen.bounds);
        s.canvas.redo();
        QCOMPARE(objects[1].samples.first().point, QPointF(70, 5));
    }

    void rotationRejectsInvalidAnglesAndMixedGroups()
    {
        Surface s;
        s.canvas.setSize({400, 100});
        Page page;
        page.strokes[1].appendExact({15, 30}, 3);
        page.strokes[1].appendExact({380, 30}, 3);
        s.canvas.setTool(Canvas::Select);
        s.canvas.loadPage(page);
        s.stroke({5, 5}, {390, 90});
        QVERIFY(s.canvas.beginRotation());
        s.canvas.previewRotation(90, false);
        QVERIFY(!s.canvas.angleFits());
        QVERIFY(!s.canvas.rotateSelection(90).isEmpty());
        QVERIFY(!s.canvas.writing() && s.canvas.hasSelection() && !s.canvas.canUndo());
        QVERIFY(!s.canvas.rotateSelection(qQNaN()).isEmpty());
        for (const auto key : {"txt", "data"}) {
            page.strokes[2].object = {{key, "x"}};
            page.strokes[2].bounds = {15, 50, 20, 15};
            s.canvas.loadPage(page);
            s.stroke({5, 5}, {390, 90});
            QVERIFY(s.canvas.hasSelection() && !s.canvas.canRotate());
            QVERIFY(!s.canvas.beginRotation());
            QVERIFY(!s.canvas.rotateSelection(10).isEmpty());
            QCOMPARE(s.canvas.sheet().strokes.first().bounds, page.strokes.first().bounds);
            QVERIFY(!s.canvas.canUndo());
        }
    }

    void lassoSelectsAcrossToolsWithoutTakingTheWholeBox()
    {
        Surface s;
        s.canvas.setTransformOrigin(QQuickItem::TopLeft);
        s.canvas.setScale(2);
        s.stroke({70, 70}, {220, 70});
        s.canvas.setTool(Canvas::Highlighter);
        s.stroke({70, 180}, {70, 225});
        s.stroke({180, 180}, {230, 180});
        const int outside = s.canvas.sheet().strokes.lastKey();
        s.canvas.setTool(Canvas::Select);
        QVERIFY(s.canvas.setProperty("lassoMode", true));
        QSignalSpy changed(&s.canvas, &Canvas::edited);
        s.tablet(QEvent::TabletPress, {40, 40}, 0.5);
        for (auto p : QPolygonF{{260, 40}, {260, 110}, {110, 110}, {110, 260}, {40, 260}, {40, 40}})
            s.tablet(QEvent::TabletMove, p, 0.5);
        QCOMPARE(s.canvas.lassoPoints().size(), 7);
        s.tablet(QEvent::TabletRelease, {40, 40}, 0);
        QVERIFY(s.canvas.lassoPoints().isEmpty());
        QVERIFY(s.canvas.hasSelection());
        QCOMPARE(changed.count(), 0);
        s.canvas.deleteSelection();
        QCOMPARE(s.canvas.sheet().strokes.keys(), QList<int>{outside});
        s.canvas.undo();
        QCOMPARE(s.canvas.sheet().strokes.size(), 3);
        s.tablet(QEvent::TabletPress, {40, 40}, 0.5);
        s.tablet(QEvent::TabletMove, {240, 240}, 0.5);
        s.canvas.clearSelection();
        QVERIFY(s.canvas.lassoPoints().isEmpty());
        QVERIFY(!s.canvas.hasSelection());
    }

    void oneStrokePerUndoAndTapReplacesRedo()
    {
        Surface s;
        s.stroke({100, 150}, {220, 180});
        QVERIFY(s.canvas.canUndo());
        s.canvas.undo();
        QVERIFY(!s.canvas.canUndo());
        QVERIFY(s.canvas.canRedo());
        s.canvas.redo();
        QVERIFY(s.canvas.canUndo());
        QVERIFY(!s.canvas.canRedo());
        s.canvas.undo();
        s.tablet(QEvent::TabletPress, {200, 200}, 0.5);
        s.tablet(QEvent::TabletRelease, {200, 200}, 0);
        QVERIFY(s.canvas.canUndo());
        QVERIFY(!s.canvas.canRedo());
    }

    void crossingBetweenSamplesErasesTheWholeStroke()
    {
        Surface s;
        s.stroke({100, 200}, {300, 200});
        s.canvas.setTool(2);
        s.stroke({200, 100}, {200, 300});
        s.canvas.undo();
        QVERIFY(s.canvas.canUndo());
        QVERIFY(s.canvas.canRedo());
        s.canvas.redo();

        // A second pass at the far end must miss and leave history unchanged.
        s.stroke({290, 190}, {290, 210});
        s.canvas.undo();
        QVERIFY(s.canvas.canUndo());
        s.canvas.undo();
        QVERIFY(!s.canvas.canUndo());
    }

    void splittingEarlyInkLeavesLaterStrokesOutOfTheEdit()
    {
        Surface s;
        s.stroke({20, 60}, {230, 60});
        for (int i = 0; i < 150; ++i)
            s.stroke({20, 180}, {230, 180});
        s.canvas.setTool(Canvas::Eraser);
        QVERIFY(s.canvas.setProperty("segmentEraser", true));
        for (int pass = 0; pass < 3; ++pass) {
            if (pass) {
                Page loaded;
                for (const auto &stroke : s.canvas.sheet().strokes)
                    loaded.strokes.insert(loaded.strokes.size() + 1, stroke);
                s.canvas.loadPage(std::move(loaded), pass == 2);
            }
            QCOMPARE(s.canvas.sheet().packedCount, pass == 2 ? 151 : 0);
            QSignalSpy edits(&s.canvas, &Canvas::editApplied);
            s.stroke({95, 40}, {95, 90});
            QCOMPARE(s.canvas.sheet().strokes.size(), 152);
            QCOMPARE(edits.size(), 1);
            const auto after = edits.first().at(1).value<QMap<int, Stroke>>();
            QCOMPARE(after.size(), 2);
            s.canvas.undo();
            QCOMPARE(s.canvas.sheet().strokes.size(), 151);
        }
    }

    void segmentEraserKeepsOrderAndCommitsOnce()
    {
        Surface s;
        Page page;
        page.background = QImage(1000, 700, QImage::Format_RGB32);
        page.background.fill(Qt::white);
        for (int id : {1, 2}) {
            auto &ink = page.strokes[id];
            ink.color = id == 1 ? QColor(Qt::blue) : QColor(255, 200, 0, 64);
            ink.appendExact({20, id * 65.}, 2);
            ink.appendExact({300, id * 65.}, 4);
        }
        auto &line = page.strokes[3];
        line.object = {{"kind", "line"}};
        line.color = Qt::red;
        line.appendExact({40, 65}, 1);
        line.appendExact({280, 65}, 1);
        page.strokes[5].appendExact({250, 180}, 1);
        s.canvas.loadPage(page);
        QSignalSpy changes(&s.canvas, &Canvas::edited);
        s.canvas.setTool(Canvas::Eraser);
        QVERIFY(s.canvas.setProperty("segmentEraser", true));
        const auto &ink = s.canvas.sheet().strokes;
        s.tablet(QEvent::TabletPress, {95, 40}, 0.5);
        s.tablet(QEvent::TabletMove, {95, 160}, 0.5);
        QCOMPARE(ink.size(), 6);
        QEvent lost(QEvent::WindowDeactivate);
        QCoreApplication::sendEvent(&s.window, &lost);
        QCOMPARE(ink.keys(), page.strokes.keys());
        QVERIFY(!s.canvas.canUndo());
        QCOMPARE(changes.count(), 0);

        s.tablet(QEvent::TabletPress, {95, 40}, 0.5);
        for (auto p : QPolygonF{{95, 160}, {180, 160}, {180, 40}})
            s.tablet(QEvent::TabletMove, p, 0.5);
        s.tablet(QEvent::TabletRelease, {180, 40}, 0);
        QCOMPARE(changes.count(), 1);
        QCOMPARE(ink.size(), 8);
        for (int id = 1; id <= 6; ++id) {
            const auto &part = ink[id];
            QCOMPARE(part.color, page.strokes[id <= 3 ? 1 : 2].color);
            QVERIFY(!part.hit({95, 40}, {95, 160}, 0));
            QVERIFY(!part.hit({180, 40}, {180, 160}, 0));
        }
        QCOMPARE(ink[7].object, line.object);
        QCOMPARE(ink[8].bounds, page.strokes[5].bounds);
        const auto split = ink;
        s.canvas.undo();
        QVERIFY(!s.canvas.canUndo());
        QCOMPARE(ink.keys(), page.strokes.keys());
        QCOMPARE(ink[1].bounds, page.strokes[1].bounds);
        s.canvas.redo();
        QCOMPARE(changes.count(), 3);
        QCOMPARE(split.keys(), ink.keys());
        for (int id : ink.keys())
            QCOMPARE(split[id].bounds, ink[id].bounds);
    }

    void rulerGripsAndEdgeSnap()
    {
        Surface s;
        s.canvas.setGuide(Canvas::Ruler, {200, 180});
        const auto &ink = s.canvas.sheet().strokes;
        s.stroke({30, 230}, {300, 178});
        QCOMPARE(ink.last().samples.last().point, QPointF(300, 178));
        s.stroke({30, 184}, {300, 80});
        QCOMPARE(ink.last().bounds, QRectF(30, 180, 270, 0));
        s.stroke({200, 210}, {180, 170}); // Move the grip.
        s.stroke({320, 170}, {150, 280}); // Rotate by 90°.
        QCOMPARE(ink.size(), 2);
        s.canvas.setTool(Canvas::Highlighter);
        s.stroke({184, 40}, {90, 310});
        QCOMPARE(ink.last().bounds, QRectF(180, 40, 0, 270));
        s.canvas.undo();
        QCOMPARE(ink.size(), 2);
        s.canvas.setTool(Canvas::Eraser);
        QCOMPARE(s.canvas.guide(), Canvas::NoGuide);
    }

    void protractorFollowsArcAtZoom()
    {
        Surface s;
        s.canvas.setTransformOrigin(QQuickItem::TopLeft);
        const QPointF center(160, 180);
        s.canvas.setGuide(Canvas::Protractor, center);
        s.canvas.setScale(1.25);
        const auto &ink = s.canvas.sheet().strokes;
        s.stroke({200, 101}, {300, 225});
        QCOMPARE(ink.size(), 1);
        QVERIFY(ink.last().samples.size() > 8);
        for (auto sample : ink.last().samples) {
            QCOMPARE(QLineF(center, sample.point).length(), 104.);
            QVERIFY(sample.point.y() <= center.y());
        }
        s.stroke({200, 355}, {200, 100}); // Opposite half stays free.
        QCOMPARE(ink.last().samples.last().point, QPointF(160, 80));
        s.canvas.turnGuide(90);
        s.stroke({333, 225}, {200, 100});
        QCOMPARE(ink.last().samples.first().point, QPointF(264, 180));
        QCOMPARE(ink.last().samples.last().point, QPointF(160, 76));
    }

    void clearingLaserReleasesItsBeam()
    {
        LaserTrail trail(nullptr);
        trail.begin({10, 10});
        QPointer<QQuickItem> beam = trail.childItems().first();
        QCOMPARE(beam->parent(), &trail);
        trail.clear();
        QVERIFY(beam.isNull());
        trail.finish({20, 20});
        QVERIFY(trail.childItems().isEmpty());
        trail.begin({30, 30});
        QCOMPARE(trail.childItems().size(), 1);
    }

    void continuousLaserRetiresOldestBeams()
    {
        LaserTrail trail(nullptr);
        trail.begin({});
        QPointer<QQuickItem> first = trail.childItems().constFirst();
        trail.finish({1, 0});
        for (int i = 0; i < 64; ++i) {
            trail.begin({});
            trail.finish({1, 0});
        }
        QVERIFY(!first);
        QCOMPARE(trail.childItems().size(), 32);

        trail.begin({});
        QPointer<QQuickItem> start = trail.childItems().constLast();
        for (int i = 1; i <= 9000; ++i)
            trail.add({qreal(i), 0});
        QVERIFY(!start);
        QCOMPARE(trail.childItems().size(), 32);
        QPointer<QQuickItem> tip = trail.childItems().constLast();
        trail.finish({9001, 0});
        QCOMPARE(trail.childItems().constLast(), tip.data());
        trail.clear();
        QVERIFY(!tip);
    }

    void laserFadesWithoutEdits()
    {
        Surface s;
        s.window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&s.window));
        QSignalSpy changed(&s.canvas, &Canvas::edited);
        s.canvas.setTool(Canvas::Laser);
        s.stroke({40, 40}, {160, 40});
        s.stroke({40, 80}, {160, 80});
        auto *trail = s.canvas.findChild<QQuickItem *>("laserTrail");
        QVERIFY(trail);
        QCOMPARE(trail->childItems().size(), 2);
        if (s.window.rendererInterface()->graphicsApi() != QSGRendererInterface::Software) {
            const auto image = s.window.grabWindow();
            const auto pixel = image.pixelColor((QPointF(100, 40) * image.devicePixelRatio()).toPoint());
            QVERIFY(pixel.red() > 200 && pixel.green() < 100);
        }
        QTRY_VERIFY_WITH_TIMEOUT(trail->childItems().isEmpty(), 3000);
        s.stroke({40, 40}, {120, 70});
        s.canvas.setTool(Canvas::Pen);
        QVERIFY(!s.canvas.findChild<QQuickItem *>("laserTrail"));
        QVERIFY(s.canvas.sheet().strokes.isEmpty());
        QVERIFY(!s.canvas.canUndo());
        QCOMPARE(changed.size(), 0);
    }

    void shapesUseTheInkHistory()
    {
        Surface s;
        s.canvas.setTool(Canvas::Rectangle);
        s.canvas.setInkColor(Qt::red);
        s.stroke({160, 140}, {30, 20});
        const auto &strokes = s.canvas.sheet().strokes;
        QCOMPARE(strokes.last().bounds, QRectF(30, 20, 130, 120));
        QCOMPARE(strokes.last().samples.size(), 5);
        QVERIFY(!strokes.last().hit({80, 90}, {80, 90}, 1));
        s.canvas.setTool(Canvas::Eraser);
        s.stroke({80, 10}, {80, 40});
        QVERIFY(strokes.isEmpty());
        s.canvas.undo();
        QCOMPARE(strokes.last().color, QColor(Qt::red));
        for (auto tool : {Canvas::Line, Canvas::Arrow, Canvas::Ellipse}) {
            s.canvas.setTool(tool);
            s.stroke({200, 200}, {200, 200});
            QVERIFY(strokes.last().samples.size() >= 2);
            s.canvas.undo();
            QCOMPARE(strokes.size(), 1);
        }
    }

    void tappedShapesStayInsideThePage()
    {
        Surface s;
        for (auto tool : {Canvas::Rectangle, Canvas::Ellipse, Canvas::Line, Canvas::Arrow}) {
            s.canvas.setTool(tool);
            s.canvas.setWidthMm(4);
            for (auto corner : {QPointF(1, 1), QPointF(399, 399)}) {
                s.stroke(corner, corner);
                const auto &shape = s.canvas.sheet().strokes.last();
                const auto r = shape.maxRadius;
                QVERIFY(s.canvas.boundingRect().contains(shape.bounds.adjusted(-r, -r, r, r)));
                QCOMPARE(shape.bounds.width(), 110.);
            }
        }
        s.canvas.setTool(Canvas::Select);
        s.stroke({1, 1}, {399, 399});
        s.canvas.deleteSelection();
        QVERIFY(s.canvas.sheet().strokes.isEmpty());
    }
};

QTEST_MAIN(EditingTests)
#include "editing_tests.moc"
