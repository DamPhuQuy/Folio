#pragma once

#include "page/page.h"
#include <QMap>
#include <QSet>
#include <QTransform>

QString scaleSelection(const Page &page, const QSet<int> &selection, qreal factor, QMap<int, Stroke> &result);
QString placeSelection(const Page &page, const QMap<int, Stroke> &group, int lastId, QPointF center,
                       qreal &factor, QMap<int, Stroke> &result);
QString turnSelection(const Page &page, const QSet<int> &selection, const QTransform &turn, QRectF paper,
                      QPointF &shift, QMap<int, Stroke> *result = nullptr);
