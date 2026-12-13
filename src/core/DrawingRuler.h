#pragma once

#include <QPointF>
#include <QVector>

// Régua que conduz o traço: o que se desenha segue a forma escolhida.
struct DrawingRuler {
    enum class Type { None, Parallel, Radial, Ellipse };

    Type type = Type::None;
    QPointF center;          // coordenadas da imagem
    qreal angle = 0.0;       // graus: direção das paralelas ou giro da elipse
    qreal ratio = 1.0;       // altura/largura da elipse (1 = círculo)

    bool active() const { return type != Type::None; }

    // Leva "point" para a linha ou curva que passa pelo início do traço.
    QPointF constrain(const QPointF &start, const QPointF &point) const;

    // Pontos entre dois pontos já ajustados. Nas curvas, evita que um movimento
    // rápido corte caminho em linha reta. Inclui "to" e exclui "from".
    QVector<QPointF> path(const QPointF &start, const QPointF &from, const QPointF &to) const;

private:
    QPointF toLocal(const QPointF &point) const;
    QPointF fromLocal(const QPointF &local) const;
};
