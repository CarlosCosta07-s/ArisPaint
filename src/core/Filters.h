#pragma once

#include <QImage>

namespace Filters {

enum class Type { BrightnessContrast, HueSaturation, Levels, Blur, Grayscale, Invert };

// "a" e "b" dependem do filtro. Níveis usa ponto preto/branco e "c" como gama.
// A transparência é preservada, exceto no desfoque.
QImage apply(const QImage &source, Type type, int a = 0, int b = 0, qreal c = 1.0);

}
