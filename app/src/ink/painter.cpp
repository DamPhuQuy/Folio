#include "ink/stroke.h"
#include "ink/path.h"

#include <QPainter>

void Stroke::paint(QPainter &painter) const
{
    if (!picture.isNull())
        painter.drawImage(bounds, picture);
    else if (object.isEmpty())
        painter.fillPath(Ink::outline(samples, 0, samples.size()), color);
    else if (object["fill"].toBool())
        painter.fillPath(Ink::shapePath(*this), color);
    else
        painter.strokePath(Ink::shapePath(*this), QPen(color, maxRadius * 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
}
