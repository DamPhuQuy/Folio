#include "page/format/codec.h"
#include "page/format/png.h"

#include <QtEndian>

QByteArray exchangePng(QByteArray png)
{
    // The lowercase third letter in sVec is rejected by strict PNG decoders.
    // Rename only the validated native vector chunk when exporting a .wcanvas archive.
    for (qsizetype pos = 8; pos + 12 <= png.size();) {
        const qsizetype n = qFromBigEndian<quint32>(png.constData() + pos);
        if (n > png.size() - pos - 12)
            return {};
        if (QByteArrayView(png).sliced(pos + 4, 4) == "wcVe") {
            Png::setChunkType(png, pos, "sVec");
            break;
        }
        pos += n + 12;
    }
    return png;
}
