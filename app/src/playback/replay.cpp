#include "playback/replay.h"
#include "page/objects/paint.h"
#include "canvas/render/adaptive.h"

#include <QPainter>
#include <algorithm>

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
        connect(canvas, &Canvas::adaptivePaperChanged, this, &Replay::refreshPaper);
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
    session.reset(canvas ? canvas->sheet().strokes : QMap<int, Stroke>{});
    refreshRecording();
}

void Replay::refreshRecording()
{
    stop();
    stored = false;
    playable = canvas && !replayGif(canvas->sheet().metadata, stored).isEmpty();
    emit availableChanged();
}

void Replay::capture(const QMap<int, Stroke> &before, const QMap<int, Stroke> &after)
{
    if (index >= 0 || reader)
        stop();
    QElapsedTimer now;
    now.start();
    if (!session.capture(before, after, available() ? elapsed.msecsTo(now) : 0))
        return;
    elapsed = now;
    if (session.frames.size() == 1)
        emit availableChanged();
}

void Replay::refreshPaper()
{
    if (!canvas || index < 0 || reader)
        return;
    const auto &sheet = canvas->sheet();
    adaptive = canvas->adaptivePaper() && Adaptive::allowed(sheet);
    paper = adaptive ? Adaptive::paper(sheet) : sheet.background;
    update();
}

void Replay::play()
{
    stop();
    if (!available())
        return;
    reduction = canvas->sheet().reduction;
    index = 0;
    refreshPaper();
    if (session.begin(shown))
        timer.start(session.frames.constFirst().delay);
    else
        paper = {};
    update();
}

void Replay::playOriginal()
{
    stop();
    if (!hasOriginal() || !canvas)
        return;
    // Paper edits can replace the metadata. Pin its storage while the decoder borrows the GIF.
    playbackMetadata = canvas->sheet().metadata;
    const auto gif = replayGif(playbackMetadata, stored);
    original.setData(QByteArray::fromRawData(gif.data(), gif.size()));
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
    } else if (index >= 0 && index < session.frames.size()) {
        if (!session.frames.at(index++).apply(shown))
            paper = {};
        else if (index < session.frames.size())
            timer.start(session.frames.at(index).delay);
    }
    update();
}

void Replay::stop()
{
    timer.stop();
    reader.reset();
    original.close();
    original.setData({});
    playbackMetadata.clear();
    paper = {};
    shown.clear();
    index = -1;
    update();
}

void Replay::paint(QPainter *painter)
{
    if (paper.isNull()) {
        if (reader || index >= 0) {
            painter->setPen(Qt::darkGray);
            painter->drawText(boundingRect(), Qt::AlignCenter, reader ? "Cannot decode the original replay GIF."
                                                                     : "Cannot decode an image in this replay.");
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
        if (adaptive)
            Adaptive::paint(*painter, shown);
        else
            paintObjects(*painter, shown);
    }
    painter->restore();
}
