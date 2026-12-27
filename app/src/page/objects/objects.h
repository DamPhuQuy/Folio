#pragma once

#include "page/page.h"

bool makeObject(Stroke &stroke, const QJsonObject &entry, const Page *page = nullptr, int replacing = 0);
void drawTextObject(QPainter &painter, const QJsonObject &entry, QColor color);
