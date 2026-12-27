#pragma once

#include "page/history.h"
#include "page/page.h"

#include <QCursor>
#include <QQuickItem>
#include <QPointer>
#include <QPolygonF>
#include <QSet>
#include <QTimer>
#include <utility>

class LaserTrail;
class Stencil;

class Canvas : public QQuickItem {
    Q_OBJECT
    QML_NAMED_ELEMENT(InkCanvas)
    Q_PROPERTY(int tool READ tool WRITE setTool NOTIFY toolChanged)
    Q_PROPERTY(QSizeF pixelDensity READ pixelDensity NOTIFY pixelDensityChanged)
    Q_PROPERTY(int guide READ guide NOTIFY guideChanged)
    Q_PROPERTY(qreal widthMm READ widthMm WRITE setWidthMm NOTIFY widthChangedMm)
    Q_PROPERTY(QColor inkColor READ inkColor WRITE setInkColor NOTIFY inkColorChanged)
    Q_PROPERTY(QRectF selectionRect READ selectionRect NOTIFY selectionChanged)
    Q_PROPERTY(bool lassoMode MEMBER lassoMode NOTIFY lassoModeChanged)
    Q_PROPERTY(bool segmentEraser MEMBER segmentEraser NOTIFY segmentEraserChanged)
    Q_PROPERTY(QList<QPointF> lassoPoints READ lassoPoints NOTIFY selectionChanged)
    Q_PROPERTY(bool hasSelection READ hasSelection NOTIFY selectionChanged)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY historyChanged)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY historyChanged)

public:
    enum Tool { Calligraphy, Pen, Eraser, Highlighter, Select, Line, Arrow, Rectangle, Ellipse, Text, Laser };
    Q_ENUM(Tool)
    struct Presets {
        qreal widths[Select + 1] = {0.6, 0.6, 0.6, 4.0, 0.6};
        QColor colors[Select + 1] = {{}, {}, {}, QColor(0xff, 0xe6, 0x00), {}};
    };
    enum Guide { NoGuide, Ruler, Protractor };
    Q_ENUM(Guide)

    explicit Canvas(QQuickItem *parent = nullptr);
    static void configureSurface();
    int tool() const { return selected; }
    void setTool(int tool);
    int guide() const;
    Q_INVOKABLE void setGuide(int kind, QPointF center);
    Q_INVOKABLE void turnGuide(int degrees);
    qreal widthMm() const { return presets.widths[preset()]; }
    void setWidthMm(qreal mm);
    QColor inkColor() const;
    void setInkColor(QColor color);
    QRectF selectionRect() const { return box.translated(drag); }
    const QList<QPointF> &lassoPoints() const { return lasso; }
    bool hasSelection() const { return !selection.isEmpty(); }
    Q_INVOKABLE QString setPaper(const QJsonObject &paper, const QUrl &image);
    Q_INVOKABLE QVariantMap paperSettings() const { return current.paper.toVariantMap(); }
    Q_INVOKABLE QString putText(int id, QPointF point, const QJsonObject &style);
    Q_INVOKABLE QString insertPicture(const QUrl &file, QPointF center);
    Q_INVOKABLE QString resizeSelection(qreal factor);
    Q_INVOKABLE void clearSelection();
    Q_INVOKABLE void deleteSelection();
    virtual bool canUndo() const { return history.canUndo(); }
    virtual bool canRedo() const { return history.canRedo(); }
    Q_INVOKABLE virtual void undo();
    Q_INVOKABLE virtual void redo();
    QSizeF pixelDensity() const;
    const Page &sheet() const { return current; }
    void loadPage(Page page, bool storedIds = false);

signals:
    void pixelDensityChanged();
    void toolChanged();
    void guideChanged();
    void widthChangedMm();
    void inkColorChanged();
    void selectionChanged();
    void lassoModeChanged();
    void segmentEraserChanged();
    void historyChanged();
    void edited();
    void editApplied(const QMap<int, Stroke> &before, const QMap<int, Stroke> &after);
    void textRequested(int id, QPointF point, const QJsonObject &style);
    void pageLoaded(bool storedIds);
    void recordingChanged();

protected:
    void setMetadata(QByteArray metadata) { current.metadata = std::move(metadata); emit recordingChanged(); }
    bool writing() const { return active != None; }
    void finishStroke();
    Presets presets;
    virtual bool editable() const { return true; }
    virtual bool hasStrokeHistory(int) const { return false; }
    void useSpacedIds() { current.packedCount = 0; }
    virtual QString record(const PageEdit &edit) { history.commit(edit); return {}; }
    void replayEdit(const PageEdit &edit, bool reverse);
    void itemChange(ItemChange change, const ItemChangeData &data) override;
    bool eventFilter(QObject *watched, QEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseUngrabEvent() override;
    QSGNode *updatePaintNode(QSGNode *old, UpdatePaintNodeData *) override;

private:
    static constexpr qreal eraserRadius = 8;
    static constexpr int cacheThreshold = 128;
    static constexpr int idStride = Page::idStride;

    class BaseLayer;
    BaseLayer *baseLayer;
    Stencil *stencil = nullptr;
    LaserTrail *laser = nullptr;
    void refreshLayer();
    void cacheInk();
    void scheduleCache();
    void refreshPaper();
    void invalidate(int id);
    QSGNode *syncPage(QSGNode *old, bool behind);

    enum Input { None, Mouse, Tablet };

    void rebuildCursors();
    void updateCursor();
    void setInput(Input source);
    void begin(Input source, QPointF point, qreal pressure, quint64 timestamp, bool eraserTip = false);
    void move(QPointF point, qreal pressure, quint64 timestamp);
    void eraseTo(QPointF point);
    void settleTip(QPointF point);
    void finish(QPointF point, qreal pressure = 0.5, quint64 timestamp = 0);
    void cancel();
    void apply(const PageEdit &edit, bool reverse);
    QString commit(PageEdit edit);
    void dragSelection(QPointF point);
    void finishSelection(QPointF point);
    QString putObject(int id, Stroke stroke);
    void drawShape(QPointF point);
    bool shapeTool() const { return selected >= Line && selected <= Ellipse; }
    Tool preset() const { return selected > Select ? Pen : selected; }

    Tool selected = Calligraphy;
    QSet<int> selection, rebuild;
    bool lassoMode = false;
    QPolygonF lasso;
    QRectF box;
    QPointF anchor, drag;
    bool moving = false;
    bool erasing = false, segmentEraser = false;
    Input active = None;
    QCursor tipCursor, eraserCursor;
    QPointer<const QPointingDevice> stylus;
    bool hasPressure = false;
    QPointF previous;
    qreal previousPressure = 0;
    quint64 previousTime = 0;
    QTimer settleTimer;
    int nextId = 0;
    PageEdit pending;
    EditHistory history;
    Page current;
    bool replaced = false;
    QSet<int> dirty;
    QPointer<QQuickWindow> host;
};
