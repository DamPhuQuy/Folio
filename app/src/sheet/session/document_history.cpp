#include "sheet/writingsheet.h"

qsizetype Change::memoryCost() const
{
    QSet<qint64> surfaces;
    qsizetype total = sizeof(Change) + (before.size() + after.size()) * sizeof(qint64);
    total += edit.memoryCost(surfaces);
    for (const auto *group : {&added, &removed})
        for (const auto &page : *group)
            total += EditHistory::pageCost(page, surfaces);
    return total;
}

bool WritingSheet::canUndo() const
{
    return standalone() ? !readOnly() && !session().past.empty() : Canvas::canUndo();
}

bool WritingSheet::canRedo() const
{
    return standalone() ? !readOnly() && !session().future.empty() : Canvas::canRedo();
}

bool WritingSheet::hasStrokeHistory(int through) const
{
    const auto page = file().pages.value(number);
    for (const auto *stack : {&session().past, &session().future})
        for (const auto &change : *stack)
            if (change.page == page && change.before.isEmpty() &&
                ((!change.edit.before.empty() && change.edit.before.firstKey() <= through) ||
                 (!change.edit.after.empty() && change.edit.after.firstKey() <= through)))
                return true;
    return false;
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

QString WritingSheet::record(const PageEdit &edit)
{
    if (readOnly())
        return "This document is read-only.";
    if (!standalone()) {
        const auto issue = Canvas::record(edit);
        if (!issue.isEmpty())
            fail(issue);
        return issue;
    }
    Change change;
    // The initial draft always starts at page id 1, before its first background commit.
    change.page = file().pages.value(number, 1);
    change.edit = edit;
    change.cost = change.memoryCost();
    if (change.cost > Change::limit) {
        fail("This edit is too large to undo safely. Try a smaller change.");
        return error();
    }
    remember(std::move(change));
    return {};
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
    while (historyCost > Change::limit) {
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
    change.serial = sequence + 1;
    Q_ASSERT(change.cost > 0 && change.cost <= Change::limit);
    tab.past.push_back(std::move(change));
    ++sequence;
    for (const auto &redo : tab.future)
        historyCost -= redo.cost;
    tab.future.clear();
    historyCost += tab.past.back().cost;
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
        applyHistoryEdit(change.edit, undoing);
    } else if (!save() || !arrange(change, undoing)) {
        return;
    }
    if (change.edit.paper) {
        historyCost -= change.cost;
        change.cost = change.memoryCost();
        historyCost += change.cost;
    }
    target.push_back(std::move(change));
    source.pop_back();
    reduceHistory();
    emit historyChanged();
}
