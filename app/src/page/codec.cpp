#include "page/codec.h"
#include "page/limits.h"
#include "page/paint.h"
#include "page/paper.h"
#include "page/png.h"
#include "page/vectors.h"

#include <QBuffer>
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
                vectors = data.toByteArray();
        } else if (tag == "sRST") {
            if (loaded.raster.isNull())
                loaded.raster = data.toByteArray();
        } else if (tag == "wcIn") {
            native = data == "1";
        } else {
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
    const auto rasterSize = flat.isNull() ? logical / 2 : flat.size();
    if (loaded.metadata.isEmpty())
        loaded.metadata = paperChunks(settings);

    loaded.paper = settings;
    if (custom && native && !loaded.raster.isEmpty())
        loaded.paper["template"] = "custom";
    if (large && logical == rasterSize * 2)
        loaded.reduction = 2;
    if (readVectors(vectors, native, loaded, flat.isNull())) {
        if (!loaded.raster.isEmpty()) {
            const auto base = decode(loaded.raster);
            if (!base.isNull() && base.size() == rasterSize && (loaded.flattened || !base.hasAlphaChannel()))
                loaded.background = base;
            else if (!base.isNull()) {
                loaded.background = paperImage(settings, rasterSize * loaded.reduction);
                if (!loaded.background.isNull())
                    QPainter(&loaded.background).drawImage(0, 0, base);
            }
        } else {
            loaded.background = paperImage(settings, rasterSize * loaded.reduction);
        }
    }
    // An unsupported page stays visually intact. Only ink added on top is editable.
    if (loaded.background.isNull()) {
        if (flat.isNull()) {
            error = "This large page needs a supported template, raster base and editable ink.";
            return false;
        }
        loaded.metadata += chunk("wcOl", vectors);
        if (!loaded.raster.isEmpty())
            loaded.metadata += chunk("wcRs", loaded.raster);
        loaded.raster = picture;
        loaded.background = std::move(flat);
        loaded.strokes.clear();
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
    auto flat = page.background.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    {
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
    if (!output.open(QIODevice::WriteOnly) || !flat.save(&output, "PNG"))
        return {};
    const auto vectors = vectorBytes(page);
    if (vectors.size() > maxVectors || png.size() + vectors.size() + page.metadata.size() + page.raster.size() + 48 > maxPage) {
        error = "The PNG exceeds 200 MiB or the editable ink exceeds 64 MiB.";
        return {};
    }
    const auto end = png.right(12);
    png.chop(12);
    png += page.metadata;
    if (!page.raster.isEmpty())
        png += chunk("sRST", page.raster);
    png += chunk("wcIn", "1");
    png += chunk("wcVe", vectors);
    png += end;
    error.clear();
    return png;
}
