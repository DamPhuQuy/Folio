#include "replay/recording.h"
#include "page/objects/objects.h"

#include <algorithm>

// Image objects already carry the original PNG/JPEG. Keep decoded pixels only while showing them.
static QMap<int, Stroke> snapshot(const QMap<int, Stroke> &source)
{
    auto copy = source;
    for (auto it = source.cbegin(); it != source.cend(); ++it)
        if (!it->picture.isNull() && it->isImage())
            copy[it.key()].picture = {};
    return copy;
}

void Recording::reset(const QMap<int, Stroke> &strokes)
{
    frames.clear();
    initial = snapshot(strokes);
    initial.detach(); // Pay for the index copy on page load instead of the first pen contact.
}

bool Recording::begin(QMap<int, Stroke> &shown) const
{
    shown.clear();
    return Frame{0, initial, {}}.apply(shown);
}

bool Recording::Frame::apply(QMap<int, Stroke> &strokes, bool decode) const
{
    for (int id : removed)
        strokes.remove(id);
    for (auto it = changed.cbegin(); it != changed.cend(); ++it) {
        auto stroke = *it;
        if (decode && stroke.isImage() && stroke.picture.isNull()) {
            const auto old = strokes.constFind(it.key());
            if (old != strokes.cend() && !old->picture.isNull() && old->object == stroke.object) {
                stroke.picture = old->picture;
            } else {
                Stroke image;
                if (!makeObject(image, stroke.object))
                    return false;
                // The captured bounds include moves and resizes made after the original insertion.
                stroke.picture = std::move(image.picture);
            }
        }
        strokes.insert(it.key(), std::move(stroke));
    }
    return true;
}

bool Recording::capture(const QMap<int, Stroke> &before, const QMap<int, Stroke> &after, qint64 elapsedMs)
{
    if (before.isEmpty() && after.isEmpty())
        return false;
    Frame frame;
    frame.delay = frames.isEmpty() ? 120 : std::clamp<qint64>(elapsedMs, 40, 2500);
    frame.changed = snapshot(after);
    for (auto it = before.cbegin(); it != before.cend(); ++it)
        if (!after.contains(it.key()))
            frame.removed.append(it.key());
    if (frames.size() == 400)
        frames.takeFirst().apply(initial, false);
    frames.append(std::move(frame));
    return true;
}
