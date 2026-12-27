#include "documents.h"
#include "sheet/pages/preview.h"
#include "sheet/writingsheet.h"
#include "playback/replay.h"

#include <QEventLoop>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QScreen>
#include <QStandardPaths>
#include <QTabletEvent>
#include <QTimer>
#include <QTemporaryDir>
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <numbers>
#include <vector>
#ifdef Q_OS_LINUX
#include <sys/resource.h>
#endif

#include "settings.h"

using Clock = std::chrono::steady_clock;
using Milliseconds = std::chrono::duration<double, std::milli>;

struct Benchmark : QObject {
    QPointingDevice pen{QStringLiteral("Benchmark pen"), 42, QInputDevice::DeviceType::Stylus,
                        QPointingDevice::PointerType::Pen,
                        QInputDevice::Capability::Position | QInputDevice::Capability::Pressure, 1, 1};
    std::vector<Clock::time_point> received, submitted;
    bool passed = true;
    QQuickWindow *host = nullptr;
    WritingSheet *ui = nullptr;
    bool nextPage = false;
    using Phases = std::array<Clock::time_point, 5>;
    struct Frame {
        size_t end;
        Phases phases;
        Clock::time_point update, animated, begin;
    };
    Frame rendering{};
    Clock::time_point updateRequest, afterAnimation;
    Clock::duration longestDispatch{};
    std::vector<Frame> trace;
    Clock::time_point dispatched, saved, savedBeforePress;

    bool eventFilter(QObject *, QEvent *event) override
    {
        if (event->type() == QEvent::UpdateRequest)
            updateRequest = Clock::now();
        return false;
    }

    void attach(QQuickWindow &window)
    {
        host = &window;
        window.setFlag(Qt::WindowDoesNotAcceptFocus);
        window.installEventFilter(this);
        QObject::connect(&window, &QQuickWindow::afterAnimating, &window, [this] {
            afterAnimation = Clock::now();
        });
        QObject::connect(&window, &QQuickWindow::beforeFrameBegin, &window, [this] {
            rendering.begin = Clock::now();
        }, Qt::DirectConnection);
        // Qt blocks the GUI thread during sync. Later inputs belong to a subsequent frame.
        QObject::connect(&window, &QQuickWindow::beforeSynchronizing, &window, [this] {
            rendering.phases[0] = Clock::now();
            rendering.end = received.size();
            rendering.update = updateRequest;
            rendering.animated = afterAnimation;
        }, Qt::DirectConnection);
        size_t i = 1;
        for (auto signal : {&QQuickWindow::afterSynchronizing, &QQuickWindow::beforeRendering,
                            &QQuickWindow::beforeRenderPassRecording, &QQuickWindow::afterRendering}) {
            QObject::connect(&window, signal, &window, [this, i] {
                rendering.phases[i] = Clock::now();
            }, Qt::DirectConnection);
            ++i;
        }
        QObject::connect(&window, &QQuickWindow::frameSwapped, &window, [this] {
            // Timestamp on the render thread, then record one latency per input on the GUI thread.
            QMetaObject::invokeMethod(host, [this, frame = rendering, at = Clock::now()] {
                if (frame.end > submitted.size())
                    trace.push_back(frame);
                submitted.resize(frame.end, at);
            }, Qt::QueuedConnection);
        }, Qt::DirectConnection);
        window.show();
    }

    bool sample(int stroke, int index, int points, int columns, int y)
    {
        auto &window = *host;
        const double t = points == 1 ? 0.5 : double(index) / (points - 1);
        const int waves = columns == 1 ? std::max(20, points / 20) : 1;
        const double wave = std::sin(2 * std::numbers::pi * t * waves);
        const double x = 40 + (stroke % columns + 0.9 * t) * 1200 / columns;
        const double row = y + 20 * (stroke / columns) + (columns == 1 ? 60 : 8) * wave;
        const auto offset = nextPage && !index ? ui->height() + 16 / ui->scale() : 0.;
        const auto pos = ui ? ui->mapToScene({x * ui->width() / 1280, row * 0.7 + offset})
                            : QPointF(x * window.width() / 1280, row * window.height() / 900);
        const auto type = index ? QEvent::TabletMove : QEvent::TabletPress;
        const double pressure = 0.2 + 0.75 * std::sin(std::numbers::pi * t);
        QTabletEvent event(type, &pen, pos, window.mapToGlobal(pos), pressure, 0, 0, 0, 0, 0,
                           Qt::NoModifier, index ? Qt::NoButton : Qt::LeftButton, Qt::LeftButton);
        event.ignore();
        if (ui && !index)
            savedBeforePress = saved;
        received.push_back(Clock::now());
        event.setTimestamp(std::chrono::duration_cast<std::chrono::milliseconds>(
                               received.back().time_since_epoch()).count());
        QCoreApplication::sendEvent(&window, &event);
        const auto sent = Clock::now();
        longestDispatch = std::max(longestDispatch, sent - received.back());
        if (ui && !index)
            dispatched = sent;
        if (!event.isAccepted() || index != points - 1)
            return event.isAccepted();

        // The lift settles the tip in the same frame as the final contact.
        QTabletEvent lift(QEvent::TabletRelease, &pen, pos, event.globalPosition(), 0, 0, 0, 0, 0, 0,
                          Qt::NoModifier, Qt::LeftButton, Qt::NoButton);
        lift.ignore();
        QCoreApplication::sendEvent(&window, &lift);
        return lift.isAccepted();
    }

    void report(const char *name, size_t first)
    {
        std::vector<double> latency;
        double maxGap = 0;
        Clock::duration maxInterval{};
        size_t worst = first;
        int frames = 0;
        auto previous = received[first];
        for (size_t i = first; i < received.size(); ++i) {
            if (i != first)
                maxInterval = std::max(maxInterval, received[i] - received[i - 1]);
            latency.push_back(Milliseconds(submitted[i] - received[i]).count());
            if (submitted[i] != previous) {
                ++frames;
                const auto gap = Milliseconds(submitted[i] - previous).count();
                if (gap > maxGap) {
                    maxGap = gap;
                    worst = i;
                }
                previous = submitted[i];
            }
        }
        const double press = latency[0], move = latency[1];
        std::sort(latency.begin(), latency.end());
        const size_t n = latency.size();
        const double p99 = latency[n - n / 100 - 1];
        // A single stalled press can fall outside the percentile of a whole stroke.
        const bool ok = frames && p99 <= 33.3 && maxGap <= 50 && (!ui || press <= 33.3);
        qInfo("%-12s inputs=%zu frames=%d first_press=%.3f first_move=%.3f p99=%.3f "
              "max=%.3f max_gap=%.3f %s", name, n, frames, press, move, p99,
              latency.back(), maxGap, ok ? "PASS" : "FAIL");
        qInfo("  sample_span=%.3f max_input_interval=%.3f longest_dispatch=%.3f DPR=%.2f",
              Milliseconds(received.back() - received[first]).count(), Milliseconds(maxInterval).count(),
              Milliseconds(longestDispatch).count(), host->devicePixelRatio());
        passed &= ok;
        const auto stage = [&](size_t sample) {
            return std::ranges::find_if(trace, [sample](const Frame &frame) { return frame.end > sample; });
        };
        const auto contact = stage(first), peak = stage(worst);
        if (contact == trace.end() || peak == trace.end()) {
            qCritical("Missing frame trace");
            passed = false;
            return;
        }
        if (!ok || maxGap > 33.3) {
            const auto &[sync, ready, render, pass, done] = peak->phases;
            const auto sinceInput = [&](Clock::time_point time) {
                return time < received[worst] ? -1. : Milliseconds(time - received[worst]).count();
            };
            qInfo("  samples_in_frame=%zu to_update=%.3f to_animated=%.3f to_begin=%.3f",
                  peak->end - worst, sinceInput(peak->update),
                  sinceInput(peak->animated), sinceInput(peak->begin));
            qInfo("  gap_sample=%zu input_interval=%.3f to_sync=%.3f sync=%.3f prepare=%.3f render=%.3f swap=%.3f",
                  worst - first + 1, worst == first ? 0. : Milliseconds(received[worst] - received[worst - 1]).count(),
                  Milliseconds(sync - received[worst]).count(), Milliseconds(ready - sync).count(),
                  Milliseconds(pass - ready).count(), Milliseconds(done - pass).count(),
                  Milliseconds(submitted[worst] - done).count());
        }
        if (ui) {
            const auto &phases = contact->phases;
            const auto &[sync, ready, render, pass, done] = phases;
            if (!std::ranges::is_sorted(phases) || sync < received[first] || done > submitted[first]) {
                qCritical("Missing render stage for first contact");
                passed = false;
                return;
            }
            const double age = savedBeforePress == Clock::time_point{} ? -1
                               : Milliseconds(received[first] - savedBeforePress).count();
            qInfo("  saved_ago=%.3f dispatch=%.3f to_sync=%.3f sync=%.3f to_render=%.3f "
                  "prepare=%.3f render=%.3f swap=%.3f", age,
                  Milliseconds(dispatched - received[first]).count(), Milliseconds(sync - received[first]).count(),
                  Milliseconds(ready - sync).count(), Milliseconds(render - ready).count(),
                  Milliseconds(pass - render).count(), Milliseconds(done - pass).count(),
                  Milliseconds(submitted[first] - done).count());
        }
    }

    bool write(const char *name, int strokes, int points, int columns, int y, bool seed = false)
    {
        trace.clear();
        longestDispatch = {};
        const auto first = received.size();
        const int count = strokes * points;
        received.reserve(first + count);
        submitted.reserve(first + count);
        int sent = 0;
        QEventLoop loop;
        QTimer timer;
        timer.setTimerType(Qt::PreciseTimer);
        QObject::connect(&timer, &QTimer::timeout, &loop, [&] {
            if (sent == count) {
                if (submitted.size() == received.size())
                    loop.quit();
                return;
            }
            do {
                if (!sample(sent / points, sent % points, points, columns, y)) {
                    loop.exit(1);
                    return;
                }
                ++sent;
            } while (seed && sent < count);
        });
        timer.start(5);
        QTimer::singleShot(10000, &loop, &QEventLoop::quit);
        if (loop.exec() || sent != count || submitted.size() != received.size()) {
            qCritical("Rejected input or missing frame (sent %d/%d, submitted %zu)", sent, count,
                      submitted.size() - first);
            return false;
        }
        if (name)
            report(name, first);
        return true;
    }

    bool checkRenderer() const
    {
        const auto api = host->rendererInterface()->graphicsApi();
        qInfo() << QGuiApplication::platformName() << "Qt Quick API" << api << host->size()
                << "DPR" << host->devicePixelRatio() << "screen Hz" << host->screen()->refreshRate();
        if (!QSGRendererInterface::isApiRhiBased(api) || api == QSGRendererInterface::Null) {
            qCritical("A GPU rendering backend is required");
            return false;
        }
        qInfo("200 Hz nominal, times in ms from dispatch to frameSwapped (queued for presentation). "
              "60 Hz targets: p99 <= 33.3, max gap <= 50.");
        return true;
    }

    bool shown(const char *action, Clock::time_point start, int limit, QList<double> &samples)
    {
        // Use the same sync fence as pen events. A frame already in flight cannot complete this sample.
        received.push_back(start);
        QEventLoop wait;
        QObject::connect(host, &QQuickWindow::frameSwapped, &wait, [&] {
            if (submitted.size() == received.size())
                wait.quit();
        }, Qt::QueuedConnection);
        QTimer::singleShot(5000, &wait, [&] { wait.exit(1); });
        host->update();
        if (wait.exec() || ui->readOnly() || !ui->isEnabled() || ui->sheet().background.isNull() ||
            !host->contentItem()->contains(ui->mapToScene({ui->width() / 2, 50}))) {
            qCritical() << "Missing writable frame" << action << ui->error();
            return false;
        }
        const double ms = Milliseconds(submitted.back() - start).count();
        samples.append(ms);
        qInfo("%s tab=%d page=%d %.3f ms %s", action, ui->tabIndex() + 1, ui->pageIndex() + 1, ms,
              ms <= limit ? "PASS" : "FAIL");
        passed &= ms <= limit;
        return true;
    }

    void memory(const char *phase)
    {
        const auto cache = PagePreview::cacheBytes(), history = ui->historyBytes();
        constexpr qsizetype limit = 256 * 1024 * 1024;
        const bool ok = cache <= limit && history <= limit;
        qInfo("%s decoded=%lld cached=%lld cache_bytes=%lld undo_bytes=%lld active_background_bytes=%lld %s",
              phase, qint64(PagePreview::decodedCount()), qint64(PagePreview::cacheCount()), qint64(cache),
              qint64(history), qint64(ui->sheet().background.sizeInBytes()), ok ? "PASS" : "FAIL");
        passed &= ok;
    }

    bool navigation(const QStringList &paths)
    {
        QList<double> opens, switches;
        for (const auto &path : paths) {
            const auto start = Clock::now();
            if (!ui->openDocument(path) || ui->pageCount() != 1000 || ui->pageIndex() != 500 ||
                ui->sheet().strokes.size() != 1 || !shown("open", start, 1000, opens)) {
                qCritical() << "Failed to open the middle page" << ui->error();
                return false;
            }
        }
        memory("opened");
        if (ui->tabs().size() != 10 || !write(nullptr, 1, 50, 1, 290) || !ui->save())
            return false;
        for (int i = 501; i < 521; ++i) {
            if (!ui->goTo(i))
                return false;
            QCoreApplication::processEvents();
        }
        if (!ui->goTo(500))
            return false;
        memory("navigated");
        for (int n = 0; n < 30; ++n) {
            const auto index = n % paths.size();
            const auto start = Clock::now();
            if (!ui->activateTab(index) || ui->filePath() != paths.at(index) || ui->pageIndex() != 500 ||
                !shown("switch", start, 100, switches))
                return false;
        }
        const auto summarize = [](const char *name, QList<double> &times) {
            std::ranges::sort(times);
            const int mid = times.size() / 2;
            qInfo("%s median=%.3f max=%.3f ms", name, (times[mid - 1] + times[mid]) / 2, times.last());
        };
        summarize("open", opens);
        summarize("switch", switches);
        memory("switched");
        for (int i = paths.size() - 1; i >= 0; --i)
            if (!ui->closeTab(i))
                return false;
        memory("closed");
        return passed;
    }

    bool dense(const QTemporaryDir &folder)
    {
        const auto path = folder.filePath("Dense.folio");
        {
            Page page = blankPage();
            for (int i = 0; i < 5000; ++i) {
                auto &stroke = page.strokes[(i + 1) * Page::idStride];
                stroke.samples.reserve(200);
                for (int j = 0; j < 200; ++j) {
                    const auto t = j / 199.;
                    stroke.appendExact({30 + i % 20 * 40 + 33 * t,
                        140 + i / 20 % 50 * 18 + 5 * std::sin(t * 2 * std::numbers::pi)}, .9, .5);
                }
            }
            Document::File file;
            QString reason;
            if (!Document::create(file, path, page, reason) || !Document::insert(file, 1, blankPage(), reason)) {
                qCritical() << reason;
                return false;
            }
        }
        auto *view = host->findChild<QQuickItem *>("pageView");
        if (!ui->openDocument(path) || !view || !view->setProperty("zoom", .5))
            return false;
        Measurements::settle(700);
        if (!checkRenderer())
            return false;
        qsizetype nextStrokes = 0;
        for (const auto tool : {Canvas::Pen, Canvas::Highlighter}) {
            ui->setTool(tool);
            qInfo() << "Dense tool" << tool;
            for (int pause : {65, 1000, 2000, 5000}) {
                for (bool cross : {false, true}) {
                    if (!ui->goTo(0) || !write(nullptr, 1, 1, 1, 100))
                        return false;
                    Measurements::settle(pause);
                    const auto label = QByteArray(cross ? "next-" : "same-") + QByteArray::number(pause);
                    qInfo() << "Before contact, modified" << ui->modified() << "saving" << ui->saving();
                    nextPage = cross;
                    const auto before = cross ? nextStrokes : ui->sheet().strokes.size();
                    if (!write(label.constData(), 1, 100, 1, 100) || ui->pageIndex() != int(cross)
                        || ui->sheet().strokes.size() != before + 1)
                        return false;
                    if (cross)
                        ++nextStrokes;
                    nextPage = false;
                    memory("dense");
                }
            }
        }
        return ui->save() && passed;
    }

    bool resumeUi(Clock::time_point started)
    {
        QTemporaryDir temp;
        QQmlApplicationEngine engine;
        engine.setInitialProperties({{"visible", false}});
        engine.loadFromModule("Folio", "Main");
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
        if (!window || !(ui = window->findChild<WritingSheet *>("ink"))) {
            qCritical("Cannot find the main writing sheet");
            return false;
        }
        window->setFlag(Qt::WindowTransparentForInput);
        const auto args = QCoreApplication::arguments();
        if (args.contains("--fixed")) {
            window->setMinimumSize({1180, 800});
            window->setMaximumSize({1180, 800});
            window->resize(1180, 800);
        }
        const auto presetIndex = args.indexOf("--preset");
        if (presetIndex >= 0 && !Measurements::preset(window, args.value(presetIndex + 1)))
            return false;
        attach(*window);
        const bool standalone = args.contains("--resume-documents") || args.contains("--documents");
        if (presetIndex >= 0 && args.value(presetIndex + 1) == "custom-max") {
            ui->setTool(Canvas::Highlighter);
            ui->setWidthMm(20.);
            if (ui->widthMm() != 20.)
                return false;
        }
        if (args.contains("--dense"))
            return temp.isValid() && dense(temp);
        if (args.contains("--settings") || args.contains("--settings-baseline")) {
            QList<double> times;
            if (!shown("startup", started, 1000, times) || !checkRenderer())
                return false;
            for (auto tool : {Canvas::Calligraphy, Canvas::Pen, Canvas::Highlighter}) {
                ui->setTool(tool);
                if (!write(nullptr, 1, 50, 1, 360) || !ui->save())
                    return false;
                Measurements::settle(250);
                const auto cpu = Measurements::cpuMs();
                if (!write("settings-ink", 1, 400, 1, 500))
                    return false;
                const auto end = Measurements::cpuMs();
                if (cpu < 0 || end <= cpu)
                    return false;
                qInfo("settings tool=%d cpu_ms=%.3f", int(tool), end - cpu);
                if (!ui->save())
                    return false;
            }
            const auto before = ui->sheet().strokes.size();
            return Measurements::dialogs(window, pen, args.contains("--settings-baseline")) &&
                   before == ui->sheet().strokes.size() && !ui->modified() && passed;
        }
        BackgroundJobs jobs;
        if (standalone) {
            QList<double> times;
            if (!temp.isValid() || !shown("startup", started, 1000, times) || !checkRenderer())
                return false;
            const auto paths = documents(temp, args.contains("--documents") || args.contains("--backup") ? 10 : 1);
            if (paths.isEmpty())
                return false;
            if (args.contains("--documents"))
                return navigation(paths);
            if (!ui->openDocument(paths.first()) || ui->pageIndex() != 500)
                return false;
            jobs.start(paths, temp.path());
        } else {
            if (!write(nullptr, 1, 240, 1, 290) || !checkRenderer())
                return false;
            if (!temp.isValid() || !ui->createLibrary(QUrl::fromLocalFile(temp.path()), "Benchmark")) {
                qCritical() << "Cannot create a temporary library" << ui->error();
                return false;
            }
        }
        QObject::connect(ui, &WritingSheet::statusChanged, window, [this] {
            saved = ui->modified() ? Clock::time_point{} : Clock::now();
        });
        qInfo("UI first_press target <= 33.3 ms. saved_ago is ms since autosave completed "
              "(-1 if pending). to_sync includes dispatch.");
        for (auto tool : {Canvas::Calligraphy, Canvas::Pen, Canvas::Highlighter}) {
            ui->setTool(tool);
            qInfo() << "Tool" << tool;
            // Every measured pause follows an edit, including the first one for each tool.
            if (!write(nullptr, 1, 100, 1, 500))
                return false;
            const auto pauses = standalone ? QList{1000, 2000, 5000, 5000, 2000, 1000}
                                           : QList{1000, 2000, 2000, 1000};
            for (int ms : pauses) {
                QEventLoop pause;
                QTimer::singleShot(ms, Qt::PreciseTimer, &pause, &QEventLoop::quit);
                pause.exec();
                const auto before = ui->sheet().strokes.size();
                const auto label = QByteArray("ui-") + QByteArray::number(ms / 1000) + 's';
                if (!jobs.ok || !ui->error().isEmpty() || !write(label.constData(), 1, 100, 1, 500)
                    || ui->sheet().strokes.size() != before + 1) {
                    qCritical() << "Failed to resume writing" << ui->error();
                    return false;
                }
            }
        }
        jobs.finish();
        if (!ui->save()) {
            qCritical() << ui->error();
            return false;
        }
        if (standalone)
            memory("resume");
        return passed && jobs.ok;
    }

    bool run()
    {
        QQuickWindow window;
        window.resize(1280, 900);
        window.setTitle(QStringLiteral("Folio ink benchmark"));
        attach(window);
        {
            Canvas warmup(window.contentItem());
            warmup.setSize(window.size());
            if (!write(nullptr, 1, 100, 1, 400))
                return false;
        }
        if (!checkRenderer())
            return false;
        enum Scenario { Long, Short, Resume, Highlight, Dense };
        QTemporaryDir temp;
        for (int seed : {0, 1000}) {
            qInfo("Starting strokes: %d", seed);
            for (auto scenario : {Long, Short, Resume, Highlight, Dense}) {
                if (scenario == Dense && !seed)
                    continue;
                WritingSheet canvas(window.contentItem());
                Replay replay;
                replay.setSource(&canvas);
                canvas.setTransformOrigin(QQuickItem::TopLeft);
                canvas.setScale(window.width() / canvas.implicitWidth());
                if (!temp.isValid() || !canvas.createLibrary(QUrl::fromLocalFile(temp.path()), "Benchmark")) {
                    qCritical() << "Cannot create a temporary library" << canvas.error();
                    return false;
                }
                if (seed && !write(nullptr, seed, scenario == Dense ? 200 : 20, 25, 50, true))
                    return false;
                if (scenario == Dense) {
                    // Cross the 1,024th stroke while writing over a dense page.
                    if (!write("dense-long", 1, 1200, 1, 450) ||
                        !write("dense-short", 40, 10, 10, 350))
                        return false;
                    // Split the first cached stroke and immediately resume writing.
                    const auto count = canvas.sheet().strokes.size();
                    canvas.setTool(Canvas::Eraser);
                    canvas.setProperty("segmentEraser", true);
                    if (!sample(0, 0, 1, 25, 50) || canvas.sheet().strokes.size() <= count) {
                        qCritical("Failed to split the seeded ink");
                        return false;
                    }
                    canvas.setTool(Canvas::Calligraphy);
                    if (!write("after-cut", 10, 10, 10, 350))
                        return false;
                    const auto start = canvas.mapFromScene({window.width() / 32., window.height() / 2.});
                    canvas.setGuide(Canvas::Ruler, start);
                    if (!write("ruler", 1, 200, 1, 450) || canvas.sheet().strokes.last().bounds.height() > 0.01)
                        return false;
                    const auto radius = std::clamp(window.width() * 0.26, 96., 480.) / canvas.scale();
                    const auto center = start + QPointF(radius, 0);
                    canvas.setGuide(Canvas::Protractor, center);
                    if (!write("protractor", 1, 200, 1, 450))
                        return false;
                    for (const auto &point : canvas.sheet().strokes.last().samples)
                        if (std::abs(QLineF(center, point.point).length() - radius) > 0.01)
                            return false;
                    const auto before = canvas.sheet().strokes.size();
                    canvas.setTool(Canvas::Laser);
                    if (!write("laser", 1, 200, 1, 450) || canvas.sheet().strokes.size() != before)
                        return false;
                } else if (scenario == Long || scenario == Highlight) {
                    if (scenario == Highlight)
                        canvas.setTool(Canvas::Highlighter);
                    if (!write(scenario == Long ? "long" : "highlighter", 1, 400, 1, 450))
                        return false;
                } else if (scenario == Short) {
                    if (!write("short", 40, 10, 10, 350))
                        return false;
                } else {
                    if (!write("before-pause", 1, 100, 1, 150))
                        return false;
                    for (int ms : {1000, 2000}) {
                        QEventLoop pause;
                        QTimer::singleShot(ms, Qt::PreciseTimer, &pause, &QEventLoop::quit);
                        pause.exec();
                        qInfo() << "Autosave on resume" << (canvas.saving() ? "in progress" : "finished");
                        if (!canvas.error().isEmpty()) {
                            qCritical() << canvas.error();
                            return false;
                        }
                        if (!write(ms == 1000 ? "resume-1s" : "resume-2s", 1, 200, 1, ms == 1000 ? 450 : 750))
                            return false;
                    }
                }
                if (!replay.available()) {
                    qCritical("No edits captured for replay");
                    return false;
                }
                if (!canvas.save()) {
                    qCritical() << canvas.error();
                    return false;
                }
            }
        }
        // Load a full A0 document before timing ink. Its paper upload is a separate cost.
        {
            WritingSheet canvas(window.contentItem());
            Replay replay;
            replay.setSource(&canvas);
            canvas.setTransformOrigin(QQuickItem::TopLeft);
            const auto started = Clock::now();
            const auto issue = canvas.setPaper({{"size", "a0"}, {"orientation", "portrait"},
                                                {"template", "ruled"}}, {});
            if (!issue.isEmpty() || !canvas.createLibrary(QUrl::fromLocalFile(temp.path()), "Large")) {
                qCritical() << issue << canvas.error();
                return false;
            }
            canvas.setScale(window.width() / canvas.implicitWidth());
            if (!write(nullptr, 1, 2, 25, 50))
                return false;
            qInfo("A0 creation, save and first frame %.1f ms", Milliseconds(submitted.back() - started).count());
            if (!write("a0-short", 40, 10, 10, 350))
                return false;
            QEventLoop pause;
            QTimer::singleShot(1000, Qt::PreciseTimer, &pause, &QEventLoop::quit);
            pause.exec();
            qInfo() << "A0 autosave on resume" << (canvas.saving() ? "in progress" : "finished");
            if (!write("a0-resume", 1, 200, 1, 450) || !canvas.save()) {
                qCritical() << canvas.error();
                return false;
            }
        }
        return passed;
    }
};

int main(int argc, char **argv)
{
    const auto started = Clock::now();
    QTemporaryDir storage;
    if (!storage.isValid())
        return EXIT_FAILURE;
#ifdef Q_OS_LINUX
    qputenv("XDG_DATA_HOME", storage.path().toUtf8());
    qputenv("XDG_CONFIG_HOME", storage.path().toUtf8());
#else
    QStandardPaths::setTestModeEnabled(true);
#endif
    QGuiApplication app(argc, argv);
    app.setOrganizationName("Folio Benchmarks");
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, storage.path());
    Canvas::configureSurface();
    const auto args = app.arguments();
    const bool ui = args.contains("--dense") || args.contains("--settings") || args.contains("--settings-baseline") || args.contains("--resume-ui") || args.contains("--resume-documents") || args.contains("--documents");
    const bool passed = ui ? Benchmark().resumeUi(started) : Benchmark().run();
#ifdef Q_OS_LINUX
    rusage usage{};
    if (getrusage(RUSAGE_SELF, &usage) == 0) {
        const auto seconds = [](timeval t) { return t.tv_sec + t.tv_usec / 1e6; };
        qInfo("Process CPU %.3f s, peak RSS %.1f MiB", seconds(usage.ru_utime) + seconds(usage.ru_stime),
              usage.ru_maxrss / 1024.);
    }
#endif
    return passed ? EXIT_SUCCESS : EXIT_FAILURE;
}
