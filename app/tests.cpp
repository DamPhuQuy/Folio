#include "sheet/writingsheet.h"
#include "playback/replay.h"
#include "page/paper.h"
#include "page/codec.h"

#include <QQmlApplicationEngine>
#include <QQmlProperty>
#include <QQuickWindow>
#include <QTabletEvent>
#include <QtTest>
#include <numbers>

struct Surface {
    QQuickWindow window;
    Canvas canvas{window.contentItem()};
    QPointingDevice pen;

    explicit Surface(QPointingDevice::PointerType tip = QPointingDevice::PointerType::Pen)
        : pen(QStringLiteral("Stylus"), 42, QInputDevice::DeviceType::Stylus, tip,
              QInputDevice::Capability::Position | QInputDevice::Capability::Pressure, 1, 1)
    {
        window.resize(400, 400);
        // Keep the image size stable when a tiling compositor configures the window.
        window.setMinimumSize(window.size());
        window.setMaximumSize(window.size());
        canvas.setSize(window.size());
    }

    void tablet(QEvent::Type type, QPointF pos, qreal pressure, quint64 timestamp = 0)
    {
        QTabletEvent event(type, &pen, pos, window.mapToGlobal(pos), pressure, 0, 0, 0, 0, 0,
                           Qt::NoModifier, type == QEvent::TabletMove ? Qt::NoButton : Qt::LeftButton,
                           pressure > 0 ? Qt::LeftButton : Qt::NoButton);
        event.setTimestamp(timestamp);
        QCoreApplication::sendEvent(&window, &event);
    }

    void stroke(QPointF start, QPointF end)
    {
        tablet(QEvent::TabletPress, start, 0.3);
        tablet(QEvent::TabletMove, end, 0.8);
        tablet(QEvent::TabletRelease, end, 0);
    }
};

class CanvasTests : public QObject {
    Q_OBJECT

private slots:
    void initTestCase()
    {
        Canvas::configureSurface();
    }

    void pressureLimits()
    {
        QCOMPARE(penRadius(0.6, true, 0), 0.4);
        QCOMPARE(penRadius(0.6, true, 0.5), 0.8);
        QCOMPARE(penRadius(0.6, true, 1.3), 1.2);
        QCOMPARE(penRadius(0.6, false, 0), 1.2);
    }

    void penCursorClearsOnContactAndReturnsOnLift()
    {
        Surface s;
        s.window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&s.window));
        for (auto tool : {Canvas::Calligraphy, Canvas::Pen}) {
            s.canvas.setTool(tool);
            s.tablet(QEvent::TabletMove, {80, 60}, 0);
            const auto tip = s.canvas.cursor();
            QCOMPARE(tip.shape(), Qt::BitmapCursor);
            const auto image = tip.pixmap().toImage();
            QCOMPARE(tip.hotSpot(), QRect(QPoint(), image.deviceIndependentSize().toSize()).center());
            QCOMPARE(image.pixelColor(image.rect().center()).alpha(), 0);
            s.tablet(QEvent::TabletPress, {80, 60}, 0.3);
            QCOMPARE(s.canvas.cursor().shape(), Qt::BlankCursor);
            QCOMPARE(s.window.cursor().shape(), Qt::BlankCursor);
            s.tablet(QEvent::TabletMove, {110, 60}, 0.7);
            s.tablet(QEvent::TabletRelease, {110, 60}, 0);
            QCOMPARE(s.window.cursor().shape(), Qt::BitmapCursor);
            QCOMPARE(s.canvas.cursor().pixmap().cacheKey(), tip.pixmap().cacheKey());
        }
    }

    void directTabletContactAfterLeavingToolbar()
    {
        Surface s;
        s.canvas.setY(50);
        s.window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&s.window));
        s.tablet(QEvent::TabletMove, {60, 20}, 0);
        QCOMPARE(s.window.cursor().shape(), Qt::ArrowCursor);
        s.tablet(QEvent::TabletPress, {60, 80}, 0.5);
        QCOMPARE(s.window.cursor().shape(), Qt::BlankCursor);
        s.tablet(QEvent::TabletRelease, {60, 80}, 0);
        QCOMPARE(s.window.cursor().shape(), Qt::BitmapCursor);
        s.tablet(QEvent::TabletMove, {65, 20}, 0);
        QCOMPARE(s.window.cursor().shape(), Qt::ArrowCursor);
    }

    void cursorTracksToolAndZoom()
    {
        Surface s;
        const auto penSize = s.canvas.cursor().hotSpot().x();
        s.canvas.setTool(Canvas::Highlighter);
        const auto highlightSize = s.canvas.cursor().hotSpot().x();
        QVERIFY(highlightSize > penSize);
        s.tablet(QEvent::TabletPress, {80, 60}, 0.3);
        QCOMPARE(s.canvas.cursor().shape(), Qt::BitmapCursor);
        s.tablet(QEvent::TabletRelease, {80, 60}, 0);
        s.canvas.setWidthMm(8);
        QVERIFY(s.canvas.cursor().hotSpot().x() > highlightSize);
        s.canvas.setTool(Canvas::Eraser);
        QCOMPARE(s.canvas.cursor().hotSpot().x(), highlightSize);
        s.canvas.setScale(2);
        QVERIFY(s.canvas.cursor().hotSpot().x() > highlightSize);
        s.canvas.setTool(Canvas::Text);
        QCOMPARE(s.canvas.cursor().shape(), Qt::IBeamCursor);
        s.canvas.setTool(Canvas::Line);
        QCOMPARE(s.canvas.cursor().shape(), Qt::CrossCursor);
    }

    void invertedStylusShowsEraserDuringContact()
    {
        Surface s(QPointingDevice::PointerType::Eraser);
        const auto pen = s.canvas.cursor();
        s.tablet(QEvent::TabletPress, {60, 80}, 0.5);
        QCOMPARE(s.canvas.cursor().shape(), Qt::BitmapCursor);
        QVERIFY(s.canvas.cursor().hotSpot().x() > pen.hotSpot().x());
        s.tablet(QEvent::TabletRelease, {60, 80}, 0);
        QCOMPARE(s.canvas.cursor(), pen);
        QVERIFY(s.canvas.sheet().strokes.isEmpty());
    }

    void calligraphyVariesWithDirectionAndPressure()
    {
        Surface s;
        const auto radius = [&](QPointF step, qreal pressure) {
            QPointF point(100, 100);
            s.tablet(QEvent::TabletPress, point, pressure, 100);
            for (int i = 1; i <= 16; ++i) {
                point += step;
                s.tablet(QEvent::TabletMove, point, pressure, 100 + 5 * i);
            }
            s.tablet(QEvent::TabletMove, point, pressure, 185);
            s.tablet(QEvent::TabletRelease, point, 0, 190);
            return s.canvas.sheet().strokes.last().samples.last().radius;
        };
        const auto up = radius({0, -2}, 0.5), across = radius({2, 0}, 0.5), down = radius({0, 2}, 0.5);
        QCOMPARE(up, 0.368);
        QCOMPARE(down, 1.2 * 8 / 9);
        QVERIFY(up < across && across < down);
        QVERIFY(down >= 2.8 * up);
        QVERIFY(radius({-2, 2}, 0.5) > 2.3 * radius({2, -2}, 0.5));
        QVERIFY(radius({0, 2}, 0.1) > 2 * radius({0, -2}, 0.1));
        QVERIFY(radius({-2, 2}, 0.5) > radius({2, 2}, 0.5));
        QVERIFY(radius({0, -2}, 0.1) >= 0.35);
        QVERIFY(radius({0, -2}, 0.9) > up);
        QVERIFY(radius({0, 2}, 0.1) < down);
        QCOMPARE(radius({0, 2}, 1), 1.2);
        s.canvas.setTool(Canvas::Pen);
        QCOMPARE(radius({0, -2}, 0.1), 1.2);
        QCOMPARE(radius({0, 2}, 0.9), 1.2);
    }

    void calligraphyPressureOnlyKeepsTheTrail()
    {
        Surface s;
        s.tablet(QEvent::TabletPress, {100, 100}, 0.5, 100);
        s.tablet(QEvent::TabletMove, {100, 108}, 0.5, 105);
        const auto &samples = s.canvas.sheet().strokes.last().samples;
        const auto tip = samples.last();
        QCOMPARE(tip.point, QPointF(100, 104));
        s.tablet(QEvent::TabletMove, {100, 108}, 0.9, 106);
        QCOMPARE(samples.last().point, tip.point);
        QVERIFY(samples.last().radius > tip.radius);
        const auto wider = samples.last().radius;
        s.tablet(QEvent::TabletMove, {100, 108}, 0.9, 107);
        QCOMPARE(samples.last().radius, wider);
        QTRY_COMPARE(samples.last().point, QPointF(100, 108));
        s.tablet(QEvent::TabletRelease, {100, 110}, 0);
        QCOMPARE(samples.last().point, QPointF(100, 108));

        s.tablet(QEvent::TabletPress, {80, 60}, 0.1);
        s.tablet(QEvent::TabletMove, {80, 60}, 0.8);
        s.tablet(QEvent::TabletRelease, {80, 60}, 0);
        const auto &dot = s.canvas.sheet().strokes.last().samples;
        QCOMPARE(dot.size(), 1);
        QVERIFY(dot.last().radius > penRadius(0.6, true, 0.1));
    }

    void calligraphyJitterDoesNotReverseTheNib()
    {
        Surface s;
        s.tablet(QEvent::TabletPress, {100, 100}, 0.5, 100);
        s.tablet(QEvent::TabletMove, {100, 108}, 0.5, 105);
        const auto &samples = s.canvas.sheet().strokes.last().samples;
        const auto tip = samples.last();
        s.tablet(QEvent::TabletMove, {100, 107.99}, 0.5, 106);
        QCOMPARE(samples.last().point, tip.point);
        QCOMPARE(samples.last().radius, tip.radius);
        for (int i = 1; i <= 5; ++i)
            s.tablet(QEvent::TabletMove, {100, 108 - 0.05 * i}, 0.5, 106 + i);
        QVERIFY(samples.last().radius < tip.radius);
        s.tablet(QEvent::TabletRelease, {100, 107}, 0);
    }

    void calligraphyTurnsAndLifts()
    {
        Surface s;
        s.tablet(QEvent::TabletPress, {100, 100}, 0.6);
        for (int i = 1; i <= 8; ++i)
            s.tablet(QEvent::TabletMove, {100, 100. - i * 2}, 0.6);
        const auto &samples = s.canvas.sheet().strokes.last().samples;
        QCOMPARE(samples.first().radius, samples.last().radius);
        for (int i = 1; i <= 8; ++i)
            s.tablet(QEvent::TabletMove, {100, 84. + i * 2}, 0.6);
        QVERIFY(samples.last().radius > 2 * samples.first().radius);
        const auto down = samples.last().radius;
        s.tablet(QEvent::TabletRelease, {100, 104}, 0.1);
        QCOMPARE(samples.last().point, QPointF(100, 104));
        QVERIFY(samples.last().radius < down);

        s.tablet(QEvent::TabletPress, {120, 130}, 0.5);
        s.tablet(QEvent::TabletRelease, {130, 115}, 0);
        QCOMPARE(s.canvas.sheet().strokes.last().samples.size(), 1);
        QCOMPARE(s.canvas.sheet().strokes.last().samples.first().radius, penRadius(0.6, true, 0.5));
    }

    void calligraphyRespectsWidthChangedAfterContact()
    {
        Surface s;
        s.canvas.setWidthMm(2);
        s.tablet(QEvent::TabletPress, {80, 60}, 1);
        s.canvas.setWidthMm(0.2);
        s.tablet(QEvent::TabletMove, {80, 70}, 1);
        s.tablet(QEvent::TabletRelease, {80, 70}, 0);
        for (const auto &sample : s.canvas.sheet().strokes.last().samples)
            QCOMPARE(sample.radius, 0.4);
    }

    void calligraphyChangesWidthOnTheFirstReturnSample()
    {
        Surface s;
        s.tablet(QEvent::TabletPress, {100, 100}, 0.5, 100);
        for (int i = 1; i <= 8; ++i)
            s.tablet(QEvent::TabletMove, {100, 100. + 2 * i}, 0.5, 100 + 5 * i);
        const auto &samples = s.canvas.sheet().strokes.last().samples;
        const auto down = samples.last().radius;
        QVERIFY(samples.last().point.y() < 115);
        s.tablet(QEvent::TabletMove, {100, 115}, 0.5, 145);
        QCOMPARE(samples.at(samples.size() - 2).point, QPointF(100, 116));
        QVERIFY(samples.last().radius < down);
        s.tablet(QEvent::TabletRelease, {100, 113}, 0);
        QCOMPARE(samples.last().point, QPointF(100, 115));
    }

    void calligraphyLoopHasNoSpikes()
    {
        Stroke s;
        QPointF previous(8, 0);
        s.follow(previous, previous, 0.6, 5, true);
        for (int i = 1; i <= 40; ++i) {
            const auto angle = i * std::numbers::pi / 10;
            const QPointF point(8 * std::cos(angle), 8 * std::sin(angle));
            s.follow(previous, point, 0.6, 5, true);
            previous = point;
        }
        // Ignore the first lap while the pen accelerates.
        const auto &samples = s.samples;
        const auto distance = [](const Sample &s) { return QLineF({}, s.point).length(); };
        const auto radius = distance(samples.at(20));
        for (const auto &sample : samples.sliced(21)) {
            QVERIFY(std::abs(distance(sample) - radius) < 0.2);
            QVERIFY(sample.radius > 0 && sample.radius <= 1.2);
        }
    }

    void curveKeepsThePreviousTipWhenTurning()
    {
        Stroke s;
        const QPointF tip(120, 100);
        s.append({100, 100}, 0.8);
        QVERIFY(s.hit({100, 100}, {100, 100}, 0));
        s.append(tip, 0.8);
        QVERIFY(s.hit(tip, tip, 0));
        s.append({121, 120}, 0.8);
        QVERIFY(s.hit(tip, tip, 0));
        QVERIFY(!s.hit({117.625, 102.5}, {117.625, 102.5}, 0));
    }

    void sparseArcStaysCurvedBetweenContacts()
    {
        Stroke s;
        s.append({-12, 4}, 0.1);
        s.append({0, 0}, 0.1);
        s.append({12, 4}, 0.1);
        // Quarter points on the quadratic from (-6, 2) to (6, 2) through control (0, 0).
        for (QPointF p : {QPointF(-3, 1.25), QPointF(0, 1), QPointF(3, 1.25)})
            QVERIFY(s.hit(p, p, 0));
    }

    void trailDependsOnTimeAndPreservesHooks()
    {
        for (int interval : {5, 10}) {
            Stroke s;
            QPointF previous;
            s.follow(previous, previous, 0.4, interval);
            QCOMPARE(s.samples.constLast().point, previous);
            for (int t = interval; t <= 100; t += interval) {
                const QPointF target(t * 0.2, 0);
                s.follow(previous, target, 0.4, interval);
                previous = target;
            }
            // At 0.2 px/ms a 9 ms trail is 1.8 px at either input rate.
            QVERIFY(std::abs(s.samples.constLast().point.x() - 18.2) < 0.01);
            s.follow(previous, {50, 0}, 0.4, interval);
            QCOMPARE(s.samples.constLast().point, QPointF(46, 0));
            s.follow({50, 0}, {51, 10}, 0.4, interval);
            QVERIFY(s.hit({50, 0}, {50, 0}, 0));
            s.follow({51, 10}, {51, 0}, 0.4, interval);
            QVERIFY(s.hit({51, 10}, {51, 10}, 0));
            s.follow({51, 0}, {51, 0}, 0.4, interval);
            QCOMPARE(s.samples.constLast().point, QPointF(51, 0));
        }
    }

    void smallWobblesSettleWithoutHoldingTheTipBack()
    {
        Stroke s;
        const auto radius = penRadius(0.2, true, 0);
        for (int x = 0; x <= 4; ++x) {
            const QPointF tip(x, x % 2 ? 0.5 : -0.5);
            s.append(tip, radius);
            QVERIFY(s.hit(tip, tip, 0));
        }
        QVERIFY(s.hit({1, 0.25}, {1, 0.25}, 0));
        QVERIFY(!s.hit({1, 0.5}, {1, 0.5}, 0));
        s.append({3, 0.5}, radius);
        QVERIFY(s.hit({4, -0.5}, {4, -0.5}, 0));
    }

    void penSettings()
    {
        Surface s;
        QCOMPARE(s.canvas.tool(), 0);
        s.canvas.setWidthMm(0);
        QCOMPARE(s.canvas.widthMm(), 0.2);
        s.canvas.setWidthMm(3);
        QCOMPARE(s.canvas.widthMm(), 2.0);
        s.canvas.setTool(1);
        QCOMPARE(s.canvas.widthMm(), 0.6);
        s.canvas.setTool(0);
        QCOMPARE(s.canvas.widthMm(), 2.0);
    }

    void toolsRememberColorAndWidth()
    {
        Surface s;
        s.canvas.setInkColor(Qt::red);
        s.canvas.setTool(Canvas::Highlighter);
        QCOMPARE(s.canvas.widthMm(), 4.);
        s.canvas.setWidthMm(20);
        s.canvas.setInkColor(Qt::green);
        s.stroke({20, 50}, {220, 50});
        const auto highlight = s.canvas.sheet().strokes.last();
        QCOMPARE(highlight.samples.first().radius, 24.);
        QCOMPARE(highlight.samples.last().radius, 24.);
        QCOMPARE(highlight.color.green(), 255);
        QVERIFY(std::abs(highlight.color.alphaF() - 0.24) < 0.001);
        s.canvas.setTool(Canvas::Pen);
        s.canvas.setInkColor(Qt::blue);
        s.canvas.setTool(Canvas::Calligraphy);
        QCOMPARE(s.canvas.inkColor(), QColor(Qt::red));
        QCOMPARE(s.canvas.widthMm(), 0.6);
        s.canvas.setTool(Canvas::Highlighter);
        QCOMPARE(s.canvas.inkColor(), QColor(Qt::green));
        QCOMPARE(s.canvas.widthMm(), 12.);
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

    void cachedCalligraphyKeepsThinStrokes()
    {
        QQmlApplicationEngine engine;
        engine.loadFromModule("Folio", "Main");
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window && QTest::qWaitForWindowActive(window));
        auto *ink = window->findChild<Canvas *>("ink");
        auto *view = window->findChild<QQuickItem *>("pageView");
        QVERIFY(ink && view);
        QVERIFY(view->setProperty("zoom", 0.8));
        QVERIFY(view->setProperty("contentY", 1));
        const auto origin = ink->mapToScene({});
        const auto density = ink->pixelDensity();
        const QPointF pixels(origin.x() * density.width(), origin.y() * density.height());
        QCOMPARE(pixels, QPointF(pixels.toPoint()));
        if (window->rendererInterface()->graphicsApi() == QSGRendererInterface::Software)
            QSKIP("GPU ink comparison needs a graphics backend");
        const auto point = [ink](int x, int y) { return ink->mapToScene({qreal(x), qreal(y)}).toPoint(); };
        for (int x = 50; x < 350; x += 20) {
            QTest::mousePress(window, Qt::LeftButton, {}, point(x, 150));
            QTest::mouseRelease(window, Qt::LeftButton, {}, point(x, 50));
        }
        const auto dot = [&] { QTest::mouseClick(window, Qt::LeftButton, {}, point(400, 100)); };
        for (int i = 15; i < 127; ++i)
            dot();
        QCOMPARE(ink->sheet().strokes.size(), 127);
        const auto before = window->grabWindow();
        dot();
        QCOMPARE(ink->sheet().strokes.size(), 128);
        bool cached = false;
        for (auto *item : ink->childItems())
            cached |= QQmlProperty::read(item, "layer.enabled").toBool();
        QVERIFY(cached);
        const auto after = window->grabWindow();
        const auto row = point(40, 100) * before.devicePixelRatio();
        const int end = qRound(point(360, 100).x() * before.devicePixelRatio());
        int inkAmount = 0, difference = 0;
        for (int x = row.x(); x < end; ++x) {
            const auto red = qRed(before.pixel(x, row.y()));
            inkAmount += 255 - red;
            difference += std::abs(red - qRed(after.pixel(x, row.y())));
        }
        QVERIFY(inkAmount > 0);
        QVERIFY(difference < inkAmount * 0.05);
    }

    void denseInkRemainsVisibleAndEditable()
    {
        Surface s;
        s.window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&s.window));
        if (s.window.rendererInterface()->graphicsApi() == QSGRendererInterface::Software)
            QSKIP("GPU ink comparison needs a graphics backend");

        s.canvas.setTool(Canvas::Pen);
        s.canvas.setInkColor(Qt::blue);
        s.canvas.setWidthMm(2);
        s.stroke({30, 100}, {200, 100});
        const auto pixel = [&](int x, int y) {
            const auto image = s.window.grabWindow();
            return image.pixelColor((QPointF(x, y) * image.devicePixelRatio()).toPoint());
        };
        QCOMPARE(pixel(60, 100), QColor(Qt::blue));
        s.canvas.setTool(Canvas::Highlighter);
        s.stroke({30, 20}, {140, 20});
        const auto tint = pixel(60, 20);
        s.canvas.setTool(Canvas::Pen);
        for (int i = 0; i < 1000; ++i) {
            const qreal y = 250 + i % 110;
            s.stroke({20, y}, {320, y});
        }
        QCOMPARE(pixel(60, 100), QColor(Qt::blue));
        QCOMPARE(pixel(60, 20), tint);

        Page page = s.canvas.sheet();
        Stroke picture;
        picture.object = {{"data", "image"}};
        picture.bounds = {30, 80, 100, 40};
        picture.picture = QImage(4, 4, QImage::Format_RGB32);
        picture.picture.fill(Qt::green);
        page.strokes.insert(page.strokes.lastKey() + 1, picture);
        Stroke text;
        text.object = {{"txt", "x"}};
        text.bounds = {90, 110, 20, 20};
        text.picture = QImage(4, 4, QImage::Format_RGB32);
        text.picture.fill(Qt::yellow);
        page.strokes.insert(page.strokes.lastKey() + 1, text);
        s.canvas.loadPage(std::move(page));
        QCOMPARE(pixel(60, 90), QColor(Qt::green));
        QCOMPARE(pixel(60, 100), QColor(Qt::blue));
        for (int i = 0; i < 64; ++i)
            s.stroke({20, 310}, {320, 310});
        s.canvas.setInkColor(Qt::red);
        s.tablet(QEvent::TabletPress, {100, 40}, 0.5);
        QTest::qWait(260); // Hold the pen through the pending cache refresh.
        s.tablet(QEvent::TabletMove, {100, 160}, 0.5);
        QCOMPARE(pixel(100, 100), QColor(Qt::red));
        QCOMPARE(pixel(100, 120), QColor(Qt::yellow));
        QCOMPARE(pixel(60, 100), QColor(Qt::blue));
        s.tablet(QEvent::TabletRelease, {100, 160}, 0);
        QTest::qWait(260);
        QCOMPARE(pixel(100, 100), QColor(Qt::red));
        QCOMPARE(pixel(100, 120), QColor(Qt::yellow));
        QCOMPARE(pixel(60, 310), QColor(Qt::blue));
        s.canvas.setTool(Canvas::Eraser);
        s.stroke({60, 50}, {60, 150});
        QCOMPARE(pixel(60, 100), QColor(Qt::green));
        s.canvas.undo();
        QCOMPARE(pixel(60, 100), QColor(Qt::blue));
        s.canvas.redo();
        QCOMPARE(pixel(60, 100), QColor(Qt::green));
        s.canvas.undo();
        s.canvas.setTool(Canvas::Select);
        s.stroke({60, 100}, {60, 100});
        s.tablet(QEvent::TabletPress, {60, 100}, 0.5);
        s.tablet(QEvent::TabletMove, {60, 200}, 0.5);
        QCOMPARE(pixel(60, 100), QColor(Qt::green));
        QCOMPARE(pixel(60, 200), QColor(Qt::blue));
        s.tablet(QEvent::TabletRelease, {60, 200}, 0);
        s.canvas.setWidth(5000);
        QCOMPARE(pixel(60, 200), QColor(Qt::blue));
        s.canvas.setWidth(400);
        s.canvas.setScale(1.5);
        s.canvas.setTransformOrigin(QQuickItem::TopLeft);
        QCOMPARE(pixel(90, 300), QColor(Qt::blue));
        s.canvas.loadPage({});
        QCOMPARE(pixel(90, 300), QColor(Qt::white));
    }

    void translucentInkCompositesOncePerStroke()
    {
        Surface s;
        s.window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&s.window));
        s.canvas.setTool(Canvas::Highlighter);
        s.tablet(QEvent::TabletPress, {20, 80}, 0.4);
        s.tablet(QEvent::TabletMove, {350, 80}, 0.4);
        const auto blue = [&] {
            const auto image = s.window.grabWindow();
            return image.pixelColor((QPointF(160, 80) * image.devicePixelRatio()).toPoint()).blue();
        };
        const auto first = blue();
        QVERIFY(first > 180 && first < 210);
        s.tablet(QEvent::TabletMove, {40, 80}, 0.4);
        QCOMPARE(blue(), first);
        s.tablet(QEvent::TabletRelease, {40, 80}, 0);
        const auto once = s.window.grabWindow();
        s.stroke({80, 80}, {320, 80});
        QVERIFY(blue() < first);
        s.canvas.undo();
        QCOMPARE(s.window.grabWindow(), once);
        s.canvas.setTool(Canvas::Select);
        s.stroke({160, 80}, {160, 80});
        s.tablet(QEvent::TabletPress, {160, 80}, 0.4);
        s.tablet(QEvent::TabletMove, {160, 110}, 0.4);
        QCOMPARE(blue(), 255);
        s.tablet(QEvent::TabletRelease, {160, 110}, 0);
        QCOMPARE(blue(), 255);
        s.canvas.undo();
        QCOMPARE(s.window.grabWindow(), once);
    }

    void hoverAfterLostReleaseEndsTheStroke()
    {
        Surface s;
        s.tablet(QEvent::TabletPress, {50, 50}, 0.5);
        s.tablet(QEvent::TabletMove, {300, 300}, 0);
        QVERIFY(s.canvas.canUndo());
        QCOMPARE(s.canvas.cursor().shape(), Qt::BitmapCursor);
        s.canvas.setTool(2);
        s.stroke({290, 290}, {310, 310});
        s.canvas.undo();
        QVERIFY(!s.canvas.canUndo());
    }

    void hoverAndInterruptedStrokeLeaveNoInk()
    {
        Surface s;
        s.tablet(QEvent::TabletMove, {100, 100}, 0);
        QVERIFY(!s.canvas.canUndo());
        s.tablet(QEvent::TabletPress, {120, 120}, 0.5);
        s.tablet(QEvent::TabletMove, {180, 180}, 0.8);
        QEvent deactivate(QEvent::WindowDeactivate);
        QCoreApplication::sendEvent(&s.window, &deactivate);
        QCOMPARE(s.canvas.cursor().shape(), Qt::BitmapCursor);
        s.tablet(QEvent::TabletRelease, {180, 180}, 0);
        QTest::qWait(25);
        QVERIFY(!s.canvas.canUndo());
        s.stroke({140, 140}, {180, 180});
        QVERIFY(s.canvas.canUndo());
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

    void splittingEarlyInkLeavesLaterStrokesOutOfReplay()
    {
        Surface s;
        s.stroke({20, 60}, {230, 60});
        for (int i = 0; i < 150; ++i)
            s.stroke({20, 180}, {230, 180});
        Replay replay;
        replay.setSource(&s.canvas);
        s.canvas.setTool(Canvas::Eraser);
        QVERIFY(s.canvas.setProperty("segmentEraser", true));
        for (int pass = 0; pass < 2; ++pass) {
            s.stroke({95, 40}, {95, 90});
            QCOMPARE(s.canvas.sheet().strokes.size(), 152);
            QCOMPARE(replay.recording().frames.constLast().changed.size(), 2);
            s.canvas.undo();
            Page loaded;
            for (const auto &stroke : s.canvas.sheet().strokes)
                loaded.strokes.insert(loaded.strokes.size() + 1, stroke);
            s.canvas.loadPage(std::move(loaded));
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
        Replay replay;
        replay.setSource(&s.canvas);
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
        QVERIFY(!s.canvas.canUndo() && !replay.available());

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
        s.canvas.undo();
        QVERIFY(!s.canvas.canUndo());
        QCOMPARE(ink.keys(), page.strokes.keys());
        QCOMPARE(ink[1].bounds, page.strokes[1].bounds);
        s.canvas.redo();
        const auto session = replay.recording();
        QCOMPARE(session.frames.size(), 3);
        auto played = session.initial;
        for (const auto &frame : session.frames)
            frame.apply(played);
        QCOMPARE(played.keys(), ink.keys());
        for (int id : ink.keys())
            QCOMPARE(played[id].bounds, ink[id].bounds);
    }

    void mouseDragDrawsOnePenStroke()
    {
        Surface s;
        s.canvas.setTool(1);
        s.window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&s.window));
        QTest::mousePress(&s.window, Qt::LeftButton, Qt::NoModifier, {100, 100});
        QCOMPARE(s.canvas.cursor().shape(), Qt::BitmapCursor);
        QTest::mouseMove(&s.window, {180, 120});
        QTest::mouseRelease(&s.window, Qt::LeftButton, Qt::NoModifier, {200, 150});
        QVERIFY(s.canvas.canUndo());
        s.canvas.undo();
        QVERIFY(!s.canvas.canUndo());
    }

    void writingWindow()
    {
        QQmlApplicationEngine engine;
        engine.loadFromModule("Folio", "Main");
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window && QTest::qWaitForWindowActive(window));
        QCOMPARE(window->title(), QStringLiteral("Folio"));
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
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(ink->isEnabled());
        auto *menu = window->findChild<QQuickItem *>("libraryButton");
        QVERIFY(menu);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          menu->mapToScene(menu->boundingRect().center()).toPoint());
        QTRY_VERIFY(!ink->isEnabled());
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(ink->isEnabled());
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

    void laserFadesWithoutEdits()
    {
        Surface s;
        s.window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&s.window));
        Replay replay;
        replay.setSource(&s.canvas);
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
        QVERIFY(!replay.available());
        QCOMPARE(changed.size(), 0);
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

    void mixedPageSurvivesEditingAndExchange()
    {
        QTemporaryDir tmp;
        WritingSheet sheet;
        sheet.setTool(Canvas::Text);
        const QJsonObject style{{"txt", "Tiếng Việt"}, {"size", 55}, {"italic", true}};
        QVERIFY(sheet.putText(0, {80, 60}, style).isEmpty());
        QVERIFY(sheet.modified());
        const auto &items = sheet.sheet().strokes;
        auto edit = style;
        edit["txt"] = "Đã sửa";
        QVERIFY(sheet.putText(items.firstKey(), {80, 60}, edit).isEmpty());
        sheet.undo();
        QCOMPARE(items.first().object["txt"].toString(), "Tiếng Việt");
        sheet.redo();
        QCOMPARE(items.first().object["txt"].toString(), "Đã sửa");
        const auto path = tmp.filePath("picture.png");
        const auto url = QUrl::fromLocalFile(path);
        QVERIFY(!sheet.insertPicture(url, {130, 74}).isEmpty());
        QImage image(600, 300, QImage::Format_RGB32);
        image.fill(Qt::yellow);
        QVERIFY(image.save(path));
        QVERIFY(sheet.insertPicture(url, {130, 74}).isEmpty());
        QVERIFY(sheet.hasSelection());
        const auto old = items.last().bounds;
        QVERIFY(sheet.resizeSelection(0.8).isEmpty());
        const auto smaller = items.last().bounds;
        QCOMPARE(smaller.size(), old.size() * 0.8);
        sheet.undo();
        QCOMPARE(items.last().bounds, old);
        sheet.redo();
        QVERIFY(sheet.createLibrary(QUrl::fromLocalFile(tmp.path()), "Mixed"));
        const auto archive = QUrl::fromLocalFile(tmp.filePath("mixed.wcanvas"));
        QVERIFY(sheet.exportNote(archive));
        QVERIFY(sheet.importNote(archive));
        QVERIFY(!sheet.flattened());
        QCOMPARE(items.size(), 2);
        QCOMPARE(items.first().bounds, smaller);
        QCOMPARE(items.first().picture.pixelColor(1, 1), QColor(Qt::yellow));
        QCOMPARE(items.last().object["txt"].toString(), "Đã sửa");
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
        QVERIFY(store && confirm && !store->isEnabled());
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(ink->isEnabled());
        QTemporaryDir tmp;
        QVERIFY(ink->createLibrary(QUrl::fromLocalFile(tmp.path()), "Demo"));
        click(play);
        QTRY_VERIFY(store->isVisible() && store->isEnabled());
        click(store);
        QTRY_VERIFY(confirm->property("visible").toBool());
        QVERIFY(!replay->property("hasRecording").toBool());
        QVERIFY(QMetaObject::invokeMethod(confirm, "accept"));
        QTRY_VERIFY(ink->isEnabled());
        QVERIFY2(replay->property("hasOriginal").toBool(), qPrintable(ink->error()));
    }

    void exportFromTemporaryAndSavedSheets()
    {
        QTemporaryDir tmp;
        WritingSheet sheet;
        const auto png = QUrl::fromLocalFile(tmp.filePath("page.png"));
        const auto pdf = QUrl::fromLocalFile(tmp.filePath("note.pdf"));
        QVERIFY(!sheet.exportFile(pdf, "pdf"));
        QVERIFY(sheet.exportFile(png, "png"));
        QTRY_VERIFY(!sheet.busy());
        QVERIFY(!QImage(png.toLocalFile()).isNull());
        QVERIFY(sheet.createLibrary(QUrl::fromLocalFile(tmp.path()), "Demo"));
        const auto reserved = QUrl::fromLocalFile(sheet.folder() + "/Scribble/2-1.png");
        QVERIFY(!sheet.exportFile(reserved, "png"));
        QVERIFY(!sheet.exportNote(reserved));
        sheet.setTool(Canvas::Text);
        QVERIFY(sheet.putText(0, {80, 60}, {{"txt", "Ghi chú"}, {"size", 55}}).isEmpty());
        const auto wrong = QUrl::fromLocalFile(tmp.filePath("wrong.jpg"));
        QVERIFY(!sheet.exportFile(wrong, "pdf"));
        QVERIFY(!QFileInfo::exists(wrong.toLocalFile()));
        QVERIFY(!sheet.busy());
        QVERIFY(sheet.exportFile(pdf, "pdf"));
        QTRY_VERIFY(!sheet.busy());
        QVERIFY2(sheet.error().isEmpty(), qPrintable(sheet.error()));
        QVERIFY(!sheet.modified());
        QVERIFY(QFileInfo(pdf.toLocalFile()).size() > 0);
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
            QVERIFY(!window->close());
            QTest::keyClick(window, Qt::Key_Escape);
            QTRY_VERIFY(ink->isEnabled());
            QVERIFY2(ink->createLibrary(QUrl::fromLocalFile(tmp.path()), "Tập viết"), qPrintable(ink->error()));
            root = QUrl::fromLocalFile(ink->folder());
            QVERIFY(!ink->modified());
            QCOMPARE(ink->titles(), QStringList{"Tập viết"});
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

    void importOnlyEditsTheNativeCopy()
    {
        QTemporaryDir tmp;
        const auto old = tmp.filePath("Older library");
        QVERIFY(QDir().mkpath(old + "/Scribble"));
        const QByteArray index = R"({"version":1,"nextId":4,"items":[
            {"id":1,"name":"My Notes","type":"folder","parent":0},
            {"id":2,"name":"Đại học","type":"folder","parent":1},
            {"id":3,"name":"Vở","type":"note","parent":2,
             "note":{"pages":[{"file":"Vở#01.png"},{}],"currentPage":0}}]})";
        auto page = blankPage({{"size", "a8"}});
        page.strokes[1].append({100, 100}, 1.0);
        QString error;
        const auto png = exchangePng(writePage(page, error));
        QVERIFY2(!png.isEmpty(), qPrintable(error));
        QFile original(old + "/Scribble/Vở#01.png"), tree(old + "/index.json");
        QVERIFY(tree.open(QIODevice::WriteOnly));
        QCOMPARE(tree.write(index), index.size());
        tree.close();
        QVERIFY(original.open(QIODevice::WriteOnly));
        QCOMPARE(original.write(png), png.size());
        original.close();

        QQuickWindow window;
        WritingSheet ink(window.contentItem());
        window.resize(400, 400);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QVERIFY2(ink.importLibrary(QUrl::fromLocalFile(old), QUrl::fromLocalFile(tmp.path())), qPrintable(ink.error()));
        QCOMPARE(ink.titles(), QStringList{"Đại học / Vở"});
        QCOMPARE(ink.sheet().strokes.size(), 1);
        ink.setTool(2);
        QTest::mouseClick(&window, Qt::LeftButton, Qt::NoModifier, {100, 100});
        QCOMPARE(ink.sheet().strokes.size(), 0);
        QVERIFY(ink.select(0, 1));
        QVERIFY(ink.select(0, 0));
        QCOMPARE(ink.sheet().strokes.size(), 0);
        QVERIFY(tree.open(QIODevice::ReadOnly));
        QCOMPARE(tree.readAll(), index);
        QVERIFY(original.open(QIODevice::ReadOnly));
        QCOMPARE(original.readAll(), png);
    }

    void failedWriteRetainsThePageAndCanRetry()
    {
        QTemporaryDir tmp;
        QQuickWindow window;
        WritingSheet ink(window.contentItem());
        window.resize(400, 400);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QVERIFY(ink.createLibrary(QUrl::fromLocalFile(tmp.path()), "A"));
        QTest::mouseClick(&window, Qt::LeftButton, Qt::NoModifier, {80, 120});
        QVERIFY(ink.modified());
        const auto folder = ink.folder() + "/Scribble";
        QVERIFY(QDir().rename(folder, folder + ".offline"));
        QVERIFY(!ink.addPage());
        QVERIFY(ink.modified());
        QVERIFY(!ink.error().isEmpty());
        QCOMPARE(ink.sheet().strokes.size(), 1);
        QCOMPARE(ink.pageCount(), 1);
        QVERIFY(QDir().rename(folder + ".offline", folder));
        QVERIFY2(ink.save(), qPrintable(ink.error()));
        QVERIFY(!ink.modified());
        QVERIFY(ink.error().isEmpty());
        QVERIFY(!QImage(folder + "/2-1.png").isNull());
    }

    void movingInkTrailsThenReachesLastContact()
    {
        Surface s;
        s.window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&s.window));
        if (s.window.rendererInterface()->graphicsApi() == QSGRendererInterface::Software)
            QSKIP("GPU ink comparison needs a graphics backend");
        const QPointF end(100.5, 80.5);
        auto tipColor = [&](const QImage &image) {
            const auto p = end * image.devicePixelRatio();
            return image.pixelColor(int(p.x()), int(p.y()));
        };
        const auto blank = tipColor(s.window.grabWindow());
        for (int tool : {0, 1}) {
            s.canvas.setTool(tool);
            s.tablet(QEvent::TabletPress, {90.5, 80.5}, 0.8, 100);
            s.tablet(QEvent::TabletMove, end, 0.8, 105);
            QCOMPARE(tipColor(s.window.grabWindow()), blank);
            if (tool == 0)
                QTRY_VERIFY(tipColor(s.window.grabWindow()) != blank);
            s.tablet(QEvent::TabletRelease, {112, 60}, 0);
            QVERIFY(tipColor(s.window.grabWindow()) != blank);
            s.canvas.undo();
        }
    }

    void liveInkMatchesReleaseAndRedo()
    {
        Surface s;
        s.window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&s.window));
        if (s.window.rendererInterface()->graphicsApi() == QSGRendererInterface::Software)
            QSKIP("GPU ink comparison needs a graphics backend");
        const auto blank = s.window.grabWindow();
        s.tablet(QEvent::TabletPress, {40, 80}, 0.1);
        QVERIFY(s.window.grabWindow() != blank);
        for (int i = 1; i <= 192; ++i) {
            s.tablet(QEvent::TabletMove, {40.0 + i, 80}, i / 192.0);
            if (i == 96)
                QVERIFY(s.window.grabWindow() != blank);
        }
        QTest::qWait(25);
        const auto live = s.window.grabWindow();
        QVERIFY(live != blank);
        s.tablet(QEvent::TabletRelease, {235, 74}, 0);
        QCOMPARE(s.window.grabWindow(), live);
        s.canvas.undo();
        QCOMPARE(s.window.grabWindow(), blank);
        s.canvas.redo();
        QCOMPARE(s.window.grabWindow(), live);
    }
};

QTEST_MAIN(CanvasTests)
#include "tests.moc"
