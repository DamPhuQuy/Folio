#pragma once

#include "library/library.h"
#include "page/page.h"

namespace Output {
QImage flatten(const Page &page);
QString image(const Page &page, const QString &destination);
QString pdf(const Library::Book &book, int row, const QString &destination);
}
