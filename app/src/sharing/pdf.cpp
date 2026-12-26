#include "sharing/export.h"
#include "library/catalog.h"
#include "library/page_store.h"
#include "sharing/save_file.h"

#include <QJsonArray>
#include <QPainter>
#include <QPdfWriter>

namespace {
QPageLayout layout(const QJsonObject &paper, QSize raster)
{
    const auto name = paper["size"].toString();
    auto size = QPageSize::Letter;
    for (auto id : {QPageSize::Legal, QPageSize::Tabloid, QPageSize::A0, QPageSize::A1, QPageSize::A2,
                    QPageSize::A3, QPageSize::A4, QPageSize::A5, QPageSize::A6, QPageSize::A7, QPageSize::A8}) {
        if (QPageSize::key(id).compare(name, Qt::CaseInsensitive) == 0)
            size = id;
    }
    const auto landscape = paper.contains("orientation") ? paper["orientation"] == "landscape"
                                                         : raster.width() > raster.height();
    return {size, landscape ? QPageLayout::Landscape : QPageLayout::Portrait, {}};
}
}

QString Output::pdf(const Library::Book &book, int row, const QString &destination)
{
    const auto pages = Library::noteAt(book, row).pages;
    if (pages.isEmpty() || pages.size() > 9999)
        return "Choose a note to export.";
    return saveNewFile(destination, [&](QFile &file) -> QString {
        QPdfWriter writer(&file);
        writer.setResolution(300);
        QPainter painter;
        for (int n = 0; n < pages.size(); ++n) {
            Page page;
            QString error;
            if (!Library::loadPage(book, row, n, page, error))
                return QString("Cannot read page %1. %2").arg(n + 1).arg(error);
            const auto image = flatten(page);
            if (image.isNull() || !writer.setPageLayout(layout(page.paper, image.size())))
                return QString("Cannot prepare PDF page %1.").arg(n + 1);
            if (n == 0 ? !painter.begin(&writer) : !writer.newPage())
                return QString("Cannot write PDF page %1.").arg(n + 1);
            painter.setRenderHint(QPainter::LosslessImageRendering);
            const QRectF sheet(0, 0, writer.width(), writer.height());
            QRectF target({}, QSizeF(image.size()).scaled(sheet.size(), Qt::KeepAspectRatio));
            target.moveCenter(sheet.center());
            painter.drawImage(target, image);
            if (file.error() != QFile::NoError)
                return file.errorString();
        }
        if (!painter.end())
            return "Cannot finish the PDF.";
        return {};
    });
}
