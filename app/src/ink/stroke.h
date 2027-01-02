#pragma once

#include <QList>
#include <QColor>
#include <QImage>
#include <QJsonObject>
#include <QRectF>
#include <optional>

class QPainter;

struct PenProfile {
    qreal smoothingMs = 9;
    qreal maxTrail = 4;
    int settleMs = 18;
    std::optional<bool> pressure;
    qreal minimum = 0, sensitivity = 1, midpoint = 0.5;
    qreal taperStart = 0, taperEnd = 0;

    qreal response(qreal input) const;
};

struct Sample {
    QPointF point;
    qreal radius;
    qreal pressure = -1; // Unknown for mouse input and legacy diameter samples.
};

struct Stroke {
    QList<Sample> samples;
    QRectF bounds;
    qreal maxRadius = 0;
    QColor color{0x17, 0x2f, 0x49};
    bool pencil = false;
    QJsonObject object;
    QImage picture;

    // Independent of paint order. Cutting a stroke can renumber the strokes after it.
    struct Links {
        int group = 0, node = 0, start = 0, end = 0;
        bool locked = false;
        bool operator==(const Links &) const = default;
    } links;

    bool isText() const { return object.contains(QLatin1StringView("txt")); }
    bool isImage() const { return object.contains(QLatin1StringView("data")); }
    bool isContainer() const
    {
        return samples.size() >= 3 && (object["kind"] == "rectangle" || object["kind"] == "ellipse");
    }
    int layer() const { return isImage() ? 0 : isText() ? 2 : 1; }
    QRectF footprint() const { return bounds.adjusted(-maxRadius, -maxRadius, maxRadius, maxRadius); }

    void append(QPointF point, qreal radius, qreal pressure = -1);
    void appendExact(QPointF point, qreal radius, qreal pressure = -1);
    void paint(QPainter &painter) const;
    bool follow(QPointF previous, QPointF target, qreal widthMm, quint64 elapsedMs,
                bool calligraphy = false, qreal pressure = -1, const PenProfile &profile = {});
    void taper(const PenProfile &profile);
    bool hit(QPointF from, QPointF to, qreal eraserRadius) const;
    std::optional<QList<Stroke>> cut(QPointF from, QPointF to, qreal eraserRadius) const;
};

qreal penRadius(qreal widthMm, bool calligraphy, qreal pressure);
