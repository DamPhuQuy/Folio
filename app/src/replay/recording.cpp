#include "replay/recording.h"

#include <algorithm>

void Recording::Frame::apply(QMap<int, Stroke> &strokes) const
{
    for (int id : removed)
        strokes.remove(id);
    for (auto it = changed.cbegin(); it != changed.cend(); ++it)
        strokes.insert(it.key(), it.value());
}

bool Recording::capture(const QHash<int, Stroke> &before, const QHash<int, Stroke> &after, qint64 elapsedMs)
{
    if (before.isEmpty() && after.isEmpty())
        return false;
    Frame frame;
    frame.delay = frames.isEmpty() ? 120 : std::clamp<qint64>(elapsedMs, 40, 2500);
    frame.changed = after;
    for (auto it = before.cbegin(); it != before.cend(); ++it)
        if (!after.contains(it.key()))
            frame.removed.append(it.key());
    if (frames.size() == 400)
        frames.takeFirst().apply(initial);
    frames.append(std::move(frame));
    return true;
}
