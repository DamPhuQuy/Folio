#pragma once

#include "canvas/canvas.h"
#include "library/library.h"
#include "playback/replay.h"
#include <QFutureWatcher>
#include <QLockFile>
#include <memory>
#include <optional>

class WritingSheet : public Canvas {
    Q_OBJECT
    QML_NAMED_ELEMENT(WritingSheet)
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
    static bool load(const Library::Book &book, int row, int &number, Page &page, QString &error);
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
    Q_INVOKABLE bool storeReplay(Replay *replay, bool remove);

signals:
    void documentChanged();
    void statusChanged();
    void outputFinished(const QString &error, bool copied);

private:
    bool fail(const QString &reason);
    bool canExport(const QUrl &destination);
    bool activate(Library::Book candidate, const QString &newTitle = {});
    bool showPage(int row, int page);
    bool add(const QString &title, bool newNote);
    bool replacePages(const QJsonArray &pages, int target);
    bool organize(const QString &name, int parent, bool newFolder);
    void startSave();
    bool completeSave();
    struct Result {
        QString error;
        std::optional<QByteArray> metadata;
        QImage picture = {};
    };
    bool startOutput(QFuture<Result> task);

    Library::Book book;
    std::unique_ptr<QLockFile> lock;
    int row = -1, number = 0;
    QString message;
    QTimer idle;
    QFutureWatcher<QString> writer;
    QFutureWatcher<Result> output;
    QJsonObject pendingIndex;
    bool changed = false, inFlight = false, operating = false;
};
