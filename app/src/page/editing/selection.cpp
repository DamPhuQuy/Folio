#include "page/editing/selection.h"
#include "page/objects/objects_p.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>
#include <utility>

using namespace PageLimits;

LinkIds::LinkIds(const Page &page)
{
    for (const auto &s : page.strokes) {
        if (s.links.group)
            used.insert(s.links.group);
        if (s.links.node)
            used.insert(s.links.node);
    }
}

int LinkIds::take()
{
    while (used.contains(next))
        ++next;
    return next++;
}

static QString fitSelection(const Page &page, QMap<int, Stroke> scaled, std::optional<QPointF> center,
                            qreal &factor, QMap<int, Stroke> &result)
{
    const auto limit = QStringLiteral("The selection exceeds the page's object limits.");
    ObjectBudget budget;
    for (auto it = page.strokes.cbegin(); it != page.strokes.cend(); ++it)
        if (!it->object.isEmpty() && (center || !scaled.contains(it.key())) && !budget.take(*it))
            return limit;
    QRectF before, after;
    for (const auto &s : std::as_const(scaled))
        before |= s.footprint();
    if (before.isEmpty())
        return "The selection is no longer available.";
    const QSizeF maxSize(1e6, 1e6);
    const auto size = (page.background.isNull() ? maxSize : maxSize.boundedTo(page.documentSize())) * pageScale;
    const auto sheet = page.isCanvas() ? canvasArea : QRectF({}, size);
    const auto fit = std::min(sheet.width() / before.width(), sheet.height() / before.height());
    if (factor > 1 && fit < 1)
        return "This selection already extends beyond the page.";
    if (center || factor != 1)
        factor = std::min(factor, fit);
    if (!center && qFuzzyCompare(factor, 1.0)) {
        result.clear();
        return {};
    }
    for (auto &s : scaled) {
        s.bounds = QRectF(s.bounds.topLeft() * factor, s.bounds.size() * factor);
        s.maxRadius *= factor;
        if (s.isText() && factor != 1) {
            s.object["size"] = s.object["size"].toDouble() * factor;
            if (auto frame = s.object["frame"].toObject(); !frame.isEmpty()) {
                frame["width"] = frame["width"].toDouble() * factor;
                s.object["frame"] = frame;
            }
            s.picture = textImage(s.object, s.color, budget);
            if (s.picture.isNull())
                return "Text must fit this page's limits and use a font size from 1 to 1024.";
            s.bounds.setSize(QSizeF(s.picture.size()) * pageScale);
        } else {
            if (s.isImage() && factor != 1 && (s.bounds.width() < 1 || s.bounds.height() < 1))
                return "The resized picture would be too small.";
            const auto scale = s.pencil ? pencilScale * markerScale : s.object.isEmpty() ? highlighterScale : 1.;
            if (2 * s.maxRadius / (pageScale * scale) > maxWidth || !budget.take(s))
                return limit;
        }
        after |= s.footprint();
    }
    // Font metrics can round to a different extent than the geometric scale.
    const auto room = sheet.size() - after.size();
    if (room.width() < -1e-8 || room.height() < -1e-8)
        return "The resized selection will not fit on this page.";
    const auto origin = center.value_or(before.center()) - QPointF(after.width() / 2, after.height() / 2);
    const auto shift = QPointF(std::clamp(origin.x(), sheet.left(), sheet.left() + std::max(0., room.width())),
                               std::clamp(origin.y(), sheet.top(), sheet.top() + std::max(0., room.height()))) - after.topLeft();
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

QString scaleSelection(const Page &page, const QSet<int> &selection, qreal factor, QMap<int, Stroke> &result)
{
    if (selection.isEmpty() || !std::isfinite(factor) || factor <= 0)
        return "Choose a selection and a positive size.";
    QMap<int, Stroke> group;
    for (int id : selection) {
        const auto it = page.strokes.constFind(id);
        if (it == page.strokes.cend())
            return "The selection is no longer available.";
        group.insert(id, *it);
    }
    return fitSelection(page, std::move(group), std::nullopt, factor, result);
}

QString placeSelection(const Page &page, const QMap<int, Stroke> &group, int lastId, QPointF center,
                       qreal &factor, QMap<int, Stroke> &result)
{
    if (!std::isfinite(center.x()) || !std::isfinite(center.y()) ||
        group.size() > (std::numeric_limits<int>::max() - lastId) / Page::idStride)
        return "Cannot place this selection on the page.";
    QMap<int, Stroke> copies;
    LinkIds ids(page);
    QHash<int, int> groups, nodes;
    for (const auto &stroke : group) {
        lastId += Page::idStride;
        copies.insert(copies.constEnd(), lastId, stroke);
        if (stroke.links.group && !groups.contains(stroke.links.group))
            groups.insert(stroke.links.group, ids.take());
        if (stroke.links.node && stroke.isContainer())
            nodes.insert(stroke.links.node, ids.take());
    }
    // Pasting a connector alone must never attach it to an unrelated object on the new page.
    for (auto &stroke : copies) {
        auto &links = stroke.links;
        links.group = groups.value(links.group);
        links.node = nodes.value(links.node);
        links.start = nodes.value(links.start);
        links.end = nodes.value(links.end);
    }
    factor = 1;
    return fitSelection(page, std::move(copies), center, factor, result);
}

QString turnSelection(const Page &page, const QSet<int> &selection, const QTransform &turn, QRectF paper,
                      QPointF &shift, QMap<int, Stroke> *result)
{
    QMap<int, Stroke> turned;
    QRectF area;
    ObjectBudget budget;
    for (auto it = page.strokes.cbegin(); it != page.strokes.cend(); ++it) {
        if (!selection.contains(it.key())) {
            if (!it->object.isEmpty() && !budget.take(*it))
                return "This page exceeds the object limits.";
            continue;
        }
        if (it->samples.isEmpty() || it->layer() != 1)
            return "Select only ink and shapes to rotate.";
        // Rotating the bounding box overestimates diagonal strokes and pushes them off their pivot.
        const auto first = turn.map(it->samples.first().point);
        QRectF bounds(first, first);
        for (const auto &sample : it->samples) {
            const auto p = turn.map(sample.point);
            bounds.setCoords(std::min(bounds.left(), p.x()), std::min(bounds.top(), p.y()),
                             std::max(bounds.right(), p.x()), std::max(bounds.bottom(), p.y()));
        }
        const auto r = it->maxRadius;
        area |= bounds.adjusted(-r, -r, r, r);
        if (it->object["fill"].toBool() && !budget.take((bounds.size() * 2).toSize().expandedTo({1, 1})))
            return "The rotated shape exceeds the page's object limits.";
        if (result)
            turned.insert(turned.constEnd(), it.key(), *it)->bounds = bounds;
    }
    if (area.isEmpty() || (result && turned.size() != selection.size()))
        return "The selection is no longer available.";
    const auto room = paper.size() - area.size();
    if (room.width() < -1e-8 || room.height() < -1e-8)
        return "The selection won't fit at this angle. Try a different angle or shrink it first.";
    shift = {std::max(paper.left() - area.left(), std::min(0., paper.right() - area.right())),
             std::max(paper.top() - area.top(), std::min(0., paper.bottom() - area.bottom()))};
    if (result) {
        for (auto &stroke : turned) {
            stroke.bounds.translate(shift);
            for (auto &sample : stroke.samples)
                sample.point = turn.map(sample.point) + shift;
        }
        result->swap(turned);
    }
    return {};
}
