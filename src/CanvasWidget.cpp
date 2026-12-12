#include "arispaint/CanvasWidget.hpp"

#include <QBrush>
#include <QMouseEvent>
#include <QPainter>
#include <QPaintEvent>
#include <QPixmap>
#include <QRectF>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>
#include <utility>

namespace arispaint {

CanvasWidget::CanvasWidget(QWidget* parent)
    : QWidget(parent)
{
    setAttribute(Qt::WA_OpaquePaintEvent);
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    setMinimumSize(480, 320);
    newDocument(canvasSize_);
}

void CanvasWidget::newDocument(const QSize& size)
{
    const QSize safeSize(std::clamp(size.width(), 1, 16384),
                         std::clamp(size.height(), 1, 16384));
    canvasSize_ = safeSize;
    layers_.clear();

    PaintLayer layer;
    layer.name = tr("Camada 1");
    layer.image = QImage(canvasSize_, QImage::Format_ARGB32_Premultiplied);
    layer.image.fill(Qt::transparent);
    layers_.push_back(std::move(layer));

    activeLayer_ = 0;
    zoom_ = 1.0;
    pan_ = QPointF(0.0, 0.0);
    update();
    emit layersChanged();
}

void CanvasWidget::loadImage(const QImage& image)
{
    if (image.isNull()) {
        return;
    }

    canvasSize_ = image.size();
    layers_.clear();

    PaintLayer layer;
    layer.name = tr("Imagem importada");
    layer.image = image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    layers_.push_back(std::move(layer));

    activeLayer_ = 0;
    zoom_ = 1.0;
    pan_ = QPointF(0.0, 0.0);
    update();
    emit layersChanged();
}

const QVector<PaintLayer>& CanvasWidget::layers() const noexcept
{
    return layers_;
}

int CanvasWidget::activeLayerIndex() const noexcept
{
    return activeLayer_;
}

QImage CanvasWidget::compositeImage() const
{
    QImage result(canvasSize_, QImage::Format_ARGB32_Premultiplied);
    result.fill(Qt::transparent);

    QPainter painter(&result);
    for (const PaintLayer& layer : layers_) {
        if (layer.visible && !layer.image.isNull()) {
            painter.setOpacity(std::clamp(layer.opacity, 0.0, 1.0));
            painter.drawImage(QPoint(0, 0), layer.image);
        }
    }
    return result;
}

void CanvasWidget::setLayers(const QVector<PaintLayer>& layers, int activeLayer)
{
    if (layers.isEmpty()) {
        newDocument(canvasSize_);
        return;
    }

    const QSize requestedSize = layers.first().image.size();
    if (requestedSize.isEmpty() || requestedSize.width() > 16384
        || requestedSize.height() > 16384) {
        return;
    }

    canvasSize_ = requestedSize;
    layers_ = layers;
    for (PaintLayer& layer : layers_) {
        if (layer.image.size() != canvasSize_) {
            layer.image = layer.image.scaled(canvasSize_, Qt::IgnoreAspectRatio,
                                             Qt::SmoothTransformation);
        }
        layer.image = layer.image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
        layer.opacity = std::clamp(layer.opacity, 0.0, 1.0);
    }

    const int count = static_cast<int>(layers_.size());
    activeLayer_ = std::clamp(activeLayer, 0, count - 1);
    update();
    emit layersChanged();
}

void CanvasWidget::setLayerImage(int index, const QImage& image)
{
    const int count = static_cast<int>(layers_.size());
    if (index < 0 || index >= count || image.size() != canvasSize_) {
        return;
    }

    layers_[index].image = image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    update();
    emit layersChanged();
}

void CanvasWidget::setActiveLayer(int index)
{
    const int count = static_cast<int>(layers_.size());
    if (index < 0 || index >= count) {
        return;
    }
    activeLayer_ = index;
    update();
}

void CanvasWidget::addLayer()
{
    PaintLayer layer;
    layer.name = tr("Camada %1").arg(layers_.size() + 1);
    layer.image = QImage(canvasSize_, QImage::Format_ARGB32_Premultiplied);
    layer.image.fill(Qt::transparent);
    layers_.push_back(std::move(layer));
    activeLayer_ = static_cast<int>(layers_.size()) - 1;
    update();
    emit layersChanged();
}

void CanvasWidget::removeActiveLayer()
{
    const int count = static_cast<int>(layers_.size());
    if (count <= 1 || activeLayer_ < 0 || activeLayer_ >= count) {
        return;
    }

    layers_.removeAt(activeLayer_);
    activeLayer_ = std::clamp(activeLayer_, 0, static_cast<int>(layers_.size()) - 1);
    update();
    emit layersChanged();
}

void CanvasWidget::setLayerVisible(int index, bool visible)
{
    const int count = static_cast<int>(layers_.size());
    if (index < 0 || index >= count || layers_[index].visible == visible) {
        return;
    }
    layers_[index].visible = visible;
    update();
    emit layersChanged();
}

void CanvasWidget::setTool(Tool tool)
{
    tool_ = tool;
    setCursor(tool_ == Tool::Brush ? Qt::CrossCursor : Qt::PointingHandCursor);
}

void CanvasWidget::setBrushColor(const QColor& color)
{
    if (color.isValid()) {
        brushColor_ = color;
    }
}

void CanvasWidget::setBrushSize(int size)
{
    brushSize_ = std::clamp(size, 1, 256);
}

void CanvasWidget::setBrushOpacity(qreal opacity)
{
    brushOpacity_ = std::clamp(opacity, 0.01, 1.0);
}

QTransform CanvasWidget::viewTransform() const
{
    const QRectF viewport = QRectF(rect()).adjusted(36.0, 36.0, -36.0, -36.0);
    const qreal fitScale = std::min(
        viewport.width() / static_cast<qreal>(canvasSize_.width()),
        viewport.height() / static_cast<qreal>(canvasSize_.height()));
    const qreal scale = std::max(0.001, fitScale * zoom_);

    const QPointF origin = viewport.center()
        - QPointF(canvasSize_.width() * scale / 2.0,
                  canvasSize_.height() * scale / 2.0)
        + pan_;

    QTransform transform;
    transform.translate(origin.x(), origin.y());
    transform.scale(scale, scale);
    return transform;
}

QPointF CanvasWidget::toCanvasPoint(const QPointF& widgetPoint) const
{
    bool invertible = false;
    const QTransform inverse = viewTransform().inverted(&invertible);
    return invertible ? inverse.map(widgetPoint) : QPointF();
}

void CanvasWidget::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event);

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.fillRect(rect(), QColor(38, 40, 45));

    QPixmap checker(32, 32);
    checker.fill(QColor(242, 242, 242));
    {
        QPainter checkerPainter(&checker);
        checkerPainter.fillRect(0, 0, 16, 16, QColor(218, 220, 224));
        checkerPainter.fillRect(16, 16, 16, 16, QColor(218, 220, 224));
    }

    const QTransform transform = viewTransform();
    painter.setWorldTransform(transform);
    painter.fillRect(QRectF(QPointF(0, 0), QSizeF(canvasSize_)), QBrush(checker));
    painter.drawImage(QPoint(0, 0), compositeImage());

    const qreal scale = std::max(0.001, transform.m11());
    painter.setPen(QPen(QColor(15, 15, 15), 1.0 / scale));
    painter.setBrush(Qt::NoBrush);
    painter.drawRect(QRectF(0, 0, canvasSize_.width(), canvasSize_.height()));
}

void CanvasWidget::drawSegment(const QPointF& from, const QPointF& to, bool drawPoint)
{
    const int count = static_cast<int>(layers_.size());
    if (activeLayer_ < 0 || activeLayer_ >= count) {
        return;
    }

    QImage& target = layers_[activeLayer_].image;
    QPainter painter(&target);
    painter.setRenderHint(QPainter::Antialiasing, true);

    QColor color = tool_ == Tool::Brush ? brushColor_ : QColor(Qt::white);
    color.setAlphaF(brushOpacity_);
    if (tool_ == Tool::Eraser) {
        painter.setCompositionMode(QPainter::CompositionMode_DestinationOut);
    }

    const QPen pen(color, static_cast<qreal>(brushSize_), Qt::SolidLine,
                   Qt::RoundCap, Qt::RoundJoin);
    painter.setPen(pen);
    painter.setBrush(color);

    if (drawPoint) {
        const qreal radius = static_cast<qreal>(brushSize_) / 2.0;
        painter.drawEllipse(QRectF(from.x() - radius, from.y() - radius,
                                   radius * 2.0, radius * 2.0));
    } else {
        painter.drawLine(from, to);
    }
    update();
}

void CanvasWidget::mousePressEvent(QMouseEvent* event)
{
    if (event->button() == Qt::MiddleButton || event->button() == Qt::RightButton) {
        panning_ = true;
        lastWidgetPoint_ = event->position();
        setCursor(Qt::ClosedHandCursor);
        event->accept();
        return;
    }

    if (event->button() != Qt::LeftButton || layers_.isEmpty()) {
        QWidget::mousePressEvent(event);
        return;
    }

    drawing_ = true;
    beforeStroke_ = layers_[activeLayer_].image.copy();
    lastCanvasPoint_ = toCanvasPoint(event->position());
    drawSegment(lastCanvasPoint_, lastCanvasPoint_, true);
    event->accept();
}

void CanvasWidget::mouseMoveEvent(QMouseEvent* event)
{
    if (panning_) {
        pan_ += event->position() - lastWidgetPoint_;
        lastWidgetPoint_ = event->position();
        update();
        event->accept();
        return;
    }

    if (drawing_) {
        const QPointF current = toCanvasPoint(event->position());
        drawSegment(lastCanvasPoint_, current);
        lastCanvasPoint_ = current;
        event->accept();
        return;
    }

    QWidget::mouseMoveEvent(event);
}

void CanvasWidget::mouseReleaseEvent(QMouseEvent* event)
{
    if (panning_ && (event->button() == Qt::MiddleButton
                     || event->button() == Qt::RightButton)) {
        panning_ = false;
        setCursor(tool_ == Tool::Brush ? Qt::CrossCursor : Qt::PointingHandCursor);
        event->accept();
        return;
    }

    if (drawing_ && event->button() == Qt::LeftButton) {
        drawing_ = false;
        const int count = static_cast<int>(layers_.size());
        if (!beforeStroke_.isNull() && activeLayer_ >= 0 && activeLayer_ < count) {
            emit strokeCommitted(beforeStroke_, layers_[activeLayer_].image, activeLayer_);
        }
        beforeStroke_ = QImage();
        event->accept();
        return;
    }

    QWidget::mouseReleaseEvent(event);
}

void CanvasWidget::wheelEvent(QWheelEvent* event)
{
    const qreal steps = static_cast<qreal>(event->angleDelta().y()) / 120.0;
    zoom_ = std::clamp(zoom_ * std::pow(1.12, steps), 0.1, 8.0);
    update();
    event->accept();
}

} // namespace arispaint
