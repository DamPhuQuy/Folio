#include "sharing/output/batch.h"
#include "document/names.h"
#include "page/objects/objects.h"
#include "page/paper/paper.h"

#include <QBuffer>
#include <QDir>
#include <QDirListing>
#include <QPainter>
#include <QSet>
#include <QTemporaryDir>
#include <filesystem>
#include <numeric>

namespace Output {
QList<int> range(QString text, int count)
{
    QSet<int> seen;
    for (const auto &part : text.replace(u'–', u'-').split(',')) {
        const auto ends = part.split('-');
        const int first = ends.first().toInt(), last = ends.last().toInt();
        if (ends.size() > 2 || first < 1 || first > last || last > count)
            return {};
        for (int page = first; page <= last; ++page)
            seen.insert(page - 1);
    }
    auto result = seen.values();
    std::sort(result.begin(), result.end());
    return result;
}

void Source::refresh()
{
    const auto path = file.path;
    if (Document::open(file, path, error) && pages.isEmpty()) {
        pages.resize(file.pages.size());
        std::iota(pages.begin(), pages.end(), 0);
    }
}

QList<Source> collect(const QStringList &paths)
{
    QList<Source> result;
    QSet<QString> names;
    for (const auto &root : paths) {
        const bool directory = QFileInfo(root).isDir();
        QStringList items;
        if (directory) {
            using Flag = QDirListing::IteratorFlag;
            for (const auto &entry : QDirListing(root, {"*.folio"}, Flag::Recursive | Flag::FilesOnly))
                items.append(entry.filePath());
            items.sort();
        } else {
            items.append(root);
        }
        for (const auto &item : items) {
            Source source;
            const QFileInfo info(item);
            if (directory) {
                const auto sub = QDir(root).relativeFilePath(info.absolutePath());
                if (sub != ".")
                    for (const auto &part : sub.split('/'))
                        source.folder += Files::safeName(part) + '/';
            }
            const auto base = Files::safeName(info.completeBaseName());
            source.name = base;
            for (int n = 1; names.contains((source.folder + source.name).toCaseFolded()); ++n)
                source.name = base + QString(" (%1)").arg(n);
            names.insert((source.folder + source.name).toCaseFolded());
            source.file.path = info.absoluteFilePath();
            source.refresh();
            result.append(std::move(source));
        }
    }
    return result;
}

QString Source::read(int index, Page &page) const
{
    if (!error.isEmpty())
        return error;
    if (index == current) {
        page = live;
    } else {
        QString reason;
        if (!Document::load(file, index, page, reason))
            return reason;
    }
    return page.background.isNull() ? "Cannot render this page." : QString();
}

QList<Target> Batch::targets() const
{
    QList<Target> result;
    const bool images = format == "png" || format == "jpg";
    if (!mergedName.isEmpty())
        result.append({mergedName + ".pdf", {}});
    for (int i = 0; i < sources.size(); ++i) {
        const auto &source = sources.at(i);
        const auto stem = source.folder + source.name;
        if (mergedName.isEmpty() && !images)
            result.append({stem + '.' + format, {}});
        const auto pages = source.pages.isEmpty() ? QList<int>{-1} : source.pages;
        for (int page : pages) {
            if (images) {
                auto name = stem;
                if (numbered || pages.size() > 1)
                    name += '/' + source.name + QString("-%1").arg(page + 1, 3, 10, QChar('0'));
                result.append({name + '.' + format, {}});
            }
            result.last().pages.append({i, page});
        }
    }
    return result;
}

static QByteArray pixels(const QImage &original, bool transparent)
{
    QImage clean(original.size(), transparent ? QImage::Format_ARGB32_Premultiplied : QImage::Format_RGB32);
    if (clean.isNull())
        return {};
    clean.fill(transparent ? Qt::transparent : Qt::white);
    QPainter(&clean).drawImage(0, 0, original);
    QBuffer data;
    if (!data.open(QIODevice::WriteOnly) || !clean.save(&data, "PNG"))
        return {};
    return data.data();
}

static bool sanitize(Page &page)
{
    page.metadata.clear();
    QJsonObject paper;
    if (!paperSize(page.paper).isEmpty())
        paper["size"] = page.paper["size"].toString("letter").toLower();
    paper["orientation"] = page.paper["orientation"] == "landscape" ? "landscape" : "portrait";
    paper["borderLines"] = page.paper["borderLines"].toBool(true);
    paper["bg"] = QColor(page.paper["bg"].toString("white")).name(QColor::HexArgb);
    paper["template"] = page.paper["template"].toString("ruled");
    if (page.flattened || (!page.raster.isEmpty() && paper["template"] != "custom"))
        paper["template"] = "blank";
    page.paper = paper;
    if (!page.raster.isEmpty() || page.flattened || page.paper["template"] == "custom") {
        page.raster = pixels(page.background, false);
        if (page.raster.isEmpty())
            return false;
    }
    for (auto &stroke : page.strokes) {
        QJsonObject entry;
        if (stroke.isImage()) {
            const auto image = pixels(stroke.picture, true);
            if (image.isEmpty())
                return false;
            entry["data"] = QString::fromLatin1("data:image/png;base64," + image.toBase64());
        } else if (stroke.isText()) {
            for (const auto key : {"txt", "size", "bold", "italic", "underline"})
                entry[key] = stroke.object.value(key);
            if (stroke.object["centered"].toBool())
                entry["centered"] = true;
            if (validTextFrame(stroke.object))
                entry["frame"] = stroke.object["frame"];
            entry["color"] = stroke.color.name(QColor::HexArgb);
        } else if (!stroke.object.isEmpty()) {
            const auto kind = stroke.object["kind"].toString();
            const QStringList shapes{"line", "rectangle", "ellipse", "arrow"};
            entry["kind"] = shapes.contains(kind) ? kind : "shape";
            entry["fill"] = stroke.object["fill"].toBool();
        }
        stroke.object = entry;
    }
    return true;
}

static QString writeCopy(const QString &path, int count, const auto &load)
{
    Document::File clean;
    for (int n = 0; n < count; ++n) {
        Page page;
        QString error = load(n, page);
        if (!error.isEmpty())
            return error;
        if (!sanitize(page))
            return "Cannot clean an embedded picture.";
        if (n == 0 ? !Document::create(clean, path, page, error) : !Document::insert(clean, n, page, error))
            return error;
        page = {};
        if (!Document::load(clean, n, page, error))
            return error;
    }
    return {};
}

static QString writeOutput(const Batch &job, const QString &path, int count, const auto &load)
{
    if (job.format == "folio")
        return writeCopy(path, count, load);
    QFile file(path);
    if (!file.open(QFile::WriteOnly | QFile::NewOnly))
        return file.errorString();
    QString error;
    if (job.format == "pdf") {
        error = pdf(file, count, load, job.paper);
    } else {
        Page page;
        error = load(0, page);
        const bool jpeg = job.format == "jpg";
        if (error.isEmpty() && !flatten(page, job.paper).save(&file, jpeg ? "JPEG" : "PNG", jpeg ? 92 : -1))
            error = "Cannot write this picture.";
    }
    if (file.error() != QFile::NoError || !file.flush())
        return file.errorString();
    file.close();
    return error;
}

static QString publish(const Batch &job, const QString &relative, Report &report, const auto &write)
{
    QDir folder(job.destination);
    if (!folder.isAbsolute() || !folder.exists())
        return "Choose an existing destination folder.";
    const auto components = relative.split('/');
    for (const auto &name : components) {
        const auto error = Files::nameError(name);
        if (!error.isEmpty())
            return error;
    }
    for (int n = 0; n + 1 < components.size(); ++n) {
        const auto &sub = components.at(n);
        if (QFileInfo(folder, sub).isSymLink() || !folder.mkpath(sub) || !folder.cd(sub))
            return "Cannot create the output folder.";
    }
    const auto name = components.last();
    const auto path = folder.filePath(name);
    if (job.collision == Skip && Files::exists(folder.path(), name)) {
        report.skipped.append(path);
        return {};
    }
    QTemporaryDir stage(folder.filePath(".folio-XXXXXX"));
    if (!stage.isValid())
        return stage.errorString();
    const auto temp = stage.filePath(name);
    const auto error = write(temp);
    if (!error.isEmpty())
        return error;
    if (job.collision == Replace) {
        if (job.format == "folio" || QFileInfo(path).isSymLink())
            return "Choose a new filename.";
        std::error_code ec;
        std::filesystem::rename(QFile(temp).filesystemFileName(), QFile(path).filesystemFileName(), ec);
        if (ec)
            return "Cannot replace the existing file.";
        report.written.append(path);
    } else {
        const auto available = Files::uniquePath(folder.path(), name);
        if (job.collision == Skip && available != path) {
            report.skipped.append(path);
            return {};
        }
        if (!QFile::rename(temp, available))
            return "Cannot publish the file. Check the destination and available space.";
        report.written.append(available);
    }
    return {};
}

Report run(const Batch &job, FunctionRef<bool(int, const QString &)> progress)
{
    Report report;
    if (job.sources.isEmpty() || (!job.mergedName.isEmpty() && job.format != "pdf")
        || (job.format != "png" && job.format != "jpg" && job.format != "pdf"
                                  && job.format != "folio")) {
        report.errors.append("Choose documents and an export format.");
        return report;
    }
    int done = 0;
    const auto canceled = [&](const QString &name) {
        report.canceled = !progress(done, name);
        return report.canceled;
    };
    QTemporaryDir snapshots;
    auto sources = job.sources;
    for (int i = 0; i < sources.size(); ++i) {
        auto &source = sources[i];
        if (canceled(source.name))
            return report;
        if (source.error.isEmpty() && source.pages != QList<int>{source.current}) {
            const auto path = snapshots.filePath(QString::number(i) + ".folio");
            if (!snapshots.isValid())
                source.error = snapshots.errorString();
            else if (Document::copy(source.file, path, source.error))
                Document::open(source.file, path, source.error);
            else
                source.error += " To use a newer version, reopen Export.";
        }
    }
    QMap<int, QList<int>> failed;
    const auto outputs = job.targets();
    for (const auto &target : outputs) {
        if (canceled(target.name))
            return report;
        QString error;
        for (const auto &part : target.pages) {
            const auto &source = sources.at(part.source);
            if (!source.error.isEmpty() || part.page < 0) {
                error = source.file.path + " — " + (source.error.isEmpty() ? "No pages available." : source.error);
                break;
            }
        }
        const auto load = [&](int n, Page &out) -> QString {
            const auto [index, number] = target.pages.at(n);
            const auto &item = sources.at(index);
            if (canceled(target.name))
                return "Canceled.";
            auto reason = item.read(number, out);
            if (!reason.isEmpty())
                return QString("%1 • Page %2 — %3").arg(item.name).arg(number + 1).arg(reason);
            ++done;
            return {};
        };
        const auto next = done + target.pages.size();
        if (error.isEmpty()) {
            error = publish(job, target.name, report, [&](const QString &path) {
                const auto problem = writeOutput(job, path, target.pages.size(), load);
                return canceled(target.name) ? QString("Canceled.") : problem;
            });
        }
        if (report.canceled)
            return report;
        done = next;
        if (!error.isEmpty()) {
            report.errors.append(target.name + " — " + error);
            for (const auto &part : target.pages)
                failed[part.source].append(part.page);
        }
    }
    for (auto it = failed.cbegin(); it != failed.cend(); ++it) {
        auto retry = job.sources.at(it.key());
        if (it->first() >= 0)
            retry.pages = *it;
        report.failed.append(std::move(retry));
    }
    return report;
}
}
