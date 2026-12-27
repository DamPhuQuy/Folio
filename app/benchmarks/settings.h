#pragma once

#include "canvas/canvas.h"
#include <QEventLoop>
#include <QTabletEvent>
#include <QFile>
#include <QQuickWindow>
#include <QTimer>
#include <ctime>
#ifdef Q_OS_LINUX
#include <unistd.h>
#elif defined(Q_OS_WIN)
#include <qt_windows.h>
#include <psapi.h>
#elif defined(Q_OS_MACOS)
#include <mach/mach.h>
#endif

namespace Measurements {
inline double cpuMs()
{
#ifdef Q_OS_WIN
    FILETIME creation, exit, kernel, user;
    if (!GetProcessTimes(GetCurrentProcess(), &creation, &exit, &kernel, &user))
        return -1;
    auto elapsed = [](FILETIME time) {
        return ((quint64(time.dwHighDateTime) << 32) | time.dwLowDateTime) / 10000.;
    };
    return elapsed(kernel) + elapsed(user);
#else
    return 1000. * std::clock() / CLOCKS_PER_SEC;
#endif
}

inline void settle(int ms)
{
    QEventLoop loop;
    QTimer::singleShot(ms, &loop, &QEventLoop::quit);
    loop.exec();
}

inline bool memory(const char *phase, int cycle)
{
#ifdef Q_OS_LINUX
    QFile stat("/proc/self/statm");
    if (!stat.open(QIODevice::ReadOnly))
        return false;
    const auto pages = stat.readLine().split(' ').value(1).toLongLong();
    if (pages <= 0)
        return false;
    const auto bytes = pages * sysconf(_SC_PAGESIZE);
#elif defined(Q_OS_WIN)
    PROCESS_MEMORY_COUNTERS counters{};
    if (!GetProcessMemoryInfo(GetCurrentProcess(), &counters, sizeof(counters)))
        return false;
    const auto bytes = counters.WorkingSetSize;
#elif defined(Q_OS_MACOS)
    mach_task_basic_info_data_t info{};
    mach_msg_type_number_t count = MACH_TASK_BASIC_INFO_COUNT;
    if (task_info(mach_task_self(), MACH_TASK_BASIC_INFO, reinterpret_cast<task_info_t>(&info), &count) != KERN_SUCCESS)
        return false;
    const auto bytes = info.resident_size;
#else
    const qint64 bytes = 0;
#endif
    qInfo("settings %s cycle=%d resident_mib=%.3f", phase, cycle, bytes / 1048576.);
    return bytes > 0;
}

inline bool preset(QQuickWindow *window, const QString &name)
{
    auto *settings = window->findChild<QObject *>("settings");
    if (!settings || !QStringList{"responsive", "smooth", "custom-min", "custom-max"}.contains(name))
        return false;
    QVariantMap patch;
    const bool custom = name.startsWith("custom");
    const bool maximum = name.endsWith("max");
    for (const QString pen : {"calligraphy", "pen", "highlighter"}) {
        patch[pen + "Preset"] = custom ? QStringLiteral("custom") : name;
        if (custom) {
            patch[pen + "Smoothing"] = maximum ? 30 : 0;
            patch[pen + "Trail"] = maximum ? 12 : 0;
            patch[pen + "Settle"] = maximum ? 50 : 1;
        }
    }
    if (maximum)
        patch["highlighterOpacity"] = 80;
    bool ok = false;
    if (!QMetaObject::invokeMethod(settings, "setValues", Q_RETURN_ARG(bool, ok), Q_ARG(QVariantMap, patch)) || !ok)
        return false;
    qInfo() << "Profile" << name << patch;
    return true;
}

inline void idle(QQuickWindow *window)
{
    int frames = 0;
    QObject receiver;
    QObject::connect(window, &QQuickWindow::frameSwapped, &receiver, [&] { ++frames; },
                                              Qt::QueuedConnection);
    const auto start = cpuMs();
    settle(60000);
    qInfo("idle seconds=60 frames=%d cpu_ms=%.3f", frames, cpuMs() - start);
}

inline bool exerciseTrial(QQuickWindow *window, QPointingDevice &pen)
{
    auto *trial = window->findChild<Canvas *>("trialCanvas");
    if (!trial || !trial->isVisible() || !trial->sheet().strokes.isEmpty())
        return false;
    const auto center = trial->mapToScene(trial->boundingRect().center());
    const auto mark = [&](Canvas::Tool tool) {
        trial->setTool(tool);
        for (const auto kind : {QEvent::TabletPress, QEvent::TabletMove, QEvent::TabletRelease}) {
            const auto pos = kind == QEvent::TabletPress ? center : center + QPointF(36, 0);
            const bool lift = kind == QEvent::TabletRelease;
            QTabletEvent event(kind, &pen, pos, window->mapToGlobal(pos), lift ? 0. : .7, 0, 0, 0, 0, 0,
                               Qt::NoModifier, kind == QEvent::TabletMove ? Qt::NoButton : Qt::LeftButton,
                               lift ? Qt::NoButton : Qt::LeftButton);
            event.ignore();
            QCoreApplication::sendEvent(window, &event);
            if (!event.isAccepted())
                return false;
        }
        return true;
    };
    return mark(Canvas::Pen) && trial->sheet().strokes.size() == 1 &&
           mark(Canvas::Eraser) && trial->sheet().strokes.isEmpty() &&
           mark(Canvas::Highlighter) && trial->sheet().strokes.size() == 1;
}

inline bool dialogs(QQuickWindow *window, QPointingDevice &pen, bool baseline)
{
    settle(350);
    if (!memory("initial", 0))
        return false;
    const bool checkIdle = QCoreApplication::arguments().contains("--idle");
    if (checkIdle)
        idle(window);
    for (int i = 1; i <= 10; ++i) {
        if (!baseline && !QMetaObject::invokeMethod(window, "openSettings"))
            return false;
        settle(250);
        auto *dialog = window->findChild<QObject *>("settingsDialog");
        if (!baseline && (!dialog || !dialog->property("visible").toBool()
                          || !QMetaObject::invokeMethod(dialog, "showTrial")))
            return false;
        settle(150);
        if (!baseline && !exerciseTrial(window, pen)) {
            qCritical("Could not write and erase in the Settings trial area");
            return false;
        }
        settle(100);
        if (checkIdle && i == 1)
            idle(window);
        auto *trial = window->findChild<Canvas *>("trialCanvas");
        if (!memory("open", i) || (!baseline && (!trial || !QMetaObject::invokeMethod(trial, "clearTrial")
                || !trial->sheet().strokes.isEmpty() || !QMetaObject::invokeMethod(dialog, "close"))))
            return false;
        settle(300);
        if (window->findChild<QObject *>("trialCanvas") || !memory("closed", i))
            return false;
    }
    return true;
}
}
