#include "page/paper/paper.h"
#include "page/limits.h"
#include "page/format/png.h"

#include <QBuffer>
#include <QPainter>
#include <cmath>
#include <cstring>

bool samePaperImage(const QImage &a, const QImage &b)
{
    if (a.format() != QImage::Format_Indexed8 || b.format() != QImage::Format_Indexed8)
        return a == b;
    // Compare the palette once instead of resolving the color of every indexed pixel.
    return a.size() == b.size() && a.sizeInBytes() == b.sizeInBytes() && a.colorTable() == b.colorTable()
        && std::memcmp(a.constBits(), b.constBits(), a.sizeInBytes()) == 0;
}

QSize paperSize(const QJsonObject &paper)
{
    // A canvas stores a single background swatch. Its size never constrains the ink.
    if (paper["size"] == "canvas")
        return {1, 1};
    static const QMap<QString, QSize> sizes{{"letter", {2500, 3235}}, {"legal", {2500, 4118}},
                                            {"a0", {9738, 13768}}, {"a1", {6878, 9738}},
                                            {"tabloid", {3235, 5000}}, {"a2", {4863, 6878}},
                                            {"a3", {3439, 4863}}, {"a4", {2432, 3439}}, {"a5", {1714, 2432}},
                                            {"a6", {1216, 1714}}, {"a7", {857, 1216}}, {"a8", {602, 857}}};
    auto size = sizes.value(paper["size"].toString("letter").toLower());
    if (paper["orientation"] == "landscape")
        size.transpose();
    return size;
}

// Horizontal ruling and margins have only four possible pixel colors. Let Qt composite
// those four swatches exactly as it does on true-color paper, including intersections.
static QImage ruledPaper(QSize size, QColor background, QColor rule, int step, QColor margin)
{
    QImage colors(2, 2, QImage::Format_RGB32);
    colors.fill(background.rgb());
    {
        QPainter painter(&colors);
        painter.fillRect(0, 1, 2, 1, rule);
        if (margin.isValid())
            painter.fillRect(1, 0, 1, 2, margin);
    }
    QImage image(size, QImage::Format_Indexed8);
    if (image.isNull())
        return {};
    image.setColorTable({colors.pixel(0, 0), colors.pixel(1, 0), colors.pixel(0, 1), colors.pixel(1, 1)});
    for (int y = 0; y < size.height(); ++y) {
        auto *row = image.scanLine(y);
        const int line = step && ((y && y % step == 0) || (y + 1 < size.height() && (y + 1) % step == 0)) ? 2 : 0;
        std::memset(row, line, image.bytesPerLine());
        if (margin.isValid()) {
            row[119] = row[120] = line + 1;
            row[size.width() - 121] = row[size.width() - 120] = line + 1;
        }
    }
    return image;
}

QImage paperImage(const QJsonObject &paper, QSize size, const QImage &custom)
{
    const auto pattern = paper["template"].toString("ruled");
    const bool graph = pattern == "graph", grid = pattern.startsWith("math");
    const auto suffix = pattern.mid(grid ? 4 : 5);
    static const QMap<QString, int> steps{{"", 55}, {"10", 27}, {"15", 41}, {"20", 55}, {"30", 80}, {"40", 110}};
    const int step = graph ? 7 : (grid || pattern.startsWith("ruled")) ? steps.value(suffix) : 0;
    const QColor bg(paper["bg"].toString("#FFFFFFFF"));
    const auto portrait = size.width() > size.height() ? size.transposed() : size;
    const bool half = portrait == paperSize({{"size", "a0"}}) || portrait == paperSize({{"size", "a1"}});
    const auto raster = half ? size / 2 : size;
    if (!bg.isValid() || raster.isEmpty() || quint64(raster.width()) * raster.height() > PageLimits::maxPixels)
        return {};
    const bool dark = 0.2126 * bg.redF() + 0.7152 * bg.greenF() + 0.0722 * bg.blueF() < 0.42;
    const QColor line = dark ? QColor(232, 238, 248, graph ? 26 : 41)
                      : graph ? QColor(121, 121, 134, 19)
                      : suffix.isEmpty() ? QColor(65, 168, 253, 102) : QColor(121, 128, 134, 76);
    const QColor border = dark ? QColor(255, 178, 201, 148) : QColor(196, 114, 141);
    const bool margins = paper["borderLines"].toBool(true);
    if (!half && size.width() > 242 && (pattern == "blank" || (pattern.startsWith("ruled") && step)))
        return ruledPaper(size, bg, line, step, margins ? border : QColor{});
    QImage image(raster, QImage::Format_RGB32);
    if (image.isNull())
        return {};
    image.fill(bg.rgb());
    QPainter painter(&image);
    if (half) {
        painter.scale(0.5, 0.5);
        painter.setRenderHint(QPainter::Antialiasing);
    }
    const auto w = size.width(), h = size.height();
    if (step) {
        if (graph) {
            const QColor edge = dark ? QColor(232, 238, 248, 71) : QColor(119, 126, 133, 75);
            painter.fillRect(0, 0, w, 1, edge);
            painter.fillRect(0, 0, 1, h, edge);
        }
        for (int y = step; y < h; y += step)
            painter.fillRect(0, y - 1, w, 2, line);
        if (grid || graph)
            for (int x = step; x < w; x += step)
                painter.fillRect(x - 1, 0, 2, h, line);
    } else if (pattern == "dotted10" || pattern == "dotted20") {
        const bool small = pattern == "dotted10";
        const int pitch = small ? 27 : 55;
        const qreal radius = small ? 2 : 3.8, offset = small ? 1.5 : 3.5;
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        painter.setBrush(dark ? QColor(232, 238, 248, 77)
                              : small ? QColor(117, 117, 117, 76) : QColor(121, 121, 121, 77));
        for (int y = pitch - 2; y < h; y += pitch)
            for (int x = pitch - 2; x < w; x += pitch)
                painter.drawEllipse(QPointF(x + offset, y + offset), radius, radius);
    } else if (pattern == "isometric") {
        const auto run = h * std::sqrt(3.);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(QPen(dark ? QColor(225, 233, 245, 28) : QColor(114, 124, 132, 27), 2));
        for (int k = -qCeil(run / 38); k <= qCeil(w / 38.); ++k) {
            const qreal x = k * 38;
            painter.drawLine(QLineF(x, 0, x + run, h));
            painter.drawLine(QLineF(x, 0, x - run, h));
        }
        for (qreal x = 19; x < w; x += 37.6)
            painter.fillRect(qRound(x), 0, 1, h, dark ? QColor(122, 180, 255, 26) : QColor(59, 167, 255, 15));
        for (int x = 189; x < w; x += 188)
            painter.fillRect(x, 0, 2, h, dark ? QColor(122, 180, 255, 71) : QColor(59, 167, 255, 54));
    } else if (pattern == "music") {
        const auto line = dark ? QColor(232, 238, 248, 128) : QColor(155, 155, 155);
        for (int top = 171; top < h; top += 209)
            for (int i = 0; i < 5; ++i)
                painter.fillRect(0, top + i * 23 - 1, w, 2, line);
    } else if (pattern == "todo") {
        const auto line = dark ? QColor(232, 238, 248, 41) : QColor(121, 121, 134, 76);
        painter.setPen(QPen(dark ? QColor(232, 238, 248, 87) : QColor(155, 155, 155), 2));
        for (int y = 219; y < h; y += 110) {
            painter.fillRect(0, y - 1, w, 2, line);
            painter.drawRect(172, y + 29, 48, 52);
        }
    } else if (pattern == "custom") {
        if (custom.isNull() || quint64(custom.width()) * custom.height() > PageLimits::maxPixels)
            return {};
        QRectF source({}, QSizeF(size).scaled(custom.size(), Qt::KeepAspectRatio));
        source.moveCenter(QPointF(custom.width() / 2., custom.height() / 2.));
        painter.setRenderHint(QPainter::SmoothPixmapTransform);
        painter.drawImage(QRectF({}, size), custom, source);
    } else if (pattern != "blank") {
        return {};
    }
    if (margins) {
        painter.fillRect(119, 0, 2, h, border);
        painter.fillRect(w - 121, 0, 2, h, border);
    }
    return image;
}

Page blankPage(const QJsonObject &paper, const QImage &custom)
{
    const auto size = paperSize(paper);
    Page page;
    page.paper = paper;
    page.background = paperImage(paper, size, custom);
    if (page.background.isNull())
        return {};
    page.reduction = size.width() / page.background.width();
    page.metadata = Png::paperChunks(paper);
    if (!custom.isNull()) {
        QBuffer data(&page.raster);
        if (!data.open(QIODevice::WriteOnly) || !page.background.save(&data, "PNG"))
            return {};
        page.metadata += Png::chunk("wcBg", "1");
    }
    return page;
}

Page blankCanvas()
{
    return blankPage({{"size", "canvas"}, {"template", "blank"}, {"bg", "#ffffff"}, {"borderLines", false}});
}
