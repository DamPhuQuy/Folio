#include "sheet/writingsheet.h"
#include "sheet/pages/preview.h"
#include "document/names.h"
#include "page/paper/paper.h"

#include <QDir>
#include <QDateTime>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QUuid>
#include <array>
#include <utility>

namespace {
QString localFolder(const QString &name)
{
    return QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + '/' + name;
}

bool beneath(const QString &path, const QString &root)
{
    return !root.isEmpty() && (path == root || path.startsWith(root + '/'));
}

QString viewKey(const QString &path)
{
    return "view/" + QString::fromLatin1(QUrl::toPercentEncoding(path));
}

bool localDraft(const QString &path)
{
    return QFileInfo(path).absolutePath() == localFolder("Drafts");
}

}

void WritingSheet::takeLock(Session &tab)
{
    tab.locks.clear();
    tab.readOnly = true;
    const auto data = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    const QFileInfo file(tab.file.path);
    if (data.isEmpty() || tab.file.identity.isEmpty() || !file.isWritable() || !QFileInfo(file.path()).isWritable())
        return;

    // Qt names the last directory after the executable. Hold both 0.2.0 lock paths
    // so an older AppImage or native process also sees the document as busy.
    const auto root = QFileInfo(data).absolutePath();
    const std::array folders{
        root + "/folio/Locks",
#ifdef Q_OS_LINUX
        root + "/AppRun.wrapped/Locks",
#endif
    };
    decltype(tab.locks) guards;
#ifdef __cpp_lib_inplace_vector
    static_assert(folders.size() <= guards.capacity());
#endif
    for (const auto &folder : folders) {
        if (!QDir().mkpath(folder))
            return;
        auto guard = std::make_unique<QLockFile>(folder + '/' + tab.file.identity.toHex() + ".lock");
        guard->setStaleLockTime(0);
        if (!guard->tryLock())
            return;
        guards.push_back(std::move(guard));
    }
    tab.locks = std::move(guards);
    tab.readOnly = false;
}

QString WritingSheet::draftPath(const QString &prefix)
{
    const auto dir = localFolder("Drafts");
    if (!QDir().mkpath(dir))
        return {};
    return dir + '/' + prefix + ' ' + QDateTime::currentDateTime().toString("yyyy-MM-dd HH-mm-ss ")
        + QUuid::createUuid().toString(QUuid::Id128) + ".folio";
}

QStringList WritingSheet::drafts() const
{
    QDir dir(localFolder("Drafts"));
    QStringList paths;
    for (const auto &entry : dir.entryInfoList({"*.folio"}, QDir::Files | QDir::NoSymLinks, QDir::Time))
        paths << entry.absoluteFilePath();
    return paths;
}

QStringList WritingSheet::tabPaths() const
{
    QStringList paths;
    for (const auto &tab : sessions)
        paths << tab->file.path;
    return paths;
}

QStringList WritingSheet::tabs() const
{
    QStringList titles;
    for (const auto &tab : sessions) {
        auto title = tab->draft ? QString("Untitled") : QFileInfo(tab->file.path).completeBaseName();
        if (tab->readOnly)
            title += " (read-only)";
        titles << title;
    }
    return titles;
}

void WritingSheet::captureView(qreal zoom, qreal x, qreal y)
{
    session().view = QVector3D(zoom, x, y);
}

void WritingSheet::rememberView(bool persistVisit)
{
    emit captureRequested();
    auto &tab = session();
    tab.number = number;
    tab.tools = toolState();
    tab.tools["lastPen"] = lastPen();
    tab.tools["otherPen"] = otherPen();
    if (filePath().isEmpty()) {
        tab.blankPaper = sheet().paper;
        return;
    }
    if (!tab.readOnly) {
        const auto canonical = QFileInfo(filePath()).canonicalFilePath();
        const auto pos = tab.view;
        const auto key = viewKey(canonical.isEmpty() ? filePath() : canonical);
        // Capture every tab now, but keep the settings file sync out of rapid switches.
        pendingViews.insert(key, {file().pages.value(number), pos.x(), pos.y(), pos.z()});
    }
    if (persistVisit) {
        if (tabVisit.isActive())
            recordVisit();
        else {
            flushViews();
            rememberLast();
        }
    }
}

void WritingSheet::flushViews()
{
    if (pendingViews.isEmpty())
        return;
    QSettings local;
    for (const auto &[key, view] : std::as_const(pendingViews).asKeyValueRange())
        if (local.value(key).toList() != view)
            local.setValue(key, view);
    pendingViews.clear();
}

void WritingSheet::recordVisit()
{
    tabVisit.stop();
    flushViews();
    if (!standalone() || filePath().isEmpty())
        return;
    rememberLast();
    if (!draft())
        emit fileOpened(filePath());
}

bool WritingSheet::finishSession()
{
    if (!save())
        return false;
    if (standalone())
        rememberView();
    return true;
}

bool WritingSheet::switchTo(int index, Page page, bool live)
{
    activeTab = index;
    auto &tab = session();
    number = tab.number;
    applyTools(tab.tools.isEmpty() ? defaultTools : tab.tools);
    emit widthChangedMm();
    emit inkColorChanged();
    loadPage(std::move(page), true);
    documentUpdated();
    const auto view = tab.view;
    emit restoreView(view.x(), view.y(), view.z());
    // Cycling through open tabs only needs one update to Recent and the startup document.
    if (live)
        tabVisit.start();
    else
        recordVisit();
    return true;
}

bool WritingSheet::newDocument(bool paper)
{
    if (!standalone() || !finishSession())
        return false;
    auto page = paper ? blankPage(defaultPaper) : blankCanvas();
    if (page.background.isNull())
        return fail("Cannot create a blank sheet.");
    sessions.push_back(std::make_unique<Session>());
    return switchTo(int(sessions.size()) - 1, std::move(page));
}

bool WritingSheet::openDocument(const QString &path)
{
    if (!standalone())
        return fail("Open standalone documents in a new Folio window.");
    const auto canonical = QFileInfo(path).canonicalFilePath();
    if (!canonical.endsWith(".folio", Qt::CaseInsensitive))
        return fail("Choose an existing .folio file.");
    if (modified() && !recovery().isEmpty() && canonical == QFileInfo(recovery()).canonicalFilePath())
        return fail(pageCount() > 1 ? "Use Save page to keep your changes before opening the recovery draft."
                                    : "Use Save As to keep your changes before opening the recovery draft.");
    const auto identity = Document::identity(canonical);
    for (int i = 0; i < int(sessions.size()); ++i) {
        const auto &current = sessions[i]->file;
        if (current.path == canonical)
            return activateTab(i);
        if (!identity.isEmpty() && identity == current.identity) {
            if (i != activeTab && Document::identity(current.path) != identity)
                return finishSession() && loadTab(i, canonical);
            return activateTab(i);
        }
    }
    if (!finishSession())
        return false;
    auto tab = std::make_unique<Session>();
    QString error;
    if (!Document::open(tab->file, canonical, error))
        return fail(error);
    tab->draft = localDraft(canonical);
    takeLock(*tab);
    const auto pos = QSettings().value(viewKey(canonical)).toList();
    if (pos.size() == 4) {
        tab->number = qMax(0, int(tab->file.pages.indexOf(pos[0].toLongLong())));
        tab->view = QVector3D(pos[1].toFloat(), pos[2].toFloat(), pos[3].toFloat());
    }
    Page page;
    if (!PagePreview::load(tab->file, tab->number, page, error))
        return fail(error);
    if (sessions.size() == 1 && filePath().isEmpty() && session().past.empty())
        sessions.clear();
    sessions.push_back(std::move(tab));
    if (!switchTo(int(sessions.size()) - 1, std::move(page)))
        return false;
    if (pos.size() != 4 && isCanvas() && !sheet().strokes.isEmpty())
        emit fitRequested();
    return true;
}

bool WritingSheet::activateTab(int index)
{
    if (!standalone() || index < 0 || index >= int(sessions.size()))
        return fail("No such tab.");
    if (activeTab == index)
        return true;
    if (!save())
        return false;
    rememberView(false);
    if (loadTab(index, sessions[index]->file.path))
        return true;
    flushViews();
    return false;
}

bool WritingSheet::closeTab(int index)
{
    if (index < 0 || index >= int(sessions.size()) || !standalone())
        return false;
    if (index == activeTab) {
        if (sessions.size() == 1) {
            if (!newDocument())
                return false;
        } else if (!activateTab(index > 0 ? index - 1 : 1))
            return false;
    }
    auto &tab = *sessions[index];
    if (!tab.file.path.isEmpty())
        closed = tab.file.path;
    flushViews();
    forgetHistory(tab);
    PagePreview::clear();
    sessions.erase(sessions.begin() + index);
    if (activeTab > index)
        --activeTab;
    emit documentChanged();
    return true;
}

bool WritingSheet::reopenTab()
{
    if (!canReopenTab() || !openDocument(closed))
        return false;
    closed.clear();
    return true;
}

bool WritingSheet::discardDraft(const QString &path)
{
    if (!localDraft(path) || QFileInfo(path).isSymLink())
        return fail("Choose a managed draft.");
    const auto index = tabPaths().indexOf(path);
    if (index >= 0 && !closeTab(index))
        return false;
    Session tab;
    QString error;
    if (!Document::open(tab.file, path, error))
        return fail(error);
    takeLock(tab);
    if (tab.readOnly || !QFile::remove(path))
        return fail("Cannot discard this draft. It may still be in use.");
    if (closed == path)
        closed.clear();
    QSettings local;
    if (local.value("lastDocument").toString() == path)
        local.remove("lastDocument");
    emit draftsChanged();
    return true;
}

void WritingSheet::saved()
{
    if (draft()) {
        if (session().locks.empty())
            takeLock(session());
        emit draftsChanged();
    } else {
        emit fileSaved(filePath());
    }
}

bool WritingSheet::saveAs(const QUrl &destination, bool onlyPage)
{
    // A failed copy must not replace the original document's save or recovery status.
    const auto reject = [this](const QString &reason) {
        emit saveAsFailed(reason);
        return false;
    };
    if (!standalone() || !destination.isLocalFile() || busy())
        return reject("Choose a local destination.");
    auto path = destination.toLocalFile();
    if (!path.endsWith(".folio", Qt::CaseInsensitive))
        path += ".folio";
    const QFileInfo info(path);
    const auto invalid = Files::nameError(info.fileName());
    if (!invalid.isEmpty())
        return reject(invalid);
    if (localDraft(path))
        return reject("Choose a location outside the managed drafts folder.");
    const auto name = QFileInfo(Files::uniquePath(info.absolutePath(), info.fileName())).fileName();
    if (name != info.fileName())
        return reject("A file with this name already exists. Try " + name + " instead.");
    finishStroke();
    if (inFlight)
        completeSave();
    QString error;
    QTemporaryDir stage(info.absolutePath() + "/.folio-save-XXXXXX");
    if (!stage.isValid())
        return reject(stage.errorString());
    const auto staged = stage.filePath("document.folio");
    Document::File next;
    Page check;
    const bool fresh = onlyPage || filePath().isEmpty();
    if (!fresh && Document::copy(file(), staged, error)) {
        if (!Document::open(next, staged, error) ||
            (changed && !Document::save(next, number, sheet(), error)))
            return reject(error);
    } else if (fresh || pageCount() == 1) {
        if (!Document::create(next, staged, sheet(), error))
            return reject(error);
    } else {
        return reject(error + " The other pages are unavailable. You can save this page separately.");
    }
    const int index = onlyPage ? 0 : number;
    if (!Document::load(next, index, check, error))
        return reject(error);
    if (Files::exists(info.absolutePath(), info.fileName()) || !QFile::rename(staged, path))
        return reject("Cannot publish this copy. Choose an unused name in a writable folder.");
    if (!Document::open(next, path, error))
        return reject(error);
    auto &tab = session();
    const bool removeDraft = !onlyPage && draft() && !readOnly() && !filePath().isEmpty();
    const auto previous = filePath();
    const auto oldIdentity = file().identity;
    if (onlyPage || (!file().pages.isEmpty() && file().pages != next.pages)) {
        forgetHistory(tab);
        emit historyChanged();
    }
    number = index;
    tab.file = std::move(next);
    tab.draft = false;
    tab.recovery = {};
    takeLock(tab);
    if (sheet().packedCount && !check.strokes.contains(1))
        useSpacedIds();
    changedInk.emplace();
    changed = false;
    continuous.stop();
    idle.stop();
    saved();
    if (onlyPage)
        emit pageRequested(0);
    rememberView(false);
    recordVisit();
    documentUpdated();
    if (removeDraft) {
        if (Document::identity(previous) != oldIdentity || !QFile::remove(previous))
            fail("Saved. The old draft could not be removed.");
        emit draftsChanged();
    }
    return true;
}

bool WritingSheet::reload()
{
    if (!standalone() || busy() || filePath().isEmpty())
        return false;
    finishStroke();
    if (inFlight)
        completeSave();
    if (changed) {
        startSave();
        if (!completeSave() && recovery().isEmpty())
            return false;
    }
    Document::File fresh;
    QString error;
    Page page;
    if (!Document::open(fresh, filePath(), error))
        return fail(error);
    const int index = qMin(number, int(fresh.pages.size()) - 1);
    if (!Document::load(fresh, index, page, error))
        return fail(error);
    auto &tab = session();
    forgetHistory(tab);
    PagePreview::clear();
    tab.file = std::move(fresh);
    tab.recovery = {};
    takeLock(tab);
    changed = false;
    number = index;
    loadPage(std::move(page), true);
    return documentUpdated();
}

bool WritingSheet::prepareFileOperation(const QString &path)
{
    for (const auto &tab : sessions)
        if (beneath(tab->file.path, path) && tab->readOnly)
            return fail("Close the read-only tab first.");
    return !beneath(filePath(), path) || finishSession();
}

void WritingSheet::filesMoved(const QString &from, const QString &to)
{
    for (auto &tab : sessions) {
        if (!beneath(tab->file.path, from))
            continue;
        const auto path = to + tab->file.path.mid(from.size());
        if (tab->deferred || Document::identity(path) == tab->file.identity)
            tab->file.path = path;
        else
            fail("The file changed during the move. Check both copies before reloading.");
    }
    emit documentChanged();
}

void WritingSheet::filesTrashed(const QString &path)
{
    // Drop other tabs in this folder first so activation never reads a trashed file.
    for (int i = int(sessions.size()) - 1; i >= 0; --i)
        if (i != activeTab && beneath(sessions[i]->file.path, path))
            closeTab(i);
    if (beneath(filePath(), path))
        closeTab(activeTab);
    if (beneath(closed, path))
        closed.clear();
}

void WritingSheet::fileUnavailable(const QString &path)
{
    if (filePath() == path && !path.isEmpty() && file().identity != Document::identity(path))
        fail("The original moved, disappeared or was replaced. Your open page is still in memory.");
}
