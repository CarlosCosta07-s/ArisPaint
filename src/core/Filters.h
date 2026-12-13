#pragma once

#include <QImage>

namespace Filters {

enum class Type { BrightnessContrast, HueSaturation, Levels, Blur, Grayscale, Invert,
                  Sepia, Posterize, Sharpen, Pixelate };

// Posterizar usa "a" como tons por canal, nitidez como intensidade (%) e
// pixelizar como lado do bloco. "a" e "b" dependem do filtro. Níveis usa ponto preto/branco e "c" como gama.
// A transparência é preservada, exceto no desfoque.
QImage apply(const QImage &source, Type type, int a = 0, int b = 0, qreal c = 1.0);

}
