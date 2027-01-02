#pragma once

#include "page/page.h"
#include <QFont>

bool makeObject(Stroke &stroke, const QJsonObject &entry, const Page *page = nullptr, int replacing = 0);
QString textFitError(const QJsonObject &entry, QSize paper);
QFont textFont(const QJsonObject &style);
QString wrapText(QJsonObject &entry, int available);
QJsonObject textForEditing(const QJsonObject &entry);
QList<QRectF> findText(const Page &page, const QString &query);
bool validTextFrame(const QJsonObject &entry);
void drawTextObject(QPainter &painter, const QJsonObject &entry, QColor color);
