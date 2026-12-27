#pragma once

#include "page/page.h"

#include <QPainter>
#include <utility>

namespace Adaptive {
inline bool allowed(const Page &page)
{
    return !page.flattened && page.raster.isEmpty() && page.paper[QLatin1StringView("template")] != "custom";
}

inline bool darkPaper(const Page &page)
{
    // A graph has two grid lines at (0, 0). Use the paper colour that generated the rules.
    QColor bg;
    if (allowed(page))
        bg = QColor::fromString(page.paper[QLatin1StringView("bg")].toStringView());
    if (!bg.isValid()) {
        if (page.background.isNull())
            return false;
        bg = page.background.pixelColor(0, 0);
    }
    return 0.2126 * bg.redF() + 0.7152 * bg.greenF() + 0.0722 * bg.blueF() < 0.42;
}

inline QImage paper(const Page &page, QImage image = {})
{
    if (image.isNull())
        image = page.background;
    if (!allowed(page) || image.isNull() || darkPaper(page))
        return image;

    // Recolour the displayed resolution only. Keep the spacing and antialiasing of the original.
    image = std::move(image).convertToFormat(QImage::Format_RGB32);
    if (auto *bits = image.bits()) {
        const auto stride = image.bytesPerLine();
        const int width = image.width(), height = image.height();
        for (int y = 0; y < height; ++y) {
            auto *row = reinterpret_cast<QRgb *>(bits + y * stride);
            for (int x = 0; x < width; ++x) {
                const int line = (255 - qGray(row[x])) / 2;
                row[x] = qRgb(30 + line, 34 + line, 40 + line);
            }
        }
    }
    return image.isNull() ? page.background : image;
}

inline Stroke ink(const Stroke &source)
{
    Stroke result = source;
    if (source.isImage())
        return result;

    const auto &color = source.color;
    if (qGray(color.rgb()) < 125)
        result.color = QColor::fromHsl(color.hslHue(), color.hslSaturation(), 205, color.alpha());
    if (source.isText() && !result.picture.isNull() && result.color != color) {
        QPainter painter(&result.picture);
        painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
        painter.fillRect(result.picture.rect(), QColor(result.color.rgb()));
    } else if (source.object.isEmpty() && color.alpha() < 255) {
        result.color.setAlpha(qMin(color.alpha(), 105));
    }
    return result;
}

inline void paint(QPainter &painter, const QMap<int, Stroke> &strokes)
{
    for (int layer = 0; layer < 3; ++layer)
        for (const auto &stroke : strokes)
            if (stroke.layer() == layer)
                ink(stroke).paint(painter);
}
}
