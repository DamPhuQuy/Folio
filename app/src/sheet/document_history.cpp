#include "sheet/writingsheet.h"

namespace {
qsizetype bytes(const QMap<int, Stroke> &objects)
{
    qsizetype total = 0;
    for (const auto &stroke : objects) {
        total += sizeof(Stroke) + 48 + sizeof(Sample) * stroke.samples.capacity() + stroke.picture.sizeInBytes();
        for (auto it = stroke.object.begin(); it != stroke.object.end(); ++it)
            total += it.value().toString().size() * 2;
    }
    return total;
}

qsizetype bytes(const Page &page)
{
    return sizeof(Page) + page.background.sizeInBytes() + page.metadata.size() + page.raster.size() + bytes(page.strokes);
}

qsizetype bytes(const Change &change)
{
    qsizetype cost = sizeof(Change) + bytes(change.edit.before) + bytes(change.edit.after)
        + (change.before.size() + change.after.size()) * sizeof(qint64);
    if (change.edit.paper)
        cost += bytes(*change.edit.paper);
    QSet<qint64> surfaces;
    for (const auto *group : {&change.added, &change.removed})
        for (const auto &page : *group) {
            cost += bytes(page);
            if (surfaces.contains(page.background.cacheKey()))
                cost -= page.background.sizeInBytes();
            surfaces.insert(page.background.cacheKey());
        }
    return cost;
}
}

bool WritingSheet::canUndo() const
{
    return standalone() ? !readOnly() && !session().past.empty() : Canvas::canUndo();
}

bool WritingSheet::canRedo() const
{
    return standalone() ? !readOnly() && !session().future.empty() : Canvas::canRedo();
}

void WritingSheet::undo()
{
    if (standalone())
        step(true);
    else
        Canvas::undo();
}

void WritingSheet::redo()
{
    if (standalone())
        step(false);
    else
        Canvas::redo();
}

void WritingSheet::record(const PageEdit &edit)
{
    if (!standalone())
        return Canvas::record(edit);
    Change change;
    // The initial draft always starts at page id 1, before its first background commit.
    change.page = file().pages.value(number, 1);
    change.edit = edit;
    remember(std::move(change));
}

void WritingSheet::forgetHistory(Session &tab)
{
    for (const auto &change : tab.past)
        historyCost -= change.cost;
    for (const auto &change : tab.future)
        historyCost -= change.cost;
    tab.past.clear();
    tab.future.clear();
}

void WritingSheet::reduceHistory()
{
    while (historyCost > 256 * 1024 * 1024) {
        std::deque<Change> *oldest = nullptr;
        for (const auto &tab : sessions)
            for (auto *stack : {&tab->past, &tab->future})
                if (!stack->empty() && (!oldest || stack->front().serial < oldest->front().serial))
                    oldest = stack;
        if (!oldest)
            break;
        historyCost -= oldest->front().cost;
        oldest->pop_front();
    }
}

void WritingSheet::remember(Change change)
{
    auto &tab = session();
    for (const auto &redo : tab.future)
        historyCost -= redo.cost;
    tab.future.clear();
    change.serial = ++sequence;
    change.cost = bytes(change);
    historyCost += change.cost;
    tab.past.push_back(std::move(change));
    reduceHistory();
}

void WritingSheet::step(bool undoing)
{
    auto &tab = session();
    auto &source = undoing ? tab.past : tab.future;
    auto &target = undoing ? tab.future : tab.past;
    if (readOnly() || source.empty() || busy() || writing())
        return;
    auto &change = source.back();
    if (change.before.isEmpty()) {
        const auto index = file().pages.isEmpty() ? 0 : int(file().pages.indexOf(change.page));
        if (number != index && !goTo(index))
            return;
        replayEdit(change.edit, undoing);
    } else if (!save() || !arrange(change, undoing)) {
        return;
    }
    historyCost -= change.cost;
    change.cost = bytes(change);
    historyCost += change.cost;
    target.push_back(std::move(change));
    source.pop_back();
    reduceHistory();
    emit historyChanged();
}
