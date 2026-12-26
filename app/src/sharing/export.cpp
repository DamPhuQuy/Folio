#include "sharing/export.h"
#include "page/paint.h"
#include "sharing/save_file.h"

#include <QPainter>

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
