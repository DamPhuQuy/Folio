#include "sharing/output/export.h"
#include "page/objects/paint.h"
#include "page/paper/paper.h"
#include "sharing/output/save_file.h"

#include <QPainter>

QImage Output::flatten(const Page &page, Paper paper)
{
    return flatten(page, paper, {});
}

QImage Output::flatten(const Page &page, Paper paper, std::stop_token stop)
{
    // A fresh raster keeps source image metadata and covered objects out of shared files.
    QImage image(page.background.size(), QImage::Format_RGB32);
    if (image.isNull())
        return {};
    image.fill(Qt::white);
    image.setDotsPerMeterX(qRound(4000 / (pageScale * page.reduction)));
    image.setDotsPerMeterY(image.dotsPerMeterX());
    QPainter painter(&image);
    const bool custom = page.paper["template"] == "custom";
    // Locked imports contain writing in their background. Never discard it with the paper.
    if ((paper.background && paper.pattern) || page.flattened || (!custom && !page.raster.isEmpty())
        || (custom && paper.background)) {
        painter.drawImage(QPoint(), page.background);
    } else if (paper.background || paper.pattern) {
        auto settings = page.paper;
        if (!paper.background)
            settings["bg"] = "#ffffff";
        if (!paper.pattern || custom)
            settings["template"] = "blank";
        if (!paper.pattern)
            settings["borderLines"] = false;
        const auto background = paperImage(settings, page.documentSize());
        if (background.isNull())
            return {};
        painter.drawImage(QPoint(), background);
    }
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.scale(1 / (pageScale * page.reduction), 1 / (pageScale * page.reduction));
    paintObjects(painter, page.strokes, {}, stop);
    painter.end();
    if (stop.stop_requested())
        return {};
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
