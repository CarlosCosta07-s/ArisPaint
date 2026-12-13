#pragma once

#include <QPainterPath>
#include <QPointF>
#include <QVector>

enum class SmartShapeType {
    None,
    Line,
    Rectangle,
    Ellipse,
    Polygon,
    Star
};

struct SmartShapeResult {
    SmartShapeType type = SmartShapeType::None;
    QPainterPath path;
};

// Reconhece formas livres simples sem modificar a entrada quando a confiança é baixa.
SmartShapeResult detectSmartShape(const QVector<QPointF> &points);
