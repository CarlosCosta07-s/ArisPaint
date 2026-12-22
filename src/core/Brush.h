#pragma once

#include "core/BrushDynamics.h"

#include <QColor>
#include <QImage>
#include <QPainterPath>
#include <QPointF>
#include <QVector>
#include <QtGlobal>

enum class BrushTipShape { Round = 0, Square = 1, Diamond = 2 };
enum class BrushTexturePattern { None = 0, Paper = 1, Canvas = 2, Grain = 3, Dots = 4 };
enum class PressureCurve { Linear = 0, Sensitive = 1, Firm = 2, S = 3 };

// Curvas personalizadas usam coordenadas de 0 a 255. Uma lista vazia mantém
// a resposta PressureCurve legada.
QVector<QPointF> normalizeBrushPressureCurve(const QVector<QPointF> &source);
qreal brushPressureResponse(qreal pressure, PressureCurve fallback,
                            const QVector<QPointF> &customCurve = {});

// Combina a suavização legada com correções constantes e dependentes da velocidade.
qreal strokeStabilizerAlpha(qreal legacyAmount, qreal constantCorrection,
                            qreal fastCorrection, qreal speedPixelsPerMs);
// Ajusta a resposta do filtro exponencial pelo tempo real entre eventos.
// O valor de referência de strokeStabilizerAlpha corresponde a 60 Hz.
qreal timeAdjustedStrokeStabilizerAlpha(qreal alphaAt60Hz, qreal elapsedMs);
// Smooths pressure with the same time-normalized response as the stroke stabilizer.
qreal smoothStrokePressure(qreal previousPressure, qreal inputPressure,
                           qreal alphaAt60Hz, qreal elapsedMs);
qreal smoothStrokeAngle(qreal previousAngle, qreal inputAngle,
                        qreal alphaAt60Hz, qreal elapsedMs);
// Interpolates wet paint colors in perceptually uniform OKLab space.
QColor blendWetColorsPerceptually(const QColor &first, const QColor &second,
                                  qreal amount);

// Returns a tip path centered at the origin, with the requested diameter.
QPainterPath brushTipPath(BrushTipShape shape, qreal diameter);
// Returns a deterministic 32x32 grayscale tile, or a null image for None.
QImage brushTextureMask(BrushTexturePattern pattern);
QImage scaleBrushTextureMask(const QImage &mask, qreal scalePercent);
QImage normalizeBrushTextureImage(const QImage &source);
// Edita máscaras importadas sem alterar o recurso original.
QImage invertBrushTextureMask(const QImage &source);
QImage cropBrushTipTransparentMargins(const QImage &source);
QImage invertBrushTipAlphaMask(const QImage &source);
QImage tintBrushTipImage(const QImage &alphaMask, const QColor &color);

struct BrushSettings;
// O ponto e suas cópias de simetria numa tela do tamanho informado (sem repetições).
QVector<QPointF> symmetryPoints(const QPointF &point, const QSize &canvas, const BrushSettings &settings);
// Projeção curta do próximo ponto; usada apenas como indicação visual, nunca gravada no traço.
QPointF predictStrokePoint(const QPointF &previous, const QPointF &current,
                           qreal elapsedMs, qreal horizonMs = 32.0,
                           qreal maxDistance = 24.0);

struct BrushSettings {
    qreal size = 12;          // diâmetro da ponta em pixels
    qreal opacity = 1.0;      // opacidade do traço inteiro
    qreal hardness = 0.8;     // 1 = borda dura
    qreal spacing = 8.0;      // distância entre carimbos, em % do tamanho
    qreal scatterAmount = 0.0; // dispersão radial máxima, em % do tamanho
    qreal sizeVariation = 0.0; // variação determinística do diâmetro de cada carimbo, em %
    qreal rotationVariation = 0.0; // variação determinística do ângulo de cada carimbo, em graus
    qreal hueVariation = 0.0; // variação aleatória da matiz por carimbo, em graus
    qreal saturationVariation = 0.0; // variação aleatória da saturação por carimbo, em %
    qreal valueVariation = 0.0; // variação aleatória do brilho por carimbo, em %
    qreal colorPickup = 0.0; // intensidade de coleta da cor da camada atual, em %
    bool colorPickupVisibleLayers = false; // coleta da composição visível em vez da camada ativa
    qreal wetMix = 0.0; // mistura da cor coletada com o carimbo anterior, em %
    qreal fadeStart = 0.0; // comprimento do afilamento inicial, em % do diâmetro
    qreal fadeEnd = 0.0; // comprimento do afilamento final, em % do diâmetro
    qreal stabilizer = 0.2; // suavização básica legada, entre 0 e 0.95
    qreal constantStabilizer = 0.0; // correção adicional uniforme, de 0 a 100
    qreal fastStabilizer = 0.0; // correção adicional proporcional à velocidade, de 0 a 100
    bool disableStrokePrediction = false; // desativa a indicação visual preditiva apenas neste pincel
    int scatterCount = 1;      // total de carimbos por ponto-base
    BrushTexturePattern texturePattern = BrushTexturePattern::None;
    qreal textureIntensity = 0.0; // 0 = sem modulação; 100 = intensidade máxima
    QImage customTexture;         // azulejo em tons de cinza importado de PNG
    qreal textureScale = 100.0;    // escala do azulejo em porcentagem
    qreal tipRotation = 0.0;  // rotação da ponta em graus
    BrushTipShape tipShape = BrushTipShape::Round;
    QImage customTip;          // máscara alfa importada de PNG, fundo transparente
    bool pressureSize = true; // pressão da caneta altera o tamanho
    bool pressureOpacity = false; // pressão da caneta altera a opacidade
    bool pressureHardness = false; // pressão da caneta altera a dureza da ponta geométrica
    qreal pressureSizeMinimum = 5.0; // diâmetro mínimo sob pressão baixa, em % do tamanho
    qreal pressureOpacityMinimum = 0.0; // opacidade mínima sob pressão baixa, em %
    qreal pressureHardnessMinimum = 0.0; // dureza mínima sob pressão baixa, em %
    bool tiltAffectsShape = false; // inclinação afina pontas geométricas
    qreal tiltShapeMinimum = 35.0; // espessura mínima em % na inclinação máxima
    PressureCurve pressureCurve = PressureCurve::Linear; // resposta padrão para pressão
    QVector<QPointF> pressureSizeCurve; // resposta personalizada para o diâmetro
    QVector<QPointF> pressureOpacityCurve; // resposta personalizada para a opacidade
    bool rotationFollowsStylus = false; // rotação do corpo da caneta, quando disponível
    bool rotationFollowsTilt = false; // direção da inclinação da caneta
    bool rotationFollowsDirection = false; // gira a ponta conforme a direção do traço
    bool antialias = true;    // false = bordas sem suavização
    bool mirror = false;      // espelho em torno do eixo vertical, orientável
    bool mirrorVertical = false; // espelho no eixo perpendicular
    int radial = 1;           // repetições em torno do centro (1 = desligado)
    QPointF symmetryCenter = QPointF(0.5, 0.5); // origem normalizada da simetria
    qreal symmetryAngle = 0.0; // rotação dos eixos de espelho, em graus
    bool tileX = false;       // textura contínua: o que passa da borda reaparece do outro lado
    bool tileY = false;
    // Dinâmica completa por carimbo (curvas de entrada); nula = motor padrão.
    std::shared_ptr<const BrushDynamics> dynamics;
};

// Um traço é pintado em um buffer separado e só depois aplicado à camada,
// para que a opacidade não se acumule onde o traço cruza a si mesmo.
class QPainter;

class Stroke {
public:
    Stroke(const QSize &canvas, const BrushSettings &settings, const QColor &color,
           const QImage &pickupSource = QImage());

    // Acrescenta um ponto e devolve a área alterada.
    QRect addPoint(const QPointF &pos, qreal pressure, qreal stylusRotation = 0.0,
                   qreal tiltAngle = 0.0, qreal tiltMagnitude = 0.0);
    // Finaliza o traço e aplica o afilamento final, se configurado.
    QRect finish();

    const QImage &buffer() const { return m_buffer; }
    QRect bounds() const { return m_bounds; }

private:
    struct DabPoint {
        QPointF position;
        qreal pressure = 1.0;
        qreal directionDegrees = 0.0;
        qreal stylusRotation = 0.0;
        qreal tiltAngle = 0.0;
        qreal tiltMagnitude = 0.0;
        qreal distance = 0.0;
    };

    QRect dab(const QPointF &pos, qreal pressure, qreal directionDegrees,
              qreal stylusRotation, qreal tiltAngle, qreal tiltMagnitude,
              qreal taperScale);
    quint32 nextRandom();

    // Motor com curvas de entrada (pressão, velocidade, aleatório, traço, direção, inclinação…).
    struct DabOverride {
        qreal radius = 1.0;
        qreal hardness = 0.8;
        qreal opacity = 1.0;
        qreal ratio = 1.0;
        qreal angle = 0.0;
        QColor color;
    };
    struct DynamicState;
    QRect addPointDynamic(const QPointF &pos, qreal pressure, qreal tiltAngle,
                          qreal tiltMagnitude);
    const DabOverride *m_override = nullptr;
    std::shared_ptr<DynamicState> m_dyn;

    BrushSettings m_settings;
    QColor m_color;
    QColor m_wetColor;
    QImage m_pickupSource;
    QImage m_buffer;
    QPainter *m_activePainter = nullptr;
    QImage m_customTip;
    QRect m_customTipAlphaBounds;
    QImage m_tintedTipBuffer;
    QImage m_textureAlphaMask;
    QImage m_stampBuffer;
    QRect m_bounds;
    QVector<DabPoint> m_dabs;
    QPointF m_last;
    qreal m_lastPressure = 1;
    qreal m_lastStylusRotation = 0;
    qreal m_lastTiltAngle = 0;
    qreal m_lastTiltMagnitude = 0;
    qreal m_carry = 0;
    qreal m_nextDabSpacing = 1.0;
    qreal m_strokeLength = 0.0;
    qreal m_lastDirectionDegrees = 0.0;
    quint32 m_randomState = 0x9e3779b9U;
    quint32 m_randomSeed = 0x9e3779b9U;
    bool m_wetColorStarted = false;
    bool m_started = false;
    bool m_finished = false;
};
