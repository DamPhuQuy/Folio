#pragma once

#include "support/function_ref.h"
#include "library/library.h"
#include "page/page.h"
#include <QSet>
#include <stop_token>
class QFile;

namespace Output {
struct Paper {
    bool background = true;
    bool pattern = true;
};
QImage flatten(const Page &page, Paper paper = {});
QImage flatten(const Page &page, Paper paper, std::stop_token stop);
QImage selection(const Page &page, const QSet<int> &ids);
QString image(const Page &page, const QString &destination);
QString pdf(QFile &file, int count, FunctionRef<QString(int, Page &)> load, Paper paper = {});
QString pdf(const Library::Book &book, int row, const QString &destination);
}
