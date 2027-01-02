#pragma once

#include "page/page.h"
#include <QJsonArray>

void appendLinks(QJsonArray &entries, int id, const Stroke::Links &links);
bool readLinks(Page &page, const QJsonArray &entries);

bool readVectors(const QByteArray &bytes, bool native, Page &page, bool requireBase);
QByteArray vectorBytes(const Page &page);
