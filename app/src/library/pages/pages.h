#pragma once

#include "library/library.h"

struct Page;

namespace Library {
bool appendBlank(Book &book, int row, const QString &title, int parent, QString &error);
bool movePage(Book &book, int row, int number, int destination, QString &error);
bool duplicatePage(Book &book, int row, int number, Page &page, QString &error);
bool removePage(Book &book, int row, int &number, Page &page, QString &error);
}
