#include "page/format/vectors.h"
#include "page/objects/objects_p.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QSet>
#include <charconv>
#include <cmath>

using namespace PageLimits;

void appendLinks(QJsonArray &entries, int id, const Stroke::Links &links)
{
    if (links != Stroke::Links{})
        entries.append(QJsonArray{id, links.group, links.node, links.start, links.end, links.locked});
}

bool readLinks(Page &page, const QJsonArray &entries)
{
    if (entries.isEmpty())
        return true;
    QSet<int> shapes, labels, seen;
    for (const auto entry : entries) {
        const auto row = entry.toArray();
        if (row.size() != 6 || !row.at(5).isBool())
            return false;
        const int id = row.at(0).toInt();
        if (id <= 0 || seen.contains(id))
            return false;
        seen.insert(id);
        for (int i = 1; i <= 4; ++i)
            if (row.at(i).toInt(-1) < 0)
                return false;
        auto it = page.strokes.find(id);
        if (it == page.strokes.end())
            continue; // An older editor can remove a stroke and preserve the extension.
        auto &links = it->links;
        links.group = row.at(1).toInt();
        links.locked = row.at(5).toBool();
        const int node = row.at(2).toInt();
        if (node && (it->isText() || it->isContainer())) {
            auto &keys = it->isText() ? labels : shapes;
            if (!keys.contains(node)) {
                links.node = node;
                keys.insert(node);
            }
        }
        if (it->object.value("kind") == "arrow" && it->samples.size() >= 2) {
            links.start = row.at(3).toInt();
            links.end = row.at(4).toInt();
        }
    }
    for (auto &stroke : page.strokes) {
        auto &links = stroke.links;
        if (links.node && !shapes.contains(links.node))
            links.node = 0;
        if (links.start && !shapes.contains(links.start))
            links.start = 0;
        if (links.end && !shapes.contains(links.end))
            links.end = 0;
    }
    return true;
}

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
        const auto items = json[key].toArray();
        for (const auto item : items) {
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
    const auto strokes = json["strokes"].toArray();
    for (const auto item : strokes) {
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
            const auto x = pt.value(QLatin1StringView("x")).toDouble(qQNaN());
            const auto y = pt.value(QLatin1StringView("y")).toDouble(qQNaN());
            const auto pressure = pt.value(QLatin1StringView("p"));
            const auto p = pressure.isUndefined() && !diameter ? 0.5 : pressure.toDouble(qQNaN());
            if (!(std::abs(x) <= 1e6 && std::abs(y) <= 1e6 && p >= 0 && p <= 1) || (diameter && p == 0))
                return false;
            // Native points store normalised diameters. Older highlighters ignore pressure.
            auto factor = scale;
            if (diameter)
                factor *= p;
            else if (!shape && !highlighter)
                factor = type == "calligraphy" ? (1 + 2 * p) / 3 : p > 0 ? 0.35 + 1.3 * p : 1;
            if (stroke.pencil)
                factor *= pencilScale;
            stroke.appendExact(QPointF(x, y) * pageScale, width * factor * pageScale / 2,
                               !diameter && !shape && pressure.isDouble() ? p : -1);
        }
        if (shape && (stroke.samples.size() < 2 || !budget.take(stroke)))
            return false;
        page.strokes.insert(++id, std::move(stroke));
    }
    return objects("texts", "txt") && (!json.contains("links") ||
           (json["links"].isArray() && readLinks(page, json["links"].toArray())));
}

// Write round-trippable, locale-independent coordinates without a JSON tree per sample.
static bool appendNumber(QByteArray &json, QByteArrayView field, double value)
{
    if (!std::isfinite(value))
        return false;
    char buffer[32];
    const auto [end, error] = std::to_chars(buffer, buffer + sizeof buffer, value);
    if (error != std::errc{})
        return false;
    json.append(field).append(buffer, end - buffer);
    return true;
}

QByteArray vectorBytes(const Page &page)
{
    QJsonArray texts, images, links;
    // The vector reader reconstructs IDs in layer order.
    int id = 0;
    for (int layer = 0; layer < 3; ++layer)
        for (const auto &stroke : page.strokes)
            if (stroke.layer() == layer)
                appendLinks(links, ++id, stroke.links);
    QByteArray json = R"({"v":3,"strokes":[)";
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
        const bool shape = !stroke.object.isEmpty();
        QJsonObject entry{{"color", stroke.color.name()}};
        if (shape) {
            entry["type"] = "shape";
            entry["shape"] = stroke.object;
            entry["width"] = 2 * stroke.maxRadius / pageScale;
            entry["opacity"] = 1;
        } else {
            // A fully opaque imported highlight can still be too wide for a marker.
            const bool highlighter = stroke.color.alpha() < 255 || 2 * stroke.maxRadius > maxWidth * markerScale * pageScale;
            const auto scale = stroke.pencil ? pencilScale * markerScale : highlighter ? highlighterScale : markerScale;
            entry["type"] = stroke.pencil ? "pencil" : highlighter ? "highlighter" : "marker";
            entry["width"] = 2 * stroke.maxRadius / (pageScale * scale);
            entry["opacity"] = stroke.color.alphaF();
        }
        if (json.endsWith('}'))
            json += ',';
        json += QJsonDocument(entry).toJson(QJsonDocument::Compact);
        // Extend the object with its samples while Qt handles strings and shape metadata.
        json.chop(1);
        json += R"(,"pts":[)";
        for (const auto &sample : stroke.samples) {
            if (json.endsWith('}'))
                json += ',';
            const QPointF point = sample.point / pageScale;
            if (!appendNumber(json, R"({"x":)", point.x()) ||
                !appendNumber(json, R"(,"y":)", point.y()) ||
                (!shape && !appendNumber(json, R"(,"p":)", sample.radius / stroke.maxRadius)))
                return {};
            json += '}';
            if (json.size() > maxVectors)
                return {};
        }
        json += "]}";
    }
    json += R"(],"texts":)";
    json += QJsonDocument(texts).toJson(QJsonDocument::Compact);
    json += R"(,"images":)";
    json += QJsonDocument(images).toJson(QJsonDocument::Compact);
    if (!links.isEmpty()) {
        json += R"(,"links":)";
        json += QJsonDocument(links).toJson(QJsonDocument::Compact);
    }
    json += '}';
    return json;
}
