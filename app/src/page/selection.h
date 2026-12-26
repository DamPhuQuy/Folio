#pragma once

#include "page/page.h"
#include <QHash>
#include <QSet>

QString scaleSelection(const Page &page, const QSet<int> &selection, qreal factor, QHash<int, Stroke> &result);
