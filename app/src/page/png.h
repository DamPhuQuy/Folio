#pragma once

#include <QImage>
#include <QJsonObject>

namespace Png {
constexpr char signature[] = "\x89PNG\r\n\x1a\n";
QImage decode(const QByteArray &png);
QByteArray chunk(QByteArray type, const QByteArray &bytes);
QByteArrayView nextChunk(QByteArrayView &rest);
bool largePreview(const QByteArray &png, QSize logical);
QString chunkText(const QByteArray &payload);
QByteArray paperChunks(const QJsonObject &paper);
}
