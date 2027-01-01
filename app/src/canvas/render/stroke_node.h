#pragma once

#include <QSGNode>

class QQuickWindow;
struct Stroke;

class StrokeNode : public QSGNode {
public:
    void sync(const Stroke &stroke, QQuickWindow *window, const QRectF &pageRect, bool writing,
              const QPointF *contact = nullptr);
    void previewMove(const QMatrix4x4 &matrix);

private:
    qsizetype settled = 0;
};
