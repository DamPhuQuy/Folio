#pragma once

#include "page/editing/history.h"
#include "page/page.h"

#include <QCursor>
#include <QQuickItem>
#include <QQuickTextDocument>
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
    Q_PROPERTY(qreal documentUnit READ documentUnit CONSTANT)
    Q_PROPERTY(bool canvasMode READ isCanvas NOTIFY canvasModeChanged)
    Q_PROPERTY(bool writing READ writing NOTIFY writingChanged)
    Q_PROPERTY(bool adaptivePaper READ adaptivePaper WRITE setAdaptivePaper NOTIFY adaptivePaperChanged)
    Q_PROPERTY(QVariantMap writingOptions READ writingOptions WRITE setWritingOptions NOTIFY writingOptionsChanged)
    Q_PROPERTY(QStringList quickColors READ quickColors NOTIFY quickColorsChanged)
    Q_PROPERTY(QSizeF pixelDensity READ pixelDensity NOTIFY pixelDensityChanged)
    Q_PROPERTY(int guide READ guide NOTIFY guideChanged)
    Q_PROPERTY(qreal widthMm READ widthMm WRITE setWidthMm NOTIFY widthChangedMm)
    Q_PROPERTY(QColor inkColor READ inkColor WRITE setInkColor NOTIFY inkColorChanged)
    Q_PROPERTY(QRectF selectionRect READ selectionRect NOTIFY selectionChanged)
    Q_PROPERTY(bool canRotate READ canRotate NOTIFY selectionChanged)
    Q_PROPERTY(bool rotating READ rotating NOTIFY writingChanged)
    Q_PROPERTY(qreal selectionAngle READ selectionAngle NOTIFY selectionChanged)
    Q_PROPERTY(bool angleFits READ angleFits NOTIFY selectionChanged)
    Q_PROPERTY(bool lassoMode MEMBER lassoMode WRITE setLassoMode NOTIFY lassoModeChanged)
    Q_PROPERTY(bool segmentEraser MEMBER segmentEraser WRITE setSegmentEraser NOTIFY segmentEraserChanged)
    Q_PROPERTY(QList<QPointF> lassoPoints READ lassoPoints NOTIFY selectionChanged)
    Q_PROPERTY(bool hasSelection READ hasSelection NOTIFY selectionChanged)
    Q_PROPERTY(bool selectionLocked READ selectionLocked NOTIFY selectionChanged)
    Q_PROPERTY(bool canGroup READ canGroup NOTIFY selectionChanged)
    Q_PROPERTY(bool canUngroup READ canUngroup NOTIFY selectionChanged)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY historyChanged)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY historyChanged)

public:
    enum Tool { Calligraphy, Pen, Eraser, Highlighter, Select, Line, Arrow, Rectangle, Ellipse, Text, Laser };
    Q_ENUM(Tool)
    struct Presets {
        qreal widths[Select + 1] = {0.6, 0.6, 4.0, 4.0, 0.6};
        QColor colors[Select + 1] = {{}, {}, {}, QColor(0xff, 0xe6, 0x00), {}};
    };
    enum Guide { NoGuide, Ruler, Protractor };
    Q_ENUM(Guide)

    explicit Canvas(QQuickItem *parent = nullptr);
    static void configureSurface();
    bool isCanvas() const { return current.isCanvas(); }
    QRectF boundingRect() const override { return isCanvas() ? canvasArea : QQuickItem::boundingRect(); }
    bool contains(const QPointF &point) const override
    {
        return isCanvas() ? canvasArea.contains(point) : QQuickItem::contains(point);
    }
    Q_INVOKABLE QRectF contentBounds() const { return current.contentBounds(); }
    Q_INVOKABLE QList<QRectF> findText(const QString &query) const;
    bool writing() const { return active != None; }
    bool adaptivePaper() const { return adaptive; }
    void setAdaptivePaper(bool enabled);
    QVariantMap writingOptions() const { return options; }
    void setWritingOptions(const QVariantMap &values);
    QStringList quickColors() const;
    void setSegmentEraser(bool enabled);
    void setLassoMode(bool enabled);
    Q_INVOKABLE void applyTools(const QVariantMap &values);
    Q_INVOKABLE QVariantMap toolState() const;
    Q_INVOKABLE int lastPen() const { return previousPen; }
    int otherPen() const { return alternatePen; }
    Q_INVOKABLE void clearTrial();
    Q_INVOKABLE void finishStroke();
    int tool() const { return buttonTool == EraseInk ? Eraser : buttonTool == Loop ? Select : selected; }
    void setTool(int tool);
    int guide() const;
    Q_INVOKABLE void setGuide(int kind, QPointF center);
    Q_INVOKABLE void turnGuide(int degrees);
    qreal widthMm() const { return presets.widths[preset()]; }
    void setWidthMm(qreal mm);
    QColor inkColor() const;
    void setInkColor(QColor color);
    QRectF selectionRect() const { return box.translated(drag); }
    bool canRotate() const;
    bool rotating() const { return active == Rotation; }
    qreal selectionAngle() const { return angle; }
    bool angleFits() const { return fits; }
    Q_INVOKABLE bool beginRotation();
    Q_INVOKABLE void previewRotation(qreal degrees, bool snap);
    Q_INVOKABLE QString rotateSelection(qreal degrees);
    Q_INVOKABLE void cancelTransform();
    const QList<QPointF> &lassoPoints() const { return lasso; }
    bool hasSelection() const { return !selection.isEmpty(); }
    bool selectionLocked() const;
    bool canGroup() const;
    bool canUngroup() const;
    Q_INVOKABLE QString groupSelection(bool group);
    Q_INVOKABLE QString lockSelection(bool locked);
    Q_INVOKABLE QString setPaper(const QJsonObject &paper, const QUrl &image);
    Q_INVOKABLE QVariantMap paperSettings() const { return current.paper.toVariantMap(); }
    qreal documentUnit() const { return pageScale; }
    Q_INVOKABLE QFont editorFont(const QJsonObject &style) const;
    Q_INVOKABLE void setEditorSpacing(QQuickTextDocument *document, qreal size) const;
    Q_INVOKABLE void previewText(int id);
    Q_INVOKABLE QString textIssue(QJsonObject style, qreal left) const;
    Q_INVOKABLE QString putText(int id, QPointF point, const QJsonObject &style);
    Q_INVOKABLE QString insertPicture(const QUrl &file, QPointF center);
    Q_INVOKABLE QString resizeSelection(qreal factor);
    Q_INVOKABLE void clearSelection();
    Q_INVOKABLE bool deleteSelection();
    virtual bool canUndo() const { return history.canUndo(); }
    virtual bool canRedo() const { return history.canRedo(); }
    Q_INVOKABLE virtual void undo();
    Q_INVOKABLE virtual void redo();
    QSizeF pixelDensity() const;
    const Page &sheet() const { return current; }
    void loadPage(Page page, bool storedIds = false, bool pressed = false);

signals:
    void canvasModeChanged();
    void writingChanged();
    void adaptivePaperChanged();
    void writingOptionsChanged();
    void quickColorsChanged();
    void toolsEdited();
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
    void penButton(int number, bool pressed);
    void panRequested(QPointF delta);
    void pageLoaded(bool storedIds);

protected:
    const QSet<int> &selectedIds() const { return selection; }
    QMap<int, Stroke> selectedStrokes() const;
    int lastId() const { return nextId; }
    QString makePicture(const QUrl &file, QPointF center, Stroke &picture) const;
    QString insertSelection(const PageEdit &edit);
    Presets presets;
    virtual bool editable() const { return true; }
    virtual bool hasStrokeHistory(int) const { return false; }
    void useSpacedIds() { current.packedCount = 0; }
    virtual QString record(const PageEdit &edit);
    virtual QString objectIssue(const PageEdit &) const { return {}; }
    void applyHistoryEdit(const PageEdit &edit, bool reverse);
    void itemChange(ItemChange change, const ItemChangeData &data) override;
    bool eventFilter(QObject *watched, QEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseUngrabEvent() override;
    QSGNode *updatePaintNode(QSGNode *old, UpdatePaintNodeData *) override;

private:
    static constexpr int cacheThreshold = 128;
    static constexpr int idStride = Page::idStride;

    class PaperLayer;
    class BaseLayer;
    class InkTile;
    PaperLayer *paperLayer = nullptr;
    BaseLayer *baseLayer;
    Stencil *stencil = nullptr;
    LaserTrail *laser = nullptr;
    void refreshLayer();
    void cacheInk();
    void scheduleCache();
    void refreshPaper();
    void invalidate(int id);
    QSGNode *syncPage(QSGNode *old, bool behind, InkTile *tile = nullptr);

    enum Input { None, Mouse, Tablet, Rotation };

    void rebuildCursors();
    void updateCursor();
    void changeToolField(QString key, QVariant value);
    void watchStylus(const QPointingDevice *device);
    void handleButton(Qt::MouseButton key, bool pressed, bool tipDown);
    void applyButton();
    void resetButtons();
    void applyDeferred();
    static QString toolKey(Tool tool);
    Tool nextTool() const;
    void setInput(Input source);
    void begin(Input source, QPointF point, qreal pressure, quint64 timestamp, bool eraserTip = false);
    void move(QPointF point, qreal pressure, quint64 timestamp);
    void eraseTo(QPointF point);
    void settleTip(QPointF point);
    void markTipDirty(bool motion = false);
    void finish(QPointF point, qreal pressure = 0.5, quint64 timestamp = 0);
    void cancel();
    void apply(const PageEdit &edit, bool reverse);
    QString commit(PageEdit edit);
    void dragSelection(QPointF point);
    void finishSelection(QPointF point);
    void expandSelection();
    QString replaceSelection(QMap<int, Stroke> replacements);
    QTransform selectionTransform() const;
    QString putObject(int id, Stroke stroke, int container = 0);
    int containerAt(QPointF point) const;
    void requestText(QPointF point);
    void bindArrow(Stroke &stroke);
    void disconnectNodes(PageEdit &edit, const QSet<int> &nodes) const;
    void updateConnections(QMap<int, Stroke> &replacements) const;
    void previewConnections();
    void clearPreview();
    void drawShape(QPointF point);
    bool shapeTool() const { return selected >= Line && selected <= Ellipse; }
    Tool preset() const { return tool() > Select ? Pen : Tool(tool()); }

    Tool selected = Calligraphy;
    Tool previousPen = Calligraphy, alternatePen = Pen;
    enum ButtonTool { Normal, EraseInk, Loop, Pan };
    ButtonTool buttonTool = Normal, requestedButtonTool = Normal;
    Qt::MouseButtons heldButtons;
    Qt::MouseButton activeButton = Qt::NoButton;
    bool toggled = false;
    bool spaceHeld = false, panning = false;
    QSet<int> selection, rebuild;
    QMap<int, Stroke> arrowPreview;
    bool lassoMode = false;
    QPolygonF lasso;
    QRectF box;
    QPointF anchor, drag;
    bool moving = false;
    qreal angle = 0;
    bool fits = true;
    bool erasing = false, segmentEraser = false;
    Input active = None;
    struct CursorStyle {
        QString style;
        QColor color;
        qreal radius = 0, dpr = 0;
        int line = 0;
        bool contrast = false;
        bool operator==(const CursorStyle &) const = default;
    };
    struct ToolCursor {
        CursorStyle style;
        QCursor image;
        bool hover = true, contact = true;
    };
    ToolCursor mouseCursor, penCursor, eraserCursor;
    bool tabletHover = false, eraserHover = false;
    QVariantMap options, deferredTools;
    std::optional<QVariantMap> deferredOptions;
    std::optional<bool> deferredAdaptive;
    bool deferredEdit = false, adaptive = false, darkPaper = false;
    PenProfile profiles[Highlighter + 1];
    qreal highlighterOpacity = 0.24;
    QPointer<const QPointingDevice> stylus;
    QMetaObject::Connection stylusLost;
    bool hasPressure = false;
    QPointF previous;
    qreal previousPressure = 0;
    quint64 previousTime = 0;
    QTimer settleTimer, pendingFrame;
    enum PendingTip { NoTip, FreshTip, MovingTip, ScheduledTip } pendingTip = NoTip;
    enum TipFrame { Idle, Submitting, Requested } tipFrame = Idle;
    int nextId = 0;
    int editingText = 0;
    PageEdit pending;
    EditHistory history;
    Page current;
    bool replaced = false;
    QSet<int> dirty;
    QPointer<QQuickWindow> host;
};
