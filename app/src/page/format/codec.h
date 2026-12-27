#pragma once

#include "page/page.h"

bool readPage(const QByteArray &png, const QJsonObject &paper, Page &page, QString &error);
QByteArray writePage(const Page &page, QString &error);
QByteArrayView replayData(QByteArrayView metadata);
bool replaceReplay(QByteArray &metadata, const QByteArray &gif);
bool replaceReplay(QByteArray &png, QByteArray &metadata, const QByteArray &gif);
QByteArray exchangePng(QByteArray png);
