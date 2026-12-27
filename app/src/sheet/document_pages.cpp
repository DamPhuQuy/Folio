#include "sheet/writingsheet.h"
#include "sheet/preview.h"
#include "page/paper.h"

#include <QFileInfo>
#include <QPointerEvent>
#include <algorithm>
#include <ranges>

QSizeF WritingSheet::pageSize(int index) const
{
    return QSizeF(index == number ? sheet().documentSize() : file().sizes.value(index)) * pageScale;
}

bool WritingSheet::goTo(int index)
{
    if (index < 0 || index >= pageCount() || !standalone())
        return fail("No such page.");
    if (number != index) {
        if (!save())
            return false;
        Page page;
        QString reason;
        if (!PagePreview::load(file(), index, page, reason))
            return fail(reason);
        number = index;
        loadPage(std::move(page), true);
        documentUpdated();
    }
    emit pageRequested(number);
    return true;
}

bool WritingSheet::arrange(Change &change, bool reverse)
{
    const auto &order = reverse ? change.before : change.after;
    const auto &insertions = reverse ? change.removed : change.added;
    const auto focus = reverse ? change.page : change.focus;
    const auto index = order.indexOf(focus);
    if (index < 0)
        return fail("Invalid page selection.");
    // Read the destination first so a bad page cannot leave the canvas pointing at another page.
    Page page;
    QString reason;
    if (insertions.contains(focus))
        page = insertions.value(focus);
    else if (file().pages[number] == focus)
        page = sheet();
    else if (!Document::load(file(), file().pages.indexOf(focus), page, reason))
        return fail(reason);
    if (!Document::arrange(session().file, order, insertions, reason))
        return fail(reason);
    if (!reverse) {
        for (int i = 0; i < order.size(); ++i)
            if (order[i] < 0)
                change.added.insert(file().pages[i], change.added.take(order[i]));
        change.focus = file().pages[index];
        change.after = file().pages;
    }
    number = index;
    loadPage(std::move(page), true);
    saved();
    documentUpdated();
    emit pageRequested(number);
    return true;
}

static QList<int> selectedPages(QList<int> indexes, int count)
{
    std::ranges::sort(indexes);
    if (indexes.isEmpty() || indexes.first() < 0 || indexes.last() >= count)
        return {};
    indexes.erase(std::unique(indexes.begin(), indexes.end()), indexes.end());
    return indexes;
}

bool WritingSheet::editPages(const QList<int> &pages, const QString &action, int target)
{
    const auto indexes = selectedPages(pages, pageCount());
    if (!standalone() || indexes.isEmpty() ||
        (action == "move" && (target < 0 || target >= pageCount())))
        return fail("Choose valid pages.");
    if (!ensureFile())
        return false;
    Change change;
    change.before = change.after = file().pages;
    change.page = file().pages[number];
    QString reason;
    if (action == "add") {
        change.focus = -1;
        change.added.insert(-1, blankPage());
        change.after.insert(indexes.last() + 1, -1);
    } else if (action == "move") {
        for (auto index : std::views::reverse(indexes))
            change.after.removeAt(index);
        int pos = qMin(target, int(change.after.size()));
        for (auto index : indexes)
            change.after.insert(pos++, file().pages[index]);
        change.focus = file().pages[indexes.first()];
    } else if (action == "remove" || action == "duplicate") {
        int pos = indexes.last() + 1;
        for (int index : indexes) {
            Page page;
            if (!Document::load(file(), index, page, reason))
                return fail(reason);
            if (action == "duplicate") {
                const qint64 id = -1 - change.added.size();
                change.after.insert(pos++, id);
                change.added.insert(id, std::move(page));
            } else {
                change.removed.insert(file().pages[index], std::move(page));
            }
        }
        if (action == "remove") {
            for (auto index : std::views::reverse(indexes))
                change.after.removeAt(index);
            if (change.after.isEmpty()) {
                change.after << -1;
                change.added.insert(-1, blankPage());
            }
            change.focus = change.after[qMin(indexes.first(), int(change.after.size()) - 1)];
        } else {
            change.focus = -1;
        }
    } else {
        return fail("Unknown page operation.");
    }
    if (change.before == change.after)
        return true;
    if (!arrange(change, false))
        return false;
    remember(std::move(change));
    emit historyChanged();
    return true;
}

bool WritingSheet::transferPages(const QList<int> &pages, const QString &path)
{
    const auto indexes = selectedPages(pages, pageCount());
    const auto canonical = QFileInfo(path).canonicalFilePath();
    if (!standalone() || indexes.isEmpty() || !canonical.endsWith(".folio", Qt::CaseInsensitive))
        return fail("Choose pages and another document.");
    if (!ensureFile())
        return false;
    const auto key = Document::identity(canonical);
    if (key == file().identity)
        return fail("Choose another document.");
    Session temporary;
    Session *target = &temporary;
    for (const auto &tab : sessions)
        if (tab->file.identity == key)
            target = tab.get();
    QString reason;
    if (target == &temporary) {
        if (!Document::open(target->file, canonical, reason))
            return fail(reason);
        takeLock(*target);
    }
    if (target->readOnly)
        return fail("The destination is read-only.");
    auto &dest = target->file;
    auto order = dest.pages;
    QMap<qint64, Page> added;
    for (int i = 0; i < indexes.size(); ++i) {
        Page page;
        if (!Document::load(file(), indexes[i], page, reason))
            return fail(reason);
        order << -1 - i;
        added.insert(-1 - i, std::move(page));
    }
    if (!Document::arrange(dest, order, added, reason))
        return fail(reason);
    // Old structural undo entries must never remove pages added by a different session.
    forgetHistory(*target);
    emit fileSaved(dest.path);
    for (int i = 0; i < indexes.size(); ++i) {
        Page actual;
        const auto &expected = added.constFind(-1 - i).value();
        if (!Document::load(dest, dest.pages.size() - indexes.size() + i, actual, reason) ||
            actual.strokes.keys() != expected.strokes.keys() || actual.documentSize() != expected.documentSize() ||
            actual.paper != expected.paper || actual.metadata != expected.metadata || actual.raster != expected.raster)
            return fail("Check both documents. Source pages were kept. " + reason);
    }
    // Undo restores the source and deliberately retains the verified destination copy.
    if (!editPages(indexes, "remove"))
        return fail("Copied to the destination. Check both documents before retrying. " + error());
    return true;
}


bool WritingSheet::eventFilter(QObject *watched, QEvent *event)
{
    if ((event->type() == QEvent::TabletPress || event->type() == QEvent::MouseButtonPress) &&
        standalone() && isEnabled() && isVisible() && pageCount() > 1 && !writing()) {
        const auto point = static_cast<QSinglePointEvent *>(event)->position();
        if (!contains(mapFromScene(point)))
            emit outsidePress(point);
    }
    return Canvas::eventFilter(watched, event);
}

bool WritingSheet::focusPage(int index, bool pressed)
{
    if (index == number || writing() || !standalone())
        return true;
    if (!pressed && modified()) {
        if (!inFlight && message.isEmpty())
            startSave();
        return false;
    }
    return goTo(index);
}
