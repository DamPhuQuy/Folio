#include "canvas/canvas.h"
#include "page/format/png.h"
#include "page/limits.h"
#include "page/objects/objects.h"
#include "page/paper/paper.h"

#include <QBuffer>
#include <QClipboard>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImageReader>
#include <QMimeData>
#include <QTextCursor>
#include <algorithm>
#include <cmath>
#include <memory>
#include <utility>

QString Canvas::putObject(int id, Stroke stroke)
{
    PageEdit edit;
    if (id)
        edit.before.insert(id, current.strokes.value(id));
    else
        id = nextId + idStride;
    edit.after.insert(id, std::move(stroke));
    if (const auto error = objectIssue(edit); !error.isEmpty())
        return error;
    apply(edit, false);
    if (const auto error = commit(std::move(edit)); !error.isEmpty())
        return error;
    if (selected == Select) {
        selection = {id};
        box = current.strokes.value(id).bounds.adjusted(-3, -3, 3, 3);
        emit selectionChanged();
    }
    return {};
}

QFont Canvas::editorFont(const QJsonObject &style) const
{
    return textFont(style);
}

void Canvas::setEditorSpacing(QQuickTextDocument *document, qreal size) const
{
    if (!document || !document->textDocument() || !(size >= 1 && size <= 1024))
        return;
    QTextCursor cursor(document->textDocument());
    cursor.select(QTextCursor::Document);
    QTextBlockFormat format;
    format.setLineHeight(size * 1.25, QTextBlockFormat::FixedHeight);
    cursor.mergeBlockFormat(format);
}

void Canvas::previewText(int id)
{
    if (editingText == id)
        return;
    if (editingText)
        invalidate(editingText);
    editingText = id;
    if (editingText)
        invalidate(editingText);
    update();
}

QString Canvas::textIssue(QJsonObject style, qreal left) const
{
    if (!(left >= boundingRect().left() && left <= width()))
        return "Choose a position on the page.";
    if (style.contains("frameWidth")) {
        const auto issue = wrapText(style, qFloor((width() - left) / pageScale + 1e-6));
        if (!issue.isEmpty())
            return issue;
    }
    return textFitError(style, isCanvas() ? QSize(16384, 16384) : current.documentSize());
}

QString Canvas::putText(int id, QPointF point, const QJsonObject &style)
{
    if (!editable())
        return "This document is read-only.";
    if (!std::isfinite(point.x()) || !std::isfinite(point.y()) || (style.contains("frameWidth") &&
        (point.x() < boundingRect().left() || point.x() > width())))
        return "Choose a position on the page.";
    const auto old = current.strokes.constFind(id);
    if (writing() || (id && (old == current.strokes.cend() || !old->isText())))
        return "This text is no longer available.";
    auto entry = id ? old->object : QJsonObject{{"color", inkColor().name()}};
    entry["txt"] = style.value("txt");
    entry["size"] = style.value("size");
    if (style.contains("color") && QColor(style["color"].toString()) != QColor(entry["color"].toString()))
        entry["color"] = style["color"];
    for (auto key : {"bold", "italic", "underline"})
        if (!id || entry.contains(key) || style.value(key) != QJsonValue(false))
            entry[key] = style.value(key);
    if (style.contains("frameWidth")) {
        entry["frameWidth"] = style["frameWidth"];
        if (auto issue = wrapText(entry, qFloor((width() - point.x()) / pageScale + 1e-6)); !issue.isEmpty())
            return issue;
    } else if (id && entry["txt"] != old->object["txt"])
        entry.remove("frame");
    if (id && entry == old->object && point == old->bounds.topLeft())
        return {};
    if (const auto issue = textFitError(entry, isCanvas() ? QSize(16384, 16384) : current.documentSize()); !issue.isEmpty())
        return issue;
    entry["x"] = point.x() / pageScale;
    entry["y"] = point.y() / pageScale;
    Stroke text;
    if (entry["txt"].toString().trimmed().isEmpty() || !makeObject(text, entry, &current, id))
        return "Enter text that fits the page's size limits.";
    const auto size = text.bounds.size();
    if (size.width() > width() || size.height() > height())
        return "Text is too large for this page. Add line breaks or reduce the size.";
    text.bounds.moveTo(std::clamp(point.x(), boundingRect().left(), width() - size.width()),
                       std::clamp(point.y(), boundingRect().top(), height() - size.height()));
    return putObject(id, std::move(text));
}

static QString readPicture(const QUrl &file, QImage &image, QByteArray &format)
{
    if (file.isEmpty()) {
        const auto *clipboard = QGuiApplication::clipboard();
        const auto *mime = clipboard->mimeData();
        image = mime && mime->hasFormat("image/png") ? Png::decode(mime->data("image/png")) : clipboard->image();
    } else {
        QFile source(file.toLocalFile());
        if (!file.isLocalFile() || !QFileInfo(source).isFile() || !source.open(QIODevice::ReadOnly)
            || source.size() > 40 * 1024 * 1024)
            return "Choose a local PNG or JPEG file up to 40 MiB.";
        QImageReader reader(&source);
        reader.setDecideFormatFromContent(true);
        reader.setAutoTransform(true);
        format = reader.format();
        const auto size = reader.size();
        if ((format != "png" && format != "jpeg") || size.isEmpty() ||
            quint64(size.width()) * size.height() > PageLimits::maxPixels)
            return "Choose a PNG or JPEG up to 40 megapixels.";
        image = reader.read();
    }
    if (image.isNull() || quint64(image.width()) * image.height() > PageLimits::maxPixels)
        return "No usable picture found. Choose a PNG or JPEG up to 40 megapixels.";
    return {};
}

QString Canvas::setPaper(const QJsonObject &paper, const QUrl &file)
{
    if (!editable())
        return "This document is read-only.";
    if (writing())
        return "Finish the current stroke before changing the paper.";
    if (paper == current.paper && (paper["template"] != "custom" || file.isEmpty()))
        return {};
    QImage image;
    if (paper["template"] == "custom") {
        if (file.isEmpty())
            return "Choose a PNG or JPEG for the background.";
        QByteArray format;
        const auto error = readPicture(file, image, format);
        if (!error.isEmpty())
            return error;
    }
    PageEdit edit;
    edit.paper = std::make_shared<Page>();
    const auto error = preparePaper(current, paper, image, *edit.paper);
    if (!error.isEmpty())
        return error;
    clearSelection();
    apply(edit, false);
    return commit(std::move(edit));
}

QString Canvas::makePicture(const QUrl &file, QPointF center, Stroke &picture) const
{
    if (!editable())
        return "This document is read-only.";
    if (writing())
        return "Finish the current stroke before inserting a picture.";
    QImage image;
    QByteArray format = "png";
    const auto error = readPicture(file, image, format);
    if (!error.isEmpty())
        return error;
    const auto maxSize = (isCanvas() ? paperSize({}) : current.documentSize()) * 0.65;
    if (image.width() > maxSize.width() || image.height() > maxSize.height())
        image = image.scaled(maxSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    QBuffer encoded;
    if (!encoded.open(QIODevice::WriteOnly) || !image.save(&encoded, format.constData()))
        return "Cannot encode this picture.";
    const auto size = QSizeF(image.size()) * pageScale;
    const auto pos = (center - QPointF(size.width(), size.height()) / 2) / pageScale;
    const auto area = boundingRect();
    const QJsonObject entry{{"x", std::clamp(pos.x(), area.left() / pageScale, area.right() / pageScale - image.width())},
                            {"y", std::clamp(pos.y(), area.top() / pageScale, area.bottom() / pageScale - image.height())},
                            {"w", image.width()}, {"h", image.height()},
                            {"data", QString::fromLatin1("data:image/" + format + ";base64," + encoded.data().toBase64())}};
    if (!makeObject(picture, entry, &current))
        return "Picture exceeds this page's image limits. Try a smaller picture.";
    return {};
}

QString Canvas::insertPicture(const QUrl &file, QPointF center)
{
    Stroke picture;
    if (const auto error = makePicture(file, center, picture); !error.isEmpty())
        return error;
    setTool(Select);
    return putObject(0, std::move(picture));
}
