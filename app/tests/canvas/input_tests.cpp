#include "surface.h"

#include <cmath>
#include <QtTest>

class InputTests : public QObject {
    Q_OBJECT

private slots:
    void initTestCase()
    {
        Canvas::configureSurface();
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

    void replacementStylusCanStartAfterDisconnect()
    {
        Surface s;
        s.window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&s.window));
        {
            QPointingDevice pen("Temporary pen", 43, QInputDevice::DeviceType::Stylus,
                                QPointingDevice::PointerType::Pen, QInputDevice::Capability::Position, 1, 1);
            QTabletEvent press(QEvent::TabletPress, &pen, {30, 40}, {30, 40}, 0.5, 0, 0, 0, 0, 0,
                               Qt::NoModifier, Qt::LeftButton, Qt::LeftButton);
            QCoreApplication::sendEvent(&s.window, &press);
            QCOMPARE(s.canvas.sheet().strokes.size(), 1);
        }
        s.stroke({80, 60}, {100, 65});
        QCOMPARE(s.canvas.sheet().strokes.size(), 2);
        s.canvas.undo();
        QCOMPARE(s.canvas.sheet().strokes.size(), 1);
        s.canvas.undo();
        QVERIFY(s.canvas.sheet().strokes.isEmpty());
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
};

QTEST_MAIN(InputTests)
#include "input_tests.moc"
