#include "canvas/tools/stencil.h"
#include "ink/stroke.h"

#include <QLineF>
#include <QPainter>
#include <algorithm>
#include <cmath>
#include <numbers>

Stencil::Stencil(QQuickItem *parent, bool ruler, QPointF pivot)
    : QQuickPaintedItem(parent), ruler(ruler), pivot(pivot)
{
    setObjectName("stencil");
    setAntialiasing(true);
    connect(parent, &QQuickItem::scaleChanged, this, &Stencil::resize);
    for (auto *item = parent->parentItem(); item; item = item->parentItem()) {
        if (item->clip()) {
            viewport = item;
            connect(item, &QQuickItem::heightChanged, this, &Stencil::resize);
            connect(item, &QQuickItem::widthChanged, this, &Stencil::resize);
            break;
        }
    }
    resize();
}

void Stencil::resize()
{
    const auto zoom = parentItem()->scale();
    if (zoom <= 0)
        return;
    setScale(1 / zoom);
    const auto span = std::min(parentItem()->width(), parentItem()->height()) * zoom;
    const auto limit = viewport ? std::min(viewport->width(), viewport->height()) * 0.47 : 480.;
    radius = std::clamp(std::min(span * 0.26, limit), 96., 480.);
    const auto length = std::min(4096., 2 * std::hypot(parentItem()->width(), parentItem()->height()) * zoom);
    setSize(ruler ? QSizeF(length, 104) : QSizeF(2 * radius + 8, 2 * radius + 8));
    grip = {0, ruler ? 30. : -24.};
    knob = ruler ? QPointF(std::clamp(span * 0.35, 72., 160.), 30)
                 : QPointF(0, 28 - radius);
    setPosition(pivot - boundingRect().center());
    update();
}

void Stencil::turn(qreal degrees)
{
    setRotation(std::remainder(degrees, 360.));
    update();
}

void Stencil::paint(QPainter *p)
{
    p->translate(boundingRect().center());
    const QColor teal("#086f70");
    p->setBrush(QColor(236, 249, 251, 195));
    p->setPen(QPen(teal, 1.5));
    QFont font;
    font.setPixelSize(11);
    p->setFont(font);
    if (ruler) {
        p->drawRect(QRectF(-width() / 2, 0, width(), 49));
        const auto mm = 4 / scale();
        for (int i = -int(width() / mm / 2); i <= width() / mm / 2; ++i) {
            if ((mm < 3 && i % 5) || (mm < 1.5 && i % 10))
                continue;
            const auto x = i * mm;
            p->drawLine(QPointF(x, 0), QPointF(x, i % 10 == 0 ? 12 : i % 5 == 0 ? 8 : 4));
            if (i % (mm < 2 ? 50 : 10) == 0 && i != 0)
                p->drawText(QRectF(x - 15, 13, 30, 16), Qt::AlignCenter, QString::number(std::abs(i) / 10));
        }
    } else {
        p->drawPie(QRectF(-radius, -radius, 2 * radius, 2 * radius), 0, 180 * 16);
        p->save();
        for (int i = 0; i <= 180; i += 5) {
            p->drawLine(QPointF(radius, 0), QPointF(radius - (i % 10 ? 5 : 11), 0));
            if (i % 30 == 0 && i != 90) {
                p->save();
                p->translate(radius - 24, i == 0 ? -10 : i == 180 ? 10 : 0);
                p->rotate(i);
                p->drawText(QRectF(-16, -8, 32, 16), Qt::AlignCenter, QString::number(i));
                p->restore();
            }
            p->rotate(-5);
        }
        p->restore();
    }
    for (const auto &handle : {grip, knob}) {
        p->save();
        p->translate(handle);
        p->rotate(-rotation());
        p->setPen(QPen(Qt::white, 2));
        p->setBrush(teal);
        p->drawEllipse(QPointF(), 17, 17);
        if (handle == grip) {
            p->drawText(QRectF(-17, -10, 34, 20), Qt::AlignCenter, QString::number(qRound(rotation())) + "°");
        } else {
            p->drawArc(QRectF(-7, -7, 14, 14), 0, 290 * 16);
            p->drawLine(7, 0, 3, -3);
            p->drawLine(7, 0, 10, -4);
        }
        p->restore();
    }
}

QPointF Stencil::local(QPointF point) const
{
    return mapFromItem(parentItem(), point) - boundingRect().center();
}

void Stencil::press(QPointF point)
{
    const auto p = local(point);
    const QLineF ray({}, p);
    if (QLineF(p, grip).length() <= 18) {
        action = Move;
        offset = pivot - point;
    } else if (QLineF(p, knob).length() <= 18) {
        action = Turn;
    } else if (ruler ? std::abs(p.y()) <= 12 && std::abs(p.x()) <= width() / 2 :
               std::abs(ray.length() - radius) <= 12 && (ray.angle() <= 188 || ray.angle() >= 352)) {
        action = Snap;
    }
}

void Stencil::drag(QPointF point)
{
    if (action == Move) {
        pivot = point + offset;
        const auto area = parentItem()->boundingRect();
        pivot.setX(std::clamp(pivot.x(), area.left(), area.right()));
        pivot.setY(std::clamp(pivot.y(), area.top(), area.bottom()));
        setPosition(pivot - boundingRect().center());
    } else if (point != pivot) {
        const auto angle = QLineF({}, knob).angle() - QLineF(pivot, point).angle();
        const auto straight = std::round(angle / 45.) * 45.;
        turn(std::abs(angle - straight) < 4 ? straight : std::round(angle));
    }
}

void Stencil::draw(Stroke &stroke, QPointF point, qreal width, bool nib, qreal pressure, const PenProfile &profile)
{
    const auto append = [&](QPointF p) {
        const auto exact = mapToItem(parentItem(), boundingRect().center() + p);
        stroke.follow(exact, exact, width, 0, nib, pressure, profile);
    };
    const auto pos = local(point);
    if (ruler) {
        append({pos.x(), 0});
        return;
    }
    if (pos.isNull())
        return;
    const auto angle = QLineF({}, pos).angle();
    const auto end = angle > 270 ? 0. : std::min(angle, 180.);
    // A sparse tablet report must follow the arc instead of cutting a chord.
    const auto start = stroke.samples.isEmpty() ? end : lastAngle;
    const auto steps = std::max(1, qCeil(std::abs(end - start) * std::numbers::pi / 180 * std::sqrt(radius / 2)));
    for (int i = 1; i <= steps; ++i)
        append(QLineF::fromPolar(radius, std::lerp(start, end, qreal(i) / steps)).p2());
    lastAngle = end;
}
