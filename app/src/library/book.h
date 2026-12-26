#pragma once

#include <QJsonArray>
#include <QJsonObject>

namespace Library {
struct Book {
    QString root;
    QJsonObject index;
};

struct Note {
    QString title;
    int parent = 0;
    QJsonArray pages;
    int currentPage = 0;

    QString pageFile(int number) const { return pages.at(number)["file"].toString(); }
};
}
