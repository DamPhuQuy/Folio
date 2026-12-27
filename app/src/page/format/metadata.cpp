#include "page/format/codec.h"
#include "page/limits.h"
#include "page/format/png.h"

#include <QtEndian>

using namespace Png;
using PageLimits::maxPage;

QByteArrayView replayData(QByteArrayView metadata)
{
    while (!metadata.isEmpty()) {
        const auto full = nextChunk(metadata);
        if (full.isEmpty())
            return {};
        if (full.sliced(4, 4) == "sINK")
            return full.sliced(8, full.size() - 12);
    }
    return {};
}

bool replaceReplay(QByteArray &metadata, const QByteArray &gif)
{
    if (metadata.size() > maxPage)
        return false;
    QByteArray extra;
    for (auto rest = QByteArrayView(metadata); !rest.isEmpty();) {
        const auto full = nextChunk(rest);
        if (full.isEmpty())
            return false;
        if (full.sliced(4, 4) != "sINK")
            extra.append(full.data(), full.size());
    }
    if (!gif.isEmpty()) {
        if (extra.size() + gif.size() + 12 > maxPage)
            return false;
        appendChunk(extra, "sINK", gif);
    }
    metadata.swap(extra);
    return true;
}

bool replaceReplay(QByteArray &png, QByteArray &metadata, const QByteArray &gif)
{
    if (png.size() < 45 || png.size() > maxPage || !png.startsWith(signature) ||
        QByteArrayView(png).sliced(12, 4) != "IHDR")
        return false;
    // Preserve the original pixels and editable payload, even for legacy pages.
    auto extra = metadata;
    if (!replaceReplay(extra, gif))
        return false;
    const auto recordingSize = gif.isEmpty() ? 0 : gif.size() + 12;
    QByteArray image(signature);
    for (auto rest = QByteArrayView(png).sliced(8); !rest.isEmpty();) {
        const auto full = nextChunk(rest);
        if (full.isEmpty())
            return false;
        const auto tag = full.sliced(4, 4);
        if (tag == "IEND") {
            if (full.size() != 12 || !rest.isEmpty() || image.size() + recordingSize + 12 > maxPage)
                return false;
            image.append(QByteArrayView(extra).last(recordingSize));
            image.append(full.data(), full.size());
            png.swap(image);
            metadata.swap(extra);
            return true;
        }
        if (tag != "sINK")
            image.append(full.data(), full.size());
    }
    return false;
}

QByteArray exchangePng(QByteArray png)
{
    // The lowercase third letter in sVec is rejected by strict PNG decoders.
    // Rename only the validated native vector chunk when exporting a .wcanvas archive.
    for (qsizetype pos = 8; pos + 12 <= png.size();) {
        const qsizetype n = qFromBigEndian<quint32>(png.constData() + pos);
        if (n > png.size() - pos - 12)
            return {};
        if (QByteArrayView(png).sliced(pos + 4, 4) == "wcVe") {
            setChunkType(png, pos, "sVec");
            break;
        }
        pos += n + 12;
    }
    return png;
}
