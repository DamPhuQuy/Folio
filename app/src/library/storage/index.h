#pragma once

#include "library/library.h"

namespace Library {
bool checkIndex(Book &book, QString &error, const QString &source = {},
                QStringList *damaged = nullptr);
}
