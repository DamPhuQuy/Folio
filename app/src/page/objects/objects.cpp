#include "page/objects/objects.h"
#include "page/objects/objects_p.h"

#include <QBuffer>
#include <QCryptographicHash>
#include <QGuiApplication>
#include <QImageReader>
#include <QJsonArray>
#include <QPainter>
#include <QTextLayout>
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

QFont textFont(const QJsonObject &style)
{
    QFont font(QStringList{"Segoe UI", "Noto Sans", "sans-serif"});
    font.setPixelSize(qRound(style["size"].toDouble()));
    font.setWeight(style["bold"].toBool() ? QFont::DemiBold : QFont::Normal);
    font.setItalic(style["italic"].toBool());
    font.setUnderline(style["underline"].toBool());
    return font;
}

namespace {
struct TextLayout {
    QFont font;
    QStringList lines;
    qreal step, ascent;
    QRect rect;
    qsizetype wideLine = 0;
    bool centered;

    explicit TextLayout(const QJsonObject &entry, int maxWidth = 0)
        : font(textFont(entry)), centered(entry["centered"].toBool())
    {
        const auto size = entry["size"].toDouble();
        const QFontMetricsF metrics(font);
        lines = entry["txt"].toString().split('\n');
        step = size * 1.25;
        ascent = metrics.ascent();
        const auto width = entry["frame"].toObject()["width"].toDouble();
        QRectF bounds(0, 0, std::max(1., width), lines.size() * step);
        for (qsizetype i = 0; i < lines.size(); ++i) {
            bounds |= metrics.boundingRect(lines.at(i)).translated(0, i * step + ascent);
            if (maxWidth && bounds.toAlignedRect().width() > maxWidth) {
                wideLine = i + 1;
                break;
            }
        }
        rect = bounds.toAlignedRect();
    }

    qreal lineX(qsizetype i) const
    {
        if (!centered || lines.size() == 1)
            return 0;
        return QRectF(rect).center().x() - QFontMetricsF(font).boundingRect(lines.at(i)).center().x();
    }

    void draw(QPainter &painter, QColor color) const
    {
        painter.translate(-rect.topLeft());
        painter.setFont(font);
        painter.setPen(color);
        for (qsizetype i = 0; i < lines.size(); ++i)
            painter.drawText(QPointF(lineX(i), i * step + ascent), lines.at(i));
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

static QString signature(const QString &text)
{
    return QString::fromLatin1(QCryptographicHash::hash(text.toUtf8(), QCryptographicHash::Sha256).toHex());
}

bool validTextFrame(const QJsonObject &entry)
{
    const auto frame = entry["frame"].toObject();
    const auto width = frame["width"].toDouble(-1);
    const auto text = entry["txt"].toString();
    if (frame.size() != 3 || width < 0 || width > 16384 || !frame["soft"].isArray() ||
        text.size() > 20000 || frame["digest"].toString() != signature(text))
        return false;
    int previous = -1;
    for (const auto index : frame["soft"].toArray()) {
        const int pos = index.toInt(-1);
        if (pos <= previous + 1 || pos >= text.size() - 1 || text.at(pos) != '\n' ||
            text.at(pos - 1) == '\n' || text.at(pos + 1) == '\n')
            return false;
        previous = pos;
    }
    return true;
}

QJsonObject textForEditing(const QJsonObject &entry)
{
    auto style = entry;
    const auto frame = style.take("frame").toObject();
    if (validTextFrame(entry)) {
        const auto rendered = entry["txt"].toString();
        QString text;
        int from = 0;
        for (const auto index : frame["soft"].toArray()) {
            text += QStringView(rendered).sliced(from, index.toInt() - from);
            from = index.toInt() + 1;
        }
        text += QStringView(rendered).sliced(from);
        style["txt"] = text;
        style["frameWidth"] = frame["width"];
    }
    return style;
}

QList<QRectF> findText(const Page &page, const QString &query)
{
    QList<QRectF> results;
    const auto term = query.normalized(QString::NormalizationForm_C);
    if (term.trimmed().isEmpty())
        return results;
    for (const auto &stroke : page.strokes) {
        if (!stroke.isText())
            continue;
        const auto text = textForEditing(stroke.object)["txt"].toString().normalized(QString::NormalizationForm_C);
        auto match = text.indexOf(term, 0, Qt::CaseInsensitive);
        if (match < 0)
            continue;
        const TextLayout layout(stroke.object);
        qsizetype offset = 0;
        QRectF hit;
        for (qsizetype i = 0; i < layout.lines.size() && match >= 0; ++i) {
            const auto row = layout.lines.at(i).normalized(QString::NormalizationForm_C);
            const auto end = offset + row.size();
            if (match < end) {
                QTextLayout glyphs(row, layout.font);
                glyphs.beginLayout();
                auto line = glyphs.createLine();
                line.setNumColumns(row.size());
                glyphs.endLayout();
                const auto left = layout.lineX(i);
                while (match >= 0 && match < end) {
                    const auto x1 = line.cursorToX(int(std::max(offset, match) - offset));
                    const auto x2 = line.cursorToX(int(std::min(end, match + term.size()) - offset));
                    const auto pos = QPointF(left + std::min(x1, x2), i * layout.step) - layout.rect.topLeft();
                    hit |= QRectF(stroke.bounds.topLeft() + pos * pageScale,
                                  QSizeF(std::max(1., std::abs(x2 - x1)), layout.step) * pageScale);
                    if (match + term.size() > end)
                        break; // A match can continue on the next soft-wrapped line.
                    results.append(hit);
                    hit = {};
                    match = text.indexOf(term, match + term.size(), Qt::CaseInsensitive);
                }
            }
            offset = end;
            if (offset < text.size() && text.at(offset) == '\n')
                ++offset;
        }
    }
    return results;
}

QString wrapText(QJsonObject &entry, int available)
{
    const auto width = entry.take("frameWidth").toDouble(-1);
    if (!validText(entry) || width < 0 || width > 16384)
        return "Enter up to 20,000 characters at a size from 1 to 1024.";
    const auto limit = width > 0 ? width : std::min(available, 16384);
    if (limit < 1 || limit > available)
        return "The text frame is wider than the available space.";
    QJsonArray soft;
    QString rendered;
    const auto font = textFont(entry);
    QTextOption option;
    option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    const auto paragraphs = entry["txt"].toString().split('\n');
    for (qsizetype i = 0; i < paragraphs.size(); ++i) {
        if (i)
            rendered += '\n';
        const auto &paragraph = paragraphs.at(i);
        QTextLayout layout(paragraph, font);
        layout.setTextOption(option);
        layout.beginLayout();
        for (;;) {
            auto line = layout.createLine();
            if (!line.isValid())
                break;
            line.setLineWidth(limit);
            if (line.naturalTextWidth() > limit + 0.01)
                return "The frame is too narrow for this text. Widen it or reduce the font size.";
            if (line.textStart()) {
                soft.append(rendered.size());
                rendered += '\n';
            }
            rendered += QStringView(paragraph).sliced(line.textStart(), line.textLength());
        }
        layout.endLayout();
    }
    if (rendered.size() > 20000)
        return "Text exceeds 20,000 characters including automatic line breaks. Widen the frame or shorten the text.";
    // Old versions display and edit txt. Keep only break offsets, never a second copy of the words.
    entry["txt"] = rendered;
    entry.remove("frame");
    if (width || !soft.isEmpty())
        entry["frame"] = QJsonObject{{"width", width}, {"soft", soft}, {"digest", signature(rendered)}};
    return {};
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
    if (!ObjectBudget{}.take(layout.rect.size()))
        return "This text frame is too large to store. Use fewer lines or a smaller frame.";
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
        if (!validTextFrame(entry))
            item.object.remove("frame");
        item.picture = textImage(item.object, item.color, budget);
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
