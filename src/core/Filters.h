#pragma once

#include <QImage>

namespace Filters {

enum class Type { BrightnessContrast, HueSaturation, Blur, Grayscale, Invert };

// "a" e "b" dependem do filtro: brilho/contraste (-100..100), matiz (-180..180) e
// saturação (-100..100), ou raio do desfoque (a). A transparência é preservada,
// exceto no desfoque.
QImage apply(const QImage &source, Type type, int a = 0, int b = 0);

}
