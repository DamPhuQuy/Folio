#include "sharing/output/export.h"
#include "page/objects/objects.h"
#include "page/paper/paper.h"
#include "library/catalog.h"
#include "library/pages/page_store.h"
#include "sharing/output/save_file.h"

#include <QJsonArray>
#include <QPainter>
#include <QPdfWriter>
#include <QRegion>

namespace {
QPageLayout layout(const QJsonObject &paper, QSize raster)
{
    const auto name = paper["size"].toString();
    if (name == "canvas") {
        const auto mm = (QSizeF(raster) * (pageScale / 4)).expandedTo({1, 1});
        return {QPageSize(mm, QPageSize::Millimeter, "Canvas", QPageSize::ExactMatch), QPageLayout::Portrait, {}};
    }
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

bool contrasts(const Stroke &text, const QImage &base, const Output::Raster &raster)
{
    const auto origin = text.bounds.topLeft() / raster.unit - raster.pixels.topLeft();
    const auto scale = pageScale / raster.unit;
    const auto color = text.color.rgb();
    for (int y = 0; y < text.picture.height(); ++y) {
        const auto *line = reinterpret_cast<const QRgb *>(text.picture.constScanLine(y));
        for (int x = 0; x < text.picture.width(); ++x)
            if (qAlpha(line[x]) && base.pixel(int(origin.x() + x * scale), int(origin.y() + y * scale)) != color)
                return true;
    }
    return false;
}

bool paintPage(QPainter &painter, Page page, const QRectF &sheet, Output::Paper paper, QImage &previous,
               const Output::Raster &raster)
{
    const auto k = raster.unit;
    const auto size = raster.pixels.size();
    const QRectF bounds(QPointF(raster.pixels.topLeft()) * k, QSizeF(size) * k);

    // A PDF reader can extract clipped paths, text, and entire image streams.
    // Composite lower objects that touch a cover, and anything crossing the page edge.
    QRegion above;
    QList<Stroke> vectors;
    for (int layer : {2, 1}) {
        auto it = page.strokes.end();
        while (it != page.strokes.begin()) {
            const auto &stroke = *--it;
            if (stroke.layer() != layer)
                continue;
            const auto box = stroke.footprint();
            if (!bounds.intersects(box) || !stroke.color.alpha()) {
                it = page.strokes.erase(it);
                continue;
            }
            const auto rect = box.toAlignedRect();
            const bool visible = bounds.contains(box) && !above.intersects(rect);
            if (!visible || stroke.color.alpha() == 255)
                above += rect;
            if (visible) {
                vectors.prepend(stroke);
                it = page.strokes.erase(it);
            }
        }
    }
    // Reuse the PDF image stream on repeated paper, also on sheets with only exposed vectors.
    const bool reusable = !page.isCanvas() && page.strokes.isEmpty() && page.raster.isEmpty() && !page.flattened
                          && paper.background && paper.pattern;
    QImage base;
    if (reusable && samePaperImage(page.background, previous))
        base = previous;
    else if (reusable && page.background.format() == QImage::Format_Indexed8)
        base = page.background;
    else
        base = raster.paint(page, paper);
    if (base.isNull())
        return false;
    if (reusable)
        previous = base;
    vectors.removeIf([&](const Stroke &s) { return s.isText() && !contrasts(s, base, raster); });
    if (!vectors.isEmpty() && (!page.strokes.isEmpty() || !page.raster.isEmpty() || page.flattened)) {
        // Remove the pixels underneath opaque vector marks from the embedded raster too.
        QImage mask(size, QImage::Format_ARGB32_Premultiplied);
        if (mask.isNull())
            return false;
        mask.fill(Qt::transparent);
        QPainter cover(&mask);
        cover.setRenderHint(QPainter::Antialiasing);
        cover.setRenderHint(QPainter::SmoothPixmapTransform);
        cover.translate(-raster.pixels.topLeft());
        cover.scale(1 / k, 1 / k);
        for (const auto &stroke : std::as_const(vectors))
            if (stroke.color.alpha() == 255)
                stroke.paint(cover);
        cover.end();
        for (int y = 0; y < mask.height(); ++y) {
            const auto *row = reinterpret_cast<const QRgb *>(mask.constScanLine(y));
            auto *target = reinterpret_cast<QRgb *>(base.scanLine(y));
            for (int x = 0; x < mask.width(); ++x)
                if (qAlpha(row[x]) == 255)
                    target[x] = row[x];
        }
    }

    QRectF target({}, QSizeF(size).scaled(sheet.size(), Qt::KeepAspectRatio));
    target.moveCenter(sheet.center());
    painter.save();
    painter.setRenderHint(QPainter::LosslessImageRendering);
    painter.drawImage(target, base);
    painter.translate(target.topLeft());
    painter.scale(target.width() / bounds.width(), target.height() / bounds.height());
    painter.translate(-bounds.topLeft());
    for (const auto &stroke : std::as_const(vectors)) {
        if (stroke.isText()) {
            painter.save();
            painter.translate(stroke.bounds.topLeft());
            painter.scale(pageScale, pageScale);
            drawTextObject(painter, stroke.object, stroke.color);
            painter.restore();
        } else {
            stroke.paint(painter);
        }
    }
    painter.restore();
    return true;
}
}

QString Output::pdf(QFile &file, int count, FunctionRef<QString(int, Page &)> load, Paper paper)
{
    if (count < 1)
        return "Choose at least one page.";
    QPdfWriter writer(&file);
    writer.setResolution(300);
    QPainter painter;
    QImage previous;
    for (int n = 0; n < count; ++n) {
        Page page;
        const auto error = load(n, page);
        if (!error.isEmpty())
            return QString("Cannot read page %1. %2").arg(n + 1).arg(error);
        // Freeze the frame before separating exposed vectors from the composited background.
        const Raster raster(page);
        if (page.background.isNull() || !writer.setPageLayout(layout(page.paper, raster.pixels.size())))
            return QString("Cannot prepare PDF page %1.").arg(n + 1);
        if (n == 0 ? !painter.begin(&writer) : !writer.newPage())
            return QString("Cannot write PDF page %1.").arg(n + 1);
        if (!paintPage(painter, std::move(page), {0., 0., qreal(writer.width()), qreal(writer.height())}, paper, previous, raster))
            return QString("Cannot paint PDF page %1.").arg(n + 1);
        if (file.error() != QFile::NoError)
            return file.errorString();
    }
    if (!painter.end())
        return "Cannot finish the PDF.";
    return {};
}

QString Output::pdf(const Library::Book &book, int row, const QString &destination)
{
    const auto pages = Library::noteAt(book, row).pages;
    if (pages.isEmpty() || pages.size() > 9999)
        return "Choose a note to export.";
    return saveNewFile(destination, [&](QFile &file) {
        return pdf(file, pages.size(), [&](int n, Page &page) {
            QString error;
            Library::loadPage(book, row, n, page, error);
            return error;
        });
    });
}
