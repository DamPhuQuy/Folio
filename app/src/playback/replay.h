#pragma once

#include "canvas/canvas.h"
#include "replay/recording.h"
#include <QBuffer>
#include <QElapsedTimer>
#include <QImageReader>
#include <QQuickPaintedItem>
#include <memory>

class Replay : public QQuickPaintedItem {
    Q_OBJECT
    QML_NAMED_ELEMENT(Replay)
    Q_PROPERTY(Canvas *source READ source WRITE setSource NOTIFY sourceChanged)
    Q_PROPERTY(bool available READ available NOTIFY availableChanged)
    Q_PROPERTY(bool hasOriginal READ hasOriginal NOTIFY availableChanged)
    Q_PROPERTY(bool hasRecording READ hasRecording NOTIFY availableChanged)

public:
    explicit Replay(QQuickItem *parent = nullptr);
    Canvas *source() const { return canvas; }
    void setSource(Canvas *source);
    bool available() const { return !session.frames.isEmpty(); }
    bool hasOriginal() const { return playable; }
    bool hasRecording() const { return stored; }
    Recording recording() const { return session; }
    Q_INVOKABLE void play();
    Q_INVOKABLE void playOriginal();
    Q_INVOKABLE void stop();
    void paint(QPainter *painter) override;

signals:
    void sourceChanged();
    void availableChanged();

private:
    void reset();
    void refreshPaper();
    bool adaptive = false;
    void refreshRecording();
    void capture(const QMap<int, Stroke> &before, const QMap<int, Stroke> &after);
    void advance();

    QPointer<Canvas> canvas;
    Recording session;
    QMap<int, Stroke> shown;
    QElapsedTimer elapsed;
    QTimer timer;
    int index = -1;
    bool stored = false;
    bool playable = false;
    QByteArray playbackMetadata;
    QBuffer original;
    std::unique_ptr<QImageReader> reader;
    QImage paper;
    int reduction = 1;
};
