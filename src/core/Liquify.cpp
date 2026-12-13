#include "core/Liquify.h"

#include <QtMath>

#include <algorithm>
#include <cmath>

Liquify::Liquify(const QImage &source)
    : m_source(source.convertToFormat(QImage::Format_ARGB32_Premultiplied))
    , m_result(m_source)
    , m_columns(m_source.width() / Cell + 2)
    , m_rows(m_source.height() / Cell + 2)
    , m_offsets(m_columns * m_rows)
{
}

void Liquify::reset()
{
    m_offsets.fill(QPointF());
    m_result = m_source;
    m_changed = false;
}

QPointF Liquify::offsetAt(qreal x, qreal y) const
{
    const qreal gx = qBound<qreal>(0, x / Cell, m_columns - 1.001);
    const qreal gy = qBound<qreal>(0, y / Cell, m_rows - 1.001);
    const int ix = int(gx);
    const int iy = int(gy);
    const qreal fx = gx - ix;
    const qreal fy = gy - iy;
    const QPointF *row = m_offsets.constData() + iy * m_columns + ix;
    const QPointF top = row[0] * (1 - fx) + row[1] * fx;
    const QPointF bottom = row[m_columns] * (1 - fx) + row[m_columns + 1] * fx;
    return top * (1 - fy) + bottom * fy;
}

QRect Liquify::apply(Mode mode, const QPointF &from, const QPointF &to, qreal radius,
                     qreal strength)
{
    if (m_source.isNull() || radius < 1 || strength <= 0)
        return QRect();
    strength = qMin<qreal>(strength, 1);
    // Arrastes longos viram vários passos curtos, para não rasgar o desenho.
    const QPointF motion = to - from;
    const int steps = mode == Mode::Push
        ? qMax(1, qCeil(std::hypot(motion.x(), motion.y()) / (radius / 8)))
        : 1;
    QRect dirty;
    for (int i = 1; i <= steps; ++i)
        dirty |= dab(mode, from + motion * (qreal(i) / steps), motion / steps, radius, strength);
    render(dirty);
    return dirty;
}

QRect Liquify::dab(Mode mode, const QPointF &center, const QPointF &motion, qreal radius,
                   qreal strength)
{
    if (mode == Mode::Push && motion.isNull())
        return QRect();
    const int left = qMax(0, qFloor((center.x() - radius) / Cell));
    const int top = qMax(0, qFloor((center.y() - radius) / Cell));
    const int right = qMin(m_columns - 1, qCeil((center.x() + radius) / Cell));
    const int bottom = qMin(m_rows - 1, qCeil((center.y() + radius) / Cell));
    if (left > right || top > bottom)
        return QRect();

    // Calcula tudo antes de gravar: cada ponto lê os deslocamentos anteriores.
    QVector<QPointF> updated;
    updated.reserve((right - left + 1) * (bottom - top + 1));
    for (int gy = top; gy <= bottom; ++gy) {
        for (int gx = left; gx <= right; ++gx) {
            const QPointF point(gx * Cell, gy * Cell);
            const QPointF current = m_offsets.at(gy * m_columns + gx);
            const QPointF rel = point - center;
            const qreal distance = std::hypot(rel.x(), rel.y()) / radius;
            if (distance >= 1) {
                updated.append(current);
                continue;
            }
            const qreal falloff = std::pow(1 - distance * distance, 2);
            const qreal weight = falloff * strength;
            if (mode == Mode::Restore) {
                updated.append(current * (1 - weight * 0.35));
                continue;
            }
            QPointF step;
            switch (mode) {
            case Mode::Push: step = -motion * weight; break;
            case Mode::Bloat: step = -rel * (weight * 0.08); break;
            case Mode::Pinch: step = rel * (weight * 0.08); break;
            default: {
                // Amostrar girado num sentido faz o desenho girar no outro.
                const qreal angle = (mode == Mode::TwirlRight ? -0.12 : 0.12) * weight;
                const qreal c = std::cos(angle);
                const qreal s = std::sin(angle);
                step = QPointF(rel.x() * c - rel.y() * s, rel.x() * s + rel.y() * c) - rel;
                break;
            }
            }
            updated.append(step + offsetAt(point.x() + step.x(), point.y() + step.y()));
        }
    }
    auto value = updated.constBegin();
    for (int gy = top; gy <= bottom; ++gy)
        for (int gx = left; gx <= right; ++gx)
            m_offsets[gy * m_columns + gx] = *value++;
    m_changed = true;
    return QRect(QPoint((left - 1) * Cell, (top - 1) * Cell),
                 QPoint((right + 1) * Cell, (bottom + 1) * Cell))
        & m_source.rect();
}

void Liquify::render(const QRect &area)
{
    if (area.isEmpty())
        return;
    const int width = m_source.width();
    const int height = m_source.height();
    auto pixel = [&](int x, int y) -> QRgb {
        if (x < 0 || y < 0 || x >= width || y >= height)
            return 0;
        return reinterpret_cast<const QRgb *>(m_source.constScanLine(y))[x];
    };
    for (int y = area.top(); y <= area.bottom(); ++y) {
        QRgb *line = reinterpret_cast<QRgb *>(m_result.scanLine(y));
        for (int x = area.left(); x <= area.right(); ++x) {
            const QPointF offset = offsetAt(x, y);
            const qreal sx = x + offset.x();
            const qreal sy = y + offset.y();
            const int ix = qFloor(sx);
            const int iy = qFloor(sy);
            const int fx = int((sx - ix) * 256);
            const int fy = int((sy - iy) * 256);
            const QRgb p00 = pixel(ix, iy);
            const QRgb p10 = pixel(ix + 1, iy);
            const QRgb p01 = pixel(ix, iy + 1);
            const QRgb p11 = pixel(ix + 1, iy + 1);
            auto mix = [&](int shift) {
                const int upper = int((p00 >> shift) & 0xff) * (256 - fx)
                    + int((p10 >> shift) & 0xff) * fx;
                const int lower = int((p01 >> shift) & 0xff) * (256 - fx)
                    + int((p11 >> shift) & 0xff) * fx;
                return QRgb((upper * (256 - fy) + lower * fy + 32768) >> 16) << shift;
            };
            line[x] = mix(0) | mix(8) | mix(16) | mix(24);
        }
    }
}
