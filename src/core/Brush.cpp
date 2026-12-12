#include "core/Brush.h"

#include "core/Document.h"

#include <QLineF>
#include <QRadialGradient>
#include <QtMath>

Stroke::Stroke(const QSize &canvas, const BrushSettings &settings, const QColor &color)
    : m_settings(settings), m_color(color), m_buffer(Document::blankImage(canvas))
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
        const qreal spacing = qMax(0.5, m_settings.size * 0.08);
        const qreal length = QLineF(m_last, pos).length();
        qreal at = spacing - m_carry;
        for (; at <= length; at += spacing) {
            const qreal t = at / length;
            dirty |= dab(m_last + (pos - m_last) * t, m_lastPressure + (pressure - m_lastPressure) * t);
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
    const qreal radius = qMax(0.5, m_settings.size * scale / 2);

    QPainter p(&m_buffer);
    p.setRenderHint(QPainter::Antialiasing, m_settings.antialias);
    p.setPen(Qt::NoPen);

    auto paintAt = [&](const QPointF &c) {
        if (!m_settings.antialias) {
            const int side = qMax(1, qRound(radius * 2));
            const QRect square(qFloor(c.x() - side / 2.0 + 0.5), qFloor(c.y() - side / 2.0 + 0.5), side, side);
            p.fillRect(square, m_color);
            return square & m_buffer.rect();
        }
        if (m_settings.hardness >= 0.99) {
            p.setBrush(m_color);
        } else {
            QRadialGradient gradient(c, radius);
            QColor edge = m_color;
            edge.setAlpha(0);
            gradient.setColorAt(0, m_color);
            gradient.setColorAt(qMax(0.0, m_settings.hardness), m_color);
            gradient.setColorAt(1, edge);
            p.setBrush(gradient);
        }
        p.drawEllipse(c, radius, radius);
        return QRectF(c.x() - radius, c.y() - radius, radius * 2, radius * 2)
                   .toAlignedRect().adjusted(-1, -1, 1, 1) & m_buffer.rect();
    };

    QRect dirty = paintAt(pos);
    if (m_settings.mirror)
        dirty |= paintAt(QPointF(m_buffer.width() - pos.x(), pos.y()));
    return dirty;
}
