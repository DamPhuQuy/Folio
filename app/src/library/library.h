#pragma once

#include "library/book.h"
#include <QLockFile>
#include <memory>

namespace Library {
QString pageFile(int id, int zeroBasedPage);
QString pageDirectory(const Book &book);
std::unique_ptr<QLockFile> lockLibrary(const Book &book);
bool create(const QString &parent, Book &out, QString &error);
bool importCopy(const QString &source, const QString &parent, Book &out, QString &error);
bool open(const QString &root, Book &out, QString &error);
bool saveIndex(const Book &book, QString &error);
bool readPng(const Book &book, const QString &file, QByteArray &bytes, QString &error);
bool savePng(const Book &book, const QString &file, const QByteArray &bytes, QString &error,
             bool newOnly = false);
}
