#pragma once

#include "library/library.h"
#include "page/page.h"
#include <functional>
#include <stop_token>
class QFile;

namespace Output {
struct Paper {
    bool background = true;
    bool pattern = true;
};
QImage flatten(const Page &page, Paper paper = {});
QImage flatten(const Page &page, Paper paper, std::stop_token stop);
QString image(const Page &page, const QString &destination);
QString pdf(QFile &file, int count, const std::function<QString(int, Page &)> &load, Paper paper = {});
QString pdf(const Library::Book &book, int row, const QString &destination);
}
