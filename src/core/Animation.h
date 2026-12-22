#pragma once

#include <QColor>
#include <QImage>
#include <QString>
#include <QVector>

class Document;
struct Layer;

// Animação feita com as próprias camadas: cada camada solta ou pasta é um
// quadro, de baixo para cima. A de baixo pode ser um fundo fixo.
struct AudioTrack {
    QString path;       // arquivo de áudio no disco (referência, não é embutido)
    int offsetMs = 0;   // onde a faixa começa na linha do tempo
    int volume = 100;   // 0 a 200 %
    int fadeInMs = 0;   // transição de entrada, em milissegundos
    int fadeOutMs = 0;  // transição de saída, em milissegundos
    int trimStartMs = 0; // início do trecho no arquivo de origem
    int trimEndMs = 0;   // fim absoluto no arquivo de origem; zero = até o final
    bool muted = false; // silencia este clipe sem removê-lo do projeto
    quint32 trackId = 0; // clipes com o mesmo ID pertencem à mesma faixa
    int trackVolume = 100; // volume comum da faixa, de 0 a 200 %
    bool trackMuted = false; // silencia todos os clipes da faixa

    bool operator==(const AudioTrack &o) const
    {
        return path == o.path && offsetMs == o.offsetMs && volume == o.volume
            && fadeInMs == o.fadeInMs && fadeOutMs == o.fadeOutMs
            && trimStartMs == o.trimStartMs && trimEndMs == o.trimEndMs
            && muted == o.muted && trackId == o.trackId
            && trackVolume == o.trackVolume && trackMuted == o.trackMuted;
    }
};

struct AnimationSettings {
    static constexpr int MaxOnion = 3;
    static constexpr int MaxHold = 24;
    static constexpr int MaxAudioTracks = 8;
    static constexpr int MaxAudioClips = 64;

    bool enabled = false;
    int fps = 8;
    bool background = true; // a primeira camada/pasta aparece em todos os quadros
    bool loop = true;       // a reprodução recomeça sozinha
    bool pingPong = false;  // ida e volta; implica reprodução em loop
    int onionBefore = 1;    // quadros anteriores sobrepostos (0 a MaxOnion)
    int onionAfter = 1;     // quadros seguintes sobrepostos (0 a MaxOnion)
    QColor onionBeforeColor = QColor(235, 60, 70);
    QColor onionAfterColor = QColor(40, 170, 90);
    int onionBeforeOpacity = 32; // opacidade inicial em %, diminui com a distância
    int onionAfterOpacity = 22;
    bool onionEnabled = true;
    int masterVolume = 100; // volume geral da animação, em porcentagem
    bool snapClips = true; // encaixe magnético dos clipes na linha do tempo
    QVector<AudioTrack> audio;

    bool operator==(const AnimationSettings &o) const
    {
        return enabled == o.enabled && fps == o.fps && background == o.background
            && loop == o.loop && pingPong == o.pingPong
            && onionBefore == o.onionBefore && onionAfter == o.onionAfter
            && onionBeforeColor == o.onionBeforeColor && onionAfterColor == o.onionAfterColor
            && onionBeforeOpacity == o.onionBeforeOpacity
            && onionAfterOpacity == o.onionAfterOpacity
            && onionEnabled == o.onionEnabled && masterVolume == o.masterVolume
            && snapClips == o.snapClips
            && audio == o.audio;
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
// Duração de cada quadro, em tempos (1 = um quadro do fps), na ordem de frames().
QVector<int> holds(const Document &doc);
// Repete cada quadro pela sua duração; as imagens são compartilhadas, não copiadas.
QVector<QImage> expand(const QVector<QImage> &frames, const QVector<int> &holds);
// Para cada tempo da reprodução, o índice do quadro mostrado.
QVector<int> tickMap(const QVector<int> &holds);
// Mapa de reprodução; no modo ida e volta, não duplica os quadros das pontas.
QVector<int> playbackMap(const QVector<int> &holds, bool pingPong);
// Duração total da animação, em milissegundos.
int durationMs(const QVector<int> &holds, int fps);

}
