#pragma once

#include <QImage>
#include <QPointF>
#include <QVector>

namespace Filters {

enum class Type { BrightnessContrast, HueSaturation, Levels, Curves, Blur, Grayscale, Invert,
                  Sepia, Posterize, Sharpen, Pixelate, OilPaint };

enum class CurveChannel { RGB, Red, Green, Blue };

// Posterizar usa "a" como tons por canal, nitidez como intensidade (%) e
// pixelizar como lado do bloco. "a" e "b" dependem do filtro. Níveis usa ponto preto/branco e "c" como gama.
// A transparência é preservada, exceto no desfoque.
QImage apply(const QImage &source, Type type, int a = 0, int b = 0, qreal c = 1.0);
// Pontos de controle em coordenadas de 0 a 255, com extremos incluídos.
QImage applyCurves(const QImage &source, CurveChannel channel,
                   const QVector<QPointF> &controlPoints);

}
