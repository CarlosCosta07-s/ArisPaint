#pragma once

#include <QImage>
#include <QString>
#include <QVector>

class Document;
struct Layer;

// Animação feita com as próprias camadas: cada camada solta ou pasta é um
// quadro, de baixo para cima. A de baixo pode ser um fundo fixo.
struct AnimationSettings {
    bool enabled = false;
    int fps = 8;
    bool background = true; // a primeira camada/pasta aparece em todos os quadros

    bool operator==(const AnimationSettings &o) const
    {
        return enabled == o.enabled && fps == o.fps && background == o.background;
    }
};

namespace Animation {

struct Unit {
    int first = 0;
    int last = 0;
    quint32 groupId = 0;
};

QVector<Unit> units(const QVector<Layer> &layers);
// Posição, em units(), do primeiro quadro (1 quando há fundo fixo).
int firstFrame(const Document &doc);
int unitOf(const QVector<Unit> &units, int layer);
// Camadas do documento que aparecem com o quadro "unit" (e o fundo, se pedido).
QVector<bool> shownLayers(const Document &doc, int unit, bool background);
QImage render(const Document &doc, const QVector<bool> &shown);
// Todos os quadros, já com o fundo.
QVector<QImage> frames(const Document &doc);

}
