#pragma once

#include "core/Balloon.h"

#include <QByteArray>
#include <QColor>
#include <QImage>
#include <QPoint>

class Document;

// Texto e balões continuam editáveis: a camada guarda os dados e uma impressão
// digital do desenho. Mover a camada é permitido; se os pixels forem alterados
// (pintar, filtrar, girar), ela passa a ser um desenho comum.
namespace LayerObject {

enum class Kind { None = 0, Text = 1, Balloon = 2 };

struct Text {
    QString text;
    QFont font;              // com o tamanho em pixels
    QColor color = Qt::black; // o alfa guarda a opacidade
    QPoint position;         // canto superior esquerdo da caixa
    int boxWidth = 400;
    int alignment = Qt::AlignLeft;
};

struct Object {
    Kind kind = Kind::None;
    Text text;
    Comic::Balloon balloon;
};

QImage renderText(const QSize &page, const Text &text);

// "rendered" é a imagem da camada recém-desenhada, do tamanho da página.
QByteArray pack(const Text &text, const QImage &rendered);
QByteArray pack(const Comic::Balloon &balloon, const QImage &rendered);

// Devolve o objeto, já na posição atual, ou Kind::None se o desenho mudou.
Object unpack(const QByteArray &data, const QImage &current);

// Camada visível mais alta com um objeto desse tipo sob o ponto, ou -1.
int layerAt(const Document &doc, const QPoint &point, Kind kind);

}
