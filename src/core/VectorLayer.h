#pragma once

#include <QColor>
#include <QImage>
#include <QPointF>
#include <QRect>
#include <QVector>

#include <cmath>

#include <QPainterPath>

class QPainter;

// Caminhos vetoriais editáveis: traços abertos ou contornos fechados com espessura e cor.
struct VectorStroke {
    QVector<QPointF> points;
    qreal width = 4; // largura nominal; também é a largura de traços legados
    QVector<qreal> widths; // diâmetro por ponto; vazio significa largura uniforme
    bool closed = false; // conecta o último nó ao primeiro
    bool filled = false; // preenche o interior de um contorno fechado
    QColor color = Qt::black; // o alfa guarda a opacidade

    qreal widthAt(int index) const
    {
        return widths.size() == points.size() && index >= 0 && index < widths.size()
            ? qBound(qreal(0.5), widths.at(index), qreal(500.0)) : width;
    }

    qreal maximumWidth() const
    {
        qreal result = width;
        for (qreal value : widths)
            if (std::isfinite(value))
                result = qMax(result, value);
        return qBound(qreal(0.5), result, qreal(500.0));
    }

    bool operator==(const VectorStroke &o) const
    {
        return points == o.points && width == o.width && widths == o.widths
            && closed == o.closed && filled == o.filled && color == o.color;
    }
};

namespace VectorLayer {

// Geometria do traço como caminho, com a mesma forma que "paint" desenha. Serve a
// exportações vetoriais: preenche o caminho com a cor do traço e/ou o contorna com
// "strokeWidth" e extremidades arredondadas.
struct Outline {
    QPainterPath path;
    bool fill = false;
    qreal strokeWidth = 0; // zero: sem contorno
    bool closed = false;   // o caminho é um único contorno fechado
};
Outline outline(const VectorStroke &stroke);

void paint(QPainter &p, const VectorStroke &stroke);
QImage render(const QSize &page, const QVector<VectorStroke> &strokes);
QRect bounds(const VectorStroke &stroke); // área que o traço ocupa
qreal distance(const VectorStroke &stroke, const QPointF &point); // distância ao contorno visível; negativa dentro
// Reduz os pontos sem afastar a linha mais que "tolerance" pixels.
QVector<QPointF> simplify(const QVector<QPointF> &points, qreal tolerance = 1.5);
// Simplifica a geometria mantendo alinhado o perfil de espessura por ponto.
VectorStroke simplify(const VectorStroke &stroke, qreal tolerance = 1.5);
// Gera cópias geométricas de um traço vetorial usando os mesmos eixos de simetria do pincel.
QVector<VectorStroke> symmetryCopies(const VectorStroke &stroke, const QSize &canvas,
                                     bool mirror, bool mirrorVertical, int radial,
                                     const QPointF &centerNormalized, qreal axisAngle);
// Remove os traços que o caminho da borracha toca.
QVector<VectorStroke> erase(const QVector<VectorStroke> &strokes, const QVector<QPointF> &path,
                            qreal radius);

}
