#include "core/Smudge.h"

#include <QLineF>
#include <QtMath>

Smudge::Smudge(const QImage &layer, qreal size, qreal strength, const QPointF &start)
    : m_image(layer.copy()), m_side(qBound(2, qRound(size), 300)),
      m_strength(qBound(0.0, strength, 1.0)), m_last(start)
{
    m_carried = m_image.copy(patchRect(start));
}

QRect Smudge::patchRect(const QPointF &pos) const
{
    return QRect(qFloor(pos.x()) - m_side / 2, qFloor(pos.y()) - m_side / 2, m_side, m_side);
}

QRect Smudge::moveTo(const QPointF &pos)
{
    const qreal spacing = qMax(1.0, m_side * 0.08);
    const qreal length = QLineF(m_last, pos).length();
    const int steps = int(length / spacing);
    QRect dirty;
    const QPointF from = m_last;
    for (int i = 1; i <= steps; ++i) {
        m_last = from + (pos - from) * (i * spacing / length);
        dirty |= dab(m_last);
    }
    m_bounds |= dirty;
    return dirty;
}

QRect Smudge::dab(const QPointF &pos)
{
    const QRect patch = patchRect(pos);
    const QRect area = patch & m_image.rect();
    const qreal radius = m_side / 2.0;
    for (int y = area.top(); y <= area.bottom(); ++y) {
        QRgb *line = reinterpret_cast<QRgb *>(m_image.scanLine(y));
        QRgb *carried = reinterpret_cast<QRgb *>(m_carried.scanLine(y - patch.top()));
        for (int x = area.left(); x <= area.right(); ++x) {
            const qreal dx = x - patch.left() + 0.5 - radius;
            const qreal dy = y - patch.top() + 0.5 - radius;
            const qreal d = std::sqrt(dx * dx + dy * dy) / radius;
            if (d >= 1.0)
                continue;
            const int w = qRound(256 * m_strength * qMin(1.0, (1.0 - d) * 2.0));
            QRgb &source = carried[x - patch.left()];
            const QRgb under = line[x];
            auto mix = [w](int a, int b) { return (a * (256 - w) + b * w) >> 8; };
            line[x] = qRgba(mix(qRed(under), qRed(source)), mix(qGreen(under), qGreen(source)),
                            mix(qBlue(under), qBlue(source)), mix(qAlpha(under), qAlpha(source)));
            source = line[x]; // a ponta leva a mistura adiante
        }
    }
    return area;
}
