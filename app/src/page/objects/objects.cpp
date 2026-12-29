#include "page/objects/objects.h"
#include "page/objects/objects_p.h"

#include <QBuffer>
#include <QGuiApplication>
#include <QImageReader>
#include <QPainter>
#include <cmath>
#include <utility>

static QImage pictureImage(const QString &data, ObjectBudget &budget)
{
    if (!budget.takeImage(data.size()))
        return {};
    const auto type = data.startsWith("data:image/png;base64,") ? "png"
                      : data.startsWith("data:image/jpeg;base64,") ? "jpeg" : nullptr;
    if (!type)
        return {};
    auto bytes = QByteArray::fromBase64(QStringView(data).sliced(data.indexOf(',') + 1).toLatin1(),
                                        QByteArray::AbortOnBase64DecodingErrors);
    QBuffer input(&bytes);
    if (bytes.isEmpty() || !input.open(QIODevice::ReadOnly))
        return {};
    QImageReader reader(&input, type);
    reader.setAutoDetectImageFormat(false);
    const auto size = reader.size();
    if (!budget.take(size))
        return {};
    auto image = reader.read();
    if (image.size() != size)
        return {};
    return std::move(image).convertToFormat(QImage::Format_ARGB32_Premultiplied);
}

namespace {
struct TextLayout {
    QFont font{QStringList{"Segoe UI", "Noto Sans", "sans-serif"}};
    QStringList lines;
    qreal step, ascent;
    QRect rect;
    qsizetype wideLine = 0;

    explicit TextLayout(const QJsonObject &entry, int maxWidth = 0)
    {
        const auto size = entry["size"].toDouble();
        font.setPixelSize(qRound(size));
        font.setWeight(entry["bold"].toBool() ? QFont::DemiBold : QFont::Normal);
        font.setItalic(entry["italic"].toBool());
        font.setUnderline(entry["underline"].toBool());
        const QFontMetricsF metrics(font);
        lines = entry["txt"].toString().split('\n');
        step = size * 1.25;
        ascent = metrics.ascent();
        QRectF bounds(0, 0, 1, lines.size() * step);
        for (qsizetype i = 0; i < lines.size(); ++i) {
            bounds |= metrics.boundingRect(lines.at(i)).translated(0, i * step + ascent);
            if (maxWidth && bounds.toAlignedRect().width() > maxWidth) {
                wideLine = i + 1;
                break;
            }
        }
        rect = bounds.toAlignedRect();
    }

    void draw(QPainter &painter, QColor color) const
    {
        painter.translate(-rect.topLeft());
        painter.setFont(font);
        painter.setPen(color);
        for (qsizetype i = 0; i < lines.size(); ++i)
            painter.drawText(QPointF(0, i * step + ascent), lines.at(i));
    }
};
}

void drawTextObject(QPainter &painter, const QJsonObject &entry, QColor color)
{
    TextLayout(entry).draw(painter, color);
}

static bool validText(const QJsonObject &entry)
{
    const auto text = entry["txt"].toString();
    const auto size = entry["size"].toDouble();
    if (!qobject_cast<QGuiApplication *>(QCoreApplication::instance()) ||
        text.isEmpty() || text.size() > 20000 || !(size >= 1 && size <= 1024))
        return false;
    for (const auto key : {"bold", "italic", "underline"})
        if (entry.contains(key) && !entry[key].isBool())
            return false;
    return true;
}

QString textFitError(const QJsonObject &entry, QSize paper)
{
    if (!validText(entry))
        return "Enter up to 20,000 characters at a size from 1 to 1024.";
    const TextLayout layout(entry, paper.width());
    if (layout.wideLine)
        return QString("Line %1 is too wide. Press Enter to split it or reduce the size.").arg(layout.wideLine);
    if (layout.rect.height() > paper.height())
        return "Text is too tall for this page. Use fewer lines or reduce the size.";
    return {};
}

QImage textImage(const QJsonObject &entry, QColor color, ObjectBudget &budget)
{
    if (!color.isValid() || !validText(entry))
        return {};
    const TextLayout layout(entry);
    if (!budget.take(layout.rect.size()))
        return {};
    QImage image(layout.rect.size(), QImage::Format_ARGB32_Premultiplied);
    if (image.isNull())
        return {};
    image.fill(Qt::transparent);
    QPainter painter(&image);
    layout.draw(painter, color);
    return image;
}

bool readObject(Stroke &stroke, const QJsonObject &entry, ObjectBudget &budget)
{
    const auto x = entry["x"].toDouble(), y = entry["y"].toDouble();
    if (!entry["x"].isDouble() || !entry["y"].isDouble() || !(std::abs(x) <= 1e6 && std::abs(y) <= 1e6) ||
        entry.contains("txt") == entry.contains("data"))
        return false;
    Stroke item;
    item.object = entry;
    QSizeF box;
    if (item.isImage()) {
        const auto w = entry["w"].toDouble(), h = entry["h"].toDouble();
        if (!(w > 0 && h > 0 && w <= 1e6 && h <= 1e6))
            return false;
        item.picture = pictureImage(entry["data"].toString(), budget);
        box = QSizeF(w, h);
    } else {
        item.color = QColor(entry["color"].toString());
        item.picture = textImage(entry, item.color, budget);
        box = item.picture.size();
    }
    if (item.picture.isNull())
        return false;
    item.bounds = QRectF(QPointF(x, y) * pageScale, box * pageScale);
    stroke = std::move(item);
    return true;
}

bool makeObject(Stroke &stroke, const QJsonObject &entry, const Page *page, int replacing)
{
    ObjectBudget budget;
    if (page) {
        for (auto it = page->strokes.cbegin(); it != page->strokes.cend(); ++it) {
            if (it.key() == replacing || it->object.isEmpty())
                continue;
            if (!budget.take(*it))
                return false;
        }
    }
    return readObject(stroke, entry, budget);
}
