#include "surface.h"
#include "canvas/render/adaptive.h"
#include "canvas/render/stroke_node.h"
#include "sheet/writingsheet.h"

#include <QQmlApplicationEngine>
#include <QQmlProperty>
#include <QQuickItemGrabResult>
#include <QSGGeometryNode>
#include <QSGImageNode>
#include <QtTest>
#include <algorithm>
#include <atomic>
#include <cmath>

class CanvasTests : public QObject {
    Q_OBJECT

    struct UpdateRequests : QObject {
        int requests = 0;
        int blockFirst = 0;
        bool eventFilter(QObject *, QEvent *event) override
        {
            return event->type() == QEvent::UpdateRequest && ++requests <= blockFirst;
        }
    };

    static bool showForCapture(QQuickWindow &window)
    {
        // A focus change cancels an active stroke. These tests inject tablet events directly.
        window.setFlag(Qt::WindowDoesNotAcceptFocus);
        window.show();
        if (!QTest::qWaitForWindowExposed(&window))
            return false;
        // Wayland can assign the output scale after the initial exposure.
        QSignalSpy presented(&window, &QQuickWindow::frameSwapped);
        window.update();
        return presented.wait();
    }

private slots:
    void initTestCase()
    {
        Canvas::configureSurface();
        QCOMPARE(QQuickWindow::graphicsApi(), QSGRendererInterface::OpenGL);
    }

    void adaptiveDisplayLeavesOriginalContentIntact()
    {
        Surface s;
        Page page;
        page.background = QImage(80, 80, QImage::Format_RGB32);
        page.background.fill(Qt::white);
        page.background.setPixelColor(0, 5, QColor("#99aaff"));
        auto dark = Adaptive::paper(page);
        QVERIFY(dark.pixelColor(0, 0).lightness() < 60);
        QVERIFY(dark.pixelColor(0, 5).lightness() > dark.pixelColor(0, 0).lightness());
        QCOMPARE(page.background.pixelColor(0, 0), QColor(Qt::white));
        page.flattened = true;
        QCOMPARE(Adaptive::paper(page), page.background);
        page.flattened = false;
        page.paper["template"] = "custom";
        QCOMPARE(Adaptive::paper(page), page.background);
        page.paper = {};
        s.canvas.loadPage(page);
        const auto color = s.canvas.inkColor();
        s.stroke({10, 10}, {20, 20});
        QSignalSpy edits(&s.canvas, &Canvas::edited);
        s.canvas.setAdaptivePaper(true);
        QCOMPARE(s.canvas.inkColor(), color);
        const auto &ink = s.canvas.sheet().strokes.first();
        QVERIFY(Adaptive::ink(ink).color.lightness() > 155);
        QCOMPARE(ink.color, color);
        Stroke object;
        object.object["data"] = "image";
        object.picture = page.background;
        QCOMPARE(Adaptive::ink(object).picture, page.background);
        Stroke highlight;
        highlight.color = QColor(255, 230, 0, 61);
        QCOMPARE(Adaptive::ink(highlight).color, highlight.color);
        Stroke text;
        text.object["txt"] = "ữ";
        text.color = Qt::blue;
        text.picture = QImage(4, 4, QImage::Format_ARGB32_Premultiplied);
        text.picture.fill(Qt::blue);
        text.picture.setPixelColor(0, 0, Qt::transparent);
        const auto readable = Adaptive::ink(text);
        QCOMPARE(readable.picture.pixelColor(0, 0).alpha(), 0);
        QVERIFY(readable.picture.pixelColor(1, 1).lightness() >= 200);
        QCOMPARE(text.picture.pixelColor(1, 1), QColor(Qt::blue));
        s.canvas.setAdaptivePaper(false);
        QCOMPARE(edits.size(), 0);
        s.canvas.undo();
        QVERIFY(s.canvas.sheet().strokes.isEmpty());
    }

    void adaptiveDisplayChangesLiveAndCachedInkTogether()
    {
        Surface s;
        QVERIFY(showForCapture(s.window));
        if (s.window.rendererInterface()->graphicsApi() == QSGRendererInterface::Software)
            QSKIP("GPU ink comparison needs a graphics backend");
        Page page;
        page.background = QImage(1024, 1024, QImage::Format_RGB32);
        page.background.fill(Qt::white);
        Stroke ink;
        ink.appendExact({30, 90}, 4.);
        ink.appendExact({180, 90}, 4.);
        for (int id = 1; id <= 128; ++id)
            page.strokes.insert(id, ink);
        s.canvas.loadPage(page);
        s.canvas.setTool(Canvas::Pen);
        s.canvas.setWidthMm(2.);
        const auto pixel = [&](int y) {
            const auto image = s.window.grabWindow();
            return image.pixelColor((QPointF(80, y) * image.devicePixelRatio()).toPoint());
        };
        QCOMPARE(pixel(90), ink.color);
        s.canvas.setAdaptivePaper(true);
        QVERIFY(pixel(60).lightness() < 60);
        const auto cached = pixel(90);
        QVERIFY(cached.lightness() > 155);
        s.tablet(QEvent::TabletPress, {30, 120}, 0.5);
        s.tablet(QEvent::TabletMove, {180, 120}, 0.5);
        QCOMPARE(pixel(120), cached);
        s.canvas.setAdaptivePaper(false);
        QCOMPARE(pixel(120), cached);
        s.tablet(QEvent::TabletRelease, {180, 120}, 0);
        QCOMPARE(pixel(90), ink.color);
        QCOMPARE(pixel(120), ink.color);
        QCOMPARE(pixel(60), QColor(Qt::white));
    }

    void connectorTracksTheShapeBeforePenUp()
    {
        Surface s;
        QVERIFY(showForCapture(s.window));
        if (s.window.rendererInterface()->graphicsApi() == QSGRendererInterface::Software)
            QSKIP("GPU ink comparison needs a graphics backend");
        Page page;
        page.background = QImage(1200, 1200, QImage::Format_RGB32);
        page.background.fill(Qt::white);
        Stroke ink;
        ink.appendExact({10, 25}, 2.);
        for (int i = 1; i <= 128; ++i)
            page.strokes.insert(i, ink);
        s.canvas.loadPage(page);
        s.canvas.setTool(Canvas::Rectangle);
        s.stroke({40, 70}, {120, 130});
        s.stroke({280, 70}, {360, 130});
        s.canvas.setTool(Canvas::Arrow);
        s.canvas.setWidthMm(2.);
        s.stroke({120, 100}, {280, 100});
        const auto marked = [&](int y) {
            const auto image = s.window.grabWindow();
            return image.pixelColor((QPointF(200, y) * image.devicePixelRatio()).toPoint()).lightness() < 150;
        };
        QVERIFY(marked(100) && !marked(180));
        s.canvas.setTool(Canvas::Select);
        s.stroke({80, 100}, {80, 100});
        s.tablet(QEvent::TabletPress, {80, 100}, 0.5);
        s.tablet(QEvent::TabletMove, {80, 260}, 0.5);
        QVERIFY(marked(180));
        QVERIFY(!marked(100));
        s.canvas.cancelTransform();
        QVERIFY(marked(100) && !marked(180));
        s.stroke({80, 100}, {80, 260});
        QVERIFY(marked(180) && !marked(100));
    }

    void switchingIndexedPaperPreservesColorAndDropsInk()
    {
        Surface s;
        QVERIFY(showForCapture(s.window));
        if (s.window.rendererInterface()->graphicsApi() == QSGRendererInterface::Software)
            QSKIP("GPU ink comparison needs a graphics backend");
        Page page;
        page.background = QImage(1024, 1024, QImage::Format_Indexed8);
        page.background.setColorTable({qRgb(255, 255, 255), qRgb(0, 255, 0)});
        page.background.fill(0);
        const auto sample = [&] {
            const auto image = s.window.grabWindow();
            const auto density = s.canvas.pixelDensity();
            return image.pixelColor(qRound(70 * density.width()), qRound(90 * density.height()));
        };
        auto marked = page;
        auto &stroke = marked.strokes[8];
        stroke.color = Qt::red;
        stroke.appendExact({30, 90}, 5);
        stroke.appendExact({120, 90}, 5);
        s.canvas.loadPage(marked);
        QCOMPARE(sample(), QColor(Qt::red));
        page.background = page.background.copy();
        s.canvas.loadPage(page);
        QCOMPARE(sample(), QColor(Qt::white));
        s.canvas.setAdaptivePaper(true);
        QVERIFY(sample().lightness() < 60);
        page.flattened = true;
        s.canvas.loadPage(page);
        QCOMPARE(sample(), QColor(Qt::white));
        s.canvas.setAdaptivePaper(false);
        page.background.setColor(0, qRgb(0, 0, 255));
        s.canvas.loadPage(page);
        QCOMPARE(sample(), QColor(Qt::blue));
        page.background.fill(1);
        s.canvas.loadPage(page);
        QCOMPARE(sample(), QColor(Qt::green));
    }

    void indexedPaperKeepsMarginsAndCenter()
    {
        Surface s;
        QVERIFY(showForCapture(s.window));
        Page page;
        // At half scale this also exercises the reduced paper preview.
        page.background = QImage(800, 128, QImage::Format_Indexed8);
        page.background.setColorTable({qRgb(255, 255, 255), qRgb(0, 0, 255), qRgb(255, 0, 0)});
        page.background.fill(0);
        for (int y = 0; y < 128; ++y) {
            auto *line = page.background.scanLine(y);
            if (y >= 48 && y < 64)
                std::fill_n(line, 800, 1);
            std::fill_n(line + 112, 8, 2);
            std::fill_n(line + 680, 8, 2);
        }
        s.canvas.setTransformOrigin(QQuickItem::TopLeft);
        s.canvas.setScale(0.5 / (pageScale * s.canvas.pixelDensity().width()));
        s.canvas.loadPage(page);
        const auto ruled = s.window.grabWindow();
        for (int x = 0; x < 400; ++x) {
            const bool margin = (x >= 56 && x < 60) || (x >= 340 && x < 344);
            QCOMPARE(ruled.pixelColor(x, 27), QColor(margin ? Qt::red : Qt::blue));
        }
        // The same source pixels at full resolution can cover twice the physical paper.
        const auto half = s.canvas.scale();
        s.canvas.setScale(half * 2);
        QCOMPARE(s.window.grabWindow().pixelColor(115, 54), QColor(Qt::red));
        page.reduction = 2;
        s.canvas.loadPage(page);
        QCOMPARE(s.window.grabWindow().pixelColor(230, 108), QColor(Qt::red));
        page.reduction = 1;
        s.canvas.setScale(half);
        // An indexed image may also have details between the margins.
        for (int y = 0; y < 128; ++y)
            std::fill_n(page.background.scanLine(y) + 380, 8, 2);
        s.canvas.loadPage(page);
        QCOMPARE(s.window.grabWindow().pixelColor(192, 27), QColor(Qt::red));
    }

    void paperDetailFollowsZoom_data()
    {
        QTest::addColumn<bool>("indexed");
        QTest::newRow("rgb") << false;
        QTest::newRow("indexed") << true;
    }

    void paperDetailFollowsZoom()
    {
        QFETCH(bool, indexed);
        Surface s;
        QVERIFY(showForCapture(s.window));
        Page page;
        page.background = QImage(1024, 256, QImage::Format_RGB32);
        for (int y = 0; y < page.background.height(); ++y) {
            auto *line = reinterpret_cast<QRgb *>(page.background.scanLine(y));
            for (int x = 0; x < page.background.width(); ++x)
                line[x] = x % 2 ? qRgb(255, 255, 255) : qRgb(0, 0, 0);
        }
        if (indexed)
            page.background = page.background.convertToFormat(QImage::Format_Indexed8);
        s.canvas.setTransformOrigin(QQuickItem::TopLeft);
        // The offscreen OpenGL surface can clip the top rows at fractional display scales.
        s.canvas.setY(s.window.height() - 32);
        const int y = qRound(s.canvas.y() * s.canvas.pixelDensity().height()) + 12;
        const auto oneToOne = 1 / (pageScale * s.canvas.pixelDensity().width());
        s.canvas.setScale(oneToOne / 4);
        s.canvas.loadPage(page);
        const auto preview = s.window.grabWindow();
        QVERIFY(std::abs(qRed(preview.pixel(20, y)) - 128) < 5);
        s.canvas.setScale(oneToOne);
        const auto detail = s.window.grabWindow();
        QVERIFY(qRed(detail.pixel(20, y)) < 10);
        QVERIFY(qRed(detail.pixel(21, y)) > 245);
        QCOMPARE(s.canvas.sheet().background.cacheKey(), page.background.cacheKey());
        if (s.window.rendererInterface()->graphicsApi() != QSGRendererInterface::Software) {
            s.canvas.setScale(oneToOne / 4);
            QVERIFY(std::abs(qRed(s.window.grabWindow().pixel(20, y)) - 128) < 5);
        }
    }

    void cachedCalligraphyKeepsThinStrokes_data()
    {
        QTest::addColumn<bool>("paperNote");
        QTest::newRow("canvas") << false;
        QTest::newRow("paper") << true;
    }

    void cachedCalligraphyKeepsThinStrokes()
    {
        QFETCH(bool, paperNote);
        QQmlApplicationEngine engine;
        engine.loadFromModule("Folio", "Main");
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window && showForCapture(*window));
        auto *ink = window->findChild<WritingSheet *>("ink");
        auto *view = window->findChild<QQuickItem *>("pageView");
        QVERIFY(ink && view);
        if (paperNote)
            QVERIFY(ink->newDocument(true) && ink->closeTab(0));
        QVERIFY(view->setProperty("zoom", 0.8));
        QVERIFY(view->setProperty("contentY", 1));
        const auto origin = ink->mapToScene({});
        const auto density = ink->pixelDensity();
        const QPointF pixels(origin.x() * density.width(), origin.y() * density.height());
        QCOMPARE(pixels, QPointF(pixels.toPoint()));
        if (window->rendererInterface()->graphicsApi() == QSGRendererInterface::Software)
            QSKIP("GPU ink comparison needs a graphics backend");
        // Resolve MSAA before reading pixels. OpenGL grabWindow() can miss subpixel strokes.
        const auto capture = [window]() -> QImage {
            const auto grab = window->contentItem()->grabToImage();
            if (!grab || !QSignalSpy(grab.get(), &QQuickItemGrabResult::ready).wait())
                return {};
            return grab->image();
        };
        // Wayland can resize the window while the first capture is pending.
        QImage paper;
        QVERIFY(QTest::qWaitFor([&] {
            paper = capture();
            return paper.deviceIndependentSize().toSize() == window->size();
        }));
        const auto point = [ink](int x, int y) { return ink->mapToScene({qreal(x), qreal(y)}).toPoint(); };
        for (int x = 50; x < 350; x += 20) {
            QTest::mousePress(window, Qt::LeftButton, {}, point(x, 150));
            QTest::mouseRelease(window, Qt::LeftButton, {}, point(x, 50));
        }
        const auto dot = [&] { QTest::mouseClick(window, Qt::LeftButton, {}, point(400, 100)); };
        for (int i = 15; i < 127; ++i)
            dot();
        QCOMPARE(ink->sheet().strokes.size(), 127);
        const auto before = capture();
        QCOMPARE(before.size(), paper.size());
        dot();
        QCOMPARE(ink->sheet().strokes.size(), 128);
        const auto after = capture();
        QCOMPARE(after.size(), before.size());
        bool cached = false;
        for (auto *item : ink->findChildren<QQuickItem *>())
            cached |= QQmlProperty::read(item, "layer.enabled").toBool();
        QVERIFY(cached);
        const auto row = point(40, 100) * before.devicePixelRatio();
        const int end = qRound(point(360, 100).x() * before.devicePixelRatio());
        int inkAmount = 0, difference = 0;
        for (int x = row.x(); x < end; ++x) {
            const auto red = qRed(before.pixel(x, row.y()));
            inkAmount += qRed(paper.pixel(x, row.y())) - red;
            difference += std::abs(red - qRed(after.pixel(x, row.y())));
        }
        QVERIFY(inkAmount > 0);
        QVERIFY(difference < inkAmount * 0.05);
    }

    void denseGroupPreviewLeavesPaperFixed_data()
    {
        QTest::addColumn<bool>("pasted");
        QTest::newRow("whole page") << false;
        QTest::newRow("paste over ink") << true;
    }

    void denseGroupPreviewLeavesPaperFixed()
    {
        QFETCH(bool, pasted);
        Surface s;
        QVERIFY(showForCapture(s.window));
        if (s.window.rendererInterface()->graphicsApi() == QSGRendererInterface::Software)
            QSKIP("GPU ink comparison needs a graphics backend");
        Page page;
        page.background = QImage(1158, 1158, QImage::Format_RGB32);
        page.background.fill(Qt::white);
        for (int row = 40; row < 100; ++row)
            std::fill_n(reinterpret_cast<QRgb *>(page.background.scanLine(row)), 180, qRgb(255, 0, 0));
        for (int i = 1; i <= 128; ++i) {
            page.strokes[i].color = Qt::blue;
            page.strokes[i].appendExact({100. + i - 1, 160}, 5);
        }
        if (pasted) {
            PageEdit edit;
            for (const auto &[id, stroke] : std::as_const(page.strokes).asKeyValueRange())
                edit.after.insert((id + 1) * Page::idStride, stroke);
            page.strokes.clear();
            auto &dot = page.strokes[Page::idStride];
            dot.color = Qt::green;
            dot.appendExact({60, 80}, 6);
            s.canvas.loadPage(page);
            QCOMPARE(s.canvas.insertSelection(edit), QString{});
        } else {
            s.canvas.loadPage(page);
        }
        s.canvas.setTool(Canvas::Select);
        const auto check = [&](QPoint sample, QPoint blank) {
            const auto image = s.window.grabWindow();
            QVERIFY(!image.isNull());
            QCOMPARE(image.pixelColor(QPoint(34, 22) * image.devicePixelRatio()), QColor(Qt::red));
            if (pasted)
                QCOMPARE(image.pixelColor(QPoint(60, 80) * image.devicePixelRatio()), QColor(Qt::green));
            QCOMPARE(image.pixelColor(sample * image.devicePixelRatio()), QColor(Qt::blue));
            QCOMPARE(image.pixelColor(blank * image.devicePixelRatio()), QColor(Qt::white));
        };
        if (!pasted) {
            QTest::mousePress(&s.window, Qt::LeftButton, {}, {70, 130});
            QTest::mouseRelease(&s.window, Qt::LeftButton, {}, {260, 180});
        }
        QVERIFY(s.canvas.canRotate());
        check({120, 160}, {164, 110});
        QVERIFY(s.canvas.beginRotation());
        s.canvas.previewRotation(90, false);
        check({164, 110}, {120, 160});
        s.canvas.cancelTransform();
        check({120, 160}, {164, 110});
        QTest::mousePress(&s.window, Qt::LeftButton, {}, {120, 160});
        QTest::mouseMove(&s.window, {140, 210});
        check({140, 210}, {120, 160});
        QTest::mouseRelease(&s.window, Qt::LeftButton, {}, {140, 210});
        check({140, 210}, {120, 160});
        s.canvas.undo();
        check({120, 160}, {164, 110});
        s.canvas.redo();
        check({140, 210}, {120, 160});
        s.canvas.loadPage(s.canvas.sheet(), true);
        check({140, 210}, {120, 160});
    }

    void tiledInkSurvivesScrollCutAndZoom()
    {
        Surface s;
        s.window.setColor(Qt::green);
        QVERIFY(showForCapture(s.window));
        if (s.window.rendererInterface()->graphicsApi() == QSGRendererInterface::Software)
            QSKIP("GPU ink comparison needs a graphics backend");

        // A Flickable scrolls an ancestor while the canvas stays in place.
        auto *content = new QQuickItem(s.window.contentItem());
        s.canvas.setParentItem(content);
        s.canvas.setTransformOrigin(QQuickItem::TopLeft);
        s.canvas.setSize({800, 800});
        const auto density = s.canvas.pixelDensity().width();
        s.canvas.setScale(4 / density);
        Page page;
        page.background = QImage(625, 625, QImage::Format_RGB32);
        page.background.fill(Qt::white);
        page.reduction = 4;
        for (int id = 1; id < 128; ++id)
            page.strokes[id].appendExact({20, 20}, 2);
        // The translucent stroke crosses four tiles at physical pixel (2048, 2048).
        auto &line = page.strokes[128];
        line.color = QColor(0, 0, 255, 128);
        line.appendExact({440, 512}, 4);
        line.appendExact({584, 512}, 4);
        s.canvas.loadPage(std::move(page));
        const QPointF center(200, 200);
        const auto scroll = [&] { content->setPosition(center - QPointF(512, 512) * s.canvas.scale()); };
        const auto check = [&](bool cut) {
            const auto image = s.window.grabWindow();
            QVERIFY(!image.isNull());
            const QPoint p(image.width() / 2, image.height() / 2);
            QCOMPARE(image.pixelColor(p + QPoint(0, 80)), QColor(Qt::white));
            // A gap would read 255 and a double blend would read 63.
            for (int y = -2; y <= 2; ++y) {
                for (int x = -100; x <= 100; ++x) {
                    if (cut && std::abs(x) > 2 && std::abs(x) < 80)
                        continue;
                    const int red = qRed(image.pixel(p + QPoint(x, y)));
                    QVERIFY(std::abs(red - (cut && std::abs(x) <= 2 ? 255 : 127)) <= 2);
                }
            }
        };
        const QPoint away = (center * density).toPoint() + QPoint(90, 0);
        QCOMPARE(s.window.grabWindow().pixelColor(away), QColor(Qt::white));
        const auto tiles = [&] {
            QList<QSize> sizes;
            for (auto *item : s.canvas.findChildren<QQuickItem *>())
                if (QQmlProperty::read(item, "layer.enabled").toBool())
                    sizes.append(QQmlProperty::read(item, "layer.textureSize").toSize());
            return sizes;
        };
        if (density <= 2) {
            QCOMPARE(tiles().size(), 1);
            content->setPosition(center - QPointF(512, 128) * s.canvas.scale());
            QCOMPARE(s.window.grabWindow().pixelColor(away), QColor(Qt::white));
            QVERIFY(tiles().isEmpty());
        }
        scroll();
        check(false);
        QCOMPARE(tiles().size(), 4);
        s.canvas.setTool(Canvas::Eraser);
        s.canvas.setSegmentEraser(true);
        s.stroke(center, center);
        QCOMPARE(s.canvas.sheet().strokes.size(), 129);
        check(true);
        content->setPosition({});
        QCOMPARE(s.window.grabWindow().pixelColor(away), QColor(Qt::white));
        s.canvas.undo();
        scroll();
        check(false);
        for (int scale : {2, 4}) {
            s.canvas.setScale(scale / density);
            scroll();
            check(false);
            const int side = scale == 2 ? 256 : 512;
            QCOMPARE(tiles(), QList<QSize>(4, QSize(side, side)));
        }

        // The preview must leave the upper tiles as the selection moves down.
        s.canvas.setTool(Canvas::Select);
        s.stroke(center, center);
        const auto target = center + QPointF(0, 80 / density);
        s.tablet(QEvent::TabletPress, center, 0.5);
        s.tablet(QEvent::TabletMove, target, 0.5);
        const auto preview = s.window.grabWindow();
        QCOMPARE(preview.pixelColor((center * density).toPoint()), QColor(Qt::white));
        QVERIFY(std::abs(preview.pixelColor((target * density).toPoint()).red() - 127) <= 2);
        s.tablet(QEvent::TabletRelease, target, 0);
        QVERIFY(!s.window.grabWindow().isNull());
        QCOMPARE(tiles().size(), 2);
        s.canvas.undo();
        check(false);
        QCOMPARE(tiles().size(), 4);

        s.stroke(center, center);
        QVERIFY(s.canvas.beginRotation());
        s.canvas.previewRotation(90, false);
        const auto vertical = [&] {
            const auto frame = s.window.grabWindow();
            const QPoint p(frame.width() / 2, frame.height() / 2);
            QCOMPARE(frame.pixelColor(p + QPoint(70, 0)), QColor(Qt::white));
            for (int y = -100; y <= 100; ++y)
                for (int x = -2; x <= 2; ++x)
                    QVERIFY(std::abs(frame.pixelColor(p + QPoint(x, y)).red() - 127) <= 2);
        };
        vertical();
        s.canvas.cancelTransform();
        check(false);
        QVERIFY(s.canvas.rotateSelection(90).isEmpty());
        vertical();
        s.canvas.undo();
        check(false);
        s.canvas.redo();
        vertical();
        s.canvas.loadPage(s.canvas.sheet(), true);
        vertical();
    }

    void leavingDensePageKeepsNewContactIsolated()
    {
        Surface s;
        QVERIFY(showForCapture(s.window));
        if (s.window.rendererInterface()->graphicsApi() == QSGRendererInterface::Software)
            QSKIP("GPU ink comparison needs a graphics backend");
        Page page;
        page.background = QImage(1024, 1024, QImage::Format_RGB32);
        page.background.fill(Qt::white);
        for (int i = 1; i <= 128; ++i) {
            auto &stroke = page.strokes[i];
            stroke.color = Qt::red;
            stroke.appendExact({80, 90}, 5);
        }
        const auto pixel = [&](QPointF point) {
            const auto image = s.window.grabWindow();
            return image.pixelColor((s.canvas.mapToScene(point) * image.devicePixelRatio()).toPoint());
        };
        s.canvas.loadPage(page);
        QCOMPARE(pixel({80, 90}), QColor(Qt::red));
        QPointer<QQuickItem> previous;
        for (auto *item : s.canvas.childItems())
            if (QQmlProperty::read(item, "layer.enabled").toBool())
                previous = item;
        QVERIFY(previous);
        page.strokes.clear();
        s.canvas.setTool(Canvas::Highlighter);
        s.canvas.loadPage(page, true, true);
        s.tablet(QEvent::TabletPress, {110, 100}, 0.5);
        QTest::qWait(260);
        QVERIFY(s.canvas.writing());
        QCOMPARE(s.canvas.sheet().strokes.size(), 1);
        QVERIFY(previous && !previous->isVisible());
        QCOMPARE(pixel({80, 90}), QColor(Qt::white));
        const auto mark = pixel({110, 100});
        QVERIFY(mark != QColor(Qt::white));
        s.tablet(QEvent::TabletRelease, {110, 100}, 0);
        QTRY_VERIFY(!previous);
        QCOMPARE(pixel({110, 100}), mark);
        QCOMPARE(s.canvas.sheet().strokes.size(), 1);
        s.canvas.undo();
        QCOMPARE(pixel({110, 100}), QColor(Qt::white));
    }

    void firstContactAfterCaching()
    {
        if (!QGuiApplication::platformName().startsWith("wayland"))
            QSKIP("Wayland frame scheduling");
        Surface s;
        QVERIFY(showForCapture(s.window));
        UpdateRequests updates;
        s.window.installEventFilter(&updates);
        // Cross the cache threshold in one burst, before Qt synchronizes the layer.
        for (int i = 0; i < 130; ++i)
            s.stroke({10, 20}, {80, 20});
        QSignalSpy frame(&s.window, &QQuickWindow::frameSwapped);
        QVERIFY(frame.wait());
        QCoreApplication::sendPostedEvents(&s.window, QEvent::UpdateRequest);
        for (int i = 0; i < 2; ++i) {
            updates.requests = 0;
            frame.clear();
            const qreal y = 40 + 20 * i;
            s.stroke({10, y}, {80, y});
            // The first contact must not force an extra buffer while Wayland presents the cache.
            QCoreApplication::sendPostedEvents(&s.window, QEvent::UpdateRequest);
            QCOMPARE(updates.requests, 0);
            QTRY_VERIFY_WITH_TIMEOUT(!frame.isEmpty(), 300);
        }
        QCOMPARE(s.canvas.sheet().strokes.size(), 132);
    }

    void tabletUpdatesDuringSubmission()
    {
        if (!QGuiApplication::platformName().startsWith("wayland"))
            QSKIP("Wayland frame scheduling");
        Surface s;
        QVERIFY(showForCapture(s.window));
        QSignalSpy updates(&s.window, &QQuickWindow::afterAnimating);
        QEvent sync(QEvent::UpdateRequest);
        s.tablet(QEvent::TabletPress, {10, 40}, .5);
        QCoreApplication::sendEvent(&s.window, &sync);
        QCOMPARE(updates.size(), 1);
        // Deliver the next input before the GUI thread handles the completed frame.
        s.tablet(QEvent::TabletMove, {80, 40}, .7);
        s.tablet(QEvent::TabletRelease, {80, 40}, 0);
        QCoreApplication::sendEvent(&s.window, &sync);
        QCOMPARE(updates.size(), 1);
        QTRY_VERIFY_WITH_TIMEOUT(updates.size() > 1, 300);
        QCOMPARE(s.canvas.sheet().strokes.last().samples.last().point, QPointF(80, 40));
        s.stroke({10, 60}, {80, 60});
        QCOMPARE(s.canvas.sheet().strokes.size(), 2);
    }

    void tabletFrameIncludesTheNewestMove()
    {
        if (!QGuiApplication::platformName().startsWith("wayland"))
            QSKIP("Wayland frame scheduling");
        Surface s;
        QVERIFY(showForCapture(s.window));
        QSignalSpy updates(&s.window, &QQuickWindow::afterAnimating);
        QSignalSpy frames(&s.window, &QQuickWindow::afterFrameEnd);
        QEvent sync(QEvent::UpdateRequest);
        s.tablet(QEvent::TabletPress, {40, 80}, .5, 100);
        s.tablet(QEvent::TabletMove, {50, 80}, .6, 105);
        QCoreApplication::sendEvent(&s.window, &sync);
        QCOMPARE(updates.size(), 1);
        QTRY_VERIFY_WITH_TIMEOUT(!frames.isEmpty(), 300);
        QCoreApplication::sendPostedEvents(&s.canvas, QEvent::MetaCall);
        updates.clear();

        s.tablet(QEvent::TabletMove, {60, 80}, .6, 110);
        QCoreApplication::sendEvent(&s.window, &sync);
        QVERIFY(updates.isEmpty());
        s.tablet(QEvent::TabletMove, {70, 80}, .7, 115);
        s.tablet(QEvent::TabletRelease, {70, 80}, 0, 120);
        QTRY_VERIFY_WITH_TIMEOUT(!updates.isEmpty(), 300);
        QCOMPARE(s.canvas.sheet().strokes.last().samples.last().point, QPointF(70, 80));
    }

    void delayedTabletFrame()
    {
        if (!QGuiApplication::platformName().startsWith("wayland"))
            QSKIP("Wayland frame scheduling");
        Surface s;
        QVERIFY(showForCapture(s.window));
        UpdateRequests delay;
        delay.blockFirst = 1;
        s.window.installEventFilter(&delay);
        QSignalSpy frame(&s.window, &QQuickWindow::frameSwapped);
        s.stroke({10, 40}, {80, 40});
        QTRY_VERIFY_WITH_TIMEOUT(!frame.isEmpty(), 300);
        QVERIFY(delay.requests >= 2);
        QCOMPARE(s.canvas.sheet().strokes.size(), 1);
        frame.clear();
        s.stroke({10, 60}, {80, 60});
        QTRY_VERIFY_WITH_TIMEOUT(!frame.isEmpty(), 300);
        QCOMPARE(s.canvas.sheet().strokes.size(), 2);
    }

    void syncedTipDoesNotRetryAnErase()
    {
        if (!QGuiApplication::platformName().startsWith("wayland"))
            QSKIP("Wayland frame scheduling");
        Surface s;
        QVERIFY(showForCapture(s.window));
        s.stroke({10, 40}, {80, 40});
        // Sync the tip immediately, then hold the eraser's update past the tip deadline.
        QEvent sync(QEvent::UpdateRequest);
        QCoreApplication::sendEvent(&s.window, &sync);
        UpdateRequests hold;
        hold.blockFirst = 2;
        s.window.installEventFilter(&hold);
        s.canvas.setTool(Canvas::Eraser);
        s.stroke({40, 30}, {40, 50});
        QVERIFY(s.canvas.sheet().strokes.isEmpty());
        QTRY_VERIFY_WITH_TIMEOUT(hold.requests, 300);
        QTest::qWait(40);
        QCOMPARE(hold.requests, 1);
    }

    void denseInkRemainsVisibleAndEditable()
    {
        Surface s;
        QVERIFY(showForCapture(s.window));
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
        QCOMPARE(s.canvas.sheet().strokes.last().color, QColor(Qt::red));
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

    void cuttingCachedInkPreservesOverlapOrder()
    {
        Surface s;
        QVERIFY(showForCapture(s.window));
        if (s.window.rendererInterface()->graphicsApi() == QSGRendererInterface::Software)
            QSKIP("GPU ink comparison needs a graphics backend");
        Page page;
        page.background = QImage(1024, 1024, QImage::Format_RGB32);
        page.background.fill(Qt::white);
        for (int id = 1; id <= 128; ++id) {
            if (id != 64 && id != 65)
                page.strokes[id].appendExact({20, 200}, 2);
        }
        auto &line = page.strokes[64];
        line.color = Qt::blue;
        line.appendExact({30, 100}, 4);
        line.appendExact({240, 100}, 4);
        auto &dot = page.strokes[65];
        dot.color = Qt::red;
        dot.appendExact({190, 100}, 8);
        s.canvas.loadPage(page);
        s.canvas.setTool(Canvas::Pen);
        s.canvas.setInkColor(Qt::green);
        s.canvas.setWidthMm(2);
        for (int i = 0; i < 64; ++i)
            s.stroke({260, 100}, {310, 100});
        const auto check = [&](QColor center) {
            const auto image = s.window.grabWindow();
            const auto pixel = [&](int x) {
                return image.pixelColor((QPointF(x, 100) * image.devicePixelRatio()).toPoint());
            };
            QCOMPARE(pixel(100), center);
            QCOMPARE(pixel(145), QColor(Qt::blue));
            QCOMPARE(pixel(190), QColor(Qt::red));
            QCOMPARE(pixel(285), QColor(Qt::green));
        };
        check(Qt::blue);
        s.canvas.setTool(Canvas::Eraser);
        s.canvas.setSegmentEraser(true);
        s.stroke({100, 60}, {100, 140});
        QCOMPARE(s.canvas.sheet().strokes.size(), 193);
        check(Qt::white);
        QTest::qWait(260); // Allow the pending batch to join the cached layer.
        check(Qt::white);
        s.canvas.undo();
        check(Qt::blue);
    }

    void highlightSkipsUntouchedTiles()
    {
        std::atomic_int live = 0, lifted = 0, rebuilt = 0;
        Surface s;
        QVERIFY(showForCapture(s.window));
        connect(&s.window, &QQuickWindow::beforeSynchronizing, &s.window, [&] {
            const QRectF page(0, 0, 1024, 1024);
            Stroke stroke;
            stroke.color.setAlpha(61);
            stroke.appendExact({20, 20}, 8);
            StrokeNode node;
            node.sync(stroke, &s.window, page, true);
            stroke.appendExact({1000, 1000}, 8);
            node.sync(stroke, &s.window, page, true);
            live = node.firstChild()->childCount();
            node.sync(stroke, &s.window, page, false);
            lifted = node.firstChild()->childCount();
            StrokeNode fresh;
            fresh.sync(stroke, &s.window, page, false);
            rebuilt = fresh.firstChild()->childCount();
        }, Qt::ConnectionType(Qt::DirectConnection | Qt::SingleShotConnection));
        // Trigger synchronization even if the compositor has paused frame callbacks.
        QVERIFY(!s.window.grabWindow().isNull());
        // Four diagonal tiles and two neighbours at each of three crossings.
        QTRY_COMPARE(rebuilt.load(), 10);
        QCOMPARE(live.load(), 10);
        QCOMPARE(lifted.load(), 10);
    }

    void distantCanvasMarksUseBoundedTextures()
    {
        Surface s;
        QVERIFY(showForCapture(s.window));
        QRectF extent;
        int count = 0;
        QSize pixels;
        std::atomic_bool done = false;
        connect(&s.window, &QQuickWindow::beforeSynchronizing, &s.window, [&] {
            Stroke stroke;
            stroke.color.setAlpha(61);
            StrokeNode node;
            for (auto x : {-150000., -148000., 150000.}) {
                stroke.appendExact({x, -1000}, 8);
                node.sync(stroke, &s.window, canvasArea, true);
            }
            node.sync(stroke, &s.window, canvasArea, false);
            for (auto *tile = node.firstChild()->firstChild(); tile; tile = tile->nextSibling()) {
                extent |= static_cast<QSGImageNode *>(tile)->rect();
                ++count;
            }
            stroke.appendExact({0, 1000}, 8);
            stroke.object = {{"kind", "triangle"}, {"fill", true}};
            StrokeNode shape;
            shape.sync(stroke, &s.window, canvasArea, false);
            pixels = static_cast<QSGImageNode *>(shape.firstChild())->texture()->textureSize();
            done = true;
        }, Qt::ConnectionType(Qt::DirectConnection | Qt::SingleShotConnection));
        QVERIFY(!s.window.grabWindow().isNull());
        QTRY_VERIFY(done.load());
        QVERIFY(count <= 32 && extent.contains(QPointF(-150000, -1000)) && extent.contains(QPointF(150000, -1000)));
        QVERIFY(!pixels.isEmpty() && pixels.width() <= 4096);
    }

    void liveHighlightGrowsInStepsWithinThePage()
    {
        QList<QRectF> rects;
        std::atomic_bool done = false;
        Surface s;
        QVERIFY(showForCapture(s.window));
        connect(&s.window, &QQuickWindow::beforeSynchronizing, &s.window, [&] {
            Stroke stroke;
            stroke.color.setAlpha(61);
            StrokeNode node;
            for (int x : {40, 100, 198, 240}) {
                stroke.appendExact(QPointF(x, 40), 6);
                node.sync(stroke, &s.window, {0, 0, 250, 90}, true);
                rects.append(static_cast<QSGImageNode *>(node.firstChild()->firstChild())->rect());
            }
            done = true;
        }, Qt::ConnectionType(Qt::DirectConnection | Qt::SingleShotConnection));
        QVERIFY(!s.window.grabWindow().isNull());
        QTRY_VERIFY(done.load());
        const QRectF left(0, 0, 128, 90), full(0, 0, 250, 90);
        QCOMPARE(rects, QList<QRectF>({left, left, full, full}));
    }

    void shrinkingHighlightClearsThePreviousTile()
    {
        Surface s;
        QVERIFY(showForCapture(s.window));
        std::atomic_int before = 0, after = 0;
        connect(&s.window, &QQuickWindow::beforeSynchronizing, &s.window, [&] {
            Stroke stroke;
            stroke.color.setAlpha(61);
            stroke.appendExact({240, 120}, 24);
            StrokeNode node;
            node.sync(stroke, &s.window, {0, 0, 512, 256}, true);
            before = node.firstChild()->childCount();
            stroke.samples.last().radius = 4;
            node.sync(stroke, &s.window, {0, 0, 512, 256}, true);
            after = node.firstChild()->childCount();
        }, Qt::ConnectionType(Qt::DirectConnection | Qt::SingleShotConnection));
        s.canvas.setTool(Canvas::Highlighter);
        s.canvas.setWidthMm(10);
        s.canvas.setWritingOptions({{"highlighterPressure", true}});
        // The wide tip crosses x = 256. Reducing pressure leaves that tile empty.
        s.tablet(QEvent::TabletPress, {240, 120}, 1);
        const auto wide = s.window.grabWindow();
        QCOMPARE(before.load(), 2);
        QCOMPARE(after.load(), 1);
        s.tablet(QEvent::TabletMove, {240, 120}, 0.1);
        const auto narrow = s.window.grabWindow();
        QVERIFY(wide != narrow);
        s.tablet(QEvent::TabletRelease, {240, 120}, 0);
        QCOMPARE(s.window.grabWindow(), narrow);
        s.canvas.undo();
        s.canvas.redo();
        QCOMPARE(s.window.grabWindow(), narrow);
    }

    void incrementalHighlightMatchesRebuiltTiles()
    {
        Surface s;
        QVERIFY(showForCapture(s.window));
        s.canvas.setTool(Canvas::Highlighter);
        s.stroke({180, 50}, {180, 150});
        const auto under = s.window.grabWindow();

        // Grow the tiles to the left, then retrace the same stroke across the tile boundary.
        s.tablet(QEvent::TabletPress, {360, 100}, 0.4);
        for (int x : {330, 300, 270, 230, 190, 150, 110, 70, 40, 80, 120, 190, 230, 280, 330}) {
            s.tablet(QEvent::TabletMove, QPointF(x, 100), 0.4);
            QVERIFY(s.window.grabWindow() != under);
        }
        s.tablet(QEvent::TabletRelease, {330, 100}, 0);
        const auto incremental = s.window.grabWindow();
        s.canvas.undo();
        QCOMPARE(s.window.grabWindow(), under);
        s.canvas.redo();
        QCOMPARE(s.window.grabWindow(), incremental);
    }

    void translucentInkCompositesOncePerStroke()
    {
        Surface s;
        QVERIFY(showForCapture(s.window));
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

    void movingInkReachesTabletBeforeSettling()
    {
        Surface s;
        s.canvas.setTransformOrigin(QQuickItem::TopLeft);
        s.canvas.setScale(2);
        QVERIFY(showForCapture(s.window));
        if (s.window.rendererInterface()->graphicsApi() == QSGRendererInterface::Software)
            QSKIP("GPU ink comparison needs a graphics backend");
        const QPointF end(100.5, 80.5);
        auto tipColor = [&](const QImage &image) {
            const auto p = end * image.devicePixelRatio();
            return image.pixelColor(int(p.x()), int(p.y()));
        };
        const auto blank = tipColor(s.window.grabWindow());
        for (auto tool : {Canvas::Calligraphy, Canvas::Pen, Canvas::Highlighter}) {
            s.canvas.setTool(tool);
            s.canvas.setWidthMm(1.);
            s.tablet(QEvent::TabletPress, {80.5, 80.5}, 0.8, 100);
            s.tablet(QEvent::TabletMove, end, 0.8, 105);
            const auto &samples = s.canvas.sheet().strokes.last().samples;
            const auto live = tipColor(s.window.grabWindow());
            QCOMPARE(s.canvas.mapToScene(samples.last().point), end - QPointF(8, 0));
            QVERIFY(live != blank);
            s.tablet(QEvent::TabletRelease, {112, 60}, 0);
            QCOMPARE(s.canvas.mapToScene(samples.last().point), end);
            QCOMPARE(tipColor(s.window.grabWindow()), live);
            s.canvas.undo();
            QCOMPARE(tipColor(s.window.grabWindow()), blank);
        }
    }

    void incrementalVerticesMatchRebuiltInkAtChunkBoundaries_data()
    {
        QTest::addColumn<bool>("shape");
        QTest::newRow("pen") << false;
        QTest::newRow("outline") << true;
    }

    void incrementalVerticesMatchRebuiltInkAtChunkBoundaries()
    {
        QFETCH(bool, shape);
        const auto vertices = [](const StrokeNode &node) {
            QByteArray bytes;
            for (auto *child = node.firstChild(); child; child = child->nextSibling()) {
                const auto *g = static_cast<QSGGeometryNode *>(child)->geometry();
                const auto *data = static_cast<const char *>(g->vertexData());
                if (!g->indexCount())
                    bytes.append(data, g->vertexCount() * g->sizeOfVertex());
                for (int i = 0; i < g->indexCount(); ++i) {
                    const auto v = g->indexDataAsUShort()[i];
                    if (v >= g->vertexCount())
                        return QByteArray{};
                    bytes.append(data + v * g->sizeOfVertex(), g->sizeOfVertex());
                }
            }
            return bytes;
        };
        for (int count : {96, 97, 98, 384, 385, 386, 769}) {
            Stroke stroke;
            if (shape)
                stroke.object = {{"kind", "line"}};
            StrokeNode live, rebuilt;
            for (int i = 0; i < count; ++i) {
                stroke.appendExact({qreal(i), i % 2 ? 80. : 0.}, 1 + i % 5);
                live.sync(stroke, nullptr, {}, true);
            }
            const auto drawing = vertices(live);
            for (auto *child = live.firstChild(); child; child = child->nextSibling()) {
                const auto *g = static_cast<QSGGeometryNode *>(child)->geometry();
                QVERIFY(g->indexCount() > 2 * g->vertexCount());
            }
            live.sync(stroke, nullptr, {}, false);
            rebuilt.sync(stroke, nullptr, {}, false);
            // Shapes have one strip per segment. Sharp pen turns can use two.
            const auto data = vertices(live);
            const int points = shape ? 66 * count - 6 : 72 * count - 12;
            QCOMPARE(data.size(), points * qsizetype(sizeof(QSGGeometry::Point2D)));
            QCOMPARE(data, drawing);
            QCOMPARE(data, vertices(rebuilt));
            if (!shape) {
                const auto *corners = static_cast<QSGGeometryNode *>(rebuilt.firstChild())->geometry();
                QVERIFY(corners->indexCount() > 2 * corners->vertexCount());
                Stroke smooth;
                StrokeNode incremental, stored;
                QPointF contact;
                for (int i = 0; i < count; ++i) {
                    smooth.appendExact({qreal(i), 10. * std::sin(0.1 * i)}, 0.1 + i / 250.);
                    contact = smooth.samples.constLast().point + QPointF(2, 1);
                    incremental.sync(smooth, nullptr, {}, true, &contact);
                }
                auto lifted = smooth;
                lifted.appendExact(contact, smooth.samples.constLast().radius);
                StrokeNode preview;
                preview.sync(lifted, nullptr, {}, false);
                QCOMPARE(vertices(incremental), vertices(preview));
                incremental.sync(smooth, nullptr, {}, false);
                stored.sync(smooth, nullptr, {}, false);
                const auto *g = static_cast<QSGGeometryNode *>(stored.firstChild())->geometry();
                QVERIFY(g->indexCount() > 2 * g->vertexCount());
                QCOMPARE(vertices(incremental), vertices(stored));
            }
        }
    }

    void liveInkMatchesReleaseAndRedo()
    {
        Surface s;
        QVERIFY(showForCapture(s.window));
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
        const auto live = s.window.grabWindow();
        QVERIFY(live != blank);
        s.tablet(QEvent::TabletRelease, {235, 74}, 0);
        QCOMPARE(s.window.grabWindow(), live);
        s.canvas.undo();
        QCOMPARE(s.window.grabWindow(), blank);
        s.canvas.redo();
        QCOMPARE(s.window.grabWindow(), live);
    }

    void successiveStrokesMatchRebuiltInk()
    {
        Surface s;
        QVERIFY(showForCapture(s.window));
        if (s.window.rendererInterface()->graphicsApi() == QSGRendererInterface::Software)
            QSKIP("GPU ink comparison needs a graphics backend");
        const auto blank = s.window.grabWindow();
        s.canvas.setWidthMm(2);
        s.tablet(QEvent::TabletPress, {40, 60}, 0.3);
        // Cross two geometry chunks with sharp turns and pressure changes at the same point.
        for (int i = 1; i <= 200; ++i) {
            const QPointF p(40 + i, i % 2 ? 95 : 60);
            s.tablet(QEvent::TabletMove, p, 0.4);
            if (i % 16 == 0) {
                QVERIFY(s.window.grabWindow() != blank);
                s.tablet(QEvent::TabletMove, p, 0.9);
                QVERIFY(s.window.grabWindow() != blank);
            }
        }
        // Both the previous lift and the next contact reach the same frame.
        s.tablet(QEvent::TabletRelease, {240, 60}, 0);
        s.tablet(QEvent::TabletPress, {80, 40}, 0.7);
        s.tablet(QEvent::TabletMove, {80, 180}, 0.7);
        const auto live = s.window.grabWindow();
        s.tablet(QEvent::TabletRelease, {80, 180}, 0);
        const auto finished = s.window.grabWindow();
        s.canvas.undo();
        QVERIFY(s.window.grabWindow() != live);
        s.canvas.undo();
        QCOMPARE(s.window.grabWindow(), blank);
        s.canvas.redo();
        s.canvas.redo();
        QCOMPARE(s.window.grabWindow(), finished);
    }
};

QTEST_MAIN(CanvasTests)
#include "ink_tests.moc"
