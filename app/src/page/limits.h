#pragma once

#include <QtGlobal>

namespace PageLimits {
constexpr int maxPage = 200 * 1024 * 1024, maxVectors = 64 * 1024 * 1024;
constexpr quint64 maxPixels = 40'000'000;
constexpr qreal markerScale = 1.65, pencilScale = 0.6, highlighterScale = 4.2, maxWidth = 4096;
}
