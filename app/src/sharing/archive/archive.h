#pragma once

#include <QString>
#include <memory>
#include <zip.h>

namespace Exchange {
inline constexpr int maxPages = 9999;
inline constexpr qint64 maxEntry = 200 * 1024 * 1024;
inline constexpr qint64 maxTotal = 1024 * 1024 * 1024;
using Archive = std::unique_ptr<zip_t, decltype(&zip_discard)>;

inline bool fail(QString &error, const QString &message)
{
    error = message;
    return false;
}
}
