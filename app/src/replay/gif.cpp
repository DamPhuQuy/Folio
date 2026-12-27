#include "replay/recording.h"
#include "page/format/codec.h"
#include "page/objects/paint.h"

#include <QPainter>
#include <QtEndian>
#include <gif_lib.h>
#include <memory>

namespace {
constexpr int maxGif = 64 * 1024 * 1024;

int appendGif(GifFileType *gif, const GifByteType *data, int count)
{
    auto &bytes = *static_cast<QByteArray *>(gif->UserData);
    if (count < 0 || bytes.size() > maxGif)
        return 0;
    bytes.append(reinterpret_cast<const char *>(data), count);
    return count;
}

bool writeFrame(GifFileType *gif, const QImage &image, QPoint at, int delay)
{
    auto pixels = image.convertToFormat(QImage::Format_Indexed8, Qt::ThresholdDither);
    if (pixels.isNull())
        return false;
    auto palette = std::unique_ptr<ColorMapObject, decltype(&GifFreeMapObject)>(
        GifMakeMapObject(256, nullptr), GifFreeMapObject);
    if (!palette)
        return false;
    const auto colors = pixels.colorTable();
    for (int i = 0; i < 256; ++i) {
        const auto rgb = colors.value(i);
        palette->Colors[i] = {GifByteType(qRed(rgb)), GifByteType(qGreen(rgb)), GifByteType(qBlue(rgb))};
    }
    GraphicsControlBlock control{DISPOSE_DO_NOT, false, (delay + 5) / 10, NO_TRANSPARENT_COLOR};
    GifByteType extension[4];
    EGifGCBToExtension(&control, extension);
    if (EGifPutExtension(gif, GRAPHICS_EXT_FUNC_CODE, 4, extension) != GIF_OK ||
        EGifPutImageDesc(gif, at.x(), at.y(), pixels.width(), pixels.height(), false, palette.get()) != GIF_OK)
        return false;
    for (int y = 0; y < pixels.height(); ++y)
        if (EGifPutLine(gif, pixels.scanLine(y), pixels.width()) != GIF_OK)
            return false;
    return true;
}
}

QByteArrayView replayGif(QByteArrayView metadata, bool &stored)
{
    const auto gif = replayData(metadata);
    stored = !gif.isNull();
    if (gif.size() < 13 || gif.size() > maxGif ||
        (!gif.startsWith("GIF87a") && !gif.startsWith("GIF89a")))
        return {};
    const auto w = qFromLittleEndian<quint16>(gif.data() + 6);
    const auto h = qFromLittleEndian<quint16>(gif.data() + 8);
    if (!w || !h || w > 4096 || h > 4096)
        return {};
    return gif;
}

QByteArray Recording::encode(const Page &page) const
{
    const auto &background = page.background;
    if (frames.isEmpty() || background.isNull())
        return {};
    auto size = background.size();
    if (size.width() > 1280 || size.height() > 1280)
        size.scale(1280, 1280, Qt::KeepAspectRatio);
    const auto paper = background.scaled(size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                           .convertToFormat(QImage::Format_RGB32);
    if (paper.isNull())
        return {};
    QByteArray bytes;
    auto *gif = EGifOpen(&bytes, appendGif, nullptr);
    if (!gif)
        return {};
    EGifSetGifVersion(gif, true);
    bool ok = EGifPutScreenDesc(gif, size.width(), size.height(), 8, 0, nullptr) == GIF_OK;
    const auto scale = size.width() / (page.documentSize().width() * pageScale);
    QMap<int, Stroke> strokes;
    ok = ok && begin(strokes);
    auto area = paper.rect();
    const auto include = [&](const Stroke &stroke) {
        const auto pad = stroke.maxRadius * scale + 2;
        area |= QRectF(stroke.bounds.topLeft() * scale, stroke.bounds.size() * scale)
                    .adjusted(-pad, -pad, pad, pad).toAlignedRect();
    };
    for (int i = 0; ok && i <= frames.size(); ++i) {
        if (i) {
            const auto &frame = frames.at(i - 1);
            area = {};
            // Redraw both the vacated and new bounds, including underlying layers.
            for (int id : frame.removed)
                include(strokes.value(id));
            for (auto it = frame.changed.cbegin(); it != frame.changed.cend(); ++it) {
                if (strokes.contains(it.key()))
                    include(strokes.value(it.key()));
                include(it.value());
            }
            if (!frame.apply(strokes)) {
                ok = false;
                break;
            }
            area &= paper.rect();
            if (area.isEmpty())
                area = QRect(0, 0, 1, 1);
        }
        QImage patch = paper.copy(area);
        if (patch.isNull()) {
            ok = false;
            break;
        }
        QPainter painter(&patch);
        painter.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        painter.translate(-area.topLeft());
        painter.scale(scale, scale);
        paintObjects(painter, strokes, QRectF(QPointF(area.topLeft()) / scale, QSizeF(area.size()) / scale));
        painter.end();
        ok = writeFrame(gif, patch, area.topLeft(), i < frames.size() ? frames.at(i).delay : 1000);
    }
    if (EGifCloseFile(gif, nullptr) != GIF_OK || !ok || bytes.size() > maxGif)
        return {};
    return bytes;
}
