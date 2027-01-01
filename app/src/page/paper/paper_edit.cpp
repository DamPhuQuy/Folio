#include "page/paper/paper.h"
#include "page/format/codec.h"
#include "page/limits.h"
#include "page/format/png.h"

#include <utility>

QString preparePaper(const Page &page, const QJsonObject &paper, const QImage &custom, Page &next)
{
    if (page.isCanvas() || paper["size"] == "canvas")
        return "Create a new note to switch between a canvas and paper.";
    if (page.flattened || (!page.raster.isEmpty() && page.paper["template"] != "custom"))
        return "This page contains an imported background. Choose a new page to change the paper.";
    if ((paper["template"] == "custom") == custom.isNull())
        return "Choose a picture for custom paper.";
    const auto size = paperSize(paper);
    if (size.isEmpty() || (paper["orientation"] != "portrait" && paper["orientation"] != "landscape"))
        return "Choose a paper size and orientation.";
    const auto extent = QSizeF(size) * pageScale;
    const auto old = QSizeF(page.documentSize()) * pageScale;
    for (const auto &item : std::as_const(page.strokes)) {
        if ((extent.width() < old.width() && item.bounds.right() + item.maxRadius > extent.width()) ||
            (extent.height() < old.height() && item.bounds.bottom() + item.maxRadius > extent.height()))
            return "The new paper would clip your work. Move or shrink it first.";
    }
    next = blankPage(paper, custom);
    if (next.background.isNull())
        return "Cannot create this paper. Choose a supported pattern and color.";
    if (!next.raster.isEmpty()) {
        next.strokes = page.strokes;
        QString error;
        const auto png = writePage(next, error);
        if (png.isEmpty())
            return error;
        if (png.size() + page.metadata.size() > PageLimits::maxPage)
            return "This picture makes the page too large. Choose a smaller background.";
        next.strokes.clear();
    }
    return {};
}

void swapPaper(Page &page, Page &other)
{
    // Keep extension chunks on the page when undoing a paper change.
    auto updated = std::move(other.metadata);
    QByteArray original;
    for (auto rest = QByteArrayView(page.metadata); !rest.isEmpty();) {
        const auto full = Png::nextChunk(rest);
        if (full.isEmpty())
            break;
        const auto tag = full.sliced(4, 4);
        if (tag != "sVER" && tag != "sLYT" && tag != "sBKG" && tag != "sCRP" &&
            tag != "sSTD" && tag != "sPNA" && tag != "sBKC" && tag != "sBRL" && tag != "wcBg")
            updated.append(full);
        else
            original.append(full);
    }
    page.metadata = std::move(updated);
    other.metadata = std::move(original);
    page.background.swap(other.background);
    page.raster.swap(other.raster);
    page.paper.swap(other.paper);
    std::swap(page.reduction, other.reduction);
}
