#pragma once

#include "ink/stroke.h"
#include <QHash>
#include <QImage>
#include <QJsonObject>
#include <QMap>
#include <QSet>

// The canvas uses four units per millimetre. A Letter PNG is 2500 pixels wide.
constexpr qreal pageScale = 4.0 * 25.4 * 8.5 / 2500.0;

struct Page {
    QImage background;
    QMap<int, Stroke> strokes;
    bool flattened = false;
    QByteArray metadata;
    QByteArray raster;
    QJsonObject paper;
    int reduction = 1;
    QSize documentSize() const { return background.size() * reduction; }
};

QSize paperSize(const QJsonObject &paper);
Page blankPage(const QJsonObject &paper = {}, const QImage &custom = {});
QString preparePaper(const Page &page, const QJsonObject &paper, const QImage &custom, Page &next);
void swapPaper(Page &page, Page &other);
bool makeObject(Stroke &stroke, const QJsonObject &entry, const Page *page = nullptr, int replacing = 0);
QString scaleSelection(const Page &page, const QSet<int> &selection, qreal factor, QHash<int, Stroke> &result);
void paintObjects(QPainter &painter, const QMap<int, Stroke> &strokes, QRectF clip = {});
bool readPage(const QByteArray &png, const QJsonObject &paper, Page &page, QString &error);
QByteArray writePage(const Page &page, QString &error);
bool replaceReplay(QByteArray &png, QByteArray &metadata, const QByteArray &gif);
QByteArray exchangePng(const QByteArray &png);
