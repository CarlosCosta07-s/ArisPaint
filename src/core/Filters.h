#pragma once

#include <QImage>
#include <QPointF>
#include <QVector>

namespace Filters {

enum class Type { BrightnessContrast, HueSaturation, Levels, Curves, ColorBalance, Blur,
                  Grayscale, Invert, Sepia, Posterize, Sharpen, Pixelate, OilPaint, Halftone };

struct ColorBalanceSettings {
    int shadowsCyanRed = 0;
    int shadowsMagentaGreen = 0;
    int shadowsYellowBlue = 0;
    int midtonesCyanRed = 0;
    int midtonesMagentaGreen = 0;
    int midtonesYellowBlue = 0;
    int highlightsCyanRed = 0;
    int highlightsMagentaGreen = 0;
    int highlightsYellowBlue = 0;
    bool preserveLuminosity = true;
};

enum class CurveChannel { RGB, Red, Green, Blue };

// Posterizar usa "a" como tons por canal, nitidez como intensidade (%) e
// pixelizar como lado do bloco. Retícula usa "a" como espaçamento dos pontos e
// "b" como ângulo da trama, e devolve pontos pretos sobre transparência.
// "a" e "b" dependem do filtro. Níveis usa ponto preto/branco e "c" como gama.
// A transparência é preservada, exceto no desfoque.
QImage apply(const QImage &source, Type type, int a = 0, int b = 0, qreal c = 1.0);
// Pontos de controle em coordenadas de 0 a 255, com extremos incluídos.
QImage applyCurves(const QImage &source, CurveChannel channel,
                   const QVector<QPointF> &controlPoints);
// Ajusta os eixos ciano/vermelho, magenta/verde e amarelo/azul por faixa tonal.
QImage applyColorBalance(const QImage &source, const ColorBalanceSettings &settings);

}
