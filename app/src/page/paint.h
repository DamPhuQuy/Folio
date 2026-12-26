#pragma once

#include "ink/stroke.h"
#include <QMap>

void paintObjects(QPainter &painter, const QMap<int, Stroke> &strokes, QRectF clip = {});
