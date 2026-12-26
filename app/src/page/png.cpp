#include "page/png.h"
#include "page/limits.h"

#include <QtEndian>
#include <zlib.h>

namespace Png {
QImage decode(const QByteArray &png)
{
    if (png.size() < 33 || !png.startsWith(signature) || QByteArrayView(png).sliced(12, 4) != "IHDR")
        return {};
    const quint64 w = qFromBigEndian<quint32>(png.constData() + 16);
    const quint64 h = qFromBigEndian<quint32>(png.constData() + 20);
    if (w * h > PageLimits::maxPixels)
        return {};
    return QImage::fromData(png, "PNG");
}

static QByteArray be32(quint32 n)
{
    n = qToBigEndian(n);
    return QByteArray(reinterpret_cast<const char *>(&n), 4);
}

QByteArray chunk(QByteArray type, const QByteArray &bytes)
{
    type += bytes;
    return be32(type.size() - 4) + type + be32(crc32(0, reinterpret_cast<const Bytef *>(type.data()), type.size()));
}

QByteArrayView nextChunk(QByteArrayView &rest)
{
    if (rest.size() < 12)
        return {};
    const auto *ptr = reinterpret_cast<const Bytef *>(rest.data());
    const qsizetype length = qFromBigEndian<quint32>(ptr);
    if (length > rest.size() - 12 || crc32(0, ptr + 4, length + 4) != qFromBigEndian<quint32>(ptr + length + 8))
        return {};
    const auto full = rest.first(length + 12);
    rest = rest.sliced(full.size());
    return full;
}

// Verify a full-size preview without allocating a 134 MP bitmap.
// Only v2/v3 pages with a complete, editable representation can skip the preview.
bool largePreview(const QByteArray &png, QSize logical)
{
    if (png.size() < 45 || png.sliced(12, 4) != "IHDR" || png[24] != 8 ||
        (png[25] != 2 && png[25] != 6) || png[26] || png[27] || png[28] ||
        qFromBigEndian<quint32>(png.constData() + 16) != quint32(logical.width()) ||
        qFromBigEndian<quint32>(png.constData() + 20) != quint32(logical.height()))
        return false;
    z_stream stream{};
    if (inflateInit(&stream) != Z_OK)
        return false;
    const auto row = 1 + logical.width() * (png[25] == 6 ? 4 : 3);
    QByteArray scanline(row, Qt::Uninitialized);
    int status = Z_OK;
    for (auto rest = QByteArrayView(png).sliced(8); !rest.isEmpty() && status == Z_OK;) {
        const auto full = nextChunk(rest);
        if (full.isEmpty())
            break;
        if (full.sliced(4, 4) != "IDAT")
            continue;
        stream.next_in = reinterpret_cast<Bytef *>(const_cast<char *>(full.data() + 8));
        stream.avail_in = full.size() - 12;
        while (stream.avail_in && status == Z_OK) {
            if (!stream.avail_out) {
                stream.next_out = reinterpret_cast<Bytef *>(scanline.data());
                stream.avail_out = row;
            }
            status = inflate(&stream, Z_NO_FLUSH);
            if (stream.total_out > uLong(row * logical.height()) ||
                (!stream.avail_out && quint8(scanline[0]) > 4))
                status = Z_DATA_ERROR;
        }
    }
    const bool valid = status == Z_STREAM_END && !stream.avail_in && stream.total_out == uLong(row * logical.height());
    inflateEnd(&stream);
    return valid;
}

static QByteArray textChunk(const char *type, const QString &text)
{
    const auto bytes = text.toUtf8();
    return chunk(type, be32(bytes.size()) + bytes);
}

QString chunkText(const QByteArray &payload)
{
    if (payload.size() < 4 || qFromBigEndian<quint32>(payload) != payload.size() - 4)
        return {};
    return QString::fromUtf8(payload.sliced(4));
}

QByteArray paperChunks(const QJsonObject &paper)
{
    const auto pattern = paper["template"].toString("ruled");
    const auto path = pattern == "blank" || pattern == "custom" ? QString()
                                                                : "/Assets/Paper/Square/HighRes/" + pattern + ".png";
    auto size = paper["size"].toString("letter");
    if (!size.isEmpty())
        size[0] = size.at(0).toUpper();
    return chunk("sVER", be32(3)) + chunk("sLYT", QByteArray(1, paper["orientation"] == "landscape"))
           + chunk("sBKG", QByteArray(1, !path.isEmpty())) + chunk("sCRP", QByteArray(1, 1))
           + textChunk("sSTD", size) + textChunk("sPNA", path)
           + textChunk("sBKC", paper["bg"].toString("#FFFFFFFF"))
           + chunk("sBRL", QByteArray(1, paper["borderLines"].toBool(true)));
}
}
