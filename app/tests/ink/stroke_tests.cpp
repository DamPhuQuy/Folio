#include "ink/stroke.h"
#include "ink/path.h"

#include <QLineF>
#include <QPainter>
#include <cmath>
#include <numbers>
#include <QtTest>

class StrokeTests : public QObject {
    Q_OBJECT

private slots:
    void adjacentStripsReuseTheSameNormal()
    {
        Stroke stroke;
        stroke.appendExact({-12, 4}, 0.2);
        stroke.appendExact({0, 0}, 0.4);
        stroke.appendExact({12, 4}, 0.6);
        int normals = 0, strips = 0;
        const auto direction = [&](QPointF delta) { ++normals; return Ink::normal(delta); };
        const auto strip = [&](Sample a, QPointF u, Sample b, QPointF v) {
            const auto x = -6.0 + 3 * strips;
            const auto y = x / 3;
            QCOMPARE(a.point, QPointF(x, 1 + y * y / 4));
            QCOMPARE(b.point, QPointF(x + 3, 1 + (y + 1) * (y + 1) / 4));
            QCOMPARE(u, Ink::normal({6, y}));
            QCOMPARE(v, Ink::normal({6, y + 1}));
            ++strips;
        };
        QVERIFY(!Ink::walkPiece(stroke.samples, 1, direction, strip));
        QCOMPARE(strips, 4);
        QCOMPARE(normals, 5);
    }

    void joinedOutlinePreservesCapsCornersAndOverlaps()
    {
        const QList<Sample> samples{{{10, 10}, 1}, {{40, 60}, 3}, {{80, 47}, 2}, {{36, 48}, 5},
                                    {{20, 75}, 1}, {{11, 10}, 3}, {{10, 10}, 4}, {{32, 65}, 2}};
        const auto render = [](const QPainterPath &path) {
            QImage image(360, 360, QImage::Format_ARGB32_Premultiplied);
            image.fill(Qt::transparent);
            QPainter painter(&image);
            painter.setRenderHint(QPainter::Antialiasing);
            painter.scale(4, 4);
            painter.fillPath(path, QColor(233, 130, 42, 120));
            return image;
        };
        for (int from : {0, 2}) {
            const int to = int(samples.size()) - from;
            QPainterPath strips;
            strips.setFillRule(Qt::WindingFill);
            for (int i = from; i < to; ++i) {
                const auto cap = Ink::walkPiece(samples, i, Ink::normal, [&](Sample a, QPointF u, Sample b, QPointF v) {
                    const auto da = u * a.radius, db = v * b.radius;
                    strips.addPolygon({a.point - da, b.point - db, b.point + db, a.point + da});
                    strips.closeSubpath();
                });
                if (cap)
                    strips.addEllipse(samples[i].point, samples[i].radius, samples[i].radius);
            }
            const auto joined = Ink::outline(samples, from, to);
            QVERIFY(joined.elementCount() < strips.elementCount());
            QCOMPARE(render(joined), render(strips));
        }
    }

    void stationaryPressureKeepsRawDataWithoutRedrawingFixedWidthInk()
    {
        Stroke stroke;
        const QPointF start(10, 20), end(30, 20);
        QVERIFY(stroke.follow(start, start, 0.6, 0, false, 0.2));
        QVERIFY(!stroke.follow(start, start, 0.6, 5, false, 0.7));
        QCOMPARE(stroke.samples.size(), 1);
        QCOMPARE(stroke.samples.constLast().pressure, 0.7);
        QVERIFY(stroke.follow(start, end, 0.6, 5, false, 0.7));
        QVERIFY(stroke.follow(end, end, 0.6, 5, false, 0.8));
        QCOMPARE(stroke.samples.constLast().point, end);
        QVERIFY(!stroke.follow(end, end, 0.6, 5, false, 0.9));
        QCOMPARE(stroke.samples.constLast().pressure, 0.9);
        PenProfile profile;
        profile.pressure = true;
        QVERIFY(stroke.follow(end, end, 0.6, 5, false, 0.1, profile));
        QVERIFY(stroke.samples.constLast().radius < 1.2);
    }

    void pressureMappingPreservesRawSamplesAndSingleDots()
    {
        PenProfile profile;
        profile.pressure = true;
        profile.midpoint = 0.25;
        profile.minimum = 0.2;
        profile.sensitivity = 2;
        QCOMPARE(profile.response(0.1), 0.);
        QCOMPARE(profile.response(0.4), 0.25);
        QCOMPARE(profile.response(0.6), 1.);
        Stroke s;
        s.follow({}, {}, 1., 0, false, 0.1, profile);
        profile.taperStart = profile.taperEnd = 1;
        s.taper(profile);
        QCOMPARE(s.samples.first().radius, penRadius(1., true, 0));
        QCOMPARE(s.samples.first().pressure, 0.1);
        for (int i = 1; i < 11; ++i)
            s.appendExact({i * 5., 0}, 2.);
        s.taper(profile);
        QVERIFY(s.samples.first().radius > 0 && s.samples.first().radius < 0.1);
        QCOMPARE(s.samples.last().radius, 0.2);
        QCOMPARE(s.maxRadius, 2.);

        Stroke mouse;
        mouse.follow({}, {}, 1., 0, false, -1, profile);
        mouse.follow({}, {20., 0.}, 1., 5, false, -1, profile);
        mouse.taper(profile);
        QCOMPARE(mouse.samples.size(), 3);
        QCOMPARE(mouse.samples.at(1).radius, 2.);
        QCOMPARE(mouse.samples.at(1).pressure, -1.);
    }

    void pressureLimits()
    {
        QCOMPARE(penRadius(0.6, true, 0), 0.4);
        QCOMPARE(penRadius(0.6, true, 0.5), 0.8);
        QCOMPARE(penRadius(0.6, true, 1.3), 1.2);
        QCOMPARE(penRadius(0.6, false, 0), 1.2);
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

    void tangencyHitsTheStrokeWithoutCuttingIt()
    {
        Stroke ink;
        ink.appendExact({-30, -10}, 0.1);
        for (double x : {-20., -10., 0., 10., 20.})
            ink.appendExact({x, 0.3}, 0.1);
        ink.appendExact({30, 10}, 0.1);
        // Subtracting the radii from 8.4 rounds slightly above the centerline.
        const QPointF edge(0, 8.4);
        QVERIFY(ink.hit(edge, edge, 8));
        QVERIFY(!ink.cut(edge, edge, 8));
        QVERIFY(!ink.hit({0, 8.41}, {0, 8.41}, 8));
        QVERIFY(ink.cut({0, 8.39}, {0, 8.39}, 8));
    }

    void segmentEraserInterpolatesSparseInk()
    {
        Stroke ink;
        ink.pencil = true;
        ink.color = QColor(10, 20, 30, 128);
        ink.appendExact({0, 50}, 1);
        ink.appendExact({100, 50}, 5);
        const QPointF from(50, 0), to(50, 100);
        const auto pieces = ink.cut(from, to, 7);
        QVERIFY(pieces);
        QCOMPARE(pieces->size(), 2);
        const auto &left = pieces->first(), &right = pieces->last();
        QCOMPARE(left.samples.first().point, QPointF(0, 50));
        QCOMPARE(right.samples.last().point, QPointF(100, 50));
        QCOMPARE(left.bounds.right() + left.samples.last().radius, 43.);
        QCOMPARE(right.bounds.left() - right.samples.first().radius, 57.);
        for (const auto &part : *pieces) {
            QCOMPARE(part.samples.size(), 2);
            QCOMPARE(part.color, ink.color);
            QVERIFY(part.pencil);
            QCOMPARE(part.maxRadius, part.samples.last().radius);
            for (const auto &s : part.samples)
                QCOMPARE(s.radius, 1 + s.point.x() * 0.04);
            QVERIFY(!part.cut(from, to, 7));
        }
    }

    void segmentEraserHandlesDotsAndRepeatedCrossings()
    {
        Stroke ink;
        ink.appendExact({10, 10}, 2);
        QVERIFY(!ink.cut({15, 10}, {15, 10}, 3));
        const auto tap = ink.cut({10, 10}, {10, 10}, 3);
        QVERIFY(tap && tap->isEmpty());
        ink.appendExact({110, 10}, 2);
        const auto graze = ink.cut({60, 13}, {60, 25}, 3);
        QVERIFY(graze && graze->size() == 2);
        QCOMPARE(graze->first().bounds.right(), 56.);
        QCOMPARE(graze->last().bounds.left(), 64.);
        ink.appendExact({110, 30}, 2);
        ink.appendExact({10, 30}, 2);
        const auto stroke = ink.cut({60, 50}, {60, 0}, 3);
        QVERIFY(stroke && stroke->size() == 3);
        QCOMPARE(stroke->at(1).samples.size(), 4);
        QCOMPARE(stroke->at(1).bounds, QRectF(65, 10, 45, 20));
        const auto full = ink.cut({60, 20}, {60, 20}, 60);
        QVERIFY(full && full->isEmpty());
    }
};

QTEST_APPLESS_MAIN(StrokeTests)
#include "stroke_tests.moc"
