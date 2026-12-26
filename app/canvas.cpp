#include "canvas.h"
#include "page/objects.h"
#include "page/paper.h"
#include "page/selection.h"
#include "canvas/stroke_node.h"

#include <QBuffer>
#include <QClipboard>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImageReader>
#include <QPainter>
#include <QPropertyAnimation>
#include <QQuickPaintedItem>
#include <QQmlProperty>
#include <QQuickWindow>
#include <QSGImageNode>
#include <QSGTexture>
#include <QSurfaceFormat>
#include <QTabletEvent>
#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

constexpr qreal eraserRadius = 8;
constexpr int cacheThreshold = 128;
// Leave room for cuts without renumbering every later stroke in undo and replay.
constexpr int idStride = 8;
constexpr int cacheBatch = 64 * idStride;

void Canvas::configureSurface()
{
    auto format = QSurfaceFormat::defaultFormat();
    format.setSamples(4);
    // Wayland already schedules presentation. Waiting again added a frame in the ink benchmark.
    if (QGuiApplication::platformName().startsWith("wayland"))
        format.setSwapInterval(0);
    QSurfaceFormat::setDefaultFormat(format);
}

class Canvas::BaseLayer : public QQuickItem {
public:
    explicit BaseLayer(Canvas *canvas) : QQuickItem(canvas)
    {
        setFlag(ItemHasContents);
        setZ(-1);
        QQmlProperty::write(this, "layer.samples", 4);
    }

    QSGNode *updatePaintNode(QSGNode *old, UpdatePaintNodeData *) override
    {
        return static_cast<Canvas *>(parentItem())->syncPage(old, true);
    }

    bool containsStroke(int id, const Stroke &stroke) const
    {
        // Pictures stay below all ink and text stays above even the newest stroke.
        return stroke.isImage() || (id <= lastInkId && !stroke.isText());
    }

    QTimer cacheTimer;
    int lastInkId = 0;
    bool replaced = false;
    QSet<int> dirty;
};

// The guide texture only changes on zoom or rotation. Its transform also
// maps tablet and mouse samples, so both inputs follow the painted edge.
class Canvas::Stencil : public QQuickPaintedItem {
public:
    Stencil(Canvas *canvas, Guide kind, QPointF pivot)
        : QQuickPaintedItem(canvas), kind(kind), pivot(pivot)
    {
        setObjectName("stencil");
        setAntialiasing(true);
        connect(canvas, &QQuickItem::scaleChanged, this, &Stencil::resize);
        for (auto *item = canvas->parentItem(); item; item = item->parentItem()) {
            if (item->clip()) {
                viewport = item;
                connect(item, &QQuickItem::heightChanged, this, &Stencil::resize);
                connect(item, &QQuickItem::widthChanged, this, &Stencil::resize);
                break;
            }
        }
        resize();
    }

    void resize()
    {
        const auto zoom = parentItem()->scale();
        if (zoom <= 0)
            return;
        setScale(1 / zoom);
        const auto span = std::min(parentItem()->width(), parentItem()->height()) * zoom;
        const auto limit = viewport ? std::min(viewport->width(), viewport->height()) * 0.47 : 480.;
        radius = std::clamp(std::min(span * 0.26, limit), 96., 480.);
        const auto length = std::min(4096., 2 * std::hypot(parentItem()->width(), parentItem()->height()) * zoom);
        setSize(kind == Ruler ? QSizeF(length, 104) : QSizeF(2 * radius + 8, 2 * radius + 8));
        grip = {0, kind == Ruler ? 30. : -24.};
        knob = kind == Ruler ? QPointF(std::clamp(span * 0.35, 72., 160.), 30)
                             : QPointF(0, 28 - radius);
        setPosition(pivot - boundingRect().center());
        update();
    }

    void turn(qreal degrees)
    {
        setRotation(std::remainder(degrees, 360.));
        update();
    }

    void paint(QPainter *p) override
    {
        p->translate(boundingRect().center());
        const QColor teal("#086f70");
        p->setBrush(QColor(236, 249, 251, 195));
        p->setPen(QPen(teal, 1.5));
        QFont font;
        font.setPixelSize(11);
        p->setFont(font);
        if (kind == Ruler) {
            p->drawRect(QRectF(-width() / 2, 0, width(), 49));
            const auto mm = 4 / scale();
            for (int i = -int(width() / mm / 2); i <= width() / mm / 2; ++i) {
                if ((mm < 3 && i % 5) || (mm < 1.5 && i % 10))
                    continue;
                const auto x = i * mm;
                p->drawLine(QPointF(x, 0), QPointF(x, i % 10 == 0 ? 12 : i % 5 == 0 ? 8 : 4));
                if (i % (mm < 2 ? 50 : 10) == 0 && i != 0)
                    p->drawText(QRectF(x - 15, 13, 30, 16), Qt::AlignCenter, QString::number(std::abs(i) / 10));
            }
        } else {
            p->drawPie(QRectF(-radius, -radius, 2 * radius, 2 * radius), 0, 180 * 16);
            p->save();
            for (int i = 0; i <= 180; i += 5) {
                p->drawLine(QPointF(radius, 0), QPointF(radius - (i % 10 ? 5 : 11), 0));
                if (i % 30 == 0 && i != 90) {
                    p->save();
                    p->translate(radius - 24, i == 0 ? -10 : i == 180 ? 10 : 0);
                    p->rotate(i);
                    p->drawText(QRectF(-16, -8, 32, 16), Qt::AlignCenter, QString::number(i));
                    p->restore();
                }
                p->rotate(-5);
            }
            p->restore();
        }
        for (const auto &handle : {grip, knob}) {
            p->save();
            p->translate(handle);
            p->rotate(-rotation());
            p->setPen(QPen(Qt::white, 2));
            p->setBrush(teal);
            p->drawEllipse(QPointF(), 17, 17);
            if (handle == grip) {
                p->drawText(QRectF(-17, -10, 34, 20), Qt::AlignCenter, QString::number(qRound(rotation())) + "°");
            } else {
                p->drawArc(QRectF(-7, -7, 14, 14), 0, 290 * 16);
                p->drawLine(7, 0, 3, -3);
                p->drawLine(7, 0, 10, -4);
            }
            p->restore();
        }
    }

    QPointF local(QPointF point) const
    {
        return mapFromItem(parentItem(), point) - boundingRect().center();
    }

    void press(QPointF point)
    {
        const auto p = local(point);
        const QLineF ray({}, p);
        if (QLineF(p, grip).length() <= 18) {
            action = Move;
            offset = pivot - point;
        } else if (QLineF(p, knob).length() <= 18) {
            action = Turn;
        } else if (kind == Ruler ? std::abs(p.y()) <= 12 && std::abs(p.x()) <= width() / 2 :
                   std::abs(ray.length() - radius) <= 12 && (ray.angle() <= 188 || ray.angle() >= 352)) {
            action = Snap;
        }
    }

    bool dragging() const { return action == Move || action == Turn; }

    void drag(QPointF point)
    {
        if (action == Move) {
            pivot = point + offset;
            pivot.setX(std::clamp(pivot.x(), 0., parentItem()->width()));
            pivot.setY(std::clamp(pivot.y(), 0., parentItem()->height()));
            setPosition(pivot - boundingRect().center());
        } else if (point != pivot) {
            const auto angle = QLineF({}, knob).angle() - QLineF(pivot, point).angle();
            const auto straight = std::round(angle / 45.) * 45.;
            turn(std::abs(angle - straight) < 4 ? straight : std::round(angle));
        }
    }

    void draw(Stroke &stroke, QPointF point, qreal width, bool nib, qreal pressure)
    {
        const auto append = [&](QPointF p) {
            const auto exact = mapToItem(parentItem(), boundingRect().center() + p);
            stroke.follow(exact, exact, width, 0, nib, pressure);
        };
        const auto pos = local(point);
        if (kind == Ruler) {
            append({pos.x(), 0});
            return;
        }
        if (pos.isNull())
            return;
        const auto angle = QLineF({}, pos).angle();
        const auto end = angle > 270 ? 0. : std::min(angle, 180.);
        // A sparse tablet report must follow the arc instead of cutting a chord.
        const auto start = stroke.samples.isEmpty() ? end : lastAngle;
        const auto steps = std::max(1, qCeil(std::abs(end - start) * std::numbers::pi / 180 * std::sqrt(radius / 2)));
        for (int i = 1; i <= steps; ++i)
            append(QLineF::fromPolar(radius, std::lerp(start, end, qreal(i) / steps)).p2());
        lastAngle = end;
    }

    QPointer<QQuickItem> viewport;
    const Guide kind;
    enum { Free, Move, Turn, Snap } action = Free;
    QPointF pivot, grip, knob, offset;
    qreal radius = 0, lastAngle = 0;
};

int Canvas::guide() const
{
    return stencil ? stencil->kind : NoGuide;
}

void Canvas::setGuide(int kind, QPointF center)
{
    if (kind < NoGuide || kind > Protractor)
        return;
    cancel();
    delete std::exchange(stencil, nullptr);
    if (kind != NoGuide)
        stencil = new Stencil(this, static_cast<Guide>(kind), center);
    emit guideChanged();
}

void Canvas::turnGuide(int degrees)
{
    if (stencil && !writing())
        stencil->turn(stencil->rotation() + degrees);
}

// Transient strokes use the same incremental mesh as the pen, in a separate
// scene graph branch that never enters the page, history or recorder.
class Canvas::LaserTrail : public QQuickItem {
    struct Beam : QQuickItem {
        explicit Beam(QQuickItem *parent) : QQuickItem(parent)
        {
            setFlag(ItemHasContents);
            ink.color = QColor("#ff293f");
        }
        QSGNode *updatePaintNode(QSGNode *old, UpdatePaintNodeData *) override
        {
            auto *node = old ? static_cast<StrokeNode *>(old) : new StrokeNode;
            node->sync(ink, window(), {}, true);
            return node;
        }
        Stroke ink;
    };

public:
    explicit LaserTrail(Canvas *parent) : QQuickItem(parent)
    {
        setObjectName("laserTrail");
        fade.setDuration(1700);
        fade.setStartValue(1.);
        fade.setKeyValueAt(1200. / 1700, 1.);
        fade.setEndValue(0.);
        connect(&fade, &QPropertyAnimation::finished, this, &LaserTrail::clear);
    }
    void clear()
    {
        fade.stop();
        qDeleteAll(childItems());
    }
    void begin()
    {
        if (opacity() < 1)
            clear();
        fade.stop();
        setOpacity(1);
        tip = new Beam(this);
    }
    void add(QPointF point)
    {
        tip->ink.appendExact(point, 1.5);
        tip->update();
    }
    QPropertyAnimation fade{this, "opacity"};
    Beam *tip = nullptr;
};

Canvas::Canvas(QQuickItem *parent) : QQuickItem(parent), baseLayer(new BaseLayer(this))
{
    setFlag(ItemHasContents);
    setClip(true);
    setAcceptedMouseButtons(Qt::LeftButton);
    setKeepMouseGrab(true);
    connect(this, &Canvas::widthChangedMm, this, &Canvas::rebuildCursors);
    connect(this, &QQuickItem::scaleChanged, this, &Canvas::rebuildCursors);
    rebuildCursors();
    connect(this, &QQuickItem::widthChanged, this, &Canvas::refreshLayer);
    connect(this, &QQuickItem::heightChanged, this, &Canvas::refreshLayer);
    connect(this, &QQuickItem::scaleChanged, this, &Canvas::refreshLayer);
    baseLayer->cacheTimer.setSingleShot(true);
    connect(&baseLayer->cacheTimer, &QTimer::timeout, this, &Canvas::cacheInk);
    settleTimer.setSingleShot(true);
    settleTimer.setTimerType(Qt::PreciseTimer);
    connect(&settleTimer, &QTimer::timeout, this, [this] { settleTip(previous); });

    // Handle tablet events before Qt Quick converts an unhandled pen to a mouse.
    host = window();
    if (host)
        host->installEventFilter(this);
}

void Canvas::itemChange(ItemChange change, const ItemChangeData &data)
{
    QQuickItem::itemChange(change, data);
    if (change == ItemSceneChange) {
        cancel();
        if (host)
            host->removeEventFilter(this);
        host = data.window;
        if (host)
            host->installEventFilter(this);
    }
    if (change == ItemSceneChange || change == ItemDevicePixelRatioHasChanged) {
        emit pixelDensityChanged();
        rebuildCursors();
        refreshLayer();
    }
}

QSizeF Canvas::pixelDensity() const
{
    if (!window())
        return {1, 1};
    // Fractional scaling loses the exact frame size. Round half-pixel ties to even.
    const auto dpr = window()->effectiveDevicePixelRatio();
    const auto ratio = [dpr](int side) { return side ? std::nearbyint(side * dpr) / side : dpr; };
    return {ratio(window()->width()), ratio(window()->height())};
}

void Canvas::refreshLayer()
{
    const auto density = pixelDensity() * scale();
    const QSize pixels(qCeil(width() * density.width()), qCeil(height() * density.height()));
    // shortcut: render oversize pages as vectors, tile the cache if deep zoom becomes a bottleneck.
    const bool cache = baseLayer->lastInkId && !pixels.isEmpty() && pixels.width() <= 4096 &&
                       pixels.height() <= 4096 && pixels.width() * pixels.height() <= 8'000'000;
    if (cache) {
        // Keep one texel per screen pixel instead of stretching ink to a fractional edge.
        baseLayer->setSize({pixels.width() / density.width(), pixels.height() / density.height()});
        QQmlProperty::write(baseLayer, "layer.textureSize", pixels);
    } else {
        baseLayer->setSize(size());
    }
    QQmlProperty::write(baseLayer, "layer.enabled", cache);
}

void Canvas::invalidate(int id)
{
    rebuild.insert(id);
    dirty.insert(id);
    baseLayer->dirty.insert(id);
    baseLayer->update();
}

void Canvas::rebuildCursors()
{
    const auto dpr = window() ? window()->effectiveDevicePixelRatio() : 1.0;
    const auto ring = [dpr](qreal radius, QColor color) {
        const int hot = qCeil(radius) + 2;
        const int side = qRound((2 * hot + 1) * dpr);
        QPixmap image(side, side);
        image.setDevicePixelRatio(dpr);
        image.fill(Qt::transparent);
        QPainter painter(&image);
        painter.setRenderHint(QPainter::Antialiasing);
        const QPointF center(hot + 0.5, hot + 0.5);
        painter.setPen(Qt::white);
        painter.drawEllipse(center, radius + 1, radius + 1);
        painter.setPen(color);
        painter.drawEllipse(center, radius, radius);
        painter.end();
        return QCursor(image, hot, hot);
    };
    const auto radius = penRadius(widthMm(), false, 1) * scale();
    tipCursor = ring(std::max(4.0, radius), QColor(0x17, 0x2f, 0x49));
    eraserCursor = ring(eraserRadius * scale(), QColor(0xb3, 0x35, 0x35));
    updateCursor();
}

void Canvas::updateCursor()
{
    if (selected == Eraser || (active == Tablet && erasing))
        setCursor(eraserCursor);
    else if (selected == Calligraphy || selected == Pen)
        setCursor(active == Tablet ? QCursor(Qt::BlankCursor) : tipCursor);
    else if (selected == Highlighter)
        setCursor(tipCursor);
    else if (selected == Text)
        setCursor(Qt::IBeamCursor);
    else
        setCursor(selected == Select ? Qt::ArrowCursor : Qt::CrossCursor);
}

void Canvas::setInput(Input source)
{
    const auto before = std::exchange(active, source);
    if (source == None) {
        erasing = false;
        if (stencil)
            stencil->action = Stencil::Free;
    }
    if (source == Tablet || before == Tablet)
        updateCursor();
}

void Canvas::setTool(int tool)
{
    if (tool < Calligraphy || tool > Laser || tool == selected)
        return;
    cancel();
    clearSelection();
    if (stencil && tool != Calligraphy && tool != Pen && tool != Highlighter)
        setGuide(NoGuide, {});
    delete std::exchange(laser, nullptr);
    selected = static_cast<Tool>(tool);
    emit toolChanged();
    emit inkColorChanged();
    emit widthChangedMm();
}

void Canvas::setWidthMm(qreal mm)
{
    if (!std::isfinite(mm) || selected == Eraser || selected == Select || selected == Laser)
        return;
    mm = selected == Highlighter ? std::clamp(mm, 1.0, 12.0) : std::clamp(mm, 0.2, 2.0);
    if (mm == widthMm())
        return;
    widths[preset()] = mm;
    emit widthChangedMm();
}

QColor Canvas::inkColor() const
{
    if (colors[preset()].isValid())
        return colors[preset()];
    if (!current.background.isNull() && current.background.pixelColor(0, 0).lightness() < 108)
        return Qt::white;
    return QColor(0x17, 0x2f, 0x49);
}

void Canvas::setInkColor(QColor color)
{
    if (selected == Eraser || selected == Select || selected == Laser || !color.isValid())
        return;
    color.setAlpha(255);
    if (colors[preset()] == color)
        return;
    colors[preset()] = color;
    emit inkColorChanged();
}

bool Canvas::eventFilter(QObject *, QEvent *event)
{
    const auto type = event->type();
    if (type == QEvent::Resize) {
        emit pixelDensityChanged();
        if (baseLayer->lastInkId)
            refreshLayer();
    }
    if (type == QEvent::WindowDeactivate || type == QEvent::Hide)
        cancel();
    if (type != QEvent::TabletPress && type != QEvent::TabletMove && type != QEvent::TabletRelease)
        return false;
    if (type != QEvent::TabletPress && active != Tablet)
        return false;

    auto *e = static_cast<QTabletEvent *>(event);
    const QPointF point = mapFromScene(e->position());
    const auto p = e->pressure();
    if (active == Tablet && e->pointingDevice() != stylus)
        return true;
    // Some Wayland tools report fractional pressure before advertising the capability.
    if (active != Tablet)
        hasPressure = e->device()->hasCapability(QInputDevice::Capability::Pressure);
    hasPressure |= p > 0 && p < 1;
    const auto pressure = hasPressure ? p : 0.5;
    if (type == QEvent::TabletPress && e->button() == Qt::LeftButton && active != Mouse) {
        if (active == Tablet)
            finish(previous);
        if (!isVisible() || !isEnabled() || !contains(point))
            return false;
        // The scrolled part of the sheet can extend behind the toolbar.
        for (auto *item = parentItem(); item; item = item->parentItem())
            if (item->clip() && !item->contains(item->mapFromScene(e->position())))
                return false;
        // A pen can touch down without hovering first. Let Qt Quick locate the cursor item.
        if (host && host->cursor() != cursor()) {
            QTabletEvent hover(QEvent::TabletMove, e->pointingDevice(), e->position(), e->globalPosition(),
                               0, 0, 0, 0, 0, 0, e->modifiers(), Qt::NoButton, Qt::NoButton);
            hover.setTimestamp(e->timestamp());
            QCoreApplication::sendEvent(host, &hover);
        }
        stylus = e->pointingDevice();
        begin(Tablet, point, pressure, e->timestamp(), e->pointerType() == QPointingDevice::PointerType::Eraser);
    } else if (active != Tablet) {
        return false;
    } else if (type == QEvent::TabletMove) {
        if (e->buttons().testFlag(Qt::LeftButton))
            move(point, pressure, e->timestamp());
        else
            finish(previous);
    } else if (type == QEvent::TabletRelease && e->button() == Qt::LeftButton) {
        // A zero-pressure lift can already be at the first hover position.
        finish(p > 0 ? point : previous, pressure, e->timestamp());
    }
    event->accept();
    return true;
}

void Canvas::mousePressEvent(QMouseEvent *event)
{
    if (active == None)
        begin(Mouse, event->position(), 0.5, event->timestamp());
}

void Canvas::mouseMoveEvent(QMouseEvent *event)
{
    if (active == Mouse)
        move(event->position(), 0.5, event->timestamp());
}

void Canvas::mouseReleaseEvent(QMouseEvent *event)
{
    if (active == Mouse)
        finish(event->position(), 0.5, event->timestamp());
}

void Canvas::mouseUngrabEvent()
{
    if (active == Mouse)
        cancel();
}

void Canvas::begin(Input source, QPointF point, qreal pressure, quint64 timestamp, bool eraserTip)
{
    baseLayer->cacheTimer.stop();
    if (eraserTip)
        clearSelection();
    previous = point;
    erasing = selected == Eraser || eraserTip;
    setInput(source);
    anchor = point;
    if (selected == Laser && !erasing) {
        if (!laser)
            laser = new LaserTrail(this);
        laser->begin();
        laser->add(point);
        return;
    }
    if (selected == Text && !erasing)
        return;
    if (selected == Select && !erasing) {
        moving = hasSelection() && box.contains(point);
        if (!moving) {
            selection.clear();
            box = QRectF(point, point);
            if (lassoMode)
                lasso.append(point);
            emit selectionChanged();
        }
        return;
    }
    if (!erasing) {
        if (stencil && !shapeTool()) {
            stencil->press(point);
            if (stencil->dragging())
                return;
        }
        nextId += idStride;
        auto &stroke = current.strokes[nextId];
        stroke.color = inkColor();
        if (selected == Highlighter)
            stroke.color.setAlphaF(0.24);
    }
    move(point, pressure, timestamp);
}

void Canvas::eraseTo(QPointF point)
{
    Edit step;
    int dest = 0;
    for (auto it = current.strokes.cbegin(); it != current.strokes.cend(); ++it) {
        const int id = it.key();
        std::optional<QList<Stroke>> pieces;
        if (segmentEraser) {
            pieces = it->cut(previous, point, eraserRadius);
        } else if (it->picture.isNull() && it->hit(previous, point, eraserRadius)) {
            pieces.emplace();
        }

        // Ids set the paint order. Shift later strokes only until a free slot fits the split.
        if (!pieces && dest <= id)
            continue;
        step.before.insert(id, *it);
        dest = std::max(dest, id);
        if (pieces) {
            for (const auto &part : std::as_const(*pieces))
                step.after.insert(dest++, part);
        } else {
            step.after.insert(dest++, *it);
        }
    }
    if (step.before.isEmpty())
        return;
    // The gesture may cut a fragment it created in an earlier event.
    for (auto it = step.before.cbegin(); it != step.before.cend(); ++it)
        if (!pending.after.remove(it.key()))
            pending.before.insert(it.key(), *it);
    pending.after.insert(step.after);
    nextId = std::max(nextId, dest - 1);
    apply(step, false);
}

void Canvas::move(QPointF point, qreal pressure, quint64 timestamp)
{
    if (erasing) {
        eraseTo(point);
    } else if (selected == Laser) {
        laser->add(point);
    } else if (stencil && stencil->dragging()) {
        stencil->drag(point);
    } else if (stencil && stencil->action == Stencil::Snap) {
        stencil->draw(current.strokes[nextId], point, widthMm(), selected == Calligraphy, pressure);
        dirty.insert(nextId);
    } else if (selected == Select) {
        dragSelection(point);
    } else if (shapeTool()) {
        drawShape(point);
    } else if (selected == Text) {
        return;
    } else {
        auto &stroke = current.strokes[nextId];
        // Pressure reports and tiny tablet jitter must not pin a corner or restart the settling timer.
        if (active == Tablet && selected == Calligraphy && !stroke.samples.isEmpty() &&
            (point - previous).manhattanLength() < 0.1) {
            if (pressure != previousPressure) {
                const auto tip = stroke.samples.constLast().point;
                stroke.follow(tip, tip, widthMm(), 0, true, pressure);
                previousPressure = pressure;
                dirty.insert(nextId);
                update();
            }
            return;
        }
        // Use a nominal 200 Hz interval for events without distinct timestamps.
        const auto elapsed = timestamp > previousTime ? timestamp - previousTime : 5;
        stroke.follow(previous, point, widthMm(), elapsed, selected == Calligraphy, pressure);
        previousPressure = pressure;
        if (stroke.samples.constLast().point != point)
            settleTimer.start(18);
        else
            settleTimer.stop();
        dirty.insert(nextId);
    }
    previous = point;
    previousTime = timestamp;
    if (!dirty.isEmpty())
        update();
}

void Canvas::settleTip(QPointF point)
{
    auto &stroke = current.strokes[nextId];
    if (stroke.samples.constLast().point != point) {
        stroke.append(point, stroke.samples.constLast().radius);
        dirty.insert(nextId);
        update();
    }
}

void Canvas::finish(QPointF point, qreal pressure, quint64 timestamp)
{
    if (selected == Laser && !erasing) {
        laser->add(point);
        laser->fade.start();
        setInput(None);
        return;
    }
    if (stencil && stencil->dragging()) {
        if (point != previous)
            stencil->drag(point);
        setInput(None);
        return;
    }
    if (selected == Text && !erasing) {
        setInput(None);
        for (auto it = current.strokes.cend(); it != current.strokes.cbegin();) {
            --it;
            if (it->isText() && it->bounds.contains(anchor)) {
                emit textRequested(it.key(), it->bounds.topLeft(), it->object);
                return;
            }
        }
        emit textRequested(0, anchor, {});
        return;
    }
    if (selected == Select && !erasing) {
        setInput(None);
        finishSelection(point);
        return;
    }
    if (erasing) {
        if (point != previous)
            move(point, 0, previousTime);
    } else if (shapeTool()) {
        if ((point - anchor).manhattanLength() < 2) {
            const QPointF half(55, selected == Line || selected == Arrow ? 0 : 34);
            point = anchor + half;
            anchor -= half;
        }
        drawShape(point);
        update();
        pending.after.insert(nextId, current.strokes.value(nextId));
    } else {
        if (stencil && stencil->action == Stencil::Snap) {
            if (point != previous)
                move(point, pressure, timestamp);
        } else {
            if (selected == Calligraphy && point != previous)
                move(point, pressure, timestamp);
            settleTimer.stop();
            if (point != previous)
                settleTip(previous);
            settleTip(point);
        }
        pending.after.insert(nextId, current.strokes.value(nextId));
        if (selected == Highlighter) {
            dirty.insert(nextId);
            update();
        }
    }
    setInput(None);
    commit(std::exchange(pending, {}));
}

void Canvas::cacheInk()
{
    const auto &strokes = current.strokes;
    for (auto it = strokes.upperBound(baseLayer->lastInkId); it != strokes.cend(); ++it)
        if (it->layer() == 1)
            invalidate(it.key());
    baseLayer->lastInkId = nextId;
    refreshLayer();
    update();
}

void Canvas::commit(Edit edit)
{
    if (!edit.paper && edit.before.isEmpty() && edit.after.isEmpty())
        return;
    if (current.strokes.size() >= cacheThreshold &&
        (!baseLayer->lastInkId || nextId - baseLayer->lastInkId >= cacheBatch)) {
        // An extra dense-layer repaint at pen-up can stall the next stroke.
        if (!baseLayer->lastInkId || !baseLayer->dirty.isEmpty())
            cacheInk();
        else
            baseLayer->cacheTimer.start(200);
    }
    if (edit.paper) {
        // Large paper images can otherwise consume 128 MiB per undo step.
        qsizetype bytes = edit.paper->background.sizeInBytes() + edit.paper->raster.size();
        for (auto i = past.size(); i > 0; --i) {
            const auto &paper = past.at(i - 1).paper;
            if (!paper)
                continue;
            bytes += paper->background.sizeInBytes() + paper->raster.size();
            if (bytes > 256 * 1024 * 1024) {
                past.remove(0, i);
                break;
            }
        }
    }
    past.append(std::move(edit));
    future.clear();
    emit editApplied(past.constLast().before, past.constLast().after);
    emit historyChanged();
    emit edited();
}

void Canvas::finishStroke()
{
    if (writing())
        finish(previous);
}

void Canvas::drawShape(QPointF point)
{
    Stroke stroke;
    stroke.color = inkColor();
    const auto radius = penRadius(widthMm(), false, 1);
    const auto add = [&](QPointF p) { stroke.appendExact(p, radius); };
    const QRectF rect = QRectF(anchor, point).normalized();
    const auto delta = point - anchor;
    const qreal length = std::hypot(delta.x(), delta.y());
    QString kind;
    if (selected == Rectangle && !rect.isEmpty()) {
        kind = "rectangle";
        for (auto p : {rect.topLeft(), rect.topRight(), rect.bottomRight(), rect.bottomLeft(), rect.topLeft()})
            add(p);
    } else if (selected == Ellipse && !rect.isEmpty()) {
        kind = "ellipse";
        for (int i = 0; i <= 64; ++i) {
            const auto a = i * std::numbers::pi / 32;
            add(rect.center() + QPointF(rect.width() * std::cos(a), rect.height() * std::sin(a)) / 2);
        }
    } else {
        kind = "line";
        add(anchor);
        add(point);
        if (selected == Arrow && length > 1) {
            kind = "arrow";
            const auto head = delta * std::min(0.3, 26.0 / length);
            const auto wing = QPointF(-head.y(), head.x()) * 0.5;
            add(point - head + wing);
            add(point);
            add(point - head - wing);
        }
    }
    stroke.object = {{"kind", kind}, {"fill", false}};
    current.strokes[nextId] = std::move(stroke);
    rebuild.insert(nextId);
    dirty.insert(nextId);
}

void Canvas::putObject(int id, Stroke stroke)
{
    Edit edit;
    if (id)
        edit.before.insert(id, current.strokes.value(id));
    else {
        nextId += idStride;
        id = nextId;
    }
    edit.after.insert(id, std::move(stroke));
    apply(edit, false);
    commit(std::move(edit));
    if (selected == Select) {
        selection = {id};
        box = current.strokes.value(id).bounds.adjusted(-3, -3, 3, 3);
        emit selectionChanged();
    }
}

QString Canvas::putText(int id, QPointF point, const QJsonObject &style)
{
    if (writing() || (id && !current.strokes.value(id).isText()))
        return "This text is no longer available.";
    auto entry = id ? current.strokes.value(id).object : QJsonObject{{"color", inkColor().name()}};
    for (auto key : {"txt", "size", "bold", "italic", "underline"})
        entry[key] = style.value(key);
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
    putObject(id, std::move(text));
    return {};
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
            qint64(size.width()) * size.height() > 40'000'000)
            return "Choose a PNG or JPEG up to 40 megapixels.";
        image = reader.read();
    }
    if (image.isNull() || qint64(image.width()) * image.height() > 40'000'000)
        return "No usable picture found. Choose a PNG or JPEG up to 40 megapixels.";
    return {};
}

QString Canvas::setPaper(const QJsonObject &paper, const QUrl &file)
{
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
    Edit edit;
    edit.paper = std::make_shared<Page>();
    const auto error = preparePaper(current, paper, image, *edit.paper);
    if (!error.isEmpty())
        return error;
    clearSelection();
    apply(edit, false);
    commit(std::move(edit));
    return {};
}

QString Canvas::insertPicture(const QUrl &file, QPointF center)
{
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
    putObject(0, std::move(picture));
    return {};
}

QString Canvas::resizeSelection(qreal factor)
{
    if (!hasSelection() || writing())
        return {};
    Edit edit;
    const auto error = scaleSelection(current, selection, factor, edit.after);
    if (!error.isEmpty() || edit.after.isEmpty())
        return error;
    box = {};
    for (auto it = edit.after.cbegin(); it != edit.after.cend(); ++it) {
        edit.before.insert(it.key(), current.strokes.value(it.key()));
        const auto r = it->maxRadius + 3;
        box |= it->bounds.adjusted(-r, -r, r, r);
    }
    apply(edit, false);
    commit(std::move(edit));
    emit selectionChanged();
    return {};
}

void Canvas::clearSelection()
{
    if (selected == Select && !erasing)
        setInput(None);
    if (moving) {
        for (int id : std::as_const(selection))
            invalidate(id);
        update();
    }
    moving = false;
    drag = {};
    selection.clear();
    lasso.clear();
    box = {};
    emit selectionChanged();
}

void Canvas::dragSelection(QPointF point)
{
    if (moving) {
        drag = point - anchor;
        drag.setX(std::clamp(drag.x(), std::min(0., -box.left()), std::max(0., width() - box.right())));
        drag.setY(std::clamp(drag.y(), std::min(0., -box.top()), std::max(0., height() - box.bottom())));
        baseLayer->update();
        update();
    } else if (!lasso.isEmpty()) {
        if ((point - lasso.constLast()).manhattanLength() * scale() < 2)
            return;
        lasso.append(point);
    } else {
        box = QRectF(anchor, point).normalized();
    }
    emit selectionChanged();
}

void Canvas::finishSelection(QPointF point)
{
    dragSelection(point);
    if (moving) {
        moving = false;
        if (drag.isNull()) {
            for (int id : std::as_const(selection))
                invalidate(id);
            update();
        } else {
            Edit edit;
            for (int id : std::as_const(selection)) {
                auto stroke = current.strokes.value(id);
                edit.before.insert(id, stroke);
                stroke.bounds.translate(drag);
                for (auto &sample : stroke.samples)
                    sample.point += drag;
                edit.after.insert(id, std::move(stroke));
            }
            box.translate(drag);
            drag = {};
            apply(edit, false);
            commit(std::move(edit));
        }
    } else {
        // A loop can finish at the exact spot where the pen touched down.
        const auto extent = lasso.boundingRect();
        const bool tap = lasso.isEmpty() ? (point - anchor).manhattanLength() < 5
                                         : (extent.width() + extent.height()) * scale() < 5;
        const auto enclosed = [&](const Stroke &s) {
            if (lasso.isEmpty())
                return box.contains(s.bounds.topLeft()) && box.contains(s.bounds.bottomRight());
            if (lasso.size() < 3 || !extent.intersects(s.bounds.adjusted(-1, -1, 1, 1)))
                return false;
            if (!s.picture.isNull()) {
                const auto &b = s.bounds;
                for (auto x : {b.left(), b.center().x(), b.right()})
                    for (auto y : {b.top(), b.center().y(), b.bottom()})
                        if (lasso.containsPoint({x, y}, Qt::OddEvenFill))
                            return true;
                return false;
            }
            return std::any_of(s.samples.cbegin(), s.samples.cend(), [&](const Sample &sample) {
                return lasso.containsPoint(sample.point, Qt::OddEvenFill);
            });
        };
        QRectF selectedBounds;
        int layer = -1;
        for (auto it = current.strokes.cend(); it != current.strokes.cbegin();) {
            --it;
            const auto &s = it.value();
            if (tap ? s.layer() <= layer || !s.hit(point, point, 4) : !enclosed(s))
                continue;
            if (tap) {
                selection.clear();
                selectedBounds = {};
                layer = s.layer();
            }
            selection.insert(it.key());
            const qreal r = s.maxRadius + 3;
            selectedBounds |= s.bounds.adjusted(-r, -r, r, r);
            if (tap && layer == 2)
                break;
        }
        lasso.clear();
        box = selectedBounds;
    }
    emit selectionChanged();
}

void Canvas::deleteSelection()
{
    if (!hasSelection() || writing())
        return;
    Edit edit;
    for (int id : std::as_const(selection))
        edit.before.insert(id, current.strokes.value(id));
    clearSelection();
    apply(edit, false);
    commit(std::move(edit));
}

void Canvas::loadPage(Page page)
{
    baseLayer->cacheTimer.stop();
    cancel();
    clearSelection();
    if (stencil)
        setGuide(NoGuide, {});
    delete std::exchange(laser, nullptr);
    past.clear();
    future.clear();
    if (page.strokes.size() >= cacheThreshold) {
        QMap<int, Stroke> spaced;
        int id = 0;
        for (auto &stroke : page.strokes) {
            id += idStride;
            spaced.insert(spaced.end(), id, std::move(stroke));
        }
        page.strokes = std::move(spaced);
    }
    current = std::move(page);
    nextId = current.strokes.isEmpty() ? 0 : current.strokes.lastKey();
    baseLayer->lastInkId = current.strokes.size() >= cacheThreshold ? nextId : 0;
    baseLayer->dirty.clear();
    baseLayer->replaced = true;
    const auto size = current.documentSize();
    setImplicitSize(size.width() * pageScale, size.height() * pageScale);
    refreshLayer();
    baseLayer->update();
    dirty.clear();
    rebuild.clear();
    replaced = true;
    update();
    emit historyChanged();
    emit inkColorChanged();
    emit pageLoaded();
}

void Canvas::apply(const Edit &edit, bool reverse)
{
    if (edit.paper) {
        if (stencil)
            setGuide(NoGuide, {});
        if (laser)
            laser->clear();
        swapPaper(current, *edit.paper);
        baseLayer->replaced = true;
        const auto size = current.documentSize();
        setImplicitSize(size.width() * pageScale, size.height() * pageScale);
        refreshLayer();
        baseLayer->update();
        emit inkColorChanged();
        return;
    }
    const auto &old = reverse ? edit.after : edit.before;
    const auto &replacements = reverse ? edit.before : edit.after;
    for (auto it = old.cbegin(); it != old.cend(); ++it) {
        if (!replacements.contains(it.key())) {
            current.strokes.remove(it.key());
            invalidate(it.key());
        }
    }
    for (auto it = replacements.cbegin(); it != replacements.cend(); ++it) {
        current.strokes.insert(it.key(), *it);
        invalidate(it.key());
    }
    update();
}

void Canvas::cancel()
{
    if (active == None)
        return;
    if (selected == Laser && !erasing)
        laser->clear();
    if (((selected == Text || selected == Laser) && !erasing) || (stencil && stencil->dragging())) {
        setInput(None);
        return;
    }
    if (selected == Select && !erasing) {
        clearSelection();
        return;
    }
    settleTimer.stop();
    if (!erasing)
        pending.after.insert(nextId, current.strokes.value(nextId));
    apply(pending, true);
    pending = {};
    setInput(None);
}

void Canvas::undo()
{
    cancel();
    clearSelection();
    if (!canUndo())
        return;
    future.append(past.takeLast());
    apply(future.constLast(), true);
    emit editApplied(future.constLast().after, future.constLast().before);
    emit historyChanged();
    emit edited();
}

void Canvas::redo()
{
    cancel();
    clearSelection();
    if (!canRedo())
        return;
    past.append(future.takeLast());
    apply(past.constLast(), false);
    emit editApplied(past.constLast().before, past.constLast().after);
    emit historyChanged();
    emit edited();
}

QSGNode *Canvas::updatePaintNode(QSGNode *old, UpdatePaintNodeData *)
{
    return syncPage(old, false);
}

QSGNode *Canvas::syncPage(QSGNode *old, bool behind)
{
    struct PageNode : QSGNode {
        QMap<QPair<int, int>, StrokeNode *> nodes;
        void remove(int id) {
            for (int layer = 0; layer < 3; ++layer)
                delete nodes.take({layer, id});
        }
    };
    auto &changed = behind ? baseLayer->dirty : dirty;
    auto &reset = behind ? baseLayer->replaced : replaced;
    if (reset) {
        delete old;
        old = nullptr;
        reset = false;
    }
    auto *root = static_cast<PageNode *>(old);
    if (!root) {
        root = new PageNode;
        if (behind && !current.background.isNull()) {
            auto *paper = window()->createImageNode();
            paper->setTexture(window()->createTextureFromImage(current.background, QQuickWindow::TextureHasMipmaps));
            paper->setOwnsTexture(true);
            paper->setFiltering(QSGTexture::Linear);
            paper->setMipmapFiltering(QSGTexture::Linear);
            paper->setRect(0, 0, implicitWidth(), implicitHeight());
            root->appendChildNode(paper);
        }
        for (auto it = current.strokes.cbegin(); it != current.strokes.cend(); ++it)
            changed.insert(it.key());
    }

    if (!behind) {
        for (int id : std::as_const(rebuild))
            root->remove(id);
        rebuild.clear();
    }
    for (int id : std::as_const(changed)) {
        auto stroke = current.strokes.constFind(id);
        if (stroke == current.strokes.cend() || behind != baseLayer->containsStroke(id, *stroke)) {
            root->remove(id);
            continue;
        }
        if (behind)
            root->remove(id);
        const auto key = qMakePair(stroke->layer(), id);
        auto *&node = root->nodes[key];
        if (!node) {
            node = new StrokeNode;
            const auto next = root->nodes.upperBound(key);
            if (next == root->nodes.cend())
                root->appendChildNode(node);
            else
                root->insertChildNodeBefore(node, next.value());
        }
        const bool live = id == nextId && writing() && !erasing && selected != Select;
        node->sync(*stroke, window(), boundingRect(), live);
    }
    changed.clear();
    if (moving) {
        QMatrix4x4 matrix;
        matrix.translate(drag.x(), drag.y());
        for (int id : std::as_const(selection))
            if (auto *node = root->nodes.value({current.strokes.value(id).layer(), id}))
                node->previewMove(matrix);
    }
    return root;
}
