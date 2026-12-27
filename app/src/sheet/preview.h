#pragma once

#include "sheet/writingsheet.h"
#include <QQuickPaintedItem>

class PagePreview : public QQuickPaintedItem {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(WritingSheet *source MEMBER source NOTIFY requestChanged)
    Q_PROPERTY(int index MEMBER index NOTIFY requestChanged)
    Q_PROPERTY(bool thumbnail MEMBER thumbnail NOTIFY requestChanged)
public:
    explicit PagePreview(QQuickItem *parent = nullptr);
    static bool load(const Document::File &file, int index, Page &page, QString &reason);
    static qsizetype cacheBytes();
    static qsizetype cacheCount();
    static qsizetype decodedCount();
    static void clear();
    void paint(QPainter *painter) override;
signals:
    void requestChanged();
private:
    void request();
    QPointer<WritingSheet> source;
    int index = -1;
    bool thumbnail = false;
    QImage image;
    QTimer delay;
    std::shared_ptr<std::atomic_bool> pending;
};
