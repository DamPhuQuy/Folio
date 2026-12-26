#include "export.h"
#include "page/paint.h"
#include "writingsheet.h"

#include <QFileInfo>
#include <QJsonArray>
#include <QPainter>
#include <QPdfWriter>
#include <QTemporaryFile>

namespace {
QString saveNewFile(const QString &destination, auto write)
{
    const QFileInfo target(destination);
    QTemporaryFile file(target.absolutePath() + "/.writecanvas-XXXXXX");
    if (destination.isEmpty() || target.exists() || target.isSymLink() || !file.open())
        return "Choose a new file in a writable folder.";
    const auto error = write(file);
    if (!error.isEmpty())
        return error;
    if (file.error() != QFile::NoError || !file.flush() || !file.rename(destination))
        return "Cannot finish the export. Check available space and choose a new file.";
    file.setAutoRemove(false);
    return {};
}
}

QImage Output::flatten(const Page &page)
{
    // A fresh raster keeps source image metadata and covered objects out of shared files.
    QImage image(page.background.size(), QImage::Format_RGB32);
    if (image.isNull())
        return {};
    image.fill(Qt::white);
    image.setDotsPerMeterX(qRound(4000 / (pageScale * page.reduction)));
    image.setDotsPerMeterY(image.dotsPerMeterX());
    QPainter painter(&image);
    painter.drawImage(QPoint(), page.background);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.scale(1 / (pageScale * page.reduction), 1 / (pageScale * page.reduction));
    paintObjects(painter, page.strokes);
    painter.end();
    return image;
}

namespace {
QPageLayout layout(const QJsonObject &paper, QSize raster)
{
    const auto name = paper["size"].toString();
    auto size = QPageSize::Letter;
    for (auto id : {QPageSize::Legal, QPageSize::Tabloid, QPageSize::A0, QPageSize::A1, QPageSize::A2,
                    QPageSize::A3, QPageSize::A4, QPageSize::A5, QPageSize::A6, QPageSize::A7, QPageSize::A8}) {
        if (QPageSize::key(id).compare(name, Qt::CaseInsensitive) == 0)
            size = id;
    }
    const auto landscape = paper.contains("orientation") ? paper["orientation"] == "landscape"
                                                         : raster.width() > raster.height();
    return {size, landscape ? QPageLayout::Landscape : QPageLayout::Portrait, {}};
}
}

QString Output::image(const Page &page, const QString &destination)
{
    const auto suffix = QFileInfo(destination).suffix().toLower();
    const bool jpeg = suffix == "jpg" || suffix == "jpeg";
    if (!jpeg && suffix != "png")
        return "Choose a .png, .jpg or .jpeg filename.";
    return saveNewFile(destination, [&](QFile &file) -> QString {
        if (!flatten(page).save(&file, jpeg ? "JPEG" : "PNG", jpeg ? 92 : -1))
            return jpeg ? "Cannot write the page as a JPEG." : "Cannot write the page as a PNG.";
        return {};
    });
}

QString Output::pdf(const Library::Book &book, int row, const QString &destination)
{
    const auto item = book.index["items"].toArray().at(row).toObject();
    const auto pages = item["note"]["pages"].toArray();
    if (item["type"] != "note" || pages.isEmpty() || pages.size() > 9999)
        return "Choose a note to export.";
    return saveNewFile(destination, [&](QFile &file) -> QString {
        QPdfWriter writer(&file);
        writer.setResolution(300);
        QPainter painter;
        for (int n = 0; n < pages.size(); ++n) {
            Page page;
            QString error;
            if (!WritingSheet::load(book, row, n, page, error))
                return QString("Cannot read page %1. %2").arg(n + 1).arg(error);
            const auto image = flatten(page);
            if (image.isNull() || !writer.setPageLayout(layout(page.paper, image.size())))
                return QString("Cannot prepare PDF page %1.").arg(n + 1);
            if (n == 0 ? !painter.begin(&writer) : !writer.newPage())
                return QString("Cannot write PDF page %1.").arg(n + 1);
            painter.setRenderHint(QPainter::LosslessImageRendering);
            const QRectF sheet(0, 0, writer.width(), writer.height());
            QRectF target({}, QSizeF(image.size()).scaled(sheet.size(), Qt::KeepAspectRatio));
            target.moveCenter(sheet.center());
            painter.drawImage(target, image);
            if (file.error() != QFile::NoError)
                return file.errorString();
        }
        if (!painter.end())
            return "Cannot finish the PDF.";
        return {};
    });
}
