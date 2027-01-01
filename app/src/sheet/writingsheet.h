#pragma once

#include "canvas/canvas.h"
#include "sheet/session/session.h"
#include <vector>
#include "library/library.h"
#include "library/pages/page_store.h"
#include <QDeadlineTimer>
#include <QFutureWatcher>
#include <QLockFile>
#include <QUrl>
#include <memory>
#include <optional>

class QMimeData;

class WritingSheet : public Canvas {
    Q_OBJECT
    QML_NAMED_ELEMENT(WritingSheet)
    Q_PROPERTY(QVariantList inputExclusions MEMBER inputExclusions)
    Q_PROPERTY(QQuickItem *selectionControls MEMBER selectionControls)
    Q_PROPERTY(bool neighborVisible MEMBER neighborVisible)
    Q_PROPERTY(bool placingPaste MEMBER placingPaste)
    Q_PROPERTY(bool hasClipboardSelection READ hasClipboardSelection NOTIFY clipboardChanged)
    Q_PROPERTY(bool standalone READ standalone NOTIFY documentChanged)
    Q_PROPERTY(bool readOnly READ readOnly NOTIFY documentChanged)
    Q_PROPERTY(bool draft READ draft NOTIFY documentChanged)
    Q_PROPERTY(QString filePath READ filePath NOTIFY documentChanged)
    Q_PROPERTY(QStringList drafts READ drafts NOTIFY draftsChanged)
    Q_PROPERTY(QStringList tabs READ tabs NOTIFY documentChanged)
    Q_PROPERTY(QStringList tabPaths READ tabPaths NOTIFY documentChanged)
    Q_PROPERTY(int tabIndex READ tabIndex NOTIFY documentChanged)
    Q_PROPERTY(QString recovery READ recovery NOTIFY statusChanged)
    Q_PROPERTY(QString folder READ folder NOTIFY documentChanged)
    Q_PROPERTY(QStringList titles READ titles NOTIFY documentChanged)
    Q_PROPERTY(QStringList folders READ folders NOTIFY documentChanged)
    Q_PROPERTY(int folderIndex READ folderIndex NOTIFY documentChanged)
    Q_PROPERTY(QString noteTitle READ noteTitle NOTIFY documentChanged)
    Q_PROPERTY(int noteIndex READ noteIndex NOTIFY documentChanged)
    Q_PROPERTY(int pageIndex READ pageIndex NOTIFY documentChanged)
    Q_PROPERTY(int pageCount READ pageCount NOTIFY documentChanged)
    Q_PROPERTY(bool flattened READ flattened NOTIFY documentChanged)
    Q_PROPERTY(bool modified READ modified NOTIFY statusChanged)
    Q_PROPERTY(bool saving READ saving NOTIFY statusChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY statusChanged)
    Q_PROPERTY(QString error READ error NOTIFY statusChanged)

public:
    explicit WritingSheet(QQuickItem *parent = nullptr);
    ~WritingSheet() override;
    bool standalone() const { return row < 0; }
    bool readOnly() const { return standalone() && session().readOnly; }
    bool draft() const { return standalone() && session().draft; }
    const Document::File &file() const { return session().file; }
    QString filePath() const { return file().path; }
    QString recovery() const { return session().recovery.path; }
    QStringList drafts() const;
    QStringList tabs() const;
    QStringList tabPaths() const;
    int tabIndex() const { return activeTab; }
    bool canUndo() const override;
    bool canRedo() const override;
    void undo() override;
    void redo() override;
    qsizetype historyBytes() const { return historyCost; }
    Q_INVOKABLE void setDefaults(const QJsonObject &paper, bool always, const QVariantMap &tools, bool initialize = false);
    Q_INVOKABLE void applyDefaults(const QVariantMap &values);
    bool beginSession(const QString &path, const QString &startup, QObject *window);
    bool storeSession(QObject *window);
    Q_INVOKABLE bool locateTab(int index, const QUrl &url);
    Q_INVOKABLE bool newDocument(bool paper = false);
    Q_INVOKABLE bool openUrl(const QUrl &url) { return openDocument(url.toLocalFile()); }
    Q_INVOKABLE bool openDocument(const QString &path);
    Q_INVOKABLE bool saveAs(const QUrl &destination, bool onlyPage = false);
    Q_INVOKABLE bool reload();
    Q_INVOKABLE bool activateTab(int index);
    Q_INVOKABLE bool closeTab(int index);
    Q_INVOKABLE bool canReopenTab() const { return !closed.isEmpty(); }
    Q_INVOKABLE bool reopenTab();
    Q_INVOKABLE bool discardDraft(const QString &path);
    Q_INVOKABLE bool prepareFileOperation(const QString &path);
    Q_INVOKABLE void filesMoved(const QString &from, const QString &to);
    Q_INVOKABLE void filesTrashed(const QString &path);
    Q_INVOKABLE void fileUnavailable(const QString &path);
    Q_INVOKABLE void captureView(qreal zoom, qreal x, qreal y);
    Q_INVOKABLE bool finishSession();
    Q_INVOKABLE bool goTo(int index, bool pressed = false);
    Q_INVOKABLE bool focusPage(int index, bool pressed);
    Q_INVOKABLE QSizeF pageSize(int index) const;
    Q_INVOKABLE bool editPages(const QList<int> &pages, const QString &action, int target = -1);
    Q_INVOKABLE bool transferPages(const QList<int> &pages, const QString &path);
    Q_INVOKABLE bool transferToUrl(const QList<int> &pages, const QUrl &url) { return transferPages(pages, url.toLocalFile()); }
    QString folder() const { return book.root; }
    QStringList titles() const;
    QStringList folders() const;
    int folderIndex() const;
    QString noteTitle() const;
    int noteIndex() const;
    int pageIndex() const { return number; }
    int pageCount() const;
    bool flattened() const { return sheet().flattened; }
    bool modified() const { return changed || inFlight; }
    bool saving() const { return inFlight; }
    bool busy() const { return operating; }
    QString error() const { return message; }

    Q_INVOKABLE bool createLibrary(const QUrl &parent, const QString &name);
    Q_INVOKABLE bool openLibrary(const QUrl &root);
    Q_INVOKABLE bool importLibrary(const QUrl &source, const QUrl &parent);
    Q_INVOKABLE bool save();
    Q_INVOKABLE bool select(int noteIndex, int pageIndex = -1);
    Q_INVOKABLE bool addNote(const QString &name);
    Q_INVOKABLE bool addFolder(const QString &title, int parentIndex);
    Q_INVOKABLE bool renameNote(const QString &title);
    Q_INVOKABLE bool moveNote(int destinationIndex);
    Q_INVOKABLE bool addPage();
    Q_INVOKABLE bool movePage(int destinationIndex);
    Q_INVOKABLE bool duplicatePage();
    Q_INVOKABLE bool removePage();
    Q_INVOKABLE bool importNote(const QUrl &source);
    Q_INVOKABLE bool exportNote(const QUrl &destination);
    Q_INVOKABLE bool exportFile(const QUrl &destination, const QString &format);
    Q_INVOKABLE bool copyPage();
    Q_INVOKABLE bool copySelection();
    Q_INVOKABLE bool cutSelection();
    static QMap<int, Stroke> copiedSelection();
    bool hasClipboardSelection() const { return !copiedSelection().isEmpty(); }
    Q_INVOKABLE QString pasteAt(QPointF center);
    Q_INVOKABLE bool hasCutSource() const;
    Q_INVOKABLE bool returnToCut();

signals:
    void clipboardChanged();
    void pasteScaled(qreal factor);
    void documentChanged();
    void missingTab(int index, const QString &path, const QString &reason);
    void saveAsFailed(const QString &reason);
    void fileSaved(const QString &path);
    void fileOpened(const QString &path);
    void draftsChanged();
    void captureRequested();
    void restoreView(qreal zoom, qreal x, qreal y);
    void fitRequested();
    void pageRequested(int index);
    void outsidePress(QPointF point);
    void pastePressed(QPointF point);
    void statusChanged();
    void outputFinished(const QString &error, bool copied);

private:
    Session &session() { return *sessions[activeTab]; }
    const Session &session() const { return *sessions[activeTab]; }
    bool eventFilter(QObject *watched, QEvent *event) override;
    bool editable() const override { return !readOnly(); }
    bool hasStrokeHistory(int through) const override;
    QString record(const PageEdit &edit) override;
    QString objectIssue(const PageEdit &edit) const override;
    void remember(Change change);
    void step(bool undoing);
    void reduceHistory();
    void forgetHistory(Session &tab);
    bool arrange(Change &change, bool reverse);
    bool ensureFile();
    static void takeLock(Session &tab);
    static QString draftPath(const QString &prefix);
    void saved();
    void rememberView(bool persistVisit = true);
    void flushViews();
    bool switchTo(int index, Page page, bool live = false);
    void recordVisit();
    void rememberLast();
    bool loadTab(int index, const QString &path);
    QString sessionFile;
    QTimer tabVisit;
    QMap<QString, QVariantList> pendingViews;
    std::unique_ptr<QLockFile> sessionLock;
    QJsonObject defaultPaper;
    QVariantMap defaultTools;
    bool alwaysDefaultPaper = false;
    bool fail(const QString &reason);
    bool canExport(const QUrl &destination);
    bool activate(Library::Book candidate, const QString &newTitle = {});
    bool showPage(int row, int page);
    bool add(const QString &title, bool newNote);
    bool documentUpdated();
    bool organize(const QString &name, int parent, bool newFolder);
    void setupAutosave();
    bool checkpointBeforeCut();
    void startSave();
    bool completeSave();
    struct Result {
        QString error;
        QImage picture = {};
        QByteArray png = {};
    };
    bool startOutput(QFuture<Result> task);
    void completeOutput();

    struct Write {
        Document::File file;
        Document::File recovery;
        QString error;
    };
    QFutureWatcher<Write> documentWriter;
    std::optional<QSet<int>> changedInk;
    std::vector<std::unique_ptr<Session>> sessions;
    int activeTab = 0;
    QString closed;
    quint64 sequence = 0, cutSerial = 0;
    QPointer<const QMimeData> cutClipboard;
    QString cutFolder, cutPage;
    qsizetype historyCost = 0;
    QVariantList inputExclusions;
    QPointer<QQuickItem> selectionControls;
    bool neighborVisible = false;
    QDeadlineTimer editBurst;
    bool placingPaste = false;
    QTimer continuous;
    Library::Book book;
    std::unique_ptr<QLockFile> lock;
    int row = -1, number = 0;
    QString message;
    QTimer idle;
    QFutureWatcher<Library::SaveResult> writer;
    QFutureWatcher<Result> output;
    bool changed = false, inFlight = false, operating = false;
};
