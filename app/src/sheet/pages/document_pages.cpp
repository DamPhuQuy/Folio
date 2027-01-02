#include "sheet/writingsheet.h"
#include "sheet/pages/preview.h"
#include "page/paper/paper.h"

#include <QFileInfo>
#include <QJsonDocument>
#include <QPointerEvent>
#include <algorithm>
#include <ranges>

QSizeF WritingSheet::pageSize(int index) const
{
    return QSizeF(index == number ? sheet().documentSize() : file().sizes.value(index)) * pageScale;
}

bool WritingSheet::goTo(int index, bool pressed)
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
        // Share the saved page with the neighboring preview only when the pen leaves it.
        PagePreview::remember(file(), number, sheet());
        number = index;
        loadPage(std::move(page), true, pressed);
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

// Prepare the entire undo entry before modifying either file, including the last page replacement.
static bool readSelection(const Document::File &file, const QList<int> &indexes, bool duplicate,
                          Change &change, QString &error, const QJsonObject &defaultPaper)
{
    if (duplicate) {
        int pos = indexes.last() + 1;
        for (int i = 0; i < indexes.size(); ++i)
            change.after.insert(pos++, -1 - i);
        change.focus = -1;
    } else {
        for (auto index : std::views::reverse(indexes))
            change.after.removeAt(index);
        if (change.after.isEmpty()) {
            change.after << -1;
            change.added.insert(-1, blankPage(defaultPaper));
        }
        change.focus = change.after[qMin(indexes.first(), int(change.after.size()) - 1)];
    }
    change.cost = change.memoryCost();
    QHash<QByteArray, QImage> paper;
    QSet<qint64> surfaces;
    for (int index : indexes) {
        Page page;
        if (!Document::load(file, index, page, error))
            return false;
        if (page.raster.isEmpty()) {
            const auto style = QJsonDocument(page.paper).toJson(QJsonDocument::Compact);
            auto &surface = paper[style];
            if (surface.size() == page.background.size())
                page.background = surface;
            else
                surface = page.background;
        }
        change.cost += EditHistory::pageCost(page, surfaces);
        if (change.cost > Change::limit) {
            error = "This selection is too large to undo safely. Select fewer pages.";
            return false;
        }
        if (duplicate)
            change.added.insert(-1 - change.added.size(), std::move(page));
        else
            change.removed.insert(file.pages[index], std::move(page));
    }
    return true;
}

bool WritingSheet::editPages(const QList<int> &pages, const QString &action, int target)
{
    if (isCanvas())
        return fail("Create a paper note to add or manage pages.");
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
        const auto &currentPage = sheet();
        const bool useDefault = alwaysDefaultPaper || currentPage.flattened ||
            !currentPage.raster.isEmpty() || currentPage.paper["template"] == "custom";
        auto next = blankPage(useDefault ? defaultPaper : currentPage.paper);
        if (next.background.isNull())
            return fail("Cannot create the requested paper.");
        change.added.insert(-1, std::move(next));
        change.after.insert(indexes.last() + 1, -1);
    } else if (action == "move") {
        for (auto index : std::views::reverse(indexes))
            change.after.removeAt(index);
        int pos = qMin(target, int(change.after.size()));
        for (auto index : indexes)
            change.after.insert(pos++, file().pages[index]);
        change.focus = file().pages[indexes.first()];
    } else if (action == "remove" || action == "duplicate") {
        if (!readSelection(file(), indexes, action == "duplicate", change, reason, defaultPaper))
            return fail(reason);
    } else {
        return fail("Unknown page operation.");
    }
    if (change.before == change.after)
        return true;
    if (!change.cost)
        change.cost = change.memoryCost();
    if (change.cost > Change::limit)
        return fail("This change is too large to undo safely.");
    if (!arrange(change, false))
        return false;
    remember(std::move(change));
    emit historyChanged();
    return true;
}

bool WritingSheet::transferPages(const QList<int> &pages, const QString &path)
{
    if (isCanvas())
        return fail("A canvas cannot be moved into a paper note.");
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
    if (dest.canvas)
        return fail("Choose a paper note as the destination.");
    auto order = dest.pages;
    QMap<qint64, Page> added;
    Change change;
    change.before = change.after = file().pages;
    change.page = file().pages[number];
    if (!readSelection(file(), indexes, false, change, reason, defaultPaper))
        return fail(reason);
    for (int i = 0; i < indexes.size(); ++i) {
        order << -1 - i;
        added.insert(-1 - i, change.removed.value(file().pages[indexes[i]]));
    }
    if (!Document::arrange(dest, order, added, reason))
        return fail(reason);
    // Old structural undo entries must never remove pages added by a different session.
    const auto appended = dest.pages.sliced(dest.pages.size() - indexes.size());
    for (auto *stack : {&target->past, &target->future}) {
        for (auto &entry : *stack) {
            if (entry.before.isEmpty())
                continue;
            entry.before += appended;
            entry.after += appended;
            const auto extra = 2 * appended.size() * sizeof(qint64);
            entry.cost += extra;
            historyCost += extra;
        }
    }
    reduceHistory();
    emit fileSaved(dest.path);
    for (int i = 0; i < indexes.size(); ++i) {
        Page actual;
        const auto &expected = added.constFind(-1 - i).value();
        if (!Document::load(dest, dest.pages.size() - indexes.size() + i, actual, reason) ||
            actual.strokes.keys() != expected.strokes.keys() || actual.documentSize() != expected.documentSize() ||
            actual.paper != expected.paper || actual.metadata != expected.metadata || actual.raster != expected.raster)
            return fail("Check both documents. Source pages were kept. " + reason);
        for (auto it = actual.strokes.cbegin(); it != actual.strokes.cend(); ++it) {
            const auto &stroke = expected.strokes.constFind(it.key()).value();
            if (it->object != stroke.object || it->links != stroke.links ||
                it->color != stroke.color || it->pencil != stroke.pencil ||
                !std::ranges::equal(it->samples, stroke.samples, [](const Sample &a, const Sample &b) {
                    return a.point == b.point && a.radius == b.radius && a.pressure == b.pressure;
                }))
                return fail("The destination differs from the source. Both copies were kept.");
        }
    }
    added.clear();
    // Undo restores the source and deliberately retains the verified destination copy.
    if (!arrange(change, false))
        return fail("Copied to the destination. Check both documents before retrying. " + error());
    remember(std::move(change));
    emit historyChanged();
    return true;
}

bool WritingSheet::eventFilter(QObject *watched, QEvent *event)
{
    if ((event->type() == QEvent::TabletPress || event->type() == QEvent::MouseButtonPress) &&
        isEnabled() && isVisible() && !writing()) {
        auto *press = static_cast<QSinglePointEvent *>(event);
        const auto point = press->position();
        // Tablet presses reach this window filter before Qt Quick dispatches them to buttons.
        for (const auto &control : std::as_const(inputExclusions)) {
            const auto *item = control.value<QQuickItem *>();
            if (item && item->isVisible() && item->contains(item->mapFromScene(point)))
                return false;
        }
        if (selectionControls && selectionControls->isVisible()) {
            const auto local = selectionControls->mapFromScene(point);
            if (selectionControls->childAt(local.x(), local.y()))
                return false;
            if (placingPaste && press->button() == Qt::LeftButton && selectionControls->contains(local)) {
                event->accept();
                emit pastePressed(local);
                return true;
            }
        }
        if (press->button() == Qt::LeftButton && standalone() && pageCount() > 1 && !contains(mapFromScene(point)))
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
    return goTo(index, pressed);
}
