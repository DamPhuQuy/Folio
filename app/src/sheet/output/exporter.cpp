#include "sheet/output/exporter.h"
#include "document/names.h"
#include "sheet/writingsheet.h"

#include <QDir>
#include <QFileDialog>
#include <QPainter>
#include <QQuickWindow>
#include <QSettings>
#include <QStandardPaths>
#include <QtConcurrentRun>
#include <algorithm>
#include <numeric>

Exporter::Exporter(QQuickItem *parent) : QQuickPaintedItem(parent)
{
    connect(&watcher, &QFutureWatcherBase::progressValueChanged, this, &Exporter::statusChanged);
    connect(&watcher, &QFutureWatcherBase::progressTextChanged, this, &Exporter::statusChanged);
    connect(&watcher, &QFutureWatcherBase::finished, this, [this] {
        auto report = watcher.future().takeResult();
        active = false;
        job.sources = std::move(report.failed);
        emit statusChanged();
        auto summary = QString("%1 exported, %2 skipped, %3 failed")
                           .arg(report.written.size()).arg(report.skipped.size()).arg(report.errors.size());
        if (report.canceled)
            summary.prepend("Canceled • ");
        if (!job.mergedName.isEmpty() && !report.errors.isEmpty())
            summary.prepend("Merged PDF withheld • ");
        QStringList details = report.errors;
        for (const auto &path : report.skipped)
            details.append("Skipped — " + path);
        QList<QUrl> written;
        for (const auto &path : report.written)
            written.append(QUrl::fromLocalFile(path));
        emit finished(summary, details + report.written, written, !job.sources.isEmpty());
    });
}

Exporter::~Exporter()
{
    previewStop.request_stop();
    cancel();
    watcher.waitForFinished();
}

qreal Exporter::progress() const
{
    return watcher.progressMaximum() > 0 ? qreal(watcher.progressValue()) / watcher.progressMaximum() : 0;
}

void Exporter::paint(QPainter *painter)
{
    if (image.isNull())
        return;
    QRectF rect({}, QSizeF(image.size()).scaled(boundingRect().size(), Qt::KeepAspectRatio));
    rect.moveCenter(boundingRect().center());
    painter->setRenderHint(QPainter::SmoothPixmapTransform);
    painter->drawImage(rect, image);
}

void Exporter::clear()
{
    if (active)
        return;
    sources.clear();
    job = {};
    pages.clear();
    clearPreview();
}

void Exporter::clearPreview()
{
    previewStop.request_stop();
    requested = {};
    image = {};
    update();
}

QVariantMap Exporter::defaults() const
{
    const QSettings settings;
    auto values = settings.value("export").toMap();
    auto folder = values.value("destination").toUrl().toLocalFile();
    if (folder.isEmpty() || !QFileInfo(folder).isDir())
        folder = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    values["destination"] = QUrl::fromLocalFile(QFileInfo(folder).isDir() ? folder : QDir::homePath());
    return values;
}

void Exporter::chooseDocuments()
{
    // Qt Quick's fallback file dialog keeps only the last selection even in OpenFiles mode.
    const auto folder = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    auto *picker = new QFileDialog(nullptr, "Choose documents", folder, "Folio documents (*.folio)");
    picker->setAttribute(Qt::WA_DeleteOnClose);
    picker->setFileMode(QFileDialog::ExistingFiles);
    picker->winId();
    picker->windowHandle()->setTransientParent(window());
    connect(this, &QObject::destroyed, picker, &QWidget::close);
    connect(picker, &QFileDialog::filesSelected, this, &Exporter::documentsChosen);
    picker->open();
}

QString Exporter::prepare(WritingSheet *ink, const QList<int> &selection, const QStringList &paths)
{
    if (!ink || active)
        return {};
    clear();
    previewSheet = ink;
    current = paths.isEmpty();
    selected = selection;
    if (current) {
        Output::Source source;
        source.name = Files::safeName(ink->noteTitle());
        source.file = ink->file();
        source.pages.resize(ink->pageCount());
        std::iota(source.pages.begin(), source.pages.end(), 0);
        sources.append(std::move(source));
    } else {
        sources = Output::collect(paths);
    }
    for (auto &source : sources) {
        if (current || (!ink->filePath().isEmpty() && source.file.path == ink->filePath())) {
            source.live = ink->sheet();
            source.current = ink->pageIndex();
        }
    }
    return sources.size() == 1 ? sources.first().name : "Collected pages";
}

QVariantMap Exporter::plan(int scope, const QString &range, const QString &format, const QString &name,
                           bool merge, bool background, bool pattern, const QUrl &keepBothIn)
{
    if (active || sources.isEmpty())
        return {{"error", "No Folio documents found."}};
    pages.clear();
    job = {};
    job.sources = sources;
    job.format = format;
    const bool clean = format == "folio";
    if (!clean)
        job.paper = {background, pattern};
    if (current && !clean) {
        auto &source = job.sources.first();
        const auto count = source.pages.size();
        if (scope == 0)
            source.pages = {source.current};
        else if (scope == 2)
            source.pages = selected;
        else if (scope == 3)
            source.pages = Output::range(range, count);
        if (source.pages.isEmpty() || std::ranges::any_of(source.pages, [count](int n) { return n < 0 || n >= count; }))
            return {{"error", QString("Choose pages between 1 and %1.").arg(count)}};
    }
    if (merge || sources.size() == 1) {
        if (const auto error = Files::nameError(name); !error.isEmpty())
            return {{"error", error}};
        if (merge)
            job.mergedName = name;
        else
            job.sources.first().name = name;
    }
    job.numbered = (format == "png" || format == "jpg")
                   && (sources.size() > 1 || job.sources.first().pages.size() > 1);
    QStringList files;
    QHash<QString, QSet<QString>> taken;
    const auto folder = keepBothIn.toLocalFile();
    bool renamed = false;
    const auto targets = job.targets();
    for (const auto &output : targets) {
        const auto prefix = output.name.left(output.name.lastIndexOf('/') + 1);
        const auto filename = output.name.sliced(prefix.size());
        if (const auto error = Files::nameError(filename); !error.isEmpty()) {
            pages.clear();
            return {{"error", error}};
        }
        auto planned = filename;
        if (!folder.isEmpty()) {
            if (!taken.contains(prefix))
                taken.insert(prefix, Files::taken(QDir(folder).filePath(prefix)));
            planned = Files::reserveName(taken[prefix], filename);
            renamed |= planned != filename;
        }
        files.append(prefix + planned);
        pages += output.pages;
    }
    QStringList order;
    for (const auto &source : std::as_const(sources))
        order.append(source.file.path);
    return {{"pages", pages.size()}, {"files", files}, {"order", order}, {"renamed", renamed}};
}

QString Exporter::preview(int index)
{
    if (index < 0 || index >= pages.size()) {
        clearPreview();
        return {};
    }
    const auto [number, page] = pages.at(index);
    auto source = job.sources.at(number);
    const auto caption = source.folder + source.name + (source.file.canvas || source.live.isCanvas()
        ? QStringLiteral(" • Canvas") : QString(" • Page %1").arg(page + 1));
    // prepare() fixes the sources for the dialog. Renaming only changes the caption and targets.
    const PreviewKey key{number, page, job.paper.background, job.paper.pattern};
    if (key == requested)
        return caption;
    clearPreview();
    if (!source.error.isEmpty())
        return source.name + " — " + source.error;
    requested = key;
    previewStop = {};
    const auto stop = previewStop.get_token();
    // A local autosave can advance the revision between opening Export and turning a page.
    if (previewSheet && source.current >= 0 && page != source.current) {
        const auto &saved = previewSheet->file();
        if (source.file.identity == saved.identity && source.file.id == saved.id &&
            source.file.path == saved.path && source.file.pages == saved.pages)
            source.file = saved;
        if (previewSheet->saving()) {
            connect(previewSheet, &WritingSheet::statusChanged, this, [this, stop, index] {
                if (stop.stop_requested()) return;
                requested = {};
                preview(index);
            }, Qt::SingleShotConnection);
            return caption;
        }
    }
    static QThreadPool pool;
    pool.setMaxThreadCount(1);
    pool.setThreadPriority(QThread::LowPriority);
    struct Result { QImage image; QString error; };
    QtConcurrent::run(&pool, [source, page, paper = job.paper, stop] {
        Result result;
        Page content;
        if (!stop.stop_requested())
            result.error = source.read(page, content);
        if (result.error.isEmpty() && !stop.stop_requested()) {
            const auto raster = Output::flatten(content, paper, stop);
            if (!raster.isNull())
                result.image = raster.scaled(650, 780, Qt::KeepAspectRatio, Qt::SmoothTransformation);
            if (result.image.isNull())
                result.error = "Cannot render this page.";
        }
        return result;
    }).then(this, [this, stop](Result result) {
        if (stop.stop_requested())
            return;
        image = std::move(result.image);
        if (!result.error.isEmpty())
            requested = {};
        update();
        emit previewReady(result.error);
    });
    return caption;
}

QString Exporter::start(WritingSheet *ink, const QUrl &destination, int collision)
{
    if (!ink || active || pages.isEmpty())
        return "Choose pages to export.";
    const auto folder = destination.toLocalFile();
    if (folder.isEmpty() || !QFileInfo(folder).isDir())
        return "Choose an existing destination folder.";
    if (collision < Output::KeepBoth || collision > Output::Replace)
        return "Choose how to handle duplicates.";
    job.collision = Output::Collision(collision);
    job.destination = folder;
    for (auto &source : job.sources) {
        if (source.current >= 0) {
            if (source.current != ink->pageIndex() || (!source.file.path.isEmpty() &&
                (source.file.path != ink->filePath() || source.file.pages != ink->file().pages)))
                return "The document changed. Reopen Export to confirm the pages.";
            source.file = ink->file();
            source.current = ink->pageIndex();
            source.live = ink->sheet();
        }
    }
    sources.clear();
    pages.clear();
    clearPreview();
    QSettings settings;
    auto values = settings.value("export").toMap();
    values["destination"] = destination;
    if (job.format != "folio") {
        values["format"] = job.format;
        values["background"] = job.paper.background;
        values["pattern"] = job.paper.pattern;
    }
    settings.setValue("export", values);
    launch(ink);
    return {};
}

void Exporter::retry()
{
    if (active || job.sources.isEmpty())
        return;
    // Retry unreadable inputs, but keep every confirmed document revision pinned.
    for (auto &source : job.sources)
        if (!source.file.path.isEmpty() && !source.error.isEmpty())
            source.refresh();
    launch();
}

void Exporter::launch(WritingSheet *ink)
{
    if (!active) {
        stopping = false;
        active = true;
    }
    // Keep the confirmed live page, but let any pending save advance the on-disk revision.
    if (ink && ink->saving() && std::ranges::any_of(job.sources, [](const auto &source) {
            return source.current >= 0 && source.file.pages.size() > 1;
        })) {
        connect(ink, &WritingSheet::statusChanged, this, [this, ink] {
            for (auto &source : job.sources)
                if (source.current >= 0 && source.file.id == ink->file().id)
                    source.file = ink->file();
            launch(ink);
        }, Qt::SingleShotConnection);
        emit statusChanged();
        return;
    }
    static QThreadPool pool;
    pool.setMaxThreadCount(1);
    pool.setThreadPriority(QThread::LowPriority);
    watcher.setFuture(QtConcurrent::run(&pool, [this, batch = job](QPromise<Output::Report> &promise) {
        int count = 0;
        for (const auto &source : batch.sources)
            count += source.pages.size();
        promise.setProgressRange(0, count);
        promise.addResult(Output::run(batch, [&](int done, const QString &name) {
            promise.setProgressValueAndText(done, name);
            return !stopping.load();
        }));
    }));
    emit statusChanged();
}
