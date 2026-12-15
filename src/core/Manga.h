#pragma once

#include <QImage>
#include <QLine>
#include <QPoint>
#include <QRect>
#include <QSize>
#include <QString>
#include <QVector>

// Ferramentas de manuscrito: papel, sangria, margens, retículas, linhas de
// movimento e divisão de quadros.
namespace Manga {

struct Paper {
    QString name;
    double widthMm;
    double heightMm;
};

// Tamanhos de papel acabado (já cortado), em milímetros.
QVector<Paper> papers();

struct Manuscript {
    double trimWidthMm = 182;   // papel acabado
    double trimHeightMm = 257;
    int dpi = 350;
    double bleedMm = 3;         // sangria: área além do corte
    double safeMarginMm = 10;   // margem interna: nada importante fora dela
};

int mmToPx(double mm, int dpi);
QSize canvasSize(const Manuscript &m);   // papel + sangria dos quatro lados
QRect trimRect(const Manuscript &m);     // papel acabado dentro da tela
QRect safeRect(const Manuscript &m);     // área segura (margem interna)
// Camada de guias: sangria tingida, linha de corte e margem segura tracejada.
QImage guides(const Manuscript &m);

enum class ToneShape { Dots, Lines, Cross };
struct Tone {
    ToneShape shape = ToneShape::Dots;
    int density = 30;   // porcentagem de cobertura de tinta (1 a 99)
    int lpi = 60;       // linhas por polegada
    int angle = 45;
    int dpi = 350;
    QColor color = Qt::black;
};
// Retícula do tamanho da página: tinta sobre fundo transparente.
QImage tone(const QSize &size, const Tone &spec);

enum class SpeedLineKind { Focus, Motion, Impact };
struct SpeedLines {
    SpeedLineKind kind = SpeedLineKind::Focus;
    QPointF center{0.5, 0.5}; // posição relativa, para Concentração e Impacto
    int count = 90;
    int angle = 0;            // direção do movimento, em graus
    int clearRadius = 20;     // % do menor lado deixado livre no centro
    int thickness = 100;      // % da espessura padrão
    quint32 seed = 7;
    QColor color = Qt::black;
};
QImage speedLines(const QSize &size, const SpeedLines &spec);

struct Divide {
    QPointF point{0.5, 0.5}; // posição relativa do corte
    int angle = 0;           // 0 = linha horizontal, 90 = vertical
    int gutter = 24;         // espaço branco entre os quadros
    int border = 6;
    bool onlyPanelAtPoint = false;
};
// Divide quadros de uma camada de quadros (transparente por dentro). Devolve a
// camada alterada; imagem nula se o corte não atinge nenhum quadro.
QImage dividePanels(const QImage &frames, const Divide &spec);

}
