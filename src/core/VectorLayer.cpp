#include "core/VectorLayer.h"

#include "core/Document.h"

#include <QLineF>
#include <QPainter>
#include <QPainterPath>

#include <cmath>
#include <limits>

namespace VectorLayer {

namespace {

qreal toSegment(const QPointF &p, const QPointF &a, const QPointF &b)
{
    const QPointF d = b - a;
    const qreal length = QPointF::dotProduct(d, d);
    const qreal t = length > 0 ? qBound(0.0, QPointF::dotProduct(p - a, d) / length, 1.0) : 0.0;
    return QLineF(p, a + d * t).length();
}

}

Outline outline(const VectorStroke &s)
{
    Outline result;
    if (s.points.isEmpty())
        return result;
    if (s.points.size() == 1) {
        const qreal radius = s.widthAt(0) / 2;
        result.path.addEllipse(s.points.first(), radius, radius);
        result.fill = true;
    } else if (s.closed) {
        result.path.moveTo(s.points.first());
        for (int i = 1; i < s.points.size(); ++i)
            result.path.lineTo(s.points.at(i));
        result.path.closeSubpath();
        result.strokeWidth = qMax(qreal(0.5), s.width);
        result.fill = s.filled;
        result.closed = true;
    } else if (s.widths.size() == s.points.size()) {
        result.path.setFillRule(Qt::WindingFill);
        for (int i = 0; i + 1 < s.points.size(); ++i) {
            const QPointF a = s.points.at(i);
            const QPointF b = s.points.at(i + 1);
            const QPointF delta = b - a;
            const qreal length = QLineF(QPointF(), delta).length();
            if (length < 0.001)
                continue;
            const QPointF normal(-delta.y() / length, delta.x() / length);
            const qreal radiusA = s.widthAt(i) / 2;
            const qreal radiusB = s.widthAt(i + 1) / 2;
            QPolygonF segment;
            segment << a + normal * radiusA << b + normal * radiusB
                    << b - normal * radiusB << a - normal * radiusA;
            result.path.addPolygon(segment);
        }
        for (int i = 0; i < s.points.size(); ++i) {
            const qreal radius = s.widthAt(i) / 2;
            result.path.addEllipse(s.points.at(i), radius, radius);
        }
        result.fill = true;
    } else {
        result.path.moveTo(s.points.first());
        for (int i = 1; i + 1 < s.points.size(); ++i)
            result.path.quadTo(s.points.at(i), (s.points.at(i) + s.points.at(i + 1)) / 2);
        result.path.lineTo(s.points.last());
        result.strokeWidth = s.width;
    }
    return result;
}

void paint(QPainter &p, const VectorStroke &s)
{
    if (s.points.isEmpty())
        return;
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(s.color);

    if (s.points.size() == 1) {
        const qreal diameter = s.widthAt(0);
        p.drawEllipse(s.points.first(), diameter / 2, diameter / 2);
    } else if (s.closed) {
        QPainterPath path(s.points.first());
        for (int i = 1; i < s.points.size(); ++i)
            path.lineTo(s.points.at(i));
        path.closeSubpath();
        p.setPen(QPen(s.color, qMax(qreal(0.5), s.width),
                      Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.setBrush(s.filled ? QBrush(s.color) : QBrush(Qt::NoBrush));
        p.drawPath(path);
    } else if (s.widths.size() == s.points.size()) {
        // Uma silhueta única evita acumular opacidade nas junções sobrepostas.
        QPainterPath silhouette;
        silhouette.setFillRule(Qt::WindingFill);
        for (int i = 0; i + 1 < s.points.size(); ++i) {
            const QPointF a = s.points.at(i);
            const QPointF b = s.points.at(i + 1);
            const QPointF delta = b - a;
            const qreal length = QLineF(QPointF(), delta).length();
            if (length < 0.001)
                continue;
            const QPointF normal(-delta.y() / length, delta.x() / length);
            const qreal radiusA = s.widthAt(i) / 2;
            const qreal radiusB = s.widthAt(i + 1) / 2;
            QPolygonF segment;
            segment << a + normal * radiusA << b + normal * radiusB
                    << b - normal * radiusB << a - normal * radiusA;
            silhouette.addPolygon(segment);
        }
        for (int i = 0; i < s.points.size(); ++i) {
            const qreal radius = s.widthAt(i) / 2;
            silhouette.addEllipse(s.points.at(i), radius, radius);
        }
        p.fillPath(silhouette, s.color);
    } else {
        // Curvas entre os meios dos segmentos para traços uniformes legados.
        QPainterPath path(s.points.first());
        for (int i = 1; i + 1 < s.points.size(); ++i)
            path.quadTo(s.points.at(i), (s.points.at(i) + s.points.at(i + 1)) / 2);
        path.lineTo(s.points.last());
        p.strokePath(path, QPen(s.color, s.width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    }
    p.restore();
}

QImage render(const QSize &page, const QVector<VectorStroke> &strokes)
{
    QImage image = Document::blankImage(page);
    if (image.isNull())
        return image;
    QPainter p(&image);
    for (const VectorStroke &stroke : strokes)
        paint(p, stroke);
    return image;
}

QRect bounds(const VectorStroke &s)
{
    if (s.points.isEmpty())
        return QRect();
    qreal left = s.points.first().x(), right = left, top = s.points.first().y(), bottom = top;
    for (const QPointF &point : s.points) {
        left = qMin(left, point.x());
        right = qMax(right, point.x());
        top = qMin(top, point.y());
        bottom = qMax(bottom, point.y());
    }
    const qreal pad = s.maximumWidth() / 2 + 2;
    return QRectF(QPointF(left - pad, top - pad), QPointF(right + pad, bottom + pad))
        .toAlignedRect();
}

qreal distance(const VectorStroke &s, const QPointF &point)
{
    if (s.points.isEmpty())
        return std::numeric_limits<qreal>::max();
    if (s.points.size() == 1)
        return QLineF(point, s.points.first()).length() - s.widthAt(0) / 2;

    if (s.closed && s.filled) {
        QPainterPath fillPath(s.points.first());
        for (int i = 1; i < s.points.size(); ++i)
            fillPath.lineTo(s.points.at(i));
        fillPath.closeSubpath();
        if (fillPath.contains(point))
            return -qMax(qreal(0.5), s.width / 2);
    }

    qreal best = std::numeric_limits<qreal>::max();
    const int segmentCount = s.points.size() - 1 + (s.closed ? 1 : 0);
    for (int i = 0; i < segmentCount; ++i) {
        const int nextIndex = (i + 1) % s.points.size();
        const QPointF a = s.points.at(i);
        const QPointF b = s.points.at(nextIndex);
        const QPointF segment = b - a;
        const qreal lengthSquared = QPointF::dotProduct(segment, segment);
        if (lengthSquared <= 0.000001) {
            const qreal pointDistance = QLineF(point, a).length();
            best = qMin(best, pointDistance - s.widthAt(i) / 2);
            best = qMin(best, pointDistance - s.widthAt(nextIndex) / 2);
            continue;
        }
        const qreal t = qBound(qreal(0.0),
            QPointF::dotProduct(point - a, segment) / lengthSquared, qreal(1.0));
        const QPointF projected = a + segment * t;
        const qreal localWidth = s.widthAt(i)
            + (s.widthAt(nextIndex) - s.widthAt(i)) * t;
        best = qMin(best, QLineF(point, projected).length() - localWidth / 2);
    }
    return best;
}

QVector<QPointF> simplify(const QVector<QPointF> &points, qreal tolerance)
{
    if (points.size() < 3)
        return points;
    // Ramer–Douglas–Peucker, sem recursão.
    QVector<bool> keep(points.size(), false);
    keep.first() = keep.last() = true;
    QVector<QPair<int, int>> pending{{0, int(points.size()) - 1}};
    while (!pending.isEmpty()) {
        const auto [first, last] = pending.takeLast();
        qreal worst = tolerance;
        int index = -1;
        for (int i = first + 1; i < last; ++i) {
            const qreal d = toSegment(points.at(i), points.at(first), points.at(last));
            if (d > worst) {
                worst = d;
                index = i;
            }
        }
        if (index >= 0) {
            keep[index] = true;
            pending.append({first, index});
            pending.append({index, last});
        }
    }
    QVector<QPointF> result;
    for (int i = 0; i < points.size(); ++i)
        if (keep.at(i))
            result.append(points.at(i));
    return result;
}

VectorStroke simplify(const VectorStroke &stroke, qreal tolerance)
{
    VectorStroke result = stroke;
    if (stroke.widths.size() != stroke.points.size()) {
        result.points = simplify(stroke.points, tolerance);
        result.widths.clear();
        return result;
    }
    if (stroke.points.size() < 3)
        return result;

    QVector<bool> keep(stroke.points.size(), false);
    keep.first() = keep.last() = true;
    QVector<QPair<int, int>> pending{{0, int(stroke.points.size()) - 1}};
    while (!pending.isEmpty()) {
        const auto range = pending.takeLast();
        const int first = range.first;
        const int last = range.second;
        qreal worst = tolerance;
        int index = -1;
        const QPointF a = stroke.points.at(first);
        const QPointF b = stroke.points.at(last);
        const QPointF segment = b - a;
        const qreal lengthSquared = QPointF::dotProduct(segment, segment);
        for (int i = first + 1; i < last; ++i) {
            const qreal t = lengthSquared > 0.000001
                ? qBound(qreal(0.0),
                    QPointF::dotProduct(stroke.points.at(i) - a, segment) / lengthSquared,
                    qreal(1.0))
                : qreal(0.0);
            const QPointF projected = a + segment * t;
            const qreal positionError = QLineF(stroke.points.at(i), projected).length();
            const qreal expectedWidth = stroke.widthAt(first)
                + (stroke.widthAt(last) - stroke.widthAt(first)) * t;
            const qreal widthError = qAbs(stroke.widthAt(i) - expectedWidth) / 2.0;
            // A simplificação precisa conservar tanto a curva quanto a pressão.
            const qreal error = qMax(positionError, widthError);
            if (error > worst) {
                worst = error;
                index = i;
            }
        }
        if (index >= 0) {
            keep[index] = true;
            pending.append({first, index});
            pending.append({index, last});
        }
    }

    result.points.clear();
    result.widths.clear();
    result.points.reserve(stroke.points.size());
    result.widths.reserve(stroke.widths.size());
    for (int i = 0; i < stroke.points.size(); ++i) {
        if (!keep.at(i))
            continue;
        result.points.append(stroke.points.at(i));
        result.widths.append(stroke.widthAt(i));
    }
    return result;
}

QVector<VectorStroke> symmetryCopies(const VectorStroke &stroke, const QSize &canvas,
                                     bool mirror, bool mirrorVertical, int radial,
                                     const QPointF &centerNormalized, qreal axisAngle)
{
    QVector<VectorStroke> result{stroke};
    if (stroke.points.isEmpty() || canvas.isEmpty())
        return result;

    const int repeats = qBound(1, radial, 32);
    result.reserve(4 * repeats);

    const qreal nx = std::isfinite(centerNormalized.x())
        ? qBound(qreal(0.0), centerNormalized.x(), qreal(1.0)) : qreal(0.5);
    const qreal ny = std::isfinite(centerNormalized.y())
        ? qBound(qreal(0.0), centerNormalized.y(), qreal(1.0)) : qreal(0.5);
    const QPointF center(canvas.width() * nx, canvas.height() * ny);
    const qreal angle = std::isfinite(axisAngle) ? axisAngle : qreal(0.0);

    auto reflect = [&center](const QPointF &point, qreal degrees) {
        constexpr qreal Pi = 3.14159265358979323846;
        const qreal radians = degrees * Pi / 180.0;
        const QPointF axis(std::cos(radians), std::sin(radians));
        const QPointF delta = point - center;
        return center + axis * (2.0 * QPointF::dotProduct(delta, axis)) - delta;
    };
    auto appendUnique = [&result](VectorStroke candidate) {
        for (const VectorStroke &existing : result) {
            if (existing.points.size() != candidate.points.size())
                continue;
            bool sameForward = true;
            bool sameReverse = true;
            for (int i = 0; i < existing.points.size(); ++i) {
                const int reverseIndex = existing.points.size() - 1 - i;
                sameForward &= QLineF(existing.points.at(i), candidate.points.at(i)).length()
                    <= 0.001
                    && qAbs(existing.widthAt(i) - candidate.widthAt(i)) <= 0.001;
                sameReverse &= QLineF(existing.points.at(i),
                                      candidate.points.at(reverseIndex)).length() <= 0.001
                    && qAbs(existing.widthAt(i) - candidate.widthAt(reverseIndex)) <= 0.001;
            }
            if (sameForward || sameReverse)
                return;
        }
        result.append(candidate);
    };

    if (mirror) {
        VectorStroke reflected = stroke;
        for (QPointF &point : reflected.points)
            point = reflect(point, angle + 90.0);
        appendUnique(reflected);
    }

    if (mirrorVertical) {
        const QVector<VectorStroke> current = result;
        for (const VectorStroke &source : current) {
            VectorStroke reflected = source;
            for (QPointF &point : reflected.points)
                point = reflect(point, angle);
            appendUnique(reflected);
        }
    }

    if (repeats > 1) {
        const QVector<VectorStroke> current = result;
        for (int i = 1; i < repeats; ++i) {
            constexpr qreal Pi = 3.14159265358979323846;
            const qreal radians = 2.0 * Pi * i / repeats;
            const qreal cosine = std::cos(radians);
            const qreal sine = std::sin(radians);
            for (const VectorStroke &source : current) {
                VectorStroke rotated = source;
                for (QPointF &point : rotated.points) {
                    const QPointF delta = point - center;
                    point = center + QPointF(delta.x() * cosine - delta.y() * sine,
                                             delta.x() * sine + delta.y() * cosine);
                }
                appendUnique(rotated);
            }
        }
    }
    return result;
}

QVector<VectorStroke> erase(const QVector<VectorStroke> &strokes, const QVector<QPointF> &path,
                            qreal radius)
{
    QVector<VectorStroke> result;
    for (const VectorStroke &stroke : strokes) {
        bool touched = false;
        for (int i = 0; i < path.size() && !touched; ++i) {
            // Amostra o caminho da borracha para não pular traços finos.
            const QPointF a = path.at(i), b = path.value(i + 1, a);
            const int steps = 1 + int(QLineF(a, b).length() / qMax(1.0, radius / 2));
            for (int s = 0; s <= steps && !touched; ++s)
                touched = distance(stroke, a + (b - a) * (qreal(s) / steps)) <= radius;
        }
        if (!touched)
            result.append(stroke);
    }
    return result;
}

}
