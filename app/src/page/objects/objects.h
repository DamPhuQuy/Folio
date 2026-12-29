#pragma once

#include "page/page.h"

bool makeObject(Stroke &stroke, const QJsonObject &entry, const Page *page = nullptr, int replacing = 0);
QString textFitError(const QJsonObject &entry, QSize paper);
void drawTextObject(QPainter &painter, const QJsonObject &entry, QColor color);
