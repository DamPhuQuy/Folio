#include "sheet/writingsheet.h"
#include "playback/replay.h"

#include <QEventLoop>
#include <QGuiApplication>
#include <QQuickWindow>
#include <QScreen>
#include <QTabletEvent>
#include <QTimer>
#include <QTemporaryDir>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <numbers>
#include <vector>
#ifdef Q_OS_LINUX
#include <sys/resource.h>
#endif

using Clock = std::chrono::steady_clock;
using Milliseconds = std::chrono::duration<double, std::milli>;

struct Benchmark {
    QPointingDevice pen{QStringLiteral("Benchmark pen"), 42, QInputDevice::DeviceType::Stylus,
                        QPointingDevice::PointerType::Pen,
                        QInputDevice::Capability::Position | QInputDevice::Capability::Pressure, 1, 1};
    std::vector<Clock::time_point> received, submitted;
    size_t synced = 0;
    bool passed = true;
    QQuickWindow window;

    Benchmark()
    {
        window.resize(1280, 900);
        window.setFlag(Qt::WindowDoesNotAcceptFocus);
        window.setTitle(QStringLiteral("Folio ink benchmark"));
        // Qt blocks the GUI thread during sync. Later inputs belong to a subsequent frame.
        QObject::connect(&window, &QQuickWindow::beforeSynchronizing, &window, [this] {
            synced = received.size();
        }, Qt::DirectConnection);
        QObject::connect(&window, &QQuickWindow::frameSwapped, &window, [this] {
            // Timestamp on the render thread, then record one latency per input on the GUI thread.
            QMetaObject::invokeMethod(&window, [this, n = synced, at = Clock::now()] {
                submitted.resize(n, at);
            }, Qt::QueuedConnection);
        }, Qt::DirectConnection);
        window.show();
    }

    bool sample(int stroke, int index, int points, int columns, int y)
    {
        const double t = points == 1 ? 0.5 : double(index) / (points - 1);
        const int waves = columns == 1 ? std::max(20, points / 20) : 1;
        const double wave = std::sin(2 * std::numbers::pi * t * waves);
        const double x = 40 + (stroke % columns + 0.9 * t) * 1200 / columns;
        const double row = y + 20 * (stroke / columns) + (columns == 1 ? 60 : 8) * wave;
        const QPointF pos(x * window.width() / 1280, row * window.height() / 900);
        const auto type = index ? QEvent::TabletMove : QEvent::TabletPress;
        const double pressure = 0.2 + 0.75 * std::sin(std::numbers::pi * t);
        QTabletEvent event(type, &pen, pos, window.mapToGlobal(pos), pressure, 0, 0, 0, 0, 0,
                           Qt::NoModifier, index ? Qt::NoButton : Qt::LeftButton, Qt::LeftButton);
        event.ignore();
        received.push_back(Clock::now());
        event.setTimestamp(std::chrono::duration_cast<std::chrono::milliseconds>(
                               received.back().time_since_epoch()).count());
        QCoreApplication::sendEvent(&window, &event);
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
        int frames = 0;
        auto previous = received[first];
        for (size_t i = first; i < received.size(); ++i) {
            latency.push_back(Milliseconds(submitted[i] - received[i]).count());
            if (submitted[i] != previous) {
                ++frames;
                maxGap = std::max(maxGap, Milliseconds(submitted[i] - previous).count());
                previous = submitted[i];
            }
        }
        const double press = latency[0], move = latency[1];
        std::sort(latency.begin(), latency.end());
        const size_t n = latency.size();
        const double p99 = latency[n - n / 100 - 1];
        const bool ok = frames && p99 <= 33.3 && maxGap <= 50;
        qInfo("%-12s inputs=%zu frames=%d first_press=%.3f first_move=%.3f p99=%.3f "
              "max=%.3f max_gap=%.3f %s", name, n, frames, press, move, p99,
              latency.back(), maxGap, ok ? "PASS" : "FAIL");
        passed &= ok;
    }

    bool write(const char *name, int strokes, int points, int columns, int y, bool seed = false)
    {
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

    bool run()
    {
        {
            Canvas warmup(window.contentItem());
            warmup.setSize(window.size());
            if (!write(nullptr, 1, 100, 1, 400))
                return false;
        }
        const auto api = window.rendererInterface()->graphicsApi();
        qInfo() << "Qt Quick API" << api << window.size() << "screen Hz" << window.screen()->refreshRate();
        if (!QSGRendererInterface::isApiRhiBased(api) || api == QSGRendererInterface::Null) {
            qCritical("A GPU rendering backend is required");
            return false;
        }
        qInfo("200 Hz nominal, times in ms from dispatch to frameSwapped (queued for presentation). "
              "60 Hz targets: p99 <= 33.3, max gap <= 50.");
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
    QGuiApplication app(argc, argv);
    Canvas::configureSurface();
    const bool passed = Benchmark().run();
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
