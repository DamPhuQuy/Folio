#include "replay.h"
#include "page/paint.h"

#include <QPainter>
#include <QtEndian>
#include <algorithm>
#include <gif_lib.h>

namespace {
constexpr int maxGif = 64 * 1024 * 1024;

QByteArray replayGif(QByteArrayView chunks, bool &stored)
{
    while (chunks.size() >= 12) {
        const qsizetype size = qFromBigEndian<quint32>(chunks.data());
        if (size > chunks.size() - 12)
            break;
        if (chunks.sliced(4, 4) == "sINK") {
            const auto gif = chunks.sliced(8, size);
            stored = true;
            if (size < 13 || size > maxGif ||
                (!gif.startsWith("GIF87a") && !gif.startsWith("GIF89a")))
                break;
            const auto w = qFromLittleEndian<quint16>(gif.data() + 6);
            const auto h = qFromLittleEndian<quint16>(gif.data() + 8);
            if (!w || !h || w > 4096 || h > 4096)
                break;
            return gif.toByteArray();
        }
        chunks = chunks.sliced(size + 12);
    }
    return {};
}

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

QByteArray Replay::Recording::encode(const Page &page) const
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
    auto strokes = initial;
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
            frame.apply(strokes);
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

Replay::Replay(QQuickItem *parent) : QQuickPaintedItem(parent)
{
    timer.setSingleShot(true);
    connect(&timer, &QTimer::timeout, this, &Replay::advance);
}

void Replay::setSource(Canvas *source)
{
    if (source == canvas)
        return;
    if (canvas)
        disconnect(canvas, nullptr, this, nullptr);
    canvas = source;
    if (canvas) {
        connect(canvas, &Canvas::editApplied, this, &Replay::capture);
        connect(canvas, &Canvas::pageLoaded, this, &Replay::reset);
        connect(canvas, &Canvas::recordingChanged, this, &Replay::refreshRecording);
        connect(canvas, &QObject::destroyed, this, [this] {
            canvas = nullptr;
            reset();
            emit sourceChanged();
        });
    }
    reset();
    emit sourceChanged();
}

void Replay::reset()
{
    frames.clear();
    initial.clear();
    if (canvas) {
        initial = canvas->sheet().strokes;
        initial.detach(); // Pay for the index copy on page load instead of the first pen contact.
    }
    refreshRecording();
}

void Replay::refreshRecording()
{
    stop();
    stored = false;
    original.setData(canvas ? replayGif(canvas->sheet().metadata, stored) : QByteArray{});
    emit availableChanged();
}

void Replay::Frame::apply(QMap<int, Stroke> &strokes) const
{
    for (int id : removed)
        strokes.remove(id);
    for (auto it = changed.cbegin(); it != changed.cend(); ++it)
        strokes.insert(it.key(), it.value());
}

void Replay::capture(const QHash<int, Stroke> &before, const QHash<int, Stroke> &after)
{
    if (index >= 0 || reader)
        stop();
    if (before.isEmpty() && after.isEmpty())
        return;
    Frame frame;
    frame.delay = frames.isEmpty() ? 120 : std::clamp<qint64>(elapsed.elapsed(), 40, 2500);
    elapsed.start();
    frame.changed = after;
    for (auto it = before.cbegin(); it != before.cend(); ++it)
        if (!after.contains(it.key()))
            frame.removed.append(it.key());
    if (frames.size() == 400)
        frames.takeFirst().apply(initial);
    frames.append(std::move(frame));
    if (frames.size() == 1)
        emit availableChanged();
}

void Replay::play()
{
    stop();
    if (!available())
        return;
    paper = canvas->sheet().background;
    reduction = canvas->sheet().reduction;
    shown = initial;
    index = 0;
    timer.start(frames.constFirst().delay);
    update();
}

void Replay::playOriginal()
{
    stop();
    if (!hasOriginal())
        return;
    original.open(QIODevice::ReadOnly);
    reader = std::make_unique<QImageReader>(&original, "gif");
    reader->setAutoDetectImageFormat(false);
    advance();
}

void Replay::advance()
{
    if (reader) {
        paper = reader->read();
        if (!paper.isNull() && reader->canRead())
            timer.start(std::clamp(reader->nextImageDelay(), 40, 2500));
    } else if (index >= 0 && index < frames.size()) {
        frames.at(index++).apply(shown);
        if (index < frames.size())
            timer.start(frames.at(index).delay);
    }
    update();
}

void Replay::stop()
{
    timer.stop();
    reader.reset();
    original.close();
    paper = {};
    shown.clear();
    index = -1;
    update();
}

void Replay::paint(QPainter *painter)
{
    if (paper.isNull()) {
        if (reader) {
            painter->setPen(Qt::darkGray);
            painter->drawText(boundingRect(), Qt::AlignCenter, "Cannot decode the original replay GIF.");
        }
        return;
    }
    const auto fitted = QSizeF(paper.size()).scaled(size(), Qt::KeepAspectRatio);
    QRectF page({}, fitted);
    page.moveCenter(boundingRect().center());
    painter->save();
    painter->setRenderHint(QPainter::SmoothPixmapTransform);
    painter->drawImage(page, paper);
    if (!shown.isEmpty()) {
        painter->setClipRect(page);
        painter->setRenderHint(QPainter::Antialiasing);
        painter->translate(page.topLeft());
        const auto scale = fitted.width() / (paper.width() * reduction * pageScale);
        painter->scale(scale, scale);
        paintObjects(*painter, shown);
    }
    painter->restore();
}
