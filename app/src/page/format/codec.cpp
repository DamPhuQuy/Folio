#include "page/format/codec.h"
#include "page/limits.h"
#include "page/objects/paint.h"
#include "page/paper/paper.h"
#include "page/format/png.h"
#include "page/format/vectors.h"

#include <QBuffer>
#include <QImageWriter>
#include <QPainter>

using namespace Png;
using namespace PageLimits;

bool readPage(const QByteArray &png, const QJsonObject &paper, Page &page, QString &error)
{
    error = "Invalid or truncated PNG page.";
    if (png.size() > maxPage || !png.startsWith(signature))
        return false;

    Page loaded;
    QByteArray picture(signature), vectors;
    QJsonObject settings = paper;
    bool native = false, ended = false, custom = false;
    auto rest = QByteArrayView(png).sliced(8);
    while (!rest.isEmpty()) {
        const auto full = nextChunk(rest);
        if (full.isEmpty())
            return false;
        const auto tag = full.sliced(4, 4);
        const auto length = full.size() - 12;
        if (tag == "IEND") {
            if (length || !rest.isEmpty())
                return false;
            ended = true;
        }

        // Remove private chunks before decoding, including legacy chunks between IDATs.
        if (!(tag[0] == 's' && tag != "sRGB" && tag != "sBIT" && tag != "sPLT") &&
            !(tag[0] >= 'a' && tag[1] >= 'a')) {
            picture.append(full.data(), full.size());
            continue;
        }
        const auto data = full.sliced(8, length);
        if (tag == "sVec" || tag == "wcVe") {
            if (vectors.isNull())
                vectors = QByteArray::fromRawData(data.data(), data.size());
        } else if (tag == "sRST") {
            if (loaded.raster.isNull())
                loaded.raster = data.toByteArray();
        } else if (tag == "wcIn") {
            native = data == "1";
        } else if (tag != "foEd") {
            // PNG object IDs come from the vector payload. Only native databases own foEd.
            loaded.metadata.append(full.data(), full.size());
            if (tag == "wcOl")
                loaded.flattened = true;
            if (tag == "sSTD")
                settings["size"] = chunkText(data.toByteArray()).toLower();
            if (tag == "sLYT" && data.size() == 1)
                settings["orientation"] = data[0] ? "landscape" : "portrait";
            if (tag == "wcBg")
                custom = data == "1";
            if (tag == "sBKC")
                settings["bg"] = chunkText(data.toByteArray());
            if (tag == "sBRL" && data.size() == 1)
                settings["borderLines"] = data[0] != 0;
            if (tag == "sPNA") {
                const auto path = chunkText(data.toByteArray()).replace('\\', '/');
                settings["template"] = path.isEmpty() ? QString("blank") : path.section('/', -1).section('.', 0, 0);
            }
        }
    }
    if (!ended)
        return false;
    auto flat = decode(picture);
    const auto logical = paperSize(settings);
    const bool large = settings["size"] == "a0" || settings["size"] == "a1";
    if (flat.isNull() && (!large || vectors.isEmpty() || loaded.flattened || !largePreview(picture, logical))) {
        error = "Cannot decode this page or its dimensions exceed 40 megapixels.";
        return false;
    }
    const bool requireBase = flat.isNull();
    const auto rasterSize = requireBase ? logical / 2 : flat.size();
    // Editable pages need the preview only if reconstruction fails.
    if (!vectors.isEmpty())
        flat = {};
    if (loaded.metadata.isEmpty())
        loaded.metadata = paperChunks(settings);

    loaded.paper = settings;
    if (custom && native && !loaded.raster.isEmpty())
        loaded.paper["template"] = "custom";
    if (large && logical == rasterSize * 2)
        loaded.reduction = 2;
    if (readVectors(vectors, native, loaded, requireBase)) {
        if (!loaded.raster.isEmpty()) {
            const auto base = decode(loaded.raster);
            if (!base.isNull() && base.size() == rasterSize && (loaded.flattened || !base.hasAlphaChannel()))
                loaded.background = base;
            else if (!base.isNull()) {
                loaded.background = paperImage(settings, rasterSize * loaded.reduction).convertToFormat(QImage::Format_RGB32);
                if (!loaded.background.isNull())
                    QPainter(&loaded.background).drawImage(0, 0, base);
            }
        } else {
            loaded.background = paperImage(settings, rasterSize * loaded.reduction);
        }
    }
    // An unsupported page stays visually intact. Only ink added on top is editable.
    if (loaded.background.isNull()) {
        loaded.strokes.clear();
        if (flat.isNull() && !requireBase)
            flat = decode(picture);
        if (flat.isNull()) {
            error = "This large page needs a supported template, raster base and editable ink.";
            return false;
        }
        appendChunk(loaded.metadata, "wcOl", vectors);
        if (!loaded.raster.isEmpty())
            appendChunk(loaded.metadata, "wcRs", loaded.raster);
        loaded.raster = picture;
        loaded.background = std::move(flat);
        loaded.flattened = true;
    }
    page = std::move(loaded);
    error.clear();
    return true;
}

QByteArray writePage(const Page &page, QString &error)
{
    error = "Cannot encode the page image.";
    if (page.background.isNull())
        return {};
    auto flat = page.background.format() == QImage::Format_RGB32
                    ? page.background : page.background.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    if (!page.strokes.isEmpty()) {
        QPainter painter(&flat);
        if (!painter.isActive())
            return {};
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setRenderHint(QPainter::SmoothPixmapTransform);
        painter.scale(1 / (pageScale * page.reduction), 1 / (pageScale * page.reduction));
        paintObjects(painter, page.strokes);
    }
    QByteArray png;
    QBuffer output(&png);
    if (!output.open(QIODevice::WriteOnly))
        return {};
    QImageWriter encoder(&output, "PNG");
    // Use faster lossless deflate on ink pages. Keep normal compression near the file limit.
    if (page.raster.isEmpty() && flat.sizeInBytes() + page.metadata.size() + maxVectors + 1024 * 1024 < maxPage)
        encoder.setCompression(20);
    if (!encoder.write(flat))
        return {};
    flat = {};
    const auto vectors = vectorBytes(page);
    const auto size = png.size() + vectors.size() + page.metadata.size() + page.raster.size() + 48;
    if (vectors.isEmpty() || vectors.size() > maxVectors || size > maxPage) {
        error = "Cannot encode editable ink within 64 MiB or the PNG exceeds 200 MiB.";
        return {};
    }
    const auto end = png.right(12);
    png.reserve(size);
    png.chop(12);
    png += page.metadata;
    if (!page.raster.isEmpty())
        appendChunk(png, "sRST", page.raster);
    appendChunk(png, "wcIn", "1");
    appendChunk(png, "wcVe", vectors);
    png += end;
    error.clear();
    return png;
}
