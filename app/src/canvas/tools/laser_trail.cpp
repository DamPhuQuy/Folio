#include "canvas/tools/laser_trail.h"
#include "canvas/render/stroke_node.h"
#include "ink/stroke.h"

struct LaserTrail::Beam : QQuickItem {
    explicit Beam(QQuickItem *parent) : QQuickItem(parent)
    {
        setFlag(ItemHasContents);
        ink.color = QColor("#ff293f");
    }
    QSGNode *updatePaintNode(QSGNode *old, UpdatePaintNodeData *) override
    {
        auto *node = old ? static_cast<StrokeNode *>(old) : new StrokeNode;
        node->sync(ink, window(), {}, true);
        return node;
    }
    Stroke ink;
};

LaserTrail::LaserTrail(QQuickItem *parent) : QQuickItem(parent)
{
    setObjectName("laserTrail");
    fade.setDuration(1700);
    fade.setStartValue(1.);
    fade.setKeyValueAt(1200. / 1700, 1.);
    fade.setEndValue(0.);
    connect(&fade, &QPropertyAnimation::finished, this, &LaserTrail::clear);
}

void LaserTrail::clear()
{
    fade.stop();
    qDeleteAll(childItems());
}

void LaserTrail::begin(QPointF point)
{
    if (opacity() < 1)
        clear();
    fade.stop();
    setOpacity(1);
    tip = new Beam(this);
    add(point);
}

void LaserTrail::add(QPointF point)
{
    if (!tip)
        return;
    tip->ink.appendExact(point, 1.5);
    tip->update();
}

void LaserTrail::finish(QPointF point)
{
    add(point);
    fade.start();
}
