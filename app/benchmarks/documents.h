#pragma once

#include "page/paper/paper.h"
#include "sharing/output/batch.h"
#include "workspace/recovery/backup.h"

#include <QCoreApplication>
#include <QFileInfo>
#include <QSettings>
#include <QTemporaryDir>
#include <QThreadPool>
#include <QUrl>
#include <atomic>

namespace {
QStringList documents(const QTemporaryDir &folder, int count)
{
    auto blank = blankPage();
    auto ink = blank;
    auto &stroke = ink.strokes[8];
    for (int n = 0; n < 100; ++n)
        stroke.appendExact({50. + 3 * n, 100. + n}, 1 + n / 100., n / 100.);
    QString error;
    Document::File file;
    const auto first = folder.filePath("Document 1.folio");
    if (!Document::create(file, first, ink, error)) {
        qCritical() << error;
        return {};
    }
    auto order = file.pages;
    QMap<qint64, Page> additions;
    for (int i = 1; i < 1000; ++i) {
        order.append(-i);
        additions.insert(-i, i == 500 || i == 999 ? ink : blank);
    }
    if (!Document::arrange(file, order, additions, error)) {
        qCritical() << error;
        return {};
    }
    QSettings settings;
    QStringList paths;
    for (int n = 1; n <= count; ++n) {
        const auto path = folder.filePath(QString("Document %1.folio").arg(n));
        if (n > 1 && !Document::copy(file, path, error)) {
            qCritical() << error;
            return {};
        }
        const auto canonical = QFileInfo(path).canonicalFilePath();
        paths << canonical;
        // Seed a real view at 100% zoom, including the 16 px gaps in PageView.
        const auto top = 500 * (blank.documentSize().height() * pageScale + 16);
        settings.setValue("view/" + QString::fromLatin1(QUrl::toPercentEncoding(canonical)),
                          QVariantList{file.pages.at(500), 1., 0., top});
    }
    qInfo("Synthetic documents=%d pages=1000 ink=1,501,1000 initial_bytes=%lld", count, file.size);
    return paths;
}

// Repeat real jobs so that every measured press overlaps the requested workloads.
struct BackgroundJobs {
    QThreadPool pool;
    std::atomic_bool stop = false, ok = true;

    void finish()
    {
        stop = true;
        pool.waitForDone();
    }

    ~BackgroundJobs() { finish(); }

    void start(const QStringList &paths, const QString &destination)
    {
        const auto args = QCoreApplication::arguments();
        pool.setMaxThreadCount(2);
        pool.setThreadPriority(QThread::LowPriority);
        if (args.contains("--export")) {
            pool.start([this, paths, destination] {
                int pages = 0;
                while (!stop) {
                    Output::Batch job;
                    job.sources = Output::collect({paths.first()});
                    job.destination = destination;
                    job.collision = Output::Replace;
                    int completed = 0;
                    auto result = Output::run(job, [&](int n, const QString &) {
                        completed = n;
                        return !stop;
                    });
                    pages += completed;
                    if (!result.errors.isEmpty()) {
                        qCritical() << result.errors;
                        ok = false;
                        break;
                    }
                }
                qInfo("PDF pages processed=%d", pages);
            });
        }
        if (args.contains("--backup")) {
            pool.start([this, paths, destination] {
                int runs = 0;
                while (!stop) {
                    const auto error = Backup::save(destination, {{}, paths, destination + "/history"},
                                                    {}, QDateTime::currentDateTime());
                    if (!error.isEmpty()) {
                        qCritical() << error;
                        ok = false;
                        break;
                    }
                    ++runs;
                }
                qInfo("Backup passes=%d", runs);
            });
        }
    }
};
}
