#pragma once

#include <QPointer>
#include <QQuickPaintedItem>

struct Stroke;
struct PenProfile;

// The guide texture only changes on zoom or rotation. Its transform also
// maps tablet and mouse samples, so both inputs follow the painted edge.
class Stencil : public QQuickPaintedItem {
public:
    Stencil(QQuickItem *parent, bool ruler, QPointF pivot);
    bool isRuler() const { return ruler; }
    bool dragging() const { return action == Move || action == Turn; }
    bool snapping() const { return action == Snap; }
    void release() { action = Free; }
    void turn(qreal degrees);
    void press(QPointF point);
    void drag(QPointF point);
    void draw(Stroke &stroke, QPointF point, qreal width, bool nib, qreal pressure, const PenProfile &profile);
    void paint(QPainter *p) override;

private:
    void resize();
    QPointF local(QPointF point) const;

    const bool ruler;
    QPointer<QQuickItem> viewport;
    enum { Free, Move, Turn, Snap } action = Free;
    QPointF pivot, grip, knob, offset;
    qreal radius = 0, lastAngle = 0;
};
