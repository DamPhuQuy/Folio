#include "sharing/output/export.h"
#include "page/limits.h"
#include "page/objects/paint.h"
#include "page/paper/paper.h"
#include "sharing/output/save_file.h"

#include <QPainter>
#include <QtConcurrentMap>
#include <algorithm>
#include <cmath>

Output::Raster::Raster(const Page &page, QRectF selection) : unit(pageScale * page.reduction)
{
    if (!page.isCanvas() && selection.isEmpty()) {
        pixels = page.background.rect();
        return;
    }
    const auto bounds = selection.isEmpty() ? page.outputBounds() : selection;
    if (page.isCanvas()) {
        // Outward rounding can add two pixels on each axis. Reserve those before scaling.
        constexpr int side = 16384;
        unit = std::max({unit, bounds.width() / (side - 2), bounds.height() / (side - 2),
                         std::sqrt(bounds.width() * bounds.height() / (PageLimits::maxPixels - 4 * side))});
    }
    pixels = QRectF(bounds.topLeft() / unit, bounds.bottomRight() / unit).toAlignedRect();
    if (!page.isCanvas())
        pixels &= page.background.rect();
}

QImage Output::flatten(const Page &page, Paper paper, std::stop_token stop)
{
    return Raster(page).paint(page, paper, stop);
}

QImage Output::Raster::paint(const Page &page, Paper paper, std::stop_token stop) const
{
    // A fresh raster keeps source image metadata and covered objects out of shared files.
    QImage image(pixels.size(), QImage::Format_RGB32);
    if (image.isNull())
        return {};
    image.fill(Qt::white);
    image.setDotsPerMeterX(qRound(4000 / unit));
    image.setDotsPerMeterY(image.dotsPerMeterX());
    QPainter painter(&image);
    const bool custom = page.paper["template"] == "custom";
    // Locked imports contain writing in their background. Never discard it with the paper.
    if (page.isCanvas()) {
        if (paper.background)
            painter.fillRect(image.rect(), page.background.pixelColor(0, 0));
    } else if ((paper.background && paper.pattern) || page.flattened || (!custom && !page.raster.isEmpty())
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
    painter.translate(-pixels.topLeft());
    painter.scale(1 / unit, 1 / unit);
    paintObjects(painter, page.strokes, {}, stop);
    painter.end();
    if (stop.stop_requested())
        return {};
    return image;
}

QImage Output::selection(const Page &page, const QSet<int> &ids)
{
    QRectF bounds;
    for (int id : ids) {
        const auto it = page.strokes.constFind(id);
        if (it == page.strokes.cend())
            return {};
        bounds |= it->footprint();
    }
    if (bounds.isEmpty())
        return {};
    const auto [crop, unit] = Raster(page, bounds);
    if (crop.isEmpty() || quint64(crop.width()) * crop.height() > PageLimits::maxPixels)
        return {};
    QImage image(crop.size(), QImage::Format_ARGB32_Premultiplied);
    if (image.isNull())
        return {};
    image.setDotsPerMeterX(qRound(4000 / unit));
    image.setDotsPerMeterY(image.dotsPerMeterX());
    // Independent rows can render concurrently, but every row needs the same layer and occlusion order.
    const int rows = ids.size() >= 128 ? 256 : crop.height();
    auto *pixels = image.bits();
    const auto stride = image.bytesPerLine();
    const auto paint = [&](int y) {
        const int height = std::min(rows, crop.height() - y);
        QImage band(pixels + y * stride, crop.width(), height, stride, QImage::Format_ARGB32_Premultiplied);
        band.fill(Qt::transparent);
        QPainter painter(&band);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setRenderHint(QPainter::SmoothPixmapTransform);
        painter.translate(-crop.x(), -crop.y() - y);
        painter.scale(1 / unit, 1 / unit);
        const QRectF clip(bounds.x(), (crop.y() + y - 1) * unit, bounds.width(), (height + 2) * unit);
        paintObjects(painter, page.strokes, bounds.intersected(clip), {}, &ids);
    };
    if (rows >= crop.height()) {
        paint(0);
    } else {
        QList<int> offsets;
        for (int y = 0; y < crop.height(); y += rows)
            offsets.append(y);
        QtConcurrent::blockingMap(offsets, paint);
    }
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
