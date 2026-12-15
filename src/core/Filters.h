#pragma once

#include <QColor>
#include <QImage>
#include <QPointF>
#include <QVector>

namespace Filters {

enum class Type { BrightnessContrast, HueSaturation, Levels, Curves, ColorBalance, Blur,
                  Grayscale, Invert, Sepia, Posterize, Sharpen, Pixelate, OilPaint, Halftone,
                  GradientMap, Noise, ChromaticAberration, Outline, Glow, Threshold, GrayLevels,
                  MotionBlur, ZoomBlur, SpinBlur, FrostedGlass, Mosaic, Crystalize, HexPixelate,
                  TrianglePixelate, Pointillize, Vignette, FilmGrain, Bloom, Glitch, EdgeDetect,
                  Emboss, Relief, Solarize, CrossProcess, Wave, Ripple, Twirl, Fisheye,
                  Perspective, PencilSketch, Watercolor, Scanlines, PaperTexture, CrossFilter,
                  GodRays, LensFlare, StainedGlass, WetEdges, LensBlur,
                  ExtractLines, ColorToAlpha, ReplaceColor };

enum class Category { Color, Blur, Artistic, Retro, Painting, Texture, Lighting,
                      Distortion, Perspective };

struct Step {
    Type type = Type::BrightnessContrast;
    int a = 0;
    int b = 0;
    qreal c = 1.0;
    QColor from = Qt::black;
    QColor to = Qt::white;
};

struct Preset {
    int id = -1;
    const char *name = "";
    Category category = Category::Color;
    const char *description = "";
    QVector<Step> steps;
    bool supportsAdjustmentLayer = false;
};

const QVector<Preset> &library();
const Preset *preset(int id);
const char *categoryName(Category category);
QImage applyExtended(const QImage &source, Type type, int a, int b, qreal c,
                     const QColor &from, const QColor &to);
QImage applyPreset(const QImage &source, int id, int strength = 100);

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

// Extrair linhas transforma o claro em transparente e o escuro em traço: "a" é o
// ponto branco (60 a 255) e "b" maior que zero mantém a cor original do traço.
// Cor para transparente usa "from" e "a" como tolerância (0 a 100 %); substituir
// cor troca "from" por "to" com a mesma tolerância.
// Preto e branco usa "a" como limiar (1 a 254); tons de cinza em níveis usa "a" como
// quantidade de tons (2 a 16).
// Posterizar usa "a" como tons por canal, nitidez como intensidade (%) e
// pixelizar como lado do bloco. Retícula usa "a" como espaçamento dos pontos e
// "b" como ângulo da trama, e devolve pontos pretos sobre transparência.
// "a" e "b" dependem do filtro. Níveis usa ponto preto/branco e "c" como gama.
// Mapa de degradê troca a luminosidade pelas cores "from" → "to", com "a" como
// intensidade (%). Ruído usa "a" como força (%), aberração cromática como
// deslocamento em px e contorno como espessura em px, na cor "from". Brilho
// difuso usa "a" como raio e "b" como intensidade (%).
// A transparência é preservada, exceto em desfoque, aberração, contorno e brilho.
QImage apply(const QImage &source, Type type, int a = 0, int b = 0, qreal c = 1.0,
             const QColor &from = Qt::black, const QColor &to = Qt::white);
// Pontos de controle em coordenadas de 0 a 255, com extremos incluídos.
QImage applyCurves(const QImage &source, CurveChannel channel,
                   const QVector<QPointF> &controlPoints);
// Ajusta os eixos ciano/vermelho, magenta/verde e amarelo/azul por faixa tonal.
QImage applyColorBalance(const QImage &source, const ColorBalanceSettings &settings);

}
