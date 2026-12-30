#pragma once

#include <QCoreApplication>
#include <QQuickWindow>

#ifdef FOLIO_WAYLAND_PRESENTATION
#include "settings.h"
#include "qwayland-presentation-time.h"
#include <QtGui/qpa/qplatformwindow_p.h>
#include <QWaylandClientExtension>
#include <algorithm>
#include <chrono>
#include <deque>
#include <mutex>
#include <optional>
#include <vector>
#endif

namespace Measurements {
#ifdef FOLIO_WAYLAND_PRESENTATION
class Presentation {
    using Clock = std::chrono::steady_clock;
    using Time = Clock::time_point;
    using Ms = std::chrono::milliseconds;

    struct Protocol : QWaylandClientExtensionTemplate<Protocol>, QtWayland::wp_presentation {
        unsigned clockId = UINT32_MAX;
        Protocol() : QWaylandClientExtensionTemplate(1) { initialize(); }
        ~Protocol() override { if (isInitialized()) destroy(); }
        void wp_presentation_clock_id(uint32_t id) override { clockId = id; }
    };

    struct Frame : QtWayland::wp_presentation_feedback {
        size_t end;
        Time shown{};
        bool discarded = false;

        ~Frame() override { wp_presentation_feedback_destroy(object()); }
        void wp_presentation_feedback_discarded() override { discarded = true; }
        void wp_presentation_feedback_presented(uint32_t high, uint32_t low, uint32_t ns,
                                                uint32_t, uint32_t, uint32_t, uint32_t) override
        {
            shown = Time(std::chrono::seconds((quint64(high) << 32) | low) + std::chrono::nanoseconds(ns));
        }
    };

    struct Trial {
        QByteArray name;
        size_t first, end;
        int points;
        Time due;
        Ms period;
        int submissions;
    };
    std::optional<Protocol> protocol;
    std::mutex mutex;
    std::deque<Frame> frames;
    std::vector<Trial> trials;

    bool report(const Trial &trial) const
    {
        std::vector<double> latency;
        const auto ms = [](auto duration) { return std::chrono::duration<double, std::milli>(duration).count(); };
        auto previous = trial.due;
        size_t submitted = trial.first, seen = trial.first;
        int presented = 0, discarded = 0;
        double gap = 0, press = 0;
        auto it = std::ranges::upper_bound(frames, trial.first, {}, &Frame::end);
        for (; it != frames.end() && it->end <= trial.end; ++it) {
            const auto &frame = *it;
            // Only the first submission for each group of new contacts counts as a Qt update.
            if (frame.end > submitted) {
                presented += frame.shown != Time{};
                discarded += frame.discarded;
                submitted = frame.end;
            }
            // A later presented frame can carry ink from an earlier discarded submission.
            if (frame.shown == Time{} || frame.end <= seen)
                continue;
            gap = std::max(gap, ms(frame.shown - previous));
            previous = frame.shown;
            while (seen < frame.end) {
                const auto index = int(seen++ - trial.first);
                latency.push_back(ms(frame.shown - (trial.due + trial.period * index)));
                if (index % trial.points == 0)
                    press = std::max(press, latency.back());
            }
        }
        const auto n = latency.size();
        if (QCoreApplication::arguments().contains("--samples")) {
            QByteArray samples;
            for (const auto ms : latency)
                samples += ' ' + QByteArray::number(qRound64(ms * 1000));
            qInfo("presented_us %s scheduled_to_present%s", trial.name.constData(), samples.constData());
        }
        std::ranges::sort(latency);
        if (!n || seen != trial.end || presented + discarded != trial.submissions || latency.front() < 0) {
            qCritical("presentation %s submissions=%d presented=%d discarded=%d missing=%zu INCOMPLETE",
                      trial.name.constData(), trial.submissions, presented, discarded, trial.end - seen);
            return false;
        }
        qInfo("presentation %s samples=%zu presented=%d discarded=%d missing=0 "
              "p99_present=%.3f max_press_present=%.3f max_gap_present=%.3f "
              "median_present=%.3f p95_present=%.3f max_present=%.3f",
              trial.name.constData(), n, presented, discarded, latency[n - n / 100 - 1], press, gap,
              (latency[(n - 1) / 2] + latency[n / 2]) / 2, latency[n - n / 20 - 1], latency.back());
        return true;
    }

public:
    bool attach(QQuickWindow &window, const size_t &end)
    {
        if (!QCoreApplication::arguments().contains("--presentation"))
            return true;
        if (!QGuiApplication::platformName().startsWith("wayland") || !protocol.emplace().isActive()) {
            qCritical("--presentation requires a Wayland compositor with wp_presentation");
            return false;
        }
        QObject::connect(&window, &QQuickWindow::afterRendering, &window, [this, &window, &end] {
            const auto *native = window.nativeInterface<QNativeInterface::Private::QWaylandWindow>();
            if (!native || !native->surface())
                return;
            std::scoped_lock lock(mutex);
            auto &frame = frames.emplace_back();
            frame.end = end;
            frame.init(protocol->feedback(native->surface()));
        }, Qt::DirectConnection);
        return true;
    }

    void record(const char *name, size_t first, size_t end, int points, Time due, Ms period, int submissions)
    {
        if (protocol)
            trials.push_back({name, first, end, points, due, period, submissions});
    }

    bool finish()
    {
        if (!protocol)
            return true;
        // Drain callbacks once, while the window still exists, without adding pauses between strokes.
        settle(150);
        timespec now{};
        if (protocol->clockId != CLOCK_MONOTONIC || clock_gettime(CLOCK_MONOTONIC, &now) ||
            std::chrono::abs(Clock::now().time_since_epoch() - std::chrono::seconds(now.tv_sec) -
                             std::chrono::nanoseconds(now.tv_nsec)) > Ms(1)) {
            qCritical("Incompatible Wayland presentation clock");
            return false;
        }
        std::scoped_lock lock(mutex);
        bool complete = true;
        for (const auto &trial : trials)
            complete &= report(trial);
        return complete;
    }
};
#else
struct Presentation {
    bool attach(QQuickWindow &, const size_t &)
    {
        if (!QCoreApplication::arguments().contains("--presentation"))
            return true;
        qCritical("Built without Wayland presentation support");
        return false;
    }
    void record(auto...) {}
    bool finish() { return true; }
};
#endif
}
