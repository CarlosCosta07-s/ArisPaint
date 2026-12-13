#pragma once

#include <QColor>
#include <QImage>
#include <QRect>

// Materiais de preenchimento: padrões repetíveis e linhas de efeito.
namespace Materials {

enum class Kind { DotsLight, DotsMedium, DotsDark, Lines, Diagonal, CrossHatch, Grid, Checker,
                  SpeedLines, FocusLines, Image };

struct Spec {
    Kind kind = Kind::DotsMedium;
    QColor color = Qt::black;
    int scale = 100;   // porcentagem
    int angle = 0;     // graus, somado à orientação natural do material
    QImage image;      // usado por Kind::Image; mantém as próprias cores
};

// Camada transparente do tamanho da página, com o material dentro de "area".
QImage render(const QSize &page, const QRect &area, const Spec &spec);

}
