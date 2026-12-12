#include "core/Brush.h"

#include "core/Document.h"

#include <QLineF>
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>
#include <QTransform>
#include <QtMath>

#include <cmath>

namespace {
BrushSettings normalizedBrushSettings(const BrushSettings &source)
{
    BrushSettings settings = source;
    settings.size = std::isfinite(source.size)
        ? qBound(qreal(1.0), source.size, qreal(500.0)) : qreal(12.0);
    settings.opacity = std::isfinite(source.opacity)
        ? qBound(qreal(0.0), source.opacity, qreal(1.0)) : qreal(1.0);
    settings.hardness = std::isfinite(source.hardness)
        ? qBound(qreal(0.0), source.hardness, qreal(1.0)) : qreal(0.8);
    settings.spacing = std::isfinite(source.spacing)
        ? qBound(qreal(5.0), source.spacing, qreal(300.0)) : qreal(8.0);
    settings.tipRotation = std::isfinite(source.tipRotation)
        ? qBound(qreal(0.0), source.tipRotation, qreal(359.0)) : qreal(0.0);

    const int shape = static_cast<int>(source.tipShape);
    if (shape < static_cast<int>(BrushTipShape::Round)
        || shape > static_cast<int>(BrushTipShape::Diamond)) {
        settings.tipShape = BrushTipShape::Round;
    }
    return settings;
}

} // namespace

QPainterPath brushTipPath(BrushTipShape shape, qreal diameter)
{
    const qreal radius = qMax(0.5, diameter / 2.0);
    QPainterPath path;
    switch (shape) {
    case BrushTipShape::Square:
        path.addRect(QRectF(-radius, -radius, radius * 2, radius * 2));
        break;
    case BrushTipShape::Diamond:
        path.moveTo(0, -radius);
        path.lineTo(radius, 0);
        path.lineTo(0, radius);
        path.lineTo(-radius, 0);
        path.closeSubpath();
        break;
    case BrushTipShape::Round:
    default:
        path.addEllipse(QRectF(-radius, -radius, radius * 2, radius * 2));
        break;
    }
    return path;
}

Stroke::Stroke(const QSize &canvas, const BrushSettings &settings, const QColor &color)
    : m_settings(normalizedBrushSettings(settings)),
      m_color(color),
      m_buffer(Document::blankImage(canvas))
{
    m_color.setAlpha(255);
}

QRect Stroke::addPoint(const QPointF &pos, qreal pressure)
{
    pressure = qBound(0.0, pressure, 1.0);
    QRect dirty;
    if (!m_started) {
        m_started = true;
        dirty = dab(pos, pressure);
    } else {
        // Carimbos a distância regular, mesmo entre eventos distantes.
        const qreal spacing = qMax(0.5, m_settings.size * m_settings.spacing / 100.0);
        const qreal length = QLineF(m_last, pos).length();
        qreal at = spacing - m_carry;
        for (; at <= length; at += spacing) {
            const qreal t = at / length;
            dirty |= dab(m_last + (pos - m_last) * t,
                         m_lastPressure + (pressure - m_lastPressure) * t);
        }
        m_carry = length - (at - spacing);
    }
    m_last = pos;
    m_lastPressure = pressure;
    m_bounds |= dirty;
    return dirty;
}

QRect Stroke::dab(const QPointF &pos, qreal pressure)
{
    const qreal scale = m_settings.pressureSize ? qMax(0.05, pressure) : 1.0;
    const qreal radius = qMax(0.5, m_settings.size * scale / 2.0);
    const qreal extent = m_settings.tipShape == BrushTipShape::Round
        ? radius : radius * qSqrt(2.0);

    QPainter painter(&m_buffer);
    painter.setRenderHint(QPainter::Antialiasing, m_settings.antialias);
    painter.setPen(Qt::NoPen);

    auto paintAt = [&](const QPointF &center) {
        QPainterPath path = brushTipPath(m_settings.tipShape, radius * 2.0);
        QTransform transform;
        transform.translate(center.x(), center.y());
        transform.rotate(m_settings.tipRotation);
        path = transform.map(path);

        if (!m_settings.antialias || m_settings.hardness >= 0.99) {
            painter.fillPath(path, m_color);
        } else {
            QRadialGradient gradient(center, extent);
            QColor transparent = m_color;
            transparent.setAlpha(0);
            gradient.setColorAt(0.0, m_color);
            gradient.setColorAt(m_settings.hardness, m_color);
            gradient.setColorAt(1.0, transparent);
            painter.fillPath(path, gradient);
        }

        return QRectF(center.x() - extent, center.y() - extent,
                      extent * 2, extent * 2)
                   .toAlignedRect().adjusted(-1, -1, 1, 1) & m_buffer.rect();
    };

    QRect dirty = paintAt(pos);
    if (m_settings.mirror) {
        const QPointF mirrored(m_buffer.width() - pos.x(), pos.y());
        if (qAbs(mirrored.x() - pos.x()) > 0.001)
            dirty |= paintAt(mirrored);
    }
    return dirty;
}
