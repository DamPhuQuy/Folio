#include "page.h"

#include <QBuffer>
#include <QGuiApplication>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QPainter>
#include <QtEndian>
#include <algorithm>
#include <cmath>
#include <zlib.h>

namespace {
constexpr int maxPage = 200 * 1024 * 1024, maxVectors = 64 * 1024 * 1024;
constexpr quint64 maxPixels = 40'000'000;
constexpr qreal markerScale = 1.65, pencilScale = 0.6, highlighterScale = 4.2, maxWidth = 4096;
constexpr char signature[] = "\x89PNG\r\n\x1a\n";

QImage decode(const QByteArray &png)
{
    if (png.size() < 33 || !png.startsWith(signature) || QByteArrayView(png).sliced(12, 4) != "IHDR")
        return {};
    const quint64 w = qFromBigEndian<quint32>(png.constData() + 16);
    const quint64 h = qFromBigEndian<quint32>(png.constData() + 20);
    if (w * h > maxPixels)
        return {};
    return QImage::fromData(png, "PNG");
}

QByteArray be32(quint32 n)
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

QByteArray textChunk(const char *type, const QString &text)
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

QImage paperImage(const QJsonObject &paper, QSize size, const QImage &custom = {})
{
    const auto pattern = paper["template"].toString("ruled");
    const bool graph = pattern == "graph", grid = pattern.startsWith("math");
    const auto suffix = pattern.mid(grid ? 4 : 5);
    static const QMap<QString, int> steps{{"", 55}, {"10", 27}, {"15", 41}, {"20", 55}, {"30", 80}, {"40", 110}};
    const int step = graph ? 7 : (grid || pattern.startsWith("ruled")) ? steps.value(suffix) : 0;
    const QColor bg(paper["bg"].toString("#FFFFFFFF"));
    const auto portrait = size.width() > size.height() ? size.transposed() : size;
    const bool half = portrait == paperSize({{"size", "a0"}}) || portrait == paperSize({{"size", "a1"}});
    const auto raster = half ? size / 2 : size;
    if (!bg.isValid() || raster.isEmpty() || quint64(raster.width()) * raster.height() > maxPixels)
        return {};
    QImage image(raster, QImage::Format_RGB32);
    if (image.isNull())
        return {};
    image.fill(bg.rgb());
    QPainter painter(&image);
    if (half) {
        painter.scale(0.5, 0.5);
        painter.setRenderHint(QPainter::Antialiasing);
    }
    const auto w = size.width(), h = size.height();
    const bool dark = 0.2126 * bg.redF() + 0.7152 * bg.greenF() + 0.0722 * bg.blueF() < 0.42;
    if (step) {
        if (graph) {
            const QColor edge = dark ? QColor(232, 238, 248, 71) : QColor(119, 126, 133, 75);
            painter.fillRect(0, 0, w, 1, edge);
            painter.fillRect(0, 0, 1, h, edge);
        }
        const QColor line = dark ? QColor(232, 238, 248, graph ? 26 : 41)
                          : graph ? QColor(121, 121, 134, 19)
                          : suffix.isEmpty() ? QColor(65, 168, 253, 102) : QColor(121, 128, 134, 76);
        for (int y = step; y < h; y += step)
            painter.fillRect(0, y - 1, w, 2, line);
        if (grid || graph)
            for (int x = step; x < w; x += step)
                painter.fillRect(x - 1, 0, 2, h, line);
    } else if (pattern == "dotted10" || pattern == "dotted20") {
        const bool small = pattern == "dotted10";
        const int pitch = small ? 27 : 55;
        const qreal radius = small ? 2 : 3.8, offset = small ? 1.5 : 3.5;
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        painter.setBrush(dark ? QColor(232, 238, 248, 77)
                              : small ? QColor(117, 117, 117, 76) : QColor(121, 121, 121, 77));
        for (int y = pitch - 2; y < h; y += pitch)
            for (int x = pitch - 2; x < w; x += pitch)
                painter.drawEllipse(QPointF(x + offset, y + offset), radius, radius);
    } else if (pattern == "isometric") {
        const auto run = h * std::sqrt(3.);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(QPen(dark ? QColor(225, 233, 245, 28) : QColor(114, 124, 132, 27), 2));
        for (int k = -qCeil(run / 38); k <= qCeil(w / 38.); ++k) {
            const qreal x = k * 38;
            painter.drawLine(QLineF(x, 0, x + run, h));
            painter.drawLine(QLineF(x, 0, x - run, h));
        }
        for (qreal x = 19; x < w; x += 37.6)
            painter.fillRect(qRound(x), 0, 1, h, dark ? QColor(122, 180, 255, 26) : QColor(59, 167, 255, 15));
        for (int x = 189; x < w; x += 188)
            painter.fillRect(x, 0, 2, h, dark ? QColor(122, 180, 255, 71) : QColor(59, 167, 255, 54));
    } else if (pattern == "music") {
        const auto line = dark ? QColor(232, 238, 248, 128) : QColor(155, 155, 155);
        for (int top = 171; top < h; top += 209)
            for (int i = 0; i < 5; ++i)
                painter.fillRect(0, top + i * 23 - 1, w, 2, line);
    } else if (pattern == "todo") {
        const auto line = dark ? QColor(232, 238, 248, 41) : QColor(121, 121, 134, 76);
        painter.setPen(QPen(dark ? QColor(232, 238, 248, 87) : QColor(155, 155, 155), 2));
        for (int y = 219; y < h; y += 110) {
            painter.fillRect(0, y - 1, w, 2, line);
            painter.drawRect(172, y + 29, 48, 52);
        }
    } else if (pattern == "custom") {
        if (custom.isNull() || quint64(custom.width()) * custom.height() > maxPixels)
            return {};
        QRectF source({}, QSizeF(size).scaled(custom.size(), Qt::KeepAspectRatio));
        source.moveCenter(QPointF(custom.width() / 2., custom.height() / 2.));
        painter.setRenderHint(QPainter::SmoothPixmapTransform);
        painter.drawImage(QRectF({}, size), custom, source);
    } else if (pattern != "blank") {
        return {};
    }
    if (paper["borderLines"].toBool(true)) {
        const QColor border = dark ? QColor(255, 178, 201, 148) : QColor(196, 114, 141);
        painter.fillRect(119, 0, 2, h, border);
        painter.fillRect(w - 121, 0, 2, h, border);
    }
    return image;
}

struct ObjectBudget {
    int images = 40;
    qsizetype chars = 32 * 1024 * 1024;
    qint64 pixels = maxPixels;

    bool takeImage(qsizetype length)
    {
        --images;
        chars -= length;
        return images >= 0 && chars >= 0;
    }

    bool take(QSize size)
    {
        if (size.isEmpty() || size.width() > 16384 || size.height() > 16384)
            return false;
        pixels -= qint64(size.width()) * size.height();
        return pixels >= 0;
    }

    bool take(const Stroke &stroke)
    {
        if (stroke.isImage() && !takeImage(stroke.object["data"].toString().size()))
            return false;
        if (!stroke.picture.isNull())
            return take(stroke.picture.size());
        // The scene graph rasterises filled shapes at twice their logical size.
        return !stroke.object["fill"].toBool() || take((stroke.bounds.size() * 2).toSize().expandedTo({1, 1}));
    }
};

QImage pictureImage(const QString &data, ObjectBudget &budget)
{
    if (!budget.takeImage(data.size()))
        return {};
    const auto type = data.startsWith("data:image/png;base64,") ? "png"
                      : data.startsWith("data:image/jpeg;base64,") ? "jpeg" : nullptr;
    if (!type)
        return {};
    auto bytes = QByteArray::fromBase64(data.sliced(data.indexOf(',') + 1).toLatin1(),
                                        QByteArray::AbortOnBase64DecodingErrors);
    QBuffer input(&bytes);
    if (bytes.isEmpty() || !input.open(QIODevice::ReadOnly))
        return {};
    QImageReader reader(&input, type);
    reader.setAutoDetectImageFormat(false);
    const auto size = reader.size();
    if (!budget.take(size))
        return {};
    auto image = reader.read();
    if (image.size() != size)
        return {};
    return image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
}

QImage textImage(const QJsonObject &entry, QColor color, ObjectBudget &budget)
{
    const auto text = entry["txt"].toString();
    const auto size = entry["size"].toDouble();
    if (!qobject_cast<QGuiApplication *>(QCoreApplication::instance()) || !color.isValid() ||
        text.isEmpty() || text.size() > 20000 || !(size >= 1 && size <= 1024))
        return {};
    for (const auto key : {"bold", "italic", "underline"})
        if (entry.contains(key) && !entry[key].isBool())
            return {};
    QFont font(QStringList{"Segoe UI", "Noto Sans", "sans-serif"});
    font.setPixelSize(qRound(size));
    font.setWeight(entry["bold"].toBool() ? QFont::DemiBold : QFont::Normal);
    font.setItalic(entry["italic"].toBool());
    font.setUnderline(entry["underline"].toBool());
    const QFontMetricsF metrics(font);
    const auto lines = text.split('\n');
    const auto step = size * 1.25;
    QRectF bounds(0, 0, 1, lines.size() * step);
    for (qsizetype i = 0; i < lines.size(); ++i)
        bounds |= metrics.boundingRect(lines.at(i)).translated(0, i * step + metrics.ascent());
    const auto rect = bounds.toAlignedRect();
    if (!budget.take(rect.size()))
        return {};
    QImage image(rect.size(), QImage::Format_ARGB32_Premultiplied);
    if (image.isNull())
        return {};
    image.fill(Qt::transparent);
    QPainter painter(&image);
    painter.translate(-rect.topLeft());
    painter.setFont(font);
    painter.setPen(color);
    for (qsizetype i = 0; i < lines.size(); ++i)
        painter.drawText(QPointF(0, i * step + metrics.ascent()), lines.at(i));
    return image;
}

bool readObject(Stroke &stroke, const QJsonObject &entry, ObjectBudget &budget)
{
    const auto x = entry["x"].toDouble(), y = entry["y"].toDouble();
    if (!entry["x"].isDouble() || !entry["y"].isDouble() || !(std::abs(x) <= 1e6 && std::abs(y) <= 1e6) ||
        entry.contains("txt") == entry.contains("data"))
        return false;
    Stroke item;
    item.object = entry;
    QSizeF box;
    if (item.isImage()) {
        const auto w = entry["w"].toDouble(), h = entry["h"].toDouble();
        if (!(w > 0 && h > 0 && w <= 1e6 && h <= 1e6))
            return false;
        item.picture = pictureImage(entry["data"].toString(), budget);
        box = QSizeF(w, h);
    } else {
        item.color = QColor(entry["color"].toString());
        item.picture = textImage(entry, item.color, budget);
        box = item.picture.size();
    }
    if (item.picture.isNull())
        return false;
    item.bounds = QRectF(QPointF(x, y) * pageScale, box * pageScale);
    stroke = std::move(item);
    return true;
}

bool readVectors(const QByteArray &bytes, bool native, Page &page, bool requireBase = false)
{
    if (bytes.size() > maxVectors)
        return false;
    const auto json = QJsonDocument::fromJson(bytes).object();
    const int version = json["v"].toInt();
    if (version < 1 || version > 3 || !json["strokes"].isArray() ||
        (version == 1 && (requireBase || json["strokes"].toArray().isEmpty())))
        return false;
    int id = 0;
    ObjectBudget budget;
    const auto objects = [&](const char *key, const char *field) {
        if (json.contains(key) && !json[key].isArray())
            return false;
        for (const auto item : json[key].toArray()) {
            const auto entry = item.toObject();
            Stroke stroke;
            if (!entry.contains(field) || !readObject(stroke, entry, budget))
                return false;
            page.strokes.insert(++id, std::move(stroke));
        }
        return true;
    };
    if (!objects("images", "data"))
        return false;
    for (const auto item : json["strokes"].toArray()) {
        const auto entry = item.toObject();
        const auto type = entry["type"].toString();
        const bool square = type == "highlighterSquared";
        const bool highlighter = square || type == "highlighter";
        const bool shape = type == "shape";
        // An imported page can mix normalized diameters with pressure samples.
        const bool marked = entry.contains("wcIn");
        if (marked && (entry["wcIn"] != 1 || (type != "marker" && type != "highlighter" && type != "pencil")))
            return false;
        const bool diameter = !shape && (native || marked);
        Stroke stroke;
        stroke.pencil = type == "pencil";
        const auto scale = shape ? 1. : square ? 2.8 : highlighter ? highlighterScale : markerScale;
        const auto opacity = entry["opacity"].toDouble(square ? 0.85 : highlighter ? 0.24 : stroke.pencil ? 0.5 : 1.0);
        const auto width = entry["width"].toDouble();
        const auto points = entry["pts"].toArray();
        stroke.color = QColor(entry["color"].toString());
        if ((!shape && !highlighter && !stroke.pencil && type != "marker" && type != "pen" && type != "calligraphy") ||
            !stroke.color.isValid() || stroke.color.alpha() != 255 ||
            (entry.contains("opacity") && !entry["opacity"].isDouble()) || opacity <= 0 || opacity > 1 ||
            width <= 0 || width > maxWidth || points.isEmpty())
            return false;
        if (shape) {
            stroke.object = entry["shape"].toObject();
            const auto &desc = stroke.object;
            if (desc["kind"].toString().isEmpty() || desc.contains("txt") || desc.contains("data") ||
                (desc.contains("fill") && !desc["fill"].isBool()) || opacity != 1 || points.size() < 2)
                return false;
        }
        stroke.color.setAlphaF(opacity);
        if (!stroke.color.alpha())
            return false;
        stroke.samples.reserve(points.size());
        for (const auto sample : points) {
            const auto pt = sample.toObject();
            const auto x = pt["x"].toDouble(), y = pt["y"].toDouble(), p = pt["p"].toDouble(0.5);
            if (!pt["x"].isDouble() || !pt["y"].isDouble() || std::abs(x) > 1e6 || std::abs(y) > 1e6 ||
                (pt.contains("p") && !pt["p"].isDouble()) || p < 0 || p > 1 ||
                (diameter && (!pt.contains("p") || p == 0)))
                return false;
            // Native points store normalised diameters. Older highlighters ignore pressure.
            auto factor = scale;
            if (diameter)
                factor *= p;
            else if (!shape && !highlighter)
                factor = type == "calligraphy" ? (1 + 2 * p) / 3 : p > 0 ? 0.35 + 1.3 * p : 1;
            if (stroke.pencil)
                factor *= pencilScale;
            stroke.appendExact(QPointF(x, y) * pageScale, width * factor * pageScale / 2);
        }
        if (shape && (stroke.samples.size() < 2 || !budget.take(stroke)))
            return false;
        page.strokes.insert(++id, std::move(stroke));
    }
    return objects("texts", "txt");
}

QByteArray vectorBytes(const Page &page)
{
    QJsonArray strokes, texts, images;
    for (const auto &stroke : page.strokes) {
        if (stroke.isText() || stroke.isImage()) {
            auto entry = stroke.object;
            entry["x"] = stroke.bounds.x() / pageScale;
            entry["y"] = stroke.bounds.y() / pageScale;
            if (stroke.isImage()) {
                entry["w"] = stroke.bounds.width() / pageScale;
                entry["h"] = stroke.bounds.height() / pageScale;
                images.append(entry);
            } else {
                texts.append(entry);
            }
            continue;
        }
        QJsonArray points;
        const bool shape = !stroke.object.isEmpty();
        for (const auto &sample : stroke.samples) {
            const QPointF p = sample.point / pageScale;
            QJsonObject point{{"x", p.x()}, {"y", p.y()}};
            if (!shape)
                point["p"] = sample.radius / stroke.maxRadius;
            points.append(point);
        }
        if (shape) {
            strokes.append(QJsonObject{{"type", "shape"}, {"shape", stroke.object}, {"color", stroke.color.name()},
                                       {"width", 2 * stroke.maxRadius / pageScale}, {"opacity", 1}, {"pts", points}});
            continue;
        }
        // A fully opaque imported highlight can still be too wide for a marker.
        const bool highlighter = stroke.color.alpha() < 255 || 2 * stroke.maxRadius > maxWidth * markerScale * pageScale;
        const auto scale = stroke.pencil ? pencilScale * markerScale : highlighter ? highlighterScale : markerScale;
        strokes.append(QJsonObject{{"type", stroke.pencil ? "pencil" : highlighter ? "highlighter" : "marker"},
                                   {"width", 2 * stroke.maxRadius / (pageScale * scale)},
                                   {"color", stroke.color.name()}, {"opacity", stroke.color.alphaF()}, {"pts", points}});
    }
    return QJsonDocument(QJsonObject{{"v", 3}, {"strokes", strokes}, {"texts", texts},
                                      {"images", images}}).toJson(QJsonDocument::Compact);
}
}

bool makeObject(Stroke &stroke, const QJsonObject &entry, const Page *page, int replacing)
{
    ObjectBudget budget;
    if (page) {
        for (auto it = page->strokes.cbegin(); it != page->strokes.cend(); ++it) {
            if (it.key() == replacing || it->object.isEmpty())
                continue;
            if (!budget.take(*it))
                return false;
        }
    }
    return readObject(stroke, entry, budget);
}

QString scaleSelection(const Page &page, const QSet<int> &selection, qreal factor, QHash<int, Stroke> &result)
{
    if (selection.isEmpty() || !std::isfinite(factor) || factor <= 0)
        return "Choose a selection and a positive size.";
    const auto footprint = [](const Stroke &s) {
        const auto r = s.maxRadius;
        return s.bounds.adjusted(-r, -r, r, r);
    };
    const auto limit = QStringLiteral("The resized selection exceeds the page's object limits.");
    ObjectBudget budget;
    QHash<int, Stroke> scaled;
    QRectF before, after;
    for (auto it = page.strokes.cbegin(); it != page.strokes.cend(); ++it) {
        if (selection.contains(it.key())) {
            scaled.insert(it.key(), it.value());
            before |= footprint(*it);
        } else if (!it->object.isEmpty() && !budget.take(*it)) {
            return limit;
        }
    }
    if (scaled.size() != selection.size() || before.isEmpty())
        return "The selection is no longer available.";
    const QSizeF maxSize(1e6, 1e6);
    const auto sheet = (page.background.isNull() ? maxSize : maxSize.boundedTo(page.documentSize())) * pageScale;
    const auto fit = std::min(sheet.width() / before.width(), sheet.height() / before.height());
    if (factor > 1 && fit < 1)
        return "This selection already extends beyond the page.";
    if (factor != 1)
        factor = std::min(factor, fit);
    if (qFuzzyCompare(factor, 1.0)) {
        result.clear();
        return {};
    }
    for (auto &s : scaled) {
        s.bounds = QRectF(s.bounds.topLeft() * factor, s.bounds.size() * factor);
        s.maxRadius *= factor;
        if (s.isText()) {
            s.object["size"] = s.object["size"].toDouble() * factor;
            s.picture = textImage(s.object, s.color, budget);
            if (s.picture.isNull())
                return "Text must fit this page's limits and use a font size from 1 to 1024.";
            s.bounds.setSize(QSizeF(s.picture.size()) * pageScale);
        } else {
            if (s.isImage() && (s.bounds.width() < 1 || s.bounds.height() < 1))
                return "The resized picture would be too small.";
            const auto scale = s.pencil ? pencilScale * markerScale : s.object.isEmpty() ? highlighterScale : 1.;
            if (2 * s.maxRadius / (pageScale * scale) > maxWidth || !budget.take(s))
                return limit;
        }
        after |= footprint(s);
    }
    // Font metrics can round to a different extent than the geometric scale.
    const auto room = sheet - after.size();
    if (room.width() < -1e-8 || room.height() < -1e-8)
        return "The resized selection will not fit on this page.";
    const auto origin = before.center() - QPointF(after.width() / 2, after.height() / 2);
    const auto shift = QPointF(std::clamp(origin.x(), 0., std::max(0., room.width())),
                               std::clamp(origin.y(), 0., std::max(0., room.height()))) - after.topLeft();
    for (auto &s : scaled) {
        s.bounds.translate(shift);
        for (auto &sample : s.samples) {
            sample.point = sample.point * factor + shift;
            sample.radius *= factor;
            if (sample.radius <= 0)
                return limit;
        }
        if (!s.samples.isEmpty() && !s.object.isEmpty() && s.bounds.isNull())
            return "The resized shape would be too small.";
    }
    result.swap(scaled);
    return {};
}

void paintObjects(QPainter &painter, const QMap<int, Stroke> &strokes, QRectF clip)
{
    for (int layer = 0; layer < 3; ++layer)
        for (const auto &stroke : strokes) {
            const auto r = stroke.maxRadius;
            if (stroke.layer() == layer && (clip.isEmpty() || clip.intersects(stroke.bounds.adjusted(-r, -r, r, r))))
                stroke.paint(painter);
        }
}

QSize paperSize(const QJsonObject &paper)
{
    static const QMap<QString, QSize> sizes{{"letter", {2500, 3235}}, {"legal", {2500, 4118}},
                                            {"a0", {9738, 13768}}, {"a1", {6878, 9738}},
                                            {"tabloid", {3235, 5000}}, {"a2", {4863, 6878}},
                                            {"a3", {3439, 4863}}, {"a4", {2432, 3439}}, {"a5", {1714, 2432}},
                                            {"a6", {1216, 1714}}, {"a7", {857, 1216}}, {"a8", {602, 857}}};
    auto size = sizes.value(paper["size"].toString("letter").toLower());
    if (paper["orientation"] == "landscape")
        size.transpose();
    return size;
}

Page blankPage(const QJsonObject &paper, const QImage &custom)
{
    const auto size = paperSize(paper);
    Page page;
    page.paper = paper;
    page.background = paperImage(paper, size, custom);
    if (page.background.isNull())
        return {};
    page.reduction = size.width() / page.background.width();
    page.metadata = paperChunks(paper);
    if (!custom.isNull()) {
        QBuffer data(&page.raster);
        if (!data.open(QIODevice::WriteOnly) || !page.background.save(&data, "PNG"))
            return {};
        page.metadata += chunk("wcBg", "1");
    }
    return page;
}

QString preparePaper(const Page &page, const QJsonObject &paper, const QImage &custom, Page &next)
{
    if (page.flattened || (!page.raster.isEmpty() && page.paper["template"] != "custom"))
        return "This page contains an imported background. Choose a new page to change the paper.";
    if ((paper["template"] == "custom") == custom.isNull())
        return "Choose a picture for custom paper.";
    const auto size = paperSize(paper);
    if (size.isEmpty() || (paper["orientation"] != "portrait" && paper["orientation"] != "landscape"))
        return "Choose a paper size and orientation.";
    const auto extent = QSizeF(size) * pageScale;
    const auto old = QSizeF(page.documentSize()) * pageScale;
    for (const auto &item : std::as_const(page.strokes)) {
        if ((extent.width() < old.width() && item.bounds.right() + item.maxRadius > extent.width()) ||
            (extent.height() < old.height() && item.bounds.bottom() + item.maxRadius > extent.height()))
            return "The new paper would clip your work. Move or shrink it first.";
    }
    next = blankPage(paper, custom);
    if (next.background.isNull())
        return "Cannot create this paper. Choose a supported pattern and color.";
    if (!next.raster.isEmpty()) {
        next.strokes = page.strokes;
        QString error;
        const auto png = writePage(next, error);
        if (png.isEmpty())
            return error;
        if (png.size() + page.metadata.size() > maxPage)
            return "This picture makes the page too large. Choose a smaller background.";
        next.strokes.clear();
    }
    return {};
}

void swapPaper(Page &page, Page &other)
{
    // Keep the latest replay and extension chunks even after undo.
    QByteArray extra, original;
    for (auto rest = QByteArrayView(page.metadata); !rest.isEmpty();) {
        const auto full = nextChunk(rest);
        if (full.isEmpty())
            break;
        const auto tag = full.sliced(4, 4);
        if (tag != "sVER" && tag != "sLYT" && tag != "sBKG" && tag != "sCRP" &&
            tag != "sSTD" && tag != "sPNA" && tag != "sBKC" && tag != "sBRL" && tag != "wcBg")
            extra.append(full.data(), full.size());
        else
            original.append(full.data(), full.size());
    }
    page.metadata = other.metadata + extra;
    other.metadata = std::move(original);
    page.background.swap(other.background);
    page.raster.swap(other.raster);
    page.paper.swap(other.paper);
    std::swap(page.reduction, other.reduction);
}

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

bool replaceReplay(QByteArray &png, QByteArray &metadata, const QByteArray &gif)
{
    if (png.size() < 45 || png.size() > maxPage || !png.startsWith(signature) ||
        QByteArrayView(png).sliced(12, 4) != "IHDR")
        return false;
    // Preserve the original pixels and editable payload, even for legacy pages.
    const auto recording = gif.isEmpty() ? QByteArray{} : chunk("sINK", gif);
    QByteArray image(signature), extra;
    for (auto rest = QByteArrayView(metadata); !rest.isEmpty();) {
        const auto full = nextChunk(rest);
        if (full.isEmpty())
            return false;
        if (full.sliced(4, 4) != "sINK")
            extra.append(full.data(), full.size());
    }
    for (auto rest = QByteArrayView(png).sliced(8); !rest.isEmpty();) {
        const auto full = nextChunk(rest);
        if (full.isEmpty())
            return false;
        const auto tag = full.sliced(4, 4);
        if (tag == "IEND") {
            if (full.size() != 12 || !rest.isEmpty() || image.size() + recording.size() + 12 > maxPage)
                return false;
            image.append(recording).append(full.data(), full.size());
            extra.append(recording);
            png.swap(image);
            metadata.swap(extra);
            return true;
        }
        if (tag != "sINK")
            image.append(full.data(), full.size());
    }
    return false;
}

QByteArray exchangePng(const QByteArray &png)
{
    // The lowercase third letter in sVec is rejected by strict PNG decoders.
    // Rename only the validated native vector chunk when exporting a .wcanvas archive.
    for (qsizetype pos = 8; pos + 12 <= png.size();) {
        const qsizetype n = qFromBigEndian<quint32>(png.constData() + pos);
        if (n > png.size() - pos - 12)
            return {};
        if (QByteArrayView(png).sliced(pos + 4, 4) == "wcVe") {
            auto result = png;
            result.replace(pos, n + 12, chunk("sVec", png.sliced(pos + 8, n)));
            return result;
        }
        pos += n + 12;
    }
    return png;
}
