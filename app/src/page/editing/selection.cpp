#include "page/editing/selection.h"
#include "page/objects/objects_p.h"

#include <algorithm>
#include <cmath>

using namespace PageLimits;

QString scaleSelection(const Page &page, const QSet<int> &selection, qreal factor, QMap<int, Stroke> &result)
{
    if (selection.isEmpty() || !std::isfinite(factor) || factor <= 0)
        return "Choose a selection and a positive size.";
    const auto footprint = [](const Stroke &s) {
        const auto r = s.maxRadius;
        return s.bounds.adjusted(-r, -r, r, r);
    };
    const auto limit = QStringLiteral("The resized selection exceeds the page's object limits.");
    ObjectBudget budget;
    QMap<int, Stroke> scaled;
    QRectF before, after;
    for (auto it = page.strokes.cbegin(); it != page.strokes.cend(); ++it) {
        if (selection.contains(it.key())) {
            scaled.insert(scaled.end(), it.key(), it.value());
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
