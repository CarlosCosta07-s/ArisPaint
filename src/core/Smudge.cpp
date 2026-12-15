#include "core/Smudge.h"

#include <QLineF>
#include <QPainter>
#include <QtMath>

#include <cmath>

Smudge::Smudge(const QImage &layer, qreal size, qreal strength, const QPointF &start)
    : m_image(layer.convertToFormat(QImage::Format_ARGB32_Premultiplied)),
      m_side(qBound(2, qRound(size), 300)),
      m_strength(qBound(0.0, strength, 1.0)),
      m_lastInput(start)
{
    // Mantém a área carregada sempre do tamanho da ponta, mesmo junto às bordas.
    // As regiões fora da camada ficam transparentes, sem alterar o alinhamento local.
    m_carried = QImage(m_side, m_side, QImage::Format_ARGB32_Premultiplied);
    m_carried.fill(Qt::transparent);
    const QRect sourceArea = patchRect(start) & m_image.rect();
    if (!sourceArea.isEmpty()) {
        const QPoint destination = sourceArea.topLeft() - patchRect(start).topLeft();
        QPainter painter(&m_carried);
        painter.drawImage(destination, m_image, sourceArea);
    }
}

QRect Smudge::patchRect(const QPointF &pos) const
{
    return QRect(qFloor(pos.x()) - m_side / 2, qFloor(pos.y()) - m_side / 2,
                 m_side, m_side);
}

QRect Smudge::moveTo(const QPointF &pos)
{
    if (!std::isfinite(pos.x()) || !std::isfinite(pos.y()))
        return {};

    const qreal spacing = qMax(qreal(1.0), m_side * 0.08);
    const QPointF from = m_lastInput;
    const QPointF delta = pos - from;
    const qreal length = std::hypot(delta.x(), delta.y());
    QRect dirty;

    if (std::isfinite(length) && length > 0.0001) {
        qreal distanceToNextDab = spacing - m_distanceSinceDab;
        if (distanceToNextDab <= 0.0001)
            distanceToNextDab = spacing;

        for (qreal distance = distanceToNextDab;
             distance <= length + 0.0001; distance += spacing) {
            const qreal t = qBound(qreal(0.0), distance / length, qreal(1.0));
            dirty |= dab(from + delta * t);
        }

        m_distanceSinceDab = std::fmod(m_distanceSinceDab + length, spacing);
        if (m_distanceSinceDab < 0.0001
            || spacing - m_distanceSinceDab < 0.0001)
            m_distanceSinceDab = 0.0;
    }

    // Mantém todos os pontos recebidos, inclusive os que ainda não alcançaram
    // o espaçamento de um novo carimbo. Isso preserva curvas e mudanças de direção.
    m_lastInput = pos;
    m_bounds |= dirty;
    return dirty;
}

QRect Smudge::dab(const QPointF &pos)
{
    const QRect patch = patchRect(pos);
    const QRect area = patch & m_image.rect();
    const qreal radius = m_side / 2.0;
    if (area.isEmpty() || m_carried.size() != QSize(m_side, m_side))
        return {};

    for (int y = area.top(); y <= area.bottom(); ++y) {
        QRgb *line = reinterpret_cast<QRgb *>(m_image.scanLine(y));
        const QRgb *carried = reinterpret_cast<const QRgb *>(
            m_carried.constScanLine(y - patch.top()));
        for (int x = area.left(); x <= area.right(); ++x) {
            const qreal dx = x - patch.left() + 0.5 - radius;
            const qreal dy = y - patch.top() + 0.5 - radius;
            const qreal d = std::sqrt(dx * dx + dy * dy) / radius;
            if (d >= 1.0)
                continue;
            const int w = qRound(256 * m_strength * qMin(1.0, (1.0 - d) * 2.0));
            QRgb &source = m_carried.scanLine(y - patch.top())
                ? reinterpret_cast<QRgb *>(m_carried.scanLine(y - patch.top()))[x - patch.left()]
                : *reinterpret_cast<QRgb *>(m_carried.scanLine(y - patch.top()));
            const QRgb under = line[x];
            auto mix = [w](int a, int b) { return (a * (256 - w) + b * w) >> 8; };
            line[x] = qRgba(mix(qRed(under), qRed(source)),
                            mix(qGreen(under), qGreen(source)),
                            mix(qBlue(under), qBlue(source)),
                            mix(qAlpha(under), qAlpha(source)));
            source = line[x]; // a ponta leva a mistura adiante
        }
    }
    return area;
}
