#pragma once

#include "ink/stroke.h"
#include <QMap>
#include <stop_token>

void paintObjects(QPainter &painter, const QMap<int, Stroke> &strokes, QRectF clip = {});
void paintObjects(QPainter &painter, const QMap<int, Stroke> &strokes, QRectF clip, std::stop_token stop);
