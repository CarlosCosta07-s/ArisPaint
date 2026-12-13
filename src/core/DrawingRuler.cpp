#include "core/DrawingRuler.h"

#include <QLineF>
#include <QtMath>

#include <cmath>

// No sistema local a elipse vira um círculo centrado na origem.
QPointF DrawingRuler::toLocal(const QPointF &point) const
{
    const QPointF d = point - center;
    const qreal a = qDegreesToRadians(angle);
    return {d.x() * std::cos(a) + d.y() * std::sin(a),
            (-d.x() * std::sin(a) + d.y() * std::cos(a)) / qBound(0.05, ratio, 1.0)};
}

QPointF DrawingRuler::fromLocal(const QPointF &local) const
{
    const qreal a = qDegreesToRadians(angle);
    const qreal y = local.y() * qBound(0.05, ratio, 1.0);
    return center + QPointF(local.x() * std::cos(a) - y * std::sin(a),
                            local.x() * std::sin(a) + y * std::cos(a));
}

QPointF DrawingRuler::constrain(const QPointF &start, const QPointF &point) const
{
    auto project = [&](const QPointF &direction) {
        const qreal length = QPointF::dotProduct(direction, direction);
        if (length < 1e-6)
            return point;
        return start + direction * (QPointF::dotProduct(point - start, direction) / length);
    };
    switch (type) {
    case Type::Parallel: {
        const qreal a = qDegreesToRadians(angle);
        return project(QPointF(std::cos(a), std::sin(a)));
    }
    case Type::Radial:
        return project(start - center);
    case Type::Ellipse: {
        const QPointF s = toLocal(start);
        const QPointF p = toLocal(point);
        const qreal radius = std::hypot(s.x(), s.y());
        const qreal length = std::hypot(p.x(), p.y());
        if (radius < 1e-6 || length < 1e-6)
            return start;
        return fromLocal(p * (radius / length));
    }
    case Type::None:
        break;
    }
    return point;
}

QVector<QPointF> DrawingRuler::path(const QPointF &start, const QPointF &from, const QPointF &to) const
{
    if (type != Type::Ellipse)
        return {to};
    const QPointF s = toLocal(start);
    const QPointF a = toLocal(from);
    const QPointF b = toLocal(to);
    const qreal radius = std::hypot(s.x(), s.y());
    const qreal first = std::atan2(a.y(), a.x());
    const qreal sweep = std::remainder(std::atan2(b.y(), b.x()) - first, 2.0 * M_PI);
    const int steps = qBound(1, qCeil(std::abs(sweep) * radius / 3.0), 2000);
    QVector<QPointF> points;
    points.reserve(steps);
    for (int i = 1; i < steps; ++i) {
        const qreal t = first + sweep * i / steps;
        points.append(fromLocal(QPointF(std::cos(t), std::sin(t)) * radius));
    }
    points.append(to);
    return points;
}
