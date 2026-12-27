#pragma once

#include "library/library.h"

struct Page;

namespace Library {
struct SaveResult {
    QJsonObject index;
    QString error;
};

bool loadPage(const Book &book, int row, int &number, Page &page, QString &error);
SaveResult savePage(Book book, int row, int number, const Page &page);
bool saveReplay(const Book &book, const QString &file, const Page &page, const QByteArray &gif,
                QByteArray &metadata, QString &error);
}
