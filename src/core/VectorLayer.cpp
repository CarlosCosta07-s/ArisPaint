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

void paint(QPainter &p, const VectorStroke &s)
{
    if (s.points.isEmpty())
        return;
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    if (s.points.size() == 1) {
        p.setPen(Qt::NoPen);
        p.setBrush(s.color);
        p.drawEllipse(s.points.first(), s.width / 2, s.width / 2);
    } else {
        // Curvas entre os meios dos segmentos, para a linha não ficar quebrada.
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
    const qreal pad = s.width / 2 + 2;
    return QRectF(QPointF(left - pad, top - pad), QPointF(right + pad, bottom + pad))
        .toAlignedRect();
}

qreal distance(const VectorStroke &s, const QPointF &point)
{
    if (s.points.isEmpty())
        return std::numeric_limits<qreal>::max();
    qreal best = QLineF(point, s.points.first()).length();
    for (int i = 1; i < s.points.size(); ++i)
        best = qMin(best, toSegment(point, s.points.at(i - 1), s.points.at(i)));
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
                touched = distance(stroke, a + (b - a) * (qreal(s) / steps))
                    <= radius + stroke.width / 2;
        }
        if (!touched)
            result.append(stroke);
    }
    return result;
}

}
