#pragma once

#include "editing.h"
#include "sharing/output/batch.h"

#include <QFileInfo>
#include <QThreadPool>
#include <QtConcurrentRun>
#include <array>

namespace Measurements {
inline bool samePage(const QMap<int, Stroke> &expected, const QMap<int, Stroke> &actual)
{
    if (actual.size() != expected.size())
        return false;
    for (const auto &[id, a] : expected.asKeyValueRange()) {
        const auto b = actual.constFind(id);
        if (b == actual.cend() || b->color != a.color || b->samples.size() != a.samples.size() ||
            b->object["txt"] != a.object["txt"] || b->object["frame"] != a.object["frame"] ||
            b->picture != a.picture || b->bounds != a.bounds)
            return false;
        for (int j = 0; j < a.samples.size(); ++j) {
            const auto &p = a.samples[j], &q = b->samples[j];
            if (p.point != q.point || p.pressure != q.pressure || p.radius != q.radius)
                return false;
        }
    }
    return true;
}

inline bool soak(auto &meter, const QTemporaryDir &folder)
{
    using Clock = std::chrono::steady_clock;
    const auto args = QCoreApplication::arguments();
    const int seconds = args.contains("--seconds") ? args.value(args.indexOf("--seconds") + 1).toInt() : 1800;
    if (seconds <= 0) {
        qCritical("--seconds must be positive");
        return false;
    }
    auto *ink = meter.ui;
    constexpr int count = 10;
    std::array<QMap<int, Stroke>, count> expected;
    QStringList paths;
    QString error;
    const auto blank = blankPage();
    if (!memory("before", 0))
        return false;
    for (int i = 0; i < count; ++i) {
        Document::File file;
        const auto path = folder.filePath(QString("Soak-%1.folio").arg(i));
        if (!Document::create(file, path, blank, error) || !ink->openDocument(path)) {
            qCritical() << "Cannot open soak tab" << error << ink->error();
            return false;
        }
        paths << file.path;
    }
    if (ink->tabPaths() != paths)
        return false;
    // Match Exporter so successive PDF jobs reuse the same low-priority worker.
    QThreadPool exports;
    exports.setMaxThreadCount(1);
    exports.setThreadPriority(QThread::LowPriority);
    const auto start = Clock::now();
    const auto elapsed = [&] { return std::chrono::duration<double>(Clock::now() - start).count(); };
    int cycle = 0, cuts = 0, erased = 0;
    constexpr std::array tools{Canvas::Calligraphy, Canvas::Pen, Canvas::Highlighter};
    while (elapsed() < seconds) {
        const int source = cycle % count, target = (source + 1) % count;
        if (!ink->activateTab(source) || ink->filePath() != paths[source] ||
            !samePage(expected[source], ink->sheet().strokes)) {
            qCritical() << "Unexpected tab contents" << cycle << ink->error();
            return false;
        }
        ink->setTool(Canvas::Eraser);
        ink->setSegmentEraser(false);
        settle(100);
        // Bound the live document while exercising real eraser input and accumulating history.
        int text = 0;
        for (const auto &[id, s] : std::as_const(expected[source]).asKeyValueRange()) {
            if (s.isText()) {
                text = id;
            } else {
                const auto point = s.samples.first().point;
                mouse(ink, QEvent::MouseButtonPress, point);
                mouse(ink, QEvent::MouseButtonRelease, point);
                ++erased;
            }
        }
        if (ink->sheet().strokes.size() != (text ? 1 : 0)) {
            qCritical("Eraser failed in cycle %d", cycle);
            return false;
        }
        const QJsonObject style{{"txt", QString("Tiếng Việt %1").arg(cycle)}, {"size", 42}, {"frameWidth", 360}};
        if (const auto issue = ink->putText(text, {55, 55}, style); !issue.isEmpty()) {
            qCritical() << "Text edit failed" << issue;
            return false;
        }
        ink->setTool(tools[cycle % tools.size()]);
        // Read a different saved tab, concurrently with input on the active sheet.
        auto pdf = QtConcurrent::run(&exports, [path = paths[(source + 5) % count], directory = folder.path()] {
            Output::Batch job;
            job.sources = Output::collect({path});
            job.destination = directory;
            job.collision = Output::Replace;
            return Output::run(job);
        });
        const bool wrote = meter.write("soak-ink", 1, 64, 1, 310);
        const auto result = pdf.result();
        if (!wrote || ink->sheet().strokes.size() != 2 || !result.errors.isEmpty() ||
            result.written.size() != 1 || QFileInfo(result.written.first()).size() <= 0) {
            qCritical() << "Writing or PDF failed" << cycle << result.errors << result.written << ink->error();
            return false;
        }
        ink->setTool(Canvas::Select);
        mouse(ink, QEvent::MouseButtonPress, {12, 135});
        mouse(ink, QEvent::MouseMove, {815, 300});
        mouse(ink, QEvent::MouseButtonRelease, {815, 300});
        const bool cut = cycle % 2;
        if (!ink->canRotate() || !(cut ? ink->cutSelection() : ink->copySelection()) ||
            ink->copiedSelection().size() != 1 || ink->sheet().strokes.size() != (cut ? 1 : 2)) {
            qCritical() << "Copy or cut failed" << cycle << ink->error();
            return false;
        }
        cuts += cut;
        expected[source] = ink->sheet().strokes;
        if (!ink->activateTab(target) || ink->filePath() != paths[target] ||
            !samePage(expected[target], ink->sheet().strokes) || !ink->pasteAt({420, 430}).isEmpty() ||
            !ink->rotateSelection(8).isEmpty() || !ink->resizeSelection(0.92).isEmpty()) {
            qCritical() << "Transfer failed" << cycle << ink->error();
            return false;
        }
        expected[target] = ink->sheet().strokes;
        ink->undo();
        if (!ink->canRedo() || samePage(expected[target], ink->sheet().strokes))
            return false;
        ink->redo();
        if (!samePage(expected[target], ink->sheet().strokes) || !ink->modified())
            return false;
        for (int i = 0; ink->modified() && i < 60; ++i)
            settle(50);
        if (ink->modified() || !ink->error().isEmpty() || !memory("working", ++cycle)) {
            qCritical() << "Autosave failed" << cycle << ink->error();
            return false;
        }
        meter.memory("active");
        qInfo("soak t=%.3f cpu_ms=%.3f cycles=%d cuts=%d erased=%d pdf=%d autosaves=%d",
              elapsed(), cpuMs(), cycle, cuts, erased, cycle, cycle);
    }
    QGuiApplication::clipboard()->clear();
    for (int i = count - 1; i >= 0; --i)
        if (!ink->closeTab(i))
            return false;
    for (int i = 0; i < count; ++i)
        if (!ink->openDocument(paths[i]) || !samePage(expected[i], ink->sheet().strokes) ||
            !ink->closeTab(ink->tabIndex())) {
            qCritical() << "Reopen failed" << i << ink->error();
            return false;
        }
    qInfo("soak verified all %d files after close and reopen", count);
    for (int i = 0; i < 4; ++i) {
        settle(i ? 2000 : 200);
        meter.memory("released");
        if (!memory("released", i) || ink->historyBytes())
            return false;
    }
    return cycle > 0;
}
}
