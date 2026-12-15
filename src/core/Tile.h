#pragma once

#include <QImage>

// Ferramentas para texturas e padrões que se repetem sem emenda.
namespace Tile {

// Desloca a imagem; o que sai por um lado volta pelo lado oposto.
QImage offset(const QImage &image, int dx, int dy);
// Repete a imagem em colunas × linhas, para conferir a emenda.
QImage repeat(const QImage &image, int columns, int rows);
// Diferença média entre as bordas opostas (0 = sem emenda, 255 = máxima).
double seamError(const QImage &image);

}
