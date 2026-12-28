#pragma once

#include "page/page.h"

bool readPage(const QByteArray &png, const QJsonObject &paper, Page &page, QString &error);
QByteArray writePage(const Page &page, QString &error);
QByteArray exchangePng(QByteArray png);
