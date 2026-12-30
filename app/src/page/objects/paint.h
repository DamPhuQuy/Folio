#pragma once

#include "ink/stroke.h"
#include <QMap>
#include <QSet>
#include <stop_token>

void paintObjects(QPainter &painter, const QMap<int, Stroke> &strokes, QRectF clip = {},
                  std::stop_token stop = {}, const QSet<int> *selection = nullptr);
