#include "sheet/pages/preview.h"
#include "page/objects/paint.h"
#include "canvas/render/adaptive.h"

#include <QCache>
#include <QPainter>
#include <QtConcurrentRun>

namespace {
QCache<QString, Page> pages(192 * 1024 * 1024);
QCache<QString, QImage> images(64 * 1024 * 1024);
std::atomic<qsizetype> decoded = 0;

QString revision(const Document::File &file)
{
    return QString::fromLatin1(file.identity) + '/' + file.id + '/' + QString::number(file.revision)
        + '/' + QString::number(file.modified) + '/' + QString::number(file.size) + '/';
}

QString key(const Document::File &file, int index)
{
    return revision(file) + QString::number(file.pages.value(index)) + '/';
}

qsizetype cost(const Page &page)
{
    qsizetype bytes = sizeof(Page) + page.background.sizeInBytes() + page.metadata.size() + page.raster.size();
    for (const auto &stroke : page.strokes) {
        bytes += sizeof(Stroke) + stroke.picture.sizeInBytes() + stroke.samples.capacity() * sizeof(Sample);
        if (!stroke.object.isEmpty())
            bytes += stroke.object["data"].toString().size() * 2 + stroke.object["txt"].toString().size() * 2;
    }
    return bytes;
}

// At minimap scale most pressure samples fall in the same pixel. Trace the visible
// bends once instead of constructing the full calligraphic outline for each stroke.
void drawOverview(QPainter &painter, const Page &page, bool adaptive)
{
    const qreal pixel = 1 / painter.transform().m11();
    QPolygonF points;
    for (int layer = 0; layer < 3; ++layer) {
        for (const auto &s : page.strokes) {
            if (s.layer() != layer)
                continue;
            if (s.isImage()) {
                painter.drawImage(s.bounds, s.picture);
                continue;
            }
            auto color = s.color;
            if (adaptive && qGray(color.rgb()) < 125)
                color = QColor::fromHsl(color.hslHue(), color.hslSaturation(), 205, color.alpha());
            if (s.isText()) {
                if (s.bounds.height() < 4 * pixel || adaptive)
                    painter.fillRect(s.bounds.adjusted(-pixel, -pixel, pixel, pixel), color);
                else
                    painter.drawImage(s.bounds, s.picture);
                continue;
            }
            if (s.samples.isEmpty())
                continue;
            const auto width = 2 * s.maxRadius;
            painter.setPen(QPen(color, width < pixel ? 0 : width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            points.clear();
            points.append(s.samples.first().point);
            for (const auto &sample : s.samples)
                if ((sample.point - points.last()).manhattanLength() >= pixel)
                    points.append(sample.point);
            if (points.last() != s.samples.last().point)
                points.append(s.samples.last().point);
            if (points.size() == 1)
                painter.drawPoint(points.first());
            else
                painter.drawPolyline(points);
        }
    }
}

QImage render(const Page &page, int edge, bool adaptive, QRectF bounds, bool overview)
{
    const auto size = bounds.size().scaled(edge, edge, Qt::KeepAspectRatio).toSize().expandedTo({1, 1});
    adaptive = adaptive && Adaptive::allowed(page);
    auto image = adaptive ? Adaptive::paper(page, page.background.scaled(size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation))
                          : QImage(size, QImage::Format_RGB32);
    QPainter painter(&image);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    if (!adaptive)
        painter.drawImage(image.rect(), page.background);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.scale(size.width() / bounds.width(), size.height() / bounds.height());
    painter.translate(-bounds.topLeft());
    if (overview)
        drawOverview(painter, page, adaptive);
    else if (adaptive)
        Adaptive::paint(painter, page.strokes);
    else
        paintObjects(painter, page.strokes);
    return image;
}
}

qsizetype PagePreview::cacheBytes() { return pages.totalCost() + images.totalCost(); }
qsizetype PagePreview::cacheCount() { return pages.size() + images.size(); }
qsizetype PagePreview::decodedCount() { return decoded.load(); }
void PagePreview::clear() { pages.clear(); images.clear(); }

void PagePreview::remember(const Document::File &file, int index, const Page &page)
{
    const auto id = key(file, index);
    if (!pages.contains(id))
        pages.insert(id, new Page(page), cost(page));
}

void PagePreview::pageSaved(const Document::File &before, const Document::File &after, int index)
{
    // Only our own successful single-page transaction proves that the other pages survived unchanged.
    const auto previous = revision(before);
    const auto next = revision(after);
    const auto edited = key(before, index);
    const auto advance = [&](auto &cache, auto bytes) {
        for (const auto &id : cache.keys()) {
            if (!id.startsWith(previous))
                continue;
            if (id.startsWith(edited))
                cache.remove(id);
            else if (auto *value = cache.take(id))
                cache.insert(next + id.sliced(previous.size()), value, bytes(*value));
        }
    };
    advance(pages, cost);
    advance(images, [](const QImage &image) { return image.sizeInBytes(); });
}

bool PagePreview::load(const Document::File &file, int index, Page &page, QString &reason)
{
    const auto id = key(file, index);
    if (const auto *cached = pages.object(id)) {
        if (!Document::checkVersion(file, reason))
            return false;
        page = *cached;
        return true;
    }
    if (!Document::load(file, index, page, reason))
        return false;
    ++decoded;
    remember(file, index, page);
    return true;
}

PagePreview::PagePreview(QQuickItem *parent) : QQuickPaintedItem(parent)
{
    delay.setSingleShot(true);
    connect(this, &PagePreview::requestChanged, this, [this] {
        disconnect(changed);
        disconnect(paletteChanged);
        disconnect(edited);
        if (source) {
            if (overview) {
                changed = connect(source, &Canvas::pageLoaded, this, &PagePreview::requestChanged);
                edited = connect(source, &Canvas::edited, this, [this] { delay.start(320); });
            } else {
                changed = connect(source, &WritingSheet::documentChanged, this, &PagePreview::requestChanged);
            }
            paletteChanged = connect(source, &Canvas::adaptivePaperChanged, this, &PagePreview::requestChanged);
        }
        if (pending)
            *pending = true;
        image = {};
        if (!area.isEmpty()) {
            area = {};
            emit areaChanged();
        }
        update();
        delay.start(8);
    });
    connect(&delay, &QTimer::timeout, this, &PagePreview::request);
}

PagePreview::~PagePreview()
{
    if (pending)
        *pending = true;
}

void PagePreview::request()
{
    if (index < 0 || (source ? index >= source->pageCount() : draftPath.isEmpty()))
        return;
    if (overview && source && source->writing()) {
        delay.start(320);
        return;
    }
    auto file = source ? source->file() : Document::File{};
    const bool live = source && index == source->pageIndex() && (overview || source->modified() || file.path.isEmpty());
    const auto id = key(file, index);
    const bool adaptive = source && source->adaptivePaper();
    const auto name = id + (thumbnail ? "small" : "full") + (adaptive ? "-adaptive" : "");
    if (auto *cached = images.object(name); cached && source && !live) {
        image = *cached;
        update();
        return;
    }
    static QThreadPool pool;
    pool.setMaxThreadCount(1);
    pool.setThreadPriority(QThread::LowPriority);
    struct Result { Page page; QImage image; QRectF area; QString error; };
    if (pending)
        *pending = true;
    pending = std::make_shared<std::atomic_bool>(false);
    auto initial = live ? source->sheet() : Page{};
    if (source && !live)
        if (auto *cached = pages.object(id))
            initial = *cached;
    QtConcurrent::run(&pool, [file, path = draftPath, number = index, token = pending, initial, adaptive,
                              small = thumbnail, map = overview]() mutable {
        Result result;
        if (*token)
            return result;
        if (initial.background.isNull()) {
            if ((!path.isEmpty() && !Document::open(file, path, result.error)) ||
                !Document::load(file, number, initial, result.error))
                return result;
            ++decoded;
        }
        if (!*token) {
            const auto bounds = initial.outputBounds();
            if (initial.isCanvas() && !initial.strokes.isEmpty())
                result.area = bounds;
            result.image = render(initial, small ? 300 : 1600, adaptive, bounds, map);
            if (!small)
                result.page = std::move(initial);
        }
        return result;
    }).then(this, [this, id, name, live, token = pending](const Result &result) {
        if (*token)
            return;
        if (result.image.isNull())
            return emit previewFailed(result.error.isEmpty() ? "Preview unavailable." : result.error);
        image = result.image;
        if (overview && area != result.area) {
            area = result.area;
            emit areaChanged();
        }
        if (!live && source && id == key(source->file(), index)) {
            if (!result.page.background.isNull())
                remember(source->file(), index, result.page);
            images.insert(name, new QImage(image), image.sizeInBytes());
        }
        update();
    });
}

void PagePreview::paint(QPainter *painter)
{
    if (image.isNull())
        painter->fillRect(boundingRect(), Qt::white);
    else {
        painter->setRenderHint(QPainter::SmoothPixmapTransform);
        auto rect = boundingRect();
        if (!draftPath.isEmpty()) {
            rect.setSize(QSizeF(image.size()).scaled(rect.size(), Qt::KeepAspectRatio));
            rect.moveCenter(boundingRect().center());
        }
        painter->drawImage(rect, image);
    }
}
