#pragma once

#include "sharing/output/batch.h"
#include <QFutureWatcher>
#include <QPointer>
#include <QQuickPaintedItem>
#include <atomic>
#include <stop_token>

class WritingSheet;
Q_MOC_INCLUDE("sheet/writingsheet.h")

class Exporter : public QQuickPaintedItem {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(bool running READ running NOTIFY statusChanged)
    Q_PROPERTY(qreal progress READ progress NOTIFY statusChanged)
    Q_PROPERTY(QString activity READ activity NOTIFY statusChanged)

public:
    explicit Exporter(QQuickItem *parent = nullptr);
    ~Exporter() override;
    void paint(QPainter *painter) override;
    bool running() const { return active; }
    qreal progress() const;
    QString activity() const { return watcher.progressText(); }

    Q_INVOKABLE QVariantMap defaults() const;
    Q_INVOKABLE void chooseDocuments();
    Q_INVOKABLE QString localPath(const QUrl &url) const { return url.toLocalFile(); }
    Q_INVOKABLE QString prepare(WritingSheet *ink, const QList<int> &selection, const QStringList &paths);
    Q_INVOKABLE QVariantMap plan(int scope, const QString &range, const QString &format, const QString &name,
                                 bool merge, bool background, bool pattern, const QUrl &keepBothIn = {});
    Q_INVOKABLE QString preview(int index);
    Q_INVOKABLE QString start(WritingSheet *ink, const QUrl &destination, int collision);
    Q_INVOKABLE void retry();
    Q_INVOKABLE void cancel() { stopping = true; }
    Q_INVOKABLE void clear();

signals:
    void documentsChosen(const QStringList &paths);
    void statusChanged();
    void previewReady(const QString &error);
    void finished(const QString &summary, const QStringList &details, const QList<QUrl> &written, bool retry);

private:
    void launch(WritingSheet *ink = nullptr);
    void clearPreview();
    struct PreviewKey {
        int source = -1, page = -1;
        bool background = true, pattern = true;
        bool operator==(const PreviewKey &) const = default;
    } requested;
    std::stop_source previewStop{std::nostopstate};
    QPointer<WritingSheet> previewSheet;
    QList<Output::Source> sources;
    QList<int> selected;
    QList<Output::Target::Part> pages;
    Output::Batch job;
    bool current = false, active = false;
    QImage image;
    QFutureWatcher<Output::Report> watcher;
    std::atomic_bool stopping{false};
};
