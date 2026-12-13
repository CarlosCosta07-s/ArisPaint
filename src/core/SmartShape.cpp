#include "core/SmartShape.h"

#include <QLineF>
#include <QRectF>
#include <QtMath>

#include <cmath>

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

    // Elipses: compara cada ponto com a equação normalizada de uma elipse.
    const qreal rx = width / 2.0;
    const qreal ry = height / 2.0;
    const QPointF center = bounds.center();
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
