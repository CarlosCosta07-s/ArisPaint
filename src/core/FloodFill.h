#pragma once

#include <QColor>
#include <QImage>
#include <QPainterPath>
#include <QPoint>

struct FillResult {
    QImage pixels; // camada já preenchida, recortada em "area"
    QRect area;    // vazia se nada foi preenchido
};

// Preenche em "target" a região contígua de cor parecida (em "reference")
// a partir de "seed". As duas imagens devem ter o mesmo tamanho e formato
// ARGB32_Premultiplied.
FillResult floodFill(const QImage &target, const QImage &reference, const QPoint &seed,
                     const QColor &color, int tolerance, int gapClosure = 0);

// Contorno da região contígua de cor parecida a partir de "seed" (varinha mágica).
QPainterPath regionOutline(const QImage &reference, const QPoint &seed, int tolerance,
                           int gapClosure = 0);

// Seleciona globalmente todos os pixels próximos da cor do ponto inicial.
// Retorna vazio se o contorno exceder o limite de complexidade seguro.
QPainterPath colorRangeOutline(const QImage &reference, const QPoint &seed, int tolerance);
