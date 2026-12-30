#include "sheet/writingsheet.h"
#include "sheet/pages/preview.h"
#include "page/paper/paper.h"
#include "page/format/png.h"

#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>

namespace {
QVariantMap toolFields(const QVariantMap &model, const QVariantMap &defaults)
{
    auto result = defaults;
    result["lastPen"] = int(Canvas::Calligraphy);
    result["otherPen"] = int(Canvas::Pen);
    for (auto [key, value] : result.asKeyValueRange())
        if (model.contains(key))
            value = model.value(key);
    return result;
}
}

void WritingSheet::setDefaults(const QJsonObject &paper, bool always, const QVariantMap &tools, bool initialize)
{
    defaultPaper = paper;
    alwaysDefaultPaper = always;
    defaultTools = toolFields(tools, toolState());
    if (!initialize)
        return;
    applyTools(defaultTools);
    if (!defaultPaper.isEmpty() && defaultPaper != sheet().paper) {
        // Reuse the initial Letter surface when the configured paper matches the built-in blank.
        const QJsonObject standard{{"size", "letter"}, {"orientation", "portrait"}, {"template", "ruled"},
                                   {"bg", "#ffffff"}, {"borderLines", true}};
        Page page;
        if (defaultPaper == standard && sheet().paper.isEmpty()) {
            page.background = sheet().background;
            page.paper = defaultPaper;
            page.metadata = Png::paperChunks(defaultPaper);
        } else {
            page = blankPage(defaultPaper);
        }
        if (!page.background.isNull())
            loadPage(std::move(page));
    }
}

void WritingSheet::applyDefaults(const QVariantMap &values)
{
    const auto state = toolFields(values, toolState());
    for (auto &tab : sessions)
        tab->tools = state;
    applyTools(state);
    emit toolsEdited();
}

void WritingSheet::rememberLast()
{
    if (!sessionLock || filePath().isEmpty())
        return;
    QSettings local;
    if (local.value("lastDocument").toString() != filePath())
        local.setValue("lastDocument", filePath());
}

bool WritingSheet::loadTab(int index, const QString &path)
{
    auto &tab = *sessions[index];
    if (tab.file.path.isEmpty())
        return switchTo(index, blankPage(tab.blankPaper));
    const auto unavailable = [&](const QString &issue) {
        emit missingTab(index, tab.file.path, issue);
        return false;
    };
    auto file = tab.file;
    QString reason;
    int pageNumber = tab.number;
    const bool live = !tab.deferred && path == tab.file.path;
    if (!live) {
        const auto resolved = QFileInfo(path).canonicalFilePath();
        if (!resolved.endsWith(".folio", Qt::CaseInsensitive))
            return unavailable("Choose an existing .folio file.");
        file.path = resolved;
        if (tab.deferred) {
            if (!Document::open(file, resolved, reason))
                return unavailable(reason);
            for (const auto &other : sessions)
                if (other.get() != &tab && (other->file.path == resolved || other->file.identity == file.identity))
                    return unavailable("This document is already open.");
            if (!tab.file.id.isEmpty() && tab.file.id != file.id)
                return unavailable("This file was replaced. Open it separately to inspect the new document.");
            pageNumber = qMax(0, int(file.pages.indexOf(tab.deferredPage)));
        }
    }
    // For a live tab, check the original identity and revision before retaining its undo history.
    Page page;
    if (!PagePreview::load(file, pageNumber, page, reason))
        return unavailable(reason);
    if (tab.deferred || tab.file.path != file.path) {
        tab.file = std::move(file);
        tab.number = pageNumber;
        tab.draft = QFileInfo(tab.file.path).absolutePath() ==
            QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + "/Drafts";
        if (tab.deferred)
            takeLock(tab);
        tab.deferred = false;
    }
    return switchTo(index, std::move(page), live);
}

bool WritingSheet::locateTab(int index, const QUrl &url)
{
    return url.isLocalFile() && index >= 0 && index < int(sessions.size()) && index != activeTab &&
        finishSession() && loadTab(index, url.toLocalFile());
}

bool WritingSheet::beginSession(const QString &path, const QString &startup, QObject *window)
{
    if (path.isEmpty() || !QDir().mkpath(QFileInfo(path).absolutePath()))
        return fail("Cannot access the session folder.");
    auto lock = std::make_unique<QLockFile>(path + ".lock");
    lock->setStaleLockTime(0);
    const bool primary = lock->tryLock();
    if (primary) {
        sessionFile = path;
        sessionLock = std::move(lock);
    }
    if (startup == "blank")
        return true;
    QSettings local;
    const auto previous = local.value("sessionOpening").toString();
    auto open = [&](const QString &name, auto load) {
        if (name.isEmpty())
            return true;
        if (name == previous)
            return fail("Skipped a document after a startup failure — " + QFileInfo(name).fileName());
        if (primary) {
            local.setValue("sessionOpening", name);
            local.sync();
        }
        const auto ok = load();
        if (primary) {
            local.remove("sessionOpening");
            local.sync();
        }
        return ok;
    };

    QFile input(path);
    if (startup != "restore" || !input.exists()) {
        const auto last = local.value("lastDocument").toString();
        return open(last, [&] { return openDocument(last); });
    }
    if (!input.open(QIODevice::ReadOnly) || input.size() > 4 * 1024 * 1024) {
        sessionLock.reset();
        return fail("Cannot read the previous session.");
    }
    const auto state = QJsonDocument::fromJson(input.readAll()).object();
    if (state["version"].toInt() != 1 || !state["tabs"].isArray()) {
        sessionLock.reset();
        return fail("Unsupported or damaged session. Your files and drafts are still available.");
    }
    if (window)
        QMetaObject::invokeMethod(window, "restoreLayout", Q_ARG(QString, state["layout"].toString()),
                                  Q_ARG(bool, state["sidebar"].toBool()));
    const auto items = state["tabs"].toArray();
    QSet<QString> seen;
    int chosen = 0;
    for (const auto &entry : items) {
        const auto saved = entry.toObject();
        const auto name = saved["path"].toString();
        if (!QDir::isAbsolutePath(name) || !name.endsWith(".folio", Qt::CaseInsensitive) || seen.contains(name))
            continue;
        seen.insert(name);
        auto tab = std::make_unique<Session>();
        tab->file.path = name;
        tab->file.id = saved["document"].toString();
        tab->deferred = true;
        tab->deferredPage = saved["page"].toInteger();
        tab->draft = saved["draft"].toBool();
        tab->tools = toolFields(saved["tools"].toObject().toVariantMap(), defaultTools);
        tab->view = QVector3D(qBound(0., saved["zoom"].toDouble(), 20.),
                              qBound(-1.e8, saved["x"].toDouble(), 1.e8),
                              qBound(-1.e8, saved["y"].toDouble(), 1.e8));
        sessions.push_back(std::move(tab));
        if (name == state["active"].toString())
            chosen = int(sessions.size()) - 1;
    }
    if (sessions.size() == 1)
        return true;
    if (!chosen)
        chosen = 1;
    const auto name = sessions[chosen]->file.path;
    if (!open(name, [&] { return loadTab(chosen, name); })) {
        emit documentChanged();
        return false;
    }
    sessions.erase(sessions.begin());
    --activeTab;
    emit documentChanged();
    return true;
}

bool WritingSheet::storeSession(QObject *window)
{
    if (!sessionLock || !standalone())
        return true;
    rememberView();
    QJsonArray items;
    for (const auto &tab : sessions) {
        if (tab->file.path.isEmpty())
            continue;
        items.append(QJsonObject{{"path", tab->file.path}, {"draft", tab->draft}, {"document", tab->file.id},
            {"page", tab->deferred ? tab->deferredPage : tab->file.pages.value(tab->number)},
            {"tools", QJsonObject::fromVariantMap(tab->tools)}, {"zoom", tab->view.x()},
            {"x", tab->view.y()}, {"y", tab->view.z()}});
    }
    const auto data = QJsonDocument(QJsonObject{{"version", 1}, {"tabs", items}, {"active", filePath()},
        {"layout", window ? window->property("sessionLayout").toString() : QString{}},
        {"sidebar", window && window->property("sessionSidebar").toBool()}}).toJson(QJsonDocument::Compact);
    QSaveFile output(sessionFile);
    if (data.size() > 4 * 1024 * 1024 || !output.open(QIODevice::WriteOnly) ||
        output.write(data) != data.size() || !output.commit())
        return fail("Could not save this session. Your document files were kept.");
    return true;
}
