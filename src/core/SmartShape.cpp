#include "core/SmartShape.h"

#include <QLineF>
#include <QPair>
#include <QRectF>
#include <QtMath>

#include <algorithm>
#include <cmath>

namespace {

constexpr qreal TwoPi = 6.28318530717958647692;

qreal distanceToSegment(const QPointF &point, const QPointF &start,
                        const QPointF &end)
{
    const QPointF segment = end - start;
    const qreal lengthSquared = QPointF::dotProduct(segment, segment);
    if (lengthSquared < 1e-8)
        return QLineF(point, start).length();

    const qreal progress = qBound(qreal(0.0),
        QPointF::dotProduct(point - start, segment) / lengthSquared,
        qreal(1.0));
    return QLineF(point, start + segment * progress).length();
}

QVector<QPointF> simplifyOpenPath(const QVector<QPointF> &points, qreal tolerance)
{
    if (points.size() <= 2)
        return points;

    QVector<bool> keep(points.size(), false);
    keep.first() = true;
    keep.last() = true;
    QVector<QPair<int, int>> pending;
    pending.append(qMakePair(0, points.size() - 1));

    while (!pending.isEmpty()) {
        const auto range = pending.takeLast();
        const int first = range.first;
        const int last = range.second;
        qreal maximumDistance = tolerance;
        int split = -1;
        for (int i = first + 1; i < last; ++i) {
            const qreal distance = distanceToSegment(
                points.at(i), points.at(first), points.at(last));
            if (distance > maximumDistance) {
                maximumDistance = distance;
                split = i;
            }
        }
        if (split >= 0) {
            keep[split] = true;
            pending.append(qMakePair(first, split));
            pending.append(qMakePair(split, last));
        }
    }

    QVector<QPointF> result;
    for (int i = 0; i < points.size(); ++i)
        if (keep.at(i))
            result.append(points.at(i));
    return result;
}

QVector<QPointF> simplifyClosedPath(const QVector<QPointF> &points, qreal tolerance)
{
    if (points.size() < 5)
        return {};

    QVector<QPointF> closed = points;
    closed.last() = closed.first();

    int split = 1;
    qreal farthest = 0.0;
    for (int i = 1; i < closed.size() - 1; ++i) {
        const qreal distance = QLineF(closed.first(), closed.at(i)).length();
        if (distance > farthest) {
            farthest = distance;
            split = i;
        }
    }
    if (split < 2 || split >= closed.size() - 2)
        return {};

    const QVector<QPointF> firstHalf =
        simplifyOpenPath(closed.mid(0, split + 1), tolerance);
    const QVector<QPointF> secondHalf =
        simplifyOpenPath(closed.mid(split), tolerance);
    if (firstHalf.size() < 2 || secondHalf.size() < 2)
        return {};

    QVector<QPointF> result = firstHalf;
    // Evita duplicar o ponto de divisão e o ponto inicial no fechamento.
    for (int i = 1; i < secondHalf.size() - 1; ++i) {
        if (QLineF(result.constLast(), secondHalf.at(i)).length() >= 0.5)
            result.append(secondHalf.at(i));
    }

    // O algoritmo pode escolher um ponto intermediário de uma aresta longa
    // como divisão; remove-o quando os segmentos adjacentes são colineares.
    bool removed = true;
    while (removed && result.size() > 3) {
        removed = false;
        for (int i = 0; i < result.size(); ++i) {
            const QPointF previous = result.at((i - 1 + result.size()) % result.size());
            const QPointF current = result.at(i);
            const QPointF next = result.at((i + 1) % result.size());
            const QPointF incoming = current - previous;
            const QPointF outgoing = next - current;
            const qreal incomingLength = QLineF(QPointF(), incoming).length();
            const qreal outgoingLength = QLineF(QPointF(), outgoing).length();
            if (incomingLength < 0.1 || outgoingLength < 0.1) {
                result.removeAt(i);
                removed = true;
                break;
            }
            const qreal cosine = qBound(qreal(-1.0),
                QPointF::dotProduct(incoming, outgoing)
                    / (incomingLength * outgoingLength),
                qreal(1.0));
            if (qAcos(cosine) < qDegreesToRadians(qreal(8.0))) {
                result.removeAt(i);
                removed = true;
                break;
            }
        }
    }
    return result;
}

bool hasDistinctCorners(const QVector<QPointF> &raw,
                        const QVector<QPointF> &vertices)
{
    if (vertices.size() < 3 || raw.size() < 12)
        return false;

    const int window = qBound(1, raw.size() / (vertices.size() * 6), 4);
    int sharpCorners = 0;
    for (const QPointF &vertex : vertices) {
        int nearest = 0;
        qreal nearestDistance = QLineF(raw.first(), vertex).length();
        for (int i = 1; i < raw.size(); ++i) {
            const qreal distance = QLineF(raw.at(i), vertex).length();
            if (distance < nearestDistance) {
                nearestDistance = distance;
                nearest = i;
            }
        }

        const QPointF previous = raw.at((nearest - window + raw.size()) % raw.size());
        const QPointF next = raw.at((nearest + window) % raw.size());
        const QPointF incoming = vertex - previous;
        const QPointF outgoing = next - vertex;
        const qreal incomingLength = QLineF(QPointF(), incoming).length();
        const qreal outgoingLength = QLineF(QPointF(), outgoing).length();
        if (incomingLength < 0.1 || outgoingLength < 0.1)
            continue;
        const qreal cosine = qBound(qreal(-1.0),
            QPointF::dotProduct(incoming, outgoing) / (incomingLength * outgoingLength),
            qreal(1.0));
        if (qAcos(cosine) >= qDegreesToRadians(qreal(20.0)))
            ++sharpCorners;
    }

    return sharpCorners >= qCeil(vertices.size() * 0.7);
}

struct PolarVertex {
    qreal angle = 0.0;
    qreal radius = 0.0;
};

SmartShapeResult detectRegularPolygonOrStar(const QVector<QPointF> &raw,
                                            const QVector<QPointF> &vertices,
                                            const QPointF &center)
{
    const int count = vertices.size();
    if (count < 3 || count > 24 || !hasDistinctCorners(raw, vertices))
        return {};

    QVector<PolarVertex> polar;
    polar.reserve(count);
    for (const QPointF &point : vertices) {
        const QPointF delta = point - center;
        polar.append({std::atan2(delta.y(), delta.x()),
                      QLineF(center, point).length()});
    }
    std::sort(polar.begin(), polar.end(),
              [](const PolarVertex &a, const PolarVertex &b) {
                  return a.angle < b.angle;
              });

    const qreal expectedGap = TwoPi / count;
    const qreal angleTolerance = qMax(qreal(0.10), expectedGap * 0.28);
    for (int i = 0; i < count; ++i) {
        qreal gap = polar.at((i + 1) % count).angle - polar.at(i).angle;
        if (i == count - 1)
            gap += TwoPi;
        if (qAbs(gap - expectedGap) > angleTolerance)
            return {};
    }

    auto buildPath = [&polar, &center, count](qreal firstRadius, qreal secondRadius,
                                               bool alternating) {
        QPainterPath path;
        for (int i = 0; i < count; ++i) {
            const qreal angle = polar.first().angle + TwoPi * i / count;
            const qreal radius = !alternating || (i % 2 == 0)
                ? firstRadius : secondRadius;
            const QPointF point(center.x() + std::cos(angle) * radius,
                                center.y() + std::sin(angle) * radius);
            if (i == 0)
                path.moveTo(point);
            else
                path.lineTo(point);
        }
        path.closeSubpath();
        return path;
    };

    // Estrelas alternam raios externos e internos em torno do centro.
    if (count >= 6 && count % 2 == 0) {
        const bool evenIsOuter = polar.at(0).radius >= polar.at(1).radius;
        qreal outerSum = 0.0;
        qreal innerSum = 0.0;
        for (int i = 0; i < count; ++i) {
            const bool outer = ((i % 2) == 0) == evenIsOuter;
            if (outer)
                outerSum += polar.at(i).radius;
            else
                innerSum += polar.at(i).radius;
        }
        const qreal outerMean = outerSum / (count / 2.0);
        const qreal innerMean = innerSum / (count / 2.0);
        if (outerMean > innerMean * 1.35 && innerMean > 1.0) {
            qreal outerError = 0.0;
            qreal innerError = 0.0;
            qreal maximumOuterError = 0.0;
            qreal maximumInnerError = 0.0;
            for (int i = 0; i < count; ++i) {
                const bool outer = ((i % 2) == 0) == evenIsOuter;
                const qreal mean = outer ? outerMean : innerMean;
                const qreal error = qAbs(polar.at(i).radius - mean) / mean;
                if (outer) {
                    outerError += error * error;
                    maximumOuterError = qMax(maximumOuterError, error);
                } else {
                    innerError += error * error;
                    maximumInnerError = qMax(maximumInnerError, error);
                }
            }
            const qreal rmsOuter = qSqrt(outerError / (count / 2.0));
            const qreal rmsInner = qSqrt(innerError / (count / 2.0));
            if (rmsOuter <= 0.22 && rmsInner <= 0.25
                && maximumOuterError <= 0.36 && maximumInnerError <= 0.40) {
                SmartShapeResult result;
                result.type = SmartShapeType::Star;
                result.path = buildPath(evenIsOuter ? outerMean : innerMean,
                                        evenIsOuter ? innerMean : outerMean, true);
                return result;
            }
        }
    }

    if (count <= 12) {
        qreal radiusSum = 0.0;
        for (const PolarVertex &point : polar)
            radiusSum += point.radius;
        const qreal meanRadius = radiusSum / count;
        if (meanRadius > 1.0) {
            qreal squaredError = 0.0;
            qreal maximumError = 0.0;
            for (const PolarVertex &point : polar) {
                const qreal error = qAbs(point.radius - meanRadius) / meanRadius;
                squaredError += error * error;
                maximumError = qMax(maximumError, error);
            }
            const qreal rmsError = qSqrt(squaredError / count);
            if (rmsError <= 0.18 && maximumError <= 0.32) {
                SmartShapeResult result;
                result.type = SmartShapeType::Polygon;
                result.path = buildPath(meanRadius, meanRadius, false);
                return result;
            }
        }
    }

    return {};
}

} // namespace

SmartShapeResult detectSmartShape(const QVector<QPointF> &rawPoints)
{
    constexpr int MaxSamples = 512;
    QVector<QPointF> points;
    points.reserve(qMin(rawPoints.size(), MaxSamples));

    for (const QPointF &point : rawPoints) {
        if (!std::isfinite(point.x()) || !std::isfinite(point.y()))
            continue;
        if (points.isEmpty() || QLineF(points.constLast(), point).length() >= 1.0)
            points.append(point);
    }

    if (points.size() > MaxSamples) {
        QVector<QPointF> reduced;
        reduced.reserve(MaxSamples);
        for (int i = 0; i < MaxSamples; ++i) {
            const int index = qRound(i * (points.size() - 1.0) / (MaxSamples - 1.0));
            reduced.append(points.at(index));
        }
        points.swap(reduced);
    }

    if (points.size() < 3)
        return {};

    qreal pathLength = 0.0;
    qreal left = points.first().x();
    qreal right = left;
    qreal top = points.first().y();
    qreal bottom = top;
    for (int i = 1; i < points.size(); ++i)
        pathLength += QLineF(points.at(i - 1), points.at(i)).length();
    for (const QPointF &point : points) {
        left = qMin(left, point.x());
        right = qMax(right, point.x());
        top = qMin(top, point.y());
        bottom = qMax(bottom, point.y());
    }

    const QRectF bounds(QPointF(left, top), QPointF(right, bottom));
    const qreal width = bounds.width();
    const qreal height = bounds.height();
    const qreal diagonal = std::hypot(width, height);
    if (diagonal < 18.0 || pathLength < 20.0)
        return {};

    // Linhas: mede o desvio perpendicular de todos os pontos do segmento.
    const QPointF first = points.first();
    const QPointF last = points.last();
    const qreal dx = last.x() - first.x();
    const qreal dy = last.y() - first.y();
    const qreal lineLength = std::hypot(dx, dy);
    if (lineLength >= diagonal * 0.72) {
        qreal squaredDeviation = 0.0;
        qreal maximumDeviation = 0.0;
        for (const QPointF &point : points) {
            const qreal cross = (point.x() - first.x()) * dy
                - (point.y() - first.y()) * dx;
            const qreal deviation = qAbs(cross) / lineLength;
            squaredDeviation += deviation * deviation;
            maximumDeviation = qMax(maximumDeviation, deviation);
        }
        const qreal rmsDeviation = qSqrt(squaredDeviation / points.size());
        const qreal tolerance = qMax(qreal(1.8), lineLength * 0.022);
        if (rmsDeviation <= tolerance && maximumDeviation <= tolerance * 2.8) {
            SmartShapeResult result;
            result.type = SmartShapeType::Line;
            result.path.moveTo(first);
            result.path.lineTo(last);
            return result;
        }
    }

    const qreal closingDistance = QLineF(first, last).length();
    const bool closed = closingDistance <= qMax(qreal(10.0), diagonal * 0.24)
        && pathLength >= diagonal * 1.55;
    if (!closed || width < 10.0 || height < 10.0)
        return {};

    // Retângulos alinhados aos eixos: exige pontos distribuídos pelos quatro lados.
    const qreal edgeTolerance = qMax(qreal(2.5), diagonal * 0.055);
    int edgeCounts[4] = {0, 0, 0, 0};
    int edgeHits = 0;
    qreal edgeError = 0.0;
    for (const QPointF &point : points) {
        const qreal distances[4] = {
            qAbs(point.y() - top), qAbs(point.x() - right),
            qAbs(point.y() - bottom), qAbs(point.x() - left)
        };
        bool onEdge = false;
        qreal nearest = distances[0];
        for (int edge = 0; edge < 4; ++edge) {
            nearest = qMin(nearest, distances[edge]);
            if (distances[edge] <= edgeTolerance) {
                ++edgeCounts[edge];
                onEdge = true;
            }
        }
        if (onEdge)
            ++edgeHits;
        edgeError += nearest;
    }

    const int minimumEdgeSamples = qMax(2, points.size() / 12);
    const bool allEdgesCovered = edgeCounts[0] >= minimumEdgeSamples
        && edgeCounts[1] >= minimumEdgeSamples
        && edgeCounts[2] >= minimumEdgeSamples
        && edgeCounts[3] >= minimumEdgeSamples;
    const qreal averageEdgeError = edgeError / points.size();
    if (allEdgesCovered && edgeHits >= qRound(points.size() * 0.78)
        && averageEdgeError <= edgeTolerance * 0.55) {
        SmartShapeResult result;
        result.type = SmartShapeType::Rectangle;
        result.path.addRect(bounds);
        return result;
    }

    const QPointF center = bounds.center();

    // Exige quinas reais antes de simplificar polígonos; curvas suaves, como
    // círculos e elipses, não passam por esta verificação de cantos.
    const QVector<QPointF> vertices = simplifyClosedPath(
        points, qMax(qreal(2.0), diagonal * 0.03));
    if (vertices.size() >= 3) {
        const SmartShapeResult regular = detectRegularPolygonOrStar(
            points, vertices, center);
        if (regular.type != SmartShapeType::None)
            return regular;
    }

    // Elipses: compara cada ponto com a equação normalizada de uma elipse.
    const qreal rx = width / 2.0;
    const qreal ry = height / 2.0;
    qreal squaredRadialError = 0.0;
    qreal maximumRadialError = 0.0;
    for (const QPointF &point : points) {
        const qreal nx = (point.x() - center.x()) / rx;
        const qreal ny = (point.y() - center.y()) / ry;
        const qreal radialError = qAbs(std::hypot(nx, ny) - 1.0);
        squaredRadialError += radialError * radialError;
        maximumRadialError = qMax(maximumRadialError, radialError);
    }
    const qreal rmsRadialError = qSqrt(squaredRadialError / points.size());
    if (rmsRadialError <= 0.14 && maximumRadialError <= 0.28) {
        SmartShapeResult result;
        result.type = SmartShapeType::Ellipse;
        result.path.addEllipse(bounds);
        return result;
    }

    return {};
}
