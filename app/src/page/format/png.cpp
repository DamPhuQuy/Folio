#include "page/format/png.h"
#include "page/limits.h"

#include <QtConcurrentMap>
#include <QtEndian>
#include <algorithm>
#include <cstring>
#include <utility>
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

QByteArray clipboardImage(QImage image)
{
    if (image.isNull() || quint64(image.width()) * image.height() > PageLimits::maxPixels)
        return {};
    // Unfiltered RGBA scanlines avoid trying five PNG filters per row of sparse ink.
    image.convertTo(QImage::Format_RGBA8888);
    if (image.isNull())
        return {};
    const int stride = image.width() * 4 + 1;
    struct Band {
        int first, rows;
        QByteArray data;
        uLong checksum = 1;
    };
    QList<Band> bands;
    const int rows = std::max(16, 1024 * 1024 / stride);
    for (int y = 0; y < image.height(); y += rows)
        bands.append(Band{y, std::min(image.height() - y, rows), {}});
    const auto compress = [&](Band &band) {
        QByteArray input(stride * band.rows, Qt::Uninitialized);
        for (int row = 0; row < band.rows; ++row) {
            auto *out = input.data() + row * stride;
            *out = 0;
            std::memcpy(out + 1, image.constScanLine(band.first + row), stride - 1);
        }
        // Independent raw deflate blocks share a single zlib header and Adler-32 trailer.
        z_stream stream{};
        if (deflateInit2(&stream, Z_BEST_SPEED, Z_DEFLATED, -MAX_WBITS, 8, Z_DEFAULT_STRATEGY) != Z_OK)
            return;
        QByteArray data(deflateBound(&stream, input.size()) + 16, Qt::Uninitialized);
        stream.next_in = reinterpret_cast<Bytef *>(input.data());
        stream.avail_in = input.size();
        band.checksum = adler32(1, stream.next_in, stream.avail_in);
        stream.next_out = reinterpret_cast<Bytef *>(data.data());
        stream.avail_out = data.size();
        const bool last = band.first + band.rows == image.height();
        const int status = deflate(&stream, last ? Z_FINISH : Z_SYNC_FLUSH);
        const auto size = stream.total_out;
        const bool ok = !stream.avail_in && stream.avail_out && status == (last ? Z_STREAM_END : Z_OK);
        if (!last)
            deflateReset(&stream);
        if (deflateEnd(&stream) == Z_OK && ok) {
            data.truncate(size);
            band.data = std::move(data);
        }
    };
    if (bands.size() == 1)
        compress(bands.first());
    else
        QtConcurrent::blockingMap(bands, compress);
    QByteArray png = signature;
    appendChunk(png, "IHDR", be32(image.width()) + be32(image.height()) + QByteArray("\x08\x06\0\0\0", 5));
    appendChunk(png, "pHYs", be32(image.dotsPerMeterX()) + be32(image.dotsPerMeterY()) + '\1');
    appendChunk(png, "IDAT", QByteArrayView("\x78\x01", 2));
    uLong sum = 1;
    for (const auto &band : std::as_const(bands)) {
        if (band.data.isEmpty())
            return {};
        appendChunk(png, "IDAT", band.data);
        sum = adler32_combine(sum, band.checksum, stride * band.rows);
    }
    appendChunk(png, "IDAT", be32(sum));
    appendChunk(png, "IEND", {});
    return png;
}

static quint32 checksum(const char *tag, qsizetype length)
{
    return crc32(0, reinterpret_cast<const Bytef *>(tag), length + 4);
}

void setChunkType(QByteArray &png, qsizetype offset, QByteArrayView type)
{
    Q_ASSERT(type.size() == 4 && offset >= 0 && offset <= png.size() - 12);
    auto *start = png.data() + offset;
    const qsizetype length = qFromBigEndian<quint32>(start);
    Q_ASSERT(length <= png.size() - offset - 12);
    std::memcpy(start + 4, type.data(), 4);
    qToBigEndian<quint32>(checksum(start + 4, length), start + 8 + length);
}

void appendChunk(QByteArray &out, QByteArrayView type, QByteArrayView bytes)
{
    const auto offset = out.size();
    out.resize(offset + bytes.size() + 12);
    auto *start = out.data() + offset;
    qToBigEndian<quint32>(bytes.size(), start);
    if (!bytes.isEmpty())
        std::memcpy(start + 8, bytes.data(), bytes.size());
    setChunkType(out, offset, type);
}

QByteArray chunk(QByteArray type, const QByteArray &bytes)
{
    QByteArray result;
    appendChunk(result, type, bytes);
    return result;
}

QByteArrayView nextChunk(QByteArrayView &rest)
{
    if (rest.size() < 12)
        return {};
    const auto *ptr = rest.data();
    const qsizetype length = qFromBigEndian<quint32>(ptr);
    if (length > rest.size() - 12 || checksum(ptr + 4, length) != qFromBigEndian<quint32>(ptr + length + 8))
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
