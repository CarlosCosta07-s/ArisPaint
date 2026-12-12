#pragma once

#include <QColor>
#include <QImage>
#include <QPoint>

struct FillResult {
    QImage pixels; // camada já preenchida, recortada em "area"
    QRect area;    // vazia se nada foi preenchido
};

// Preenche em "target" a região contígua de cor parecida (em "reference")
// a partir de "seed". As duas imagens devem ter o mesmo tamanho e formato
// ARGB32_Premultiplied.
FillResult floodFill(const QImage &target, const QImage &reference, const QPoint &seed,
                     const QColor &color, int tolerance);
