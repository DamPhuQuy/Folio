#pragma once

#include <QList>
#include <QColor>
#include <QImage>
#include <QJsonObject>
#include <QRectF>
#include <optional>

class QPainter;

struct Sample {
    QPointF point;
    qreal radius;
};

struct Stroke {
    QList<Sample> samples;
    QRectF bounds;
    qreal maxRadius = 0;
    QColor color{0x17, 0x2f, 0x49};
    bool pencil = false;
    QJsonObject object;
    QImage picture;

    bool isText() const { return object.contains(QLatin1StringView("txt")); }
    bool isImage() const { return object.contains(QLatin1StringView("data")); }
    int layer() const { return isImage() ? 0 : isText() ? 2 : 1; }

    void append(QPointF point, qreal radius);
    void appendExact(QPointF point, qreal radius);
    void paint(QPainter &painter) const;
    void follow(QPointF previous, QPointF target, qreal widthMm, quint64 elapsedMs,
                bool calligraphy = false, qreal pressure = 0.5);
    bool hit(QPointF from, QPointF to, qreal eraserRadius) const;
    std::optional<QList<Stroke>> cut(QPointF from, QPointF to, qreal eraserRadius) const;
};

qreal penRadius(qreal widthMm, bool calligraphy, qreal pressure);
