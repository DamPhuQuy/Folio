#pragma once

#include <QPointer>
#include <QPropertyAnimation>
#include <QQuickItem>

// Transient strokes use the same incremental mesh as the pen, in a separate
// scene graph branch that never enters the page, history or recorder.
class LaserTrail : public QQuickItem {
public:
    explicit LaserTrail(QQuickItem *parent);
    void clear();
    void begin(QPointF point);
    void add(QPointF point);
    void finish(QPointF point);

private:
    struct Beam;
    QPropertyAnimation fade{this, "opacity"};
    QPointer<Beam> tip;
};
