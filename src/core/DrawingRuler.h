#pragma once

#include <QPointF>
#include <QSizeF>
#include <QVector>

// Régua que conduz o traço: o que se desenha segue a forma escolhida.
struct DrawingRuler {
    enum class Type { None, Parallel, Radial, Ellipse, Curved, Perspective1, Perspective2, Perspective3 };

    Type type = Type::None;
    QPointF center;          // coordenadas da imagem
    qreal angle = 0.0;       // graus: direção das paralelas ou giro da elipse
    qreal ratio = 1.0;       // altura/largura da elipse (1 = círculo)

    // Alças da régua curva, na ordem início, controle 1, controle 2 e fim.
    QPointF curveStart;
    QPointF curveControl1;
    QPointF curveControl2;
    QPointF curveEnd;

    // Pontos de fuga das réguas de perspectiva, também em coordenadas da imagem.
    QPointF vanishing[3];

    bool active() const { return type != Type::None; }
    bool isPerspective() const { return type == Type::Perspective1 || type == Type::Perspective2 || type == Type::Perspective3; }
    int vanishingCount() const { return isPerspective() ? int(type) - int(Type::Perspective1) + 1 : 0; }
    QPointF curvePoint(qreal t) const;
    void placeVanishingPoints(const QSizeF &page);
    // Eixo de perspectiva (0 a 2) mais alinhado ao movimento de "start" a "point".
    int axisFor(const QPointF &start, const QPointF &point) const;

    // Leva "point" para a linha ou curva que passa pelo início do traço.
    // Em perspectiva, "axis" trava a direção; -1 escolhe pelo próprio ponto.
    QPointF constrain(const QPointF &start, const QPointF &point, int axis = -1) const;

    // Pontos entre dois pontos já ajustados. Nas curvas, evita que um movimento
    // rápido corte caminho em linha reta. Inclui "to" e exclui "from".
    QVector<QPointF> path(const QPointF &start, const QPointF &from, const QPointF &to) const;

private:
    QPointF axisDirection(const QPointF &start, int axis) const;
    QPointF toLocal(const QPointF &point) const;
    QPointF fromLocal(const QPointF &local) const;
    qreal curveParameter(const QPointF &point) const;
};
