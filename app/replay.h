#pragma once

#include "canvas/canvas.h"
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

    struct Frame {
        int delay;
        QHash<int, Stroke> changed;
        QList<int> removed;
        void apply(QMap<int, Stroke> &strokes) const;
    };

public:
    struct Recording {
        QMap<int, Stroke> initial;
        QList<Frame> frames;
        QByteArray encode(const Page &page) const;
    };

    explicit Replay(QQuickItem *parent = nullptr);
    Canvas *source() const { return canvas; }
    void setSource(Canvas *source);
    bool available() const { return !frames.isEmpty(); }
    bool hasOriginal() const { return !original.buffer().isEmpty(); }
    bool hasRecording() const { return stored; }
    Recording recording() const { return {initial, frames}; }
    Q_INVOKABLE void play();
    Q_INVOKABLE void playOriginal();
    Q_INVOKABLE void stop();
    void paint(QPainter *painter) override;

signals:
    void sourceChanged();
    void availableChanged();

private:
    void reset();
    void refreshRecording();
    void capture(const QHash<int, Stroke> &before, const QHash<int, Stroke> &after);
    void advance();

    QPointer<Canvas> canvas;
    QMap<int, Stroke> initial, shown;
    QList<Frame> frames;
    QElapsedTimer elapsed;
    QTimer timer;
    int index = -1;
    bool stored = false;
    QBuffer original;
    std::unique_ptr<QImageReader> reader;
    QImage paper;
    int reduction = 1;
};
