#pragma once

#include "page/page.h"

bool samePaperImage(const QImage &a, const QImage &b);
QSize paperSize(const QJsonObject &paper);
QImage paperImage(const QJsonObject &paper, QSize size, const QImage &custom = {});
Page blankPage(const QJsonObject &paper = {}, const QImage &custom = {});
Page blankCanvas();
QString preparePaper(const Page &page, const QJsonObject &paper, const QImage &custom, Page &next);
void swapPaper(Page &page, Page &other);
