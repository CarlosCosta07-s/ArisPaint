#include "core/DrawingRuler.h"

#include <QLineF>
#include <QtMath>

#include <cmath>
#include <limits>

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

QPointF DrawingRuler::curvePoint(qreal t) const
{
    t = qBound(qreal(0.0), t, qreal(1.0));
    const qreal u = 1.0 - t;
    return curveStart * (u * u * u)
        + curveControl1 * (3.0 * u * u * t)
        + curveControl2 * (3.0 * u * t * t)
        + curveEnd * (t * t * t);
}

qreal DrawingRuler::curveParameter(const QPointF &point) const
{
    constexpr int samples = 96;
    int bestSample = 0;
    qreal bestDistance = std::numeric_limits<qreal>::max();
    auto distanceSquared = [this, &point](qreal t) {
        const QPointF delta = curvePoint(t) - point;
        return QPointF::dotProduct(delta, delta);
    };

    for (int i = 0; i <= samples; ++i) {
        const qreal t = qreal(i) / samples;
        const qreal distance = distanceSquared(t);
        if (distance < bestDistance) {
            bestDistance = distance;
            bestSample = i;
        }
    }

    qreal low = qMax(qreal(0.0), qreal(bestSample - 1) / samples);
    qreal high = qMin(qreal(1.0), qreal(bestSample + 1) / samples);
    for (int i = 0; i < 20; ++i) {
        const qreal third = (high - low) / 3.0;
        const qreal left = low + third;
        const qreal right = high - third;
        if (distanceSquared(left) <= distanceSquared(right))
            high = right;
        else
            low = left;
    }
    return (low + high) * 0.5;
}

void DrawingRuler::placeVanishingPoints(const QSizeF &page)
{
    const qreal w = page.width();
    const qreal h = page.height();
    if (type == Type::Perspective1) {
        vanishing[0] = {w / 2, h / 2};
        return;
    }
    const qreal horizon = type == Type::Perspective3 ? h * 0.3 : h * 0.45;
    vanishing[0] = {w * 0.06, horizon};
    vanishing[1] = {w * 0.94, horizon};
    vanishing[2] = {w * 0.5, h * 0.95};
}

// Um ponto: fuga, horizontal e vertical. Dois: duas fugas e vertical.
// Três: as três fugas.
QPointF DrawingRuler::axisDirection(const QPointF &start, int axis) const
{
    if (axis < vanishingCount())
        return vanishing[axis] - start;
    return type == Type::Perspective1 && axis == 1 ? QPointF(1, 0) : QPointF(0, 1);
}

int DrawingRuler::axisFor(const QPointF &start, const QPointF &point) const
{
    const QPointF motion = point - start;
    int best = 0;
    qreal bestScore = -1;
    for (int axis = 0; axis < 3; ++axis) {
        const QPointF direction = axisDirection(start, axis);
        const qreal length = std::hypot(direction.x(), direction.y());
        if (length < 1e-6)
            continue;
        const qreal score = std::abs(QPointF::dotProduct(motion, direction)) / length;
        if (score > bestScore) {
            bestScore = score;
            best = axis;
        }
    }
    return best;
}

QPointF DrawingRuler::constrain(const QPointF &start, const QPointF &point, int axis) const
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
    case Type::Curved:
        return curvePoint(curveParameter(point));
    case Type::Ellipse: {
        const QPointF s = toLocal(start);
        const QPointF p = toLocal(point);
        const qreal radius = std::hypot(s.x(), s.y());
        const qreal length = std::hypot(p.x(), p.y());
        if (radius < 1e-6 || length < 1e-6)
            return start;
        return fromLocal(p * (radius / length));
    }
    case Type::Perspective1:
    case Type::Perspective2:
    case Type::Perspective3:
        return project(axisDirection(start, axis < 0 ? axisFor(start, point) : axis));
    case Type::None:
        break;
    }
    return point;
}

QVector<QPointF> DrawingRuler::path(const QPointF &start, const QPointF &from, const QPointF &to) const
{
    if (type == Type::Curved) {
        const qreal first = curveParameter(from);
        const qreal last = curveParameter(to);
        qreal length = 0.0;
        QPointF previous = curvePoint(0.0);
        for (int i = 1; i <= 64; ++i) {
            const QPointF current = curvePoint(i / 64.0);
            length += QLineF(previous, current).length();
            previous = current;
        }
        const int steps = qBound(1, qCeil(length * qAbs(last - first) / 2.5), 2000);
        QVector<QPointF> points;
        points.reserve(steps);
        for (int i = 1; i <= steps; ++i) {
            const qreal t = first + (last - first) * i / steps;
            points.append(curvePoint(t));
        }
        return points;
    }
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
