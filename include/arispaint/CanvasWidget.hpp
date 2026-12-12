#pragma once

#include <QColor>
#include <QImage>
#include <QPointF>
#include <QSize>
#include <QString>
#include <QTransform>
#include <QVector>
#include <QWidget>

class QMouseEvent;
class QPaintEvent;
class QWheelEvent;

namespace arispaint {

struct PaintLayer {
    QString name;
    QImage image;
    bool visible = true;
    qreal opacity = 1.0;
};

class CanvasWidget final : public QWidget {
    Q_OBJECT

public:
    enum class Tool { Brush, Eraser };

    explicit CanvasWidget(QWidget* parent = nullptr);

    void newDocument(const QSize& size);
    void loadImage(const QImage& image);

    [[nodiscard]] const QVector<PaintLayer>& layers() const noexcept;
    [[nodiscard]] int activeLayerIndex() const noexcept;
    [[nodiscard]] QImage compositeImage() const;

    void setLayers(const QVector<PaintLayer>& layers, int activeLayer = 0);
    void setLayerImage(int index, const QImage& image);
    void setActiveLayer(int index);
    void addLayer();
    void removeActiveLayer();
    void setLayerVisible(int index, bool visible);

    void setTool(Tool tool);
    void setBrushColor(const QColor& color);
    void setBrushSize(int size);
    void setBrushOpacity(qreal opacity);

signals:
    void strokeCommitted(const QImage& before, const QImage& after, int layerIndex);
    void layersChanged();

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;

private:
    [[nodiscard]] QTransform viewTransform() const;
    [[nodiscard]] QPointF toCanvasPoint(const QPointF& widgetPoint) const;
    void drawSegment(const QPointF& from, const QPointF& to, bool drawPoint = false);

    QSize canvasSize_ = QSize(1920, 1080);
    QVector<PaintLayer> layers_;
    int activeLayer_ = 0;
    Tool tool_ = Tool::Brush;
    QColor brushColor_ = QColor(32, 32, 32);
    int brushSize_ = 8;
    qreal brushOpacity_ = 1.0;
    qreal zoom_ = 1.0;
    QPointF pan_ = QPointF(0.0, 0.0);
    bool drawing_ = false;
    bool panning_ = false;
    QPointF lastCanvasPoint_;
    QPointF lastWidgetPoint_;
    QImage beforeStroke_;
};

} // namespace arispaint
