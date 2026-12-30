#pragma once

#include "page/objects/objects.h"
#include "page/paper/paper.h"
#include "settings.h"
#include "sheet/writingsheet.h"

#include <QBuffer>
#include <QClipboard>
#include <QGuiApplication>
#include <QMimeData>
#include <QMouseEvent>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <numbers>
#include <utility>

namespace Measurements {
inline bool usesClipboard()
{
    const auto args = QCoreApplication::arguments();
    return args.contains("--editing") || args.contains("--soak") || args.contains("--clipboard");
}

inline void mouse(WritingSheet *ink, QEvent::Type type, QPointF point)
{
    auto *window = ink->window();
    const auto local = ink->mapToScene(point);
    QMouseEvent event(type, local, window->mapToGlobal(local),
                      type == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton,
                      type == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(window, &event);
}

inline Page groupPage(int count, bool distinct, bool mixed)
{
    auto page = blankPage();
    // Keep the M2 fixture for comparisons. Its grid repeats every 1,000 strokes.
    for (int i = 0; i < count; ++i) {
        auto &s = page.strokes[(i + 1) * Page::idStride];
        s.samples.reserve(200);
        const auto offset = distinct ? (i / 1000) * 0.76 : 0.;
        for (int j = 0; j < 200; ++j) {
            const auto t = j / 199.;
            const auto y = 140 + i / 20 % 50 * 18 + 5 * std::sin(t * 2 * std::numbers::pi) + offset;
            s.appendExact({30 + i % 20 * 40 + 33 * t, y}, 0.9, distinct ? 0.25 + 0.7 * t : 0.5);
        }
    }
    if (mixed) {
        QImage photo(2800, 1800, QImage::Format_RGB32);
        photo.fill(QColor("#93bea6"));
        QBuffer buffer;
        if (!buffer.open(QIODevice::WriteOnly) || !photo.save(&buffer, "PNG"))
            return {};
        const auto encoded = "data:image/png;base64," + QString::fromLatin1(buffer.data().toBase64());
        if (!makeObject(page.strokes[(count + 1) * Page::idStride],
                        {{"x", 190}, {"y", 500}, {"w", 1800}, {"h", 1100}, {"data", encoded}}) ||
            !makeObject(page.strokes[(count + 2) * Page::idStride],
                        {{"x", 230}, {"y", 580}, {"txt", "Bút và nét\nTiếng Việt"}, {"size", 50}, {"color", "#582c28"}}))
            return {};
    }
    return page;
}

inline bool editing(auto &meter, const QTemporaryDir &temp)
{
    using Clock = std::chrono::steady_clock;
    const auto ms = [](auto start) { return std::chrono::duration<double, std::milli>(Clock::now() - start).count(); };
    const auto args = QCoreApplication::arguments();
    const int n = args.value(args.indexOf("--editing") + 1).toInt();
    if (n != 1000 && n != 5000 && n != 10000) {
        qCritical("--editing requires 1000, 5000 or 10000 strokes");
        return false;
    }
    const bool mixed = args.contains("--mixed"), distinct = args.contains("--distinct");
    const int existing = args.contains("--partial") ? 1 : 0;
    const int objects = n + (mixed ? 2 : 0);
    const int limit = n == 1000 ? 100 : n == 5000 ? 250 : 500;
    const int selectLimit = n == 1000 ? 50 : n == 5000 ? 150 : 300;
    auto *ink = meter.ui;
    auto *view = meter.host->template findChild<QQuickItem *>("pageView");
    auto *bar = meter.host->template findChild<QQuickItem *>("selectionBar");
    const auto page = groupPage(n, distinct, mixed);
    auto target = blankPage();
    if (existing)
        target.strokes[Page::idStride].appendExact({60, 40}, 3);
    Document::File file;
    QString error;
    qInfo("GROUP n=%d samples=200 distinct=%d mixed=%d existing=%d", n, distinct, mixed, existing);
    if (page.strokes.size() != objects || !view || !bar ||
        !Document::create(file, temp.filePath("group.folio"), page, error) ||
        !Document::insert(file, 1, target, error) || !ink->openDocument(file.path)) {
        qCritical() << "Cannot prepare test group" << error << ink->error();
        return false;
    }
    ink->setTool(Canvas::Select);
    const auto zoom = std::min((view->height() - 24) / ink->height(), (view->width() - 24) / ink->width());
    view->setProperty("zoom", zoom);
    settle(700);
    qInfo() << "Group scale" << ink->scale() << "page pixels" << ink->size() * ink->scale();
    if (!qFuzzyCompare(ink->scale(), zoom))
        return false;
    QList<double> times;
    mouse(ink, QEvent::MouseButtonPress, {15, 110});
    mouse(ink, QEvent::MouseMove, {830, 1040});
    settle(60);
    auto start = Clock::now();
    mouse(ink, QEvent::MouseButtonRelease, {830, 1040});
    if (!meter.shown("select", start, selectLimit, times) || !ink->hasSelection() || !bar->isVisible())
        return false;
    start = Clock::now();
    if (!ink->copySelection()) {
        qCritical() << "Copy failed" << ink->error();
        return false;
    }
    auto *clipboard = QGuiApplication::clipboard();
    if (!clipboard->ownsClipboard() || !clipboard->mimeData()->hasFormat("image/png") ||
        clipboard->mimeData()->data("image/png").isEmpty() || ink->copiedSelection().size() != objects)
        return false;
    const auto copy = ms(start);
    qInfo("copy %.3f ms %s", copy, copy <= limit ? "PASS" : "FAIL");
    meter.passed &= copy <= limit;
    if (n == 10000) {
        const auto history = ink->historyBytes();
        start = Clock::now();
        const auto issue = ink->pasteAt({400, 500});
        if (issue.isEmpty() || ink->historyBytes() != history || ink->modified() ||
            !ink->hasSelection() || ink->sheet().strokes.size() != objects)
            return false;
        qInfo("refused %.3f ms %s", ms(start), qPrintable(issue));
    }
    if (!ink->goTo(1) || ink->sheet().strokes.size() != existing)
        return false;
    settle(350);
    start = Clock::now();
    if (const auto issue = ink->pasteAt({420, 500}); !issue.isEmpty()) {
        qCritical() << issue;
        return false;
    }
    qInfo("paste-api %.3f ms", ms(start));
    if (!meter.shown("paste", start, limit, times) || !ink->hasSelection() || !bar->isVisible() ||
        ink->sheet().strokes.size() != objects + existing || ink->canRotate() == mixed)
        return false;
    const auto pasted = ink->sheet().strokes;
    if (args.contains("--after-paste")) {
        for (auto tool : {Canvas::Calligraphy, Canvas::Pen, Canvas::Highlighter}) {
            ink->setTool(tool);
            qInfo() << "Tool" << tool;
            if (!meter.write("after-paste", 1, 100, 1, 310) || ink->sheet().strokes.size() != objects + existing + 1)
                return false;
            ink->undo();
            if (tool != Canvas::Highlighter) {
                ink->undo();
                start = Clock::now();
                if (ink->sheet().strokes.size() != existing || !ink->pasteAt({420, 500}).isEmpty() ||
                    !meter.shown("repaste", start, limit, times))
                    return false;
            }
        }
    }
    if (!ink->save())
        return false;
    Document::File disk;
    Page stored;
    if (!Document::open(disk, file.path, error) || !Document::load(disk, 1, stored, error) ||
        stored.strokes.size() != objects + existing)
        return false;
    const auto delta = std::next(pasted.cbegin(), existing)->samples.first().point - page.strokes.first().samples.first().point;
    auto before = page.strokes.cbegin();
    for (auto it = std::next(stored.strokes.cbegin(), existing); it != stored.strokes.cend(); ++it) {
        const auto &s = *it;
        if (s.color != before->color || s.samples.size() != before->samples.size() ||
            s.picture != before->picture || s.object["txt"] != before->object["txt"])
            return false;
        for (int i = 0; i < s.samples.size(); ++i) {
            const auto &v = s.samples[i], &u = before->samples[i];
            if (v.pressure != u.pressure || v.radius != u.radius || v.point != u.point + delta)
                return false;
        }
        ++before;
    }
    qInfo("reopened %d objects, %d samples verified", objects, n * 200);
    if (args.contains("--after-paste"))
        return true;
    const auto pivot = ink->selectionRect().center();
    const QPointF movement(12, 48);
    const auto matches = [&](bool moved, bool rotated) {
        QTransform turn;
        const auto center = pivot + movement;
        turn.translate(center.x(), center.y());
        turn.rotate(rotated ? 3. : 0.);
        turn.translate(-center.x(), -center.y());
        const auto &result = ink->sheet().strokes;
        if (result.size() != pasted.size())
            return false;
        for (const auto &[id, original] : pasted.asKeyValueRange()) {
            const auto it = result.constFind(id);
            if (it == result.cend() || it->samples.size() != original.samples.size() ||
                it->color != original.color || it->picture != original.picture)
                return false;
            const bool stationary = existing && id == Page::idStride;
            const auto shift = moved && !stationary ? movement : QPointF{};
            if (original.samples.isEmpty() && it->bounds != original.bounds.translated(shift))
                return false;
            for (qsizetype i = 0; i < original.samples.size(); ++i) {
                const auto &a = original.samples[i], &b = it->samples[i];
                const auto point = stationary ? a.point : turn.map(a.point + shift);
                if ((point - b.point).manhattanLength() > 1e-7 || a.pressure != b.pressure || a.radius != b.radius)
                    return false;
            }
        }
        return true;
    };
    for (bool rotation : {false, true}) {
        if (rotation && mixed)
            break;
        settle(180);
        if (rotation) {
            if (!ink->beginRotation())
                return false;
        } else {
            mouse(ink, QEvent::MouseButtonPress, pivot);
        }
        if (!ink->writing())
            return false;
        const auto motion = [&](int index, auto) {
            const auto t = (index + 1) / 200.;
            meter.received.push_back(Clock::now());
            if (rotation)
                ink->previewRotation(t * 3., false);
            else
                mouse(ink, QEvent::MouseMove, pivot + movement * t);
            const auto dispatched = Clock::now();
            if (!index)
                meter.dispatched = dispatched;
            meter.longestDispatch = std::max(meter.longestDispatch, dispatched - meter.received.back());
            return ink->writing();
        };
        if (!meter.stream(rotation ? "turn" : "drag", 1, 200, false, true, motion))
            return false;
        start = Clock::now();
        if (rotation) {
            if (!ink->rotateSelection(3.).isEmpty())
                return false;
        } else {
            mouse(ink, QEvent::MouseButtonRelease, pivot + movement);
        }
        qInfo("release-api %.3f ms", ms(start));
        if (!meter.shown(rotation ? "turned" : "moved", start, limit, times) || ink->writing() ||
            !bar->isVisible() || !ink->hasSelection() || !ink->modified() || !matches(true, rotation))
            return false;
    }
    meter.memory("editing");
    if (!ink->save() || !Document::open(disk, file.path, error) || !Document::load(disk, 1, stored, error))
        return false;
    const auto &result = ink->sheet().strokes;
    if (stored.strokes.size() != objects + existing || !ink->canUndo() ||
        (existing && stored.strokes.first().samples.first().point != QPointF(60, 40)))
        return false;
    for (const auto &[id, s] : result.asKeyValueRange()) {
        const auto it = stored.strokes.constFind(id);
        if (it == stored.strokes.cend() || it->samples.size() != s.samples.size() || it->picture != s.picture)
            return false;
        for (qsizetype i = 0; i < s.samples.size(); ++i) {
            const auto &a = s.samples[i], &b = it->samples[i];
            if (a.point != b.point || a.pressure != b.pressure || a.radius != b.radius)
                return false;
        }
    }
    ink->undo();
    if (!ink->canRedo() || !matches(!mixed, false))
        return false;
    ink->redo();
    if (!matches(true, !mixed) || !ink->save())
        return false;
    qInfo("Verified final coordinates, pressure, width and undo/redo for %d objects", objects);
    return true;
}
}
