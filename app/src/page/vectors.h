#pragma once

#include "page/page.h"

bool readVectors(const QByteArray &bytes, bool native, Page &page, bool requireBase);
QByteArray vectorBytes(const Page &page);
