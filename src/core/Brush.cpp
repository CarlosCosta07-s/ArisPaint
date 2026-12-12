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
    settings.scatterAmount = std::isfinite(source.scatterAmount)
        ? qBound(qreal(0.0), source.scatterAmount, qreal(100.0)) : qreal(0.0);
    settings.scatterCount = qBound(1, source.scatterCount, 16);
    settings.tipRotation = std::isfinite(source.tipRotation)
        ? qBound(qreal(0.0), source.tipRotation, qreal(359.0)) : qreal(0.0);

    if (!source.customTip.isNull()
        && (source.customTip.width() > 256 || source.customTip.height() > 256
            || source.customTip.width() * source.customTip.height() > 65536)) {
        settings.customTip = QImage();
    }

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

QImage tintBrushTipImage(const QImage &alphaMask, const QColor &color)
{
    if (alphaMask.isNull() || alphaMask.width() > 256 || alphaMask.height() > 256
        || alphaMask.width() * alphaMask.height() > 65536) {
        return {};
    }

    const QImage source = alphaMask.convertToFormat(QImage::Format_ARGB32);
    QImage tinted(source.size(), QImage::Format_ARGB32_Premultiplied);
    if (tinted.isNull())
        return {};

    const int colorAlpha = color.alpha();
    for (int y = 0; y < source.height(); ++y) {
        const QRgb *src = reinterpret_cast<const QRgb *>(source.constScanLine(y));
        QRgb *dst = reinterpret_cast<QRgb *>(tinted.scanLine(y));
        for (int x = 0; x < source.width(); ++x) {
            const int alpha = qAlpha(src[x]) * colorAlpha / 255;
            dst[x] = qPremultiply(qRgba(color.red(), color.green(), color.blue(), alpha));
        }
    }
    return tinted;
}

Stroke::Stroke(const QSize &canvas, const BrushSettings &settings, const QColor &color)
    : m_settings(normalizedBrushSettings(settings)),
      m_color(color),
      m_buffer(Document::blankImage(canvas))
{
    m_color.setAlpha(255);
    m_customTip = tintBrushTipImage(m_settings.customTip, m_color);
}

QRect Stroke::addPoint(const QPointF &pos, qreal pressure)
{
    pressure = qBound(0.0, pressure, 1.0);
    QRect dirty;
    if (!m_started) {
        m_started = true;
        const quint32 xSeed = static_cast<quint32>(qRound64(pos.x() * 1024.0));
        const quint32 ySeed = static_cast<quint32>(qRound64(pos.y() * 1024.0));
        const quint32 sizeSeed = static_cast<quint32>(qRound64(m_settings.size * 4096.0));
        m_randomState = xSeed ^ (ySeed * 0x85ebca6bU)
            ^ (sizeSeed * 0xc2b2ae35U) ^ 0x9e3779b9U;
        if (m_randomState == 0)
            m_randomState = 0x9e3779b9U;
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

quint32 Stroke::nextRandom()
{
    // Xorshift32: deterministic and inexpensive; each Stroke owns its sequence.
    m_randomState ^= m_randomState << 13;
    m_randomState ^= m_randomState >> 17;
    m_randomState ^= m_randomState << 5;
    return m_randomState;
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
        if (!m_customTip.isNull()) {
            const qreal scaleToSize = (radius * 2.0) / qMax(m_customTip.width(), m_customTip.height());
            const qreal width = m_customTip.width() * scaleToSize;
            const qreal height = m_customTip.height() * scaleToSize;
            const qreal halfWidth = width / 2.0;
            const qreal halfHeight = height / 2.0;
            const qreal radians = qDegreesToRadians(m_settings.tipRotation);
            const qreal extentX = qAbs(qCos(radians)) * halfWidth
                + qAbs(qSin(radians)) * halfHeight;
            const qreal extentY = qAbs(qSin(radians)) * halfWidth
                + qAbs(qCos(radians)) * halfHeight;

            painter.save();
            painter.translate(center);
            painter.rotate(m_settings.tipRotation);
            painter.setRenderHint(QPainter::SmoothPixmapTransform, m_settings.antialias);
            painter.drawImage(QRectF(-halfWidth, -halfHeight, width, height), m_customTip);
            painter.restore();

            return QRectF(center.x() - extentX, center.y() - extentY,
                          extentX * 2.0, extentY * 2.0)
                .toAlignedRect().adjusted(-1, -1, 1, 1) & m_buffer.rect();
        }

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

    QRect dirty;
    const qreal maxScatter = m_settings.size * scale
        * m_settings.scatterAmount / 100.0;
    constexpr qreal TwoPi = 6.28318530717958647692;
    const int stampCount = maxScatter > 0.0 ? m_settings.scatterCount : 1;
    for (int stamp = 0; stamp < stampCount; ++stamp) {
        QPointF center = pos;
        if (stamp > 0 && maxScatter > 0.0) {
            const qreal angle = (nextRandom() / qreal(4294967295.0)) * TwoPi;
            const qreal distance = std::sqrt(nextRandom() / qreal(4294967295.0))
                * maxScatter;
            center += QPointF(std::cos(angle) * distance,
                              std::sin(angle) * distance);
        }

        dirty |= paintAt(center);
        if (m_settings.mirror) {
            const QPointF mirrored(m_buffer.width() - center.x(), center.y());
            if (qAbs(mirrored.x() - center.x()) > 0.001)
                dirty |= paintAt(mirrored);
        }
    }
    return dirty;
}
