#include "page/editing/history.h"
#include "page/page.h"

#include <QJsonArray>
#include <algorithm>
#include <utility>

namespace {
qsizetype bytes(const QMap<int, Stroke> &objects, QSet<qint64> &surfaces)
{
    qsizetype total = 0;
    for (const auto &stroke : objects) {
        total += sizeof(Stroke) + 48 + sizeof(Sample) * stroke.samples.capacity();
        if (!stroke.picture.isNull()) {
            // Moving or scaling a picture shares its pixels and encoded data across both states.
            if (surfaces.contains(stroke.picture.cacheKey()))
                continue;
            surfaces.insert(stroke.picture.cacheKey());
            total += stroke.picture.sizeInBytes();
        }
        for (auto it = stroke.object.begin(); it != stroke.object.end(); ++it)
            total += it.value().toString().size() * 2;
        if (const auto frame = stroke.object.value("frame").toObject(); !frame.isEmpty())
            total += 256 + frame["soft"].toArray().size() * sizeof(QJsonValue);
    }
    return total;
}
}

qsizetype EditHistory::pageCost(const Page &page, QSet<qint64> &surfaces)
{
    qsizetype cost = sizeof(Page) + page.metadata.size() + page.raster.size() + bytes(page.strokes, surfaces);
    if (!surfaces.contains(page.background.cacheKey())) {
        surfaces.insert(page.background.cacheKey());
        cost += page.background.sizeInBytes();
    }
    return cost;
}

qsizetype PageEdit::memoryCost(QSet<qint64> &surfaces) const
{
    qsizetype total = bytes(before, surfaces);
    total += bytes(after, surfaces);
    if (paper)
        total += EditHistory::pageCost(*paper, surfaces);
    return total;
}

bool EditHistory::commit(PageEdit edit, const Page &current)
{
    QSet<qint64> surfaces;
    auto cost = qsizetype(sizeof(Entry)) + edit.memoryCost(surfaces);
    if (edit.paper) {
        // Undo swaps the paper in place. Budget for the larger of the two backgrounds.
        const auto imageSize = [](const Page &page) { return page.background.sizeInBytes() + page.raster.size(); };
        cost += std::max<qsizetype>(0, imageSize(current) - imageSize(*edit.paper));
    }
    if (cost > limit)
        return false;
    past.append(Entry{std::move(edit), cost});
    for (const auto &entry : std::as_const(future))
        used -= entry.cost;
    future.clear();
    used += cost;
    while (used > limit)
        used -= past.takeFirst().cost;
    return true;
}

PageEdit EditHistory::undo()
{
    future.append(past.takeLast());
    return future.constLast().edit;
}

PageEdit EditHistory::redo()
{
    past.append(future.takeLast());
    return past.constLast().edit;
}
