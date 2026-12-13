#pragma once

#include <QFont>
#include <QImage>
#include <QRectF>
#include <QString>

namespace Comic {

struct Balloon {
    enum class Shape { Oval, Rounded, Thought, Shout, Caption };
    // Para onde o rabicho aponta.
    enum class Tail { None, DownLeft, Down, DownRight, Left, Right, UpLeft, Up, UpRight };

    Shape shape = Shape::Oval;
    Tail tail = Tail::DownLeft;
    QRectF body;               // corpo do balão, em coordenadas da imagem
    qreal tailLength = 60;
    qreal border = 4;
    QString text;
    QFont font;
    int fontSize = 0;          // em pixels; 0 = o maior que couber
};

// Área do corpo reservada ao texto.
QRectF textArea(const Balloon &balloon);

// Maior tamanho de fonte com que o texto cabe na área reservada (mínimo 6).
int fittedFontSize(const Balloon &balloon);

// Camada transparente do tamanho da página com o balão desenhado.
QImage balloonLayer(const QSize &page, const Balloon &balloon);

}
