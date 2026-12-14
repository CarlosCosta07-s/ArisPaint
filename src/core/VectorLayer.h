#pragma once

#include <QColor>
#include <QImage>
#include <QPointF>
#include <QRect>
#include <QVector>

class QPainter;

// Traços que continuam editáveis: cada um é uma linha de pontos com espessura e cor.
struct VectorStroke {
    QVector<QPointF> points;
    qreal width = 4;
    QColor color = Qt::black; // o alfa guarda a opacidade

    bool operator==(const VectorStroke &o) const
    {
        return points == o.points && width == o.width && color == o.color;
    }
};

namespace VectorLayer {

void paint(QPainter &p, const VectorStroke &stroke);
QImage render(const QSize &page, const QVector<VectorStroke> &strokes);
QRect bounds(const VectorStroke &stroke); // área que o traço ocupa
qreal distance(const VectorStroke &stroke, const QPointF &point); // até a linha central
// Reduz os pontos sem afastar a linha mais que "tolerance" pixels.
QVector<QPointF> simplify(const QVector<QPointF> &points, qreal tolerance = 1.5);
// Remove os traços que o caminho da borracha toca.
QVector<VectorStroke> erase(const QVector<VectorStroke> &strokes, const QVector<QPointF> &path,
                            qreal radius);

}
