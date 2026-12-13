#pragma once

#include <QImage>

namespace Comic {

struct FrameLayout {
    int rows = 2;
    int columns = 2;
    int margin = 60;   // borda da página, em pixels
    int gutter = 24;   // espaço entre quadros
    int border = 6;    // espessura do contorno
};

// Camada de quadros: branca fora deles, transparente por dentro e com contorno
// preto, para a arte das camadas de baixo aparecer só dentro. Devolve uma imagem
// nula se os quadros não couberem na página.
QImage frames(const QSize &page, const FrameLayout &layout);

}
