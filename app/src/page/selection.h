#pragma once

#include "page/page.h"
#include <QMap>
#include <QSet>

QString scaleSelection(const Page &page, const QSet<int> &selection, qreal factor, QMap<int, Stroke> &result);
