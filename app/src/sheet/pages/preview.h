#pragma once

#include "sheet/writingsheet.h"
#include <QQuickPaintedItem>
#include <atomic>

class PagePreview : public QQuickPaintedItem {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(WritingSheet *source MEMBER source NOTIFY requestChanged)
    Q_PROPERTY(QString draftPath MEMBER draftPath NOTIFY requestChanged)
    Q_PROPERTY(int index MEMBER index NOTIFY requestChanged)
    Q_PROPERTY(bool thumbnail MEMBER thumbnail NOTIFY requestChanged)
    Q_PROPERTY(bool overview MEMBER overview NOTIFY requestChanged)
    Q_PROPERTY(QRectF area MEMBER area NOTIFY areaChanged)
public:
    explicit PagePreview(QQuickItem *parent = nullptr);
    ~PagePreview() override;
    static bool load(const Document::File &file, int index, Page &page, QString &reason);
    static void remember(const Document::File &file, int index, const Page &page);
    static void pageSaved(const Document::File &before, const Document::File &after, int index);
    static qsizetype cacheBytes();
    static qsizetype cacheCount();
    static qsizetype decodedCount();
    static void clear();
    void paint(QPainter *painter) override;
signals:
    void requestChanged();
    void areaChanged();
    void previewFailed(const QString &reason);
private:
    void request();
    QMetaObject::Connection changed, paletteChanged, edited;
    QPointer<WritingSheet> source;
    QString draftPath;
    int index = -1;
    bool thumbnail = false;
    bool overview = false;
    QRectF area;
    QImage image;
    QTimer delay;
    std::shared_ptr<std::atomic_bool> pending;
};
