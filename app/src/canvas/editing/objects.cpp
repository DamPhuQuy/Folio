#include "canvas/canvas.h"
#include "page/limits.h"
#include "page/objects/objects.h"
#include "page/paper/paper.h"

#include <QBuffer>
#include <QClipboard>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImageReader>
#include <algorithm>
#include <memory>
#include <utility>

QString Canvas::putObject(int id, Stroke stroke)
{
    PageEdit edit;
    if (id)
        edit.before.insert(id, current.strokes.value(id));
    else {
        nextId += idStride;
        id = nextId;
    }
    edit.after.insert(id, std::move(stroke));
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

QString Canvas::textIssue(const QJsonObject &style) const
{
    return textFitError(style, current.documentSize());
}

QString Canvas::putText(int id, QPointF point, const QJsonObject &style)
{
    if (!editable())
        return "This document is read-only.";
    const auto old = current.strokes.constFind(id);
    if (writing() || (id && (old == current.strokes.cend() || !old->isText())))
        return "This text is no longer available.";
    auto entry = id ? old->object : QJsonObject{{"color", inkColor().name()}};
    entry["txt"] = style.value("txt");
    entry["size"] = style.value("size");
    for (auto key : {"bold", "italic", "underline"})
        if (!id || entry.contains(key) || style.value(key) != QJsonValue(false))
            entry[key] = style.value(key);
    if (id && entry == old->object && point == old->bounds.topLeft())
        return {};
    entry["x"] = point.x() / pageScale;
    entry["y"] = point.y() / pageScale;
    Stroke text;
    if (entry["txt"].toString().trimmed().isEmpty() || !makeObject(text, entry, &current, id))
        return "Enter text that fits the page's size limits.";
    const auto size = text.bounds.size();
    if (size.width() > width() || size.height() > height())
        return "Text is too large for this page. Add line breaks or reduce the size.";
    text.bounds.moveTo(std::clamp(point.x(), 0., width() - size.width()),
                       std::clamp(point.y(), 0., height() - size.height()));
    return putObject(id, std::move(text));
}

static QString readPicture(const QUrl &file, QImage &image, QByteArray &format)
{
    if (file.isEmpty()) {
        image = QGuiApplication::clipboard()->image();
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

QString Canvas::insertPicture(const QUrl &file, QPointF center)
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
    const auto maxSize = current.documentSize() * 0.65;
    if (image.width() > maxSize.width() || image.height() > maxSize.height())
        image = image.scaled(maxSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    QBuffer encoded;
    if (!encoded.open(QIODevice::WriteOnly) || !image.save(&encoded, format.constData()))
        return "Cannot encode this picture.";
    const auto size = QSizeF(image.size()) * pageScale;
    const auto pos = (center - QPointF(size.width(), size.height()) / 2) / pageScale;
    const QJsonObject entry{{"x", std::clamp(pos.x(), 0., qreal(current.documentSize().width() - image.width()))},
                            {"y", std::clamp(pos.y(), 0., qreal(current.documentSize().height() - image.height()))},
                            {"w", image.width()}, {"h", image.height()},
                            {"data", QString::fromLatin1("data:image/" + format + ";base64," + encoded.data().toBase64())}};
    Stroke picture;
    if (!makeObject(picture, entry, &current))
        return "Picture exceeds this page's image limits. Try a smaller picture.";
    setTool(Select);
    return putObject(0, std::move(picture));
}
