#include "sheet/preview.h"
#include "page/paint.h"

#include <QCache>
#include <QDateTime>
#include <QFileInfo>
#include <QPainter>
#include <QtConcurrentRun>

namespace {
QCache<QString, Page> pages(192 * 1024 * 1024);
QCache<QString, QImage> images(64 * 1024 * 1024);
std::atomic<qsizetype> decoded = 0;

QString key(const Document::File &file, int index)
{
    return QString::fromLatin1(file.identity) + '/' + file.id + '/' + QString::number(file.revision)
        + '/' + QString::number(file.pages.value(index));
}

void retain(const QString &id, const Page &page)
{
    qsizetype bytes = sizeof(Page) + page.background.sizeInBytes() + page.metadata.size() + page.raster.size();
    for (const auto &stroke : page.strokes)
        bytes += sizeof(Stroke) + stroke.picture.sizeInBytes() + stroke.samples.capacity() * sizeof(Sample)
            + stroke.object["data"].toString().size() * 2 + stroke.object["txt"].toString().size() * 2;
    pages.insert(id, new Page(page), bytes);
}

QImage render(const Page &page, int edge)
{
    const auto size = page.documentSize().scaled(edge, edge, Qt::KeepAspectRatio);
    QImage image(size, QImage::Format_RGB32);
    QPainter painter(&image);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.drawImage(image.rect(), page.background);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.scale(size.width() / (page.documentSize().width() * pageScale),
                  size.height() / (page.documentSize().height() * pageScale));
    paintObjects(painter, page.strokes);
    return image;
}
}

qsizetype PagePreview::cacheBytes() { return pages.totalCost() + images.totalCost(); }
qsizetype PagePreview::cacheCount() { return pages.size() + images.size(); }
qsizetype PagePreview::decodedCount() { return decoded.load(); }
void PagePreview::clear() { pages.clear(); images.clear(); }

bool PagePreview::load(const Document::File &file, int index, Page &page, QString &reason)
{
    const auto id = key(file, index);
    if (const auto *cached = pages.object(id)) {
        const QFileInfo info(file.path);
        if (info.lastModified().toMSecsSinceEpoch() == file.modified && info.size() == file.size &&
            Document::identity(file.path) == file.identity) {
            page = *cached;
            return true;
        }
    }
    if (!Document::load(file, index, page, reason))
        return false;
    ++decoded;
    retain(id, page);
    return true;
}

PagePreview::PagePreview(QQuickItem *parent) : QQuickPaintedItem(parent)
{
    delay.setSingleShot(true);
    connect(this, &PagePreview::requestChanged, this, [this] {
        disconnect(changed);
        if (source)
            changed = connect(source, &WritingSheet::documentChanged, this, &PagePreview::requestChanged);
        if (pending)
            *pending = true;
        image = {};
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
    if (!source || index < 0 || index >= source->pageCount())
        return;
    const auto file = source->file();
    const bool live = index == source->pageIndex() && (source->modified() || file.path.isEmpty());
    const auto id = key(file, index);
    const auto name = id + (thumbnail ? "/small" : "/full");
    if (auto *cached = images.object(name); cached && !live) {
        image = *cached;
        update();
        return;
    }
    static QThreadPool pool;
    pool.setMaxThreadCount(1);
    pool.setThreadPriority(QThread::LowPriority);
    struct Result { Page page; QImage image; };
    pending = std::make_shared<std::atomic_bool>(false);
    auto initial = live ? source->sheet() : Page{};
    if (!live)
        if (auto *cached = pages.object(id))
            initial = *cached;
    QtConcurrent::run(&pool, [file, number = index, token = pending, initial, small = thumbnail]() mutable {
        Result result;
        QString reason;
        if (*token)
            return result;
        if (initial.background.isNull()) {
            if (!Document::load(file, number, initial, reason))
                return result;
            ++decoded;
        }
        if (!*token) {
            result.image = render(initial, small ? 300 : 1600);
            if (!small)
                result.page = std::move(initial);
        }
        return result;
    }).then(this, [this, id, name, live, token = pending](const Result &result) {
        if (*token || result.image.isNull())
            return;
        image = result.image;
        if (!live) {
            if (!result.page.background.isNull())
                retain(id, result.page);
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
        painter->drawImage(boundingRect(), image);
    }
}
