#include "page/vectors.h"
#include "page/objects_p.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <cmath>

using namespace PageLimits;

bool readVectors(const QByteArray &bytes, bool native, Page &page, bool requireBase)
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
