#pragma once

#include <QImage>
#include <QPointF>
#include <QRect>

// Ferramenta de borrar: arrasta a tinta já existente, como um dedo sobre o papel.
class Smudge {
public:
    Smudge(const QImage &layer, qreal size, qreal strength, const QPointF &start);

    // Leva a tinta até "pos" e devolve a área alterada.
    QRect moveTo(const QPointF &pos);

    const QImage &image() const { return m_image; }
    QRect bounds() const { return m_bounds; }

private:
    QRect dab(const QPointF &pos);
    QRect patchRect(const QPointF &pos) const;

    QImage m_image;
    QImage m_carried;
    int m_side;
    qreal m_strength;
    QPointF m_lastInput;
    qreal m_distanceSinceDab = 0.0;
    QRect m_bounds;
};
