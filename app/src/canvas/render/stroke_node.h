#pragma once

#include <QSGNode>

class QQuickWindow;
struct Stroke;

class StrokeNode : public QSGNode {
public:
    void sync(const Stroke &stroke, QQuickWindow *window, const QRectF &pageRect, bool writing);
    void previewMove(const QMatrix4x4 &matrix);

private:
    qsizetype settled = 0;
    int settledVertices = 0;
};
