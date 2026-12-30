#pragma once

#include <QImage>
#include <QJsonObject>

namespace Png {
constexpr char signature[] = "\x89PNG\r\n\x1a\n";
QByteArray clipboardImage(QImage image);
QImage decode(const QByteArray &png);
void appendChunk(QByteArray &out, QByteArrayView type, QByteArrayView bytes);
void setChunkType(QByteArray &png, qsizetype offset, QByteArrayView type);
QByteArray chunk(QByteArray type, const QByteArray &bytes);
QByteArrayView nextChunk(QByteArrayView &rest);
bool largePreview(const QByteArray &png, QSize logical);
QString chunkText(const QByteArray &payload);
QByteArray paperChunks(const QJsonObject &paper);
}
