#pragma once

#include "core/Animation.h"
#include "core/AutoAction.h"

#include <QColor>
#include <QImage>
#include <QObject>
#include <QPainter>
#include <QString>
#include <QtGlobal>
#include <QUndoStack>
#include <QVector>

class QUndoCommand;

struct LayerAdjustments {
    bool enabled = false;
    int brightness = 0;
    int contrast = 0;
    int hue = 0;
    int saturation = 0;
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
    int levelsBlack = 0; // níveis: 0 / 255 / 100 não mudam nada
    int levelsWhite = 255;
    int levelsGamma = 100; // em %
    int posterize = 0; // tons por canal; 0 = desligado
    int gradientStrength = 0; // mapa de degradê em %; 0 = desligado
    QColor gradientFrom = QColor(Qt::black);
    QColor gradientTo = QColor(Qt::white);
    bool operator==(const LayerAdjustments &other) const
    {
        return enabled == other.enabled && brightness == other.brightness
            && contrast == other.contrast && hue == other.hue
            && saturation == other.saturation
            && shadowsCyanRed == other.shadowsCyanRed
            && shadowsMagentaGreen == other.shadowsMagentaGreen
            && shadowsYellowBlue == other.shadowsYellowBlue
            && midtonesCyanRed == other.midtonesCyanRed
            && midtonesMagentaGreen == other.midtonesMagentaGreen
            && midtonesYellowBlue == other.midtonesYellowBlue
            && highlightsCyanRed == other.highlightsCyanRed
            && highlightsMagentaGreen == other.highlightsMagentaGreen
            && highlightsYellowBlue == other.highlightsYellowBlue
            && preserveLuminosity == other.preserveLuminosity
            && levelsBlack == other.levelsBlack && levelsWhite == other.levelsWhite
            && levelsGamma == other.levelsGamma && posterize == other.posterize
            && gradientStrength == other.gradientStrength
            && gradientFrom == other.gradientFrom && gradientTo == other.gradientTo;
    }
};

// Níveis, posterizar e mapa de degradê de um ajuste (depois das correções de cor).
QImage applyToneAdjustments(QImage image, const LayerAdjustments &adjustments);

struct LayerEffects {
    bool outlineEnabled = false;
    QColor outlineColor = QColor(20, 20, 20, 255);
    int outlineSize = 2;
    bool shadowEnabled = false;
    QColor shadowColor = QColor(0, 0, 0, 180);
    int shadowOffsetX = 4;
    int shadowOffsetY = 4;
    int shadowBlur = 8;
    int shadowOpacity = 65;
    bool glowEnabled = false;
    QColor glowColor = QColor(255, 255, 255, 180);
    int glowSize = 12;
    int glowOpacity = 45;
    bool toneEnabled = false; // os tons viram retícula de pontos
    int toneSpacing = 8;
    int toneAngle = 45;
    bool tintEnabled = false; // cor da camada: o traço escuro assume a cor
    QColor tintColor = QColor(40, 90, 220);

    bool hasEffects() const { return outlineEnabled || shadowEnabled || glowEnabled || toneEnabled || tintEnabled; }
    bool operator==(const LayerEffects &other) const
    {
        return outlineEnabled == other.outlineEnabled
            && outlineColor == other.outlineColor && outlineSize == other.outlineSize
            && shadowEnabled == other.shadowEnabled && shadowColor == other.shadowColor
            && shadowOffsetX == other.shadowOffsetX && shadowOffsetY == other.shadowOffsetY
            && shadowBlur == other.shadowBlur && shadowOpacity == other.shadowOpacity
            && glowEnabled == other.glowEnabled && glowColor == other.glowColor
            && glowSize == other.glowSize && glowOpacity == other.glowOpacity
            && toneEnabled == other.toneEnabled && toneSpacing == other.toneSpacing
            && toneAngle == other.toneAngle && tintEnabled == other.tintEnabled
            && tintColor == other.tintColor;
    }
};

struct Layer {
    QString name;
    QImage image; // sempre Format_ARGB32_Premultiplied, do tamanho da tela
    bool visible = true;
    qreal opacity = 1.0;
    QPainter::CompositionMode blend = QPainter::CompositionMode_SourceOver;
    bool clipping = false;  // aparece apenas onde a base de recorte vinculada tem pixels
    bool alphaLock = false; // pintar não altera a transparência
    quint32 groupId = 0;    // zero indica que a camada não pertence a uma pasta
    QImage mask;            // máscara raster em escala de cinza, ARGB32 premultiplicado
    bool maskEnabled = true;
    QColor labelColor; // etiqueta visual da camada; não afeta a composição
    bool locked = false; // protege pixels e máscara sem bloquear propriedades
    QByteArray object; // texto ou balão editável (ver LayerObject)
    LayerAdjustments adjustments;
    bool adjustmentLayer = false; // afeta a composição abaixo, sem armazenar pixels de arte
    LayerEffects effects; // efeitos visuais não destrutivos, calculados na composição
    int frameHold = 1;    // animação: por quantos tempos o quadro permanece na tela
    quint64 id = 0;       // identidade persistente da camada
    quint64 clippingBaseId = 0; // identidade da base de recorte; zero usa a base padrão
};

struct LayerGroup {
    quint32 id = 0;
    QString name;
    bool visible = true;
    qreal opacity = 1.0;
    bool locked = false; // protege todos os membros da pasta
};

// Resolve todas as bases de recorte em uma passagem O(n); entradas sem base válida são -1.
QVector<int> clippingBases(const QVector<Layer> &layers);
// Índice da camada que serve de máscara para "i", ou -1 se "i" não é recortada.
int clippingBase(const QVector<Layer> &layers, int i);

// Desenha a pilha de camadas recortada em "area" sobre "p" (origem em area.topLeft()).
// "replacement", se não for nulo, substitui os pixels da camada "replaced" (prévia).
void composeLayers(QPainter &p, const QVector<Layer> &layers,
                   const QVector<LayerGroup> &groups, const QRect &area,
                   int replaced = -1, const QImage *replacement = nullptr,
                   int soloLayer = -1);

// Imagem em edição: pilha de camadas (índice 0 = fundo) e histórico.
// Toda alteração passa pelo histórico, então pode ser desfeita.
class Document : public QObject {
    Q_OBJECT
public:
    static constexpr int MaxSide = 8192;
    static constexpr int MaxLayers = 100;
    static constexpr quint64 MaxPixels = 33554432ULL;
    static constexpr quint64 MaxDocumentBytes = 512ULL * 1024ULL * 1024ULL;
    static constexpr quint64 DefaultUndoHistoryBudget = 256ULL * 1024ULL * 1024ULL;

    explicit Document(QObject *parent = nullptr);
    // Limite adicional para os dados retidos por desfazer/refazer.
    void setUndoHistoryBudget(quint64 bytes);
    quint64 undoHistoryBudget() const { return m_undoHistoryBudget; }
    bool undoHistoryTrimming() const { return m_undoHistoryTrimming; }
    // Agrupa várias mutações num único comando compatível com o orçamento de memória.
    void beginUndoMacro(const QString &text);
    void endUndoMacro();

    // Substituem o documento inteiro e limpam o histórico.
    void reset(const QSize &size, const QColor &background);
    void load(const QSize &size, const QVector<Layer> &layers,
              const QVector<LayerGroup> &groups = {},
              const QColor &rulerColor = QColor(150, 90, 230),
              const QColor &symmetryRulerColor = QColor(0, 150, 255));
    bool cropToRect(const QRect &area);
    // Ajusta a tela a uma área numérica que pode ultrapassar os limites atuais.
    bool trimCanvas(const QRect &area, qreal angleDegrees = 0.0);

    QSize size() const { return m_size; }
    QRect rect() const { return QRect(QPoint(0, 0), m_size); }
    int layerCount() const { return m_layers.size(); }
    const Layer &layer(int i) const { return m_layers.at(i); }
    const QVector<Layer> &layers() const { return m_layers; }
    const QVector<LayerGroup> &groups() const { return m_groups; }
    const QColor &rulerColor() const { return m_rulerColor; }
    const QColor &symmetryRulerColor() const { return m_symmetryRulerColor; }
    bool setRulerColors(const QColor &ruler, const QColor &symmetry);
    const AnimationSettings &animation() const { return m_animation; }
    void setAnimation(const AnimationSettings &settings); // com histórico
    void loadAnimation(const AnimationSettings &settings); // ao abrir um projeto
    // Operações em faixas de camadas, usadas pelos quadros da animação.
    bool insertBlankLayer(int position, const QString &name);
    bool duplicateRange(int first, int last);
    void removeRange(int first, int last);
    void swapRanges(int first, int middle, int last); // [first,middle] <-> (middle,last]
    const LayerGroup *group(quint32 id) const;
    // Páginas da obra; a entrada da página aberta fica vazia (ver Pages).
    const QVector<QByteArray> &pages() const { return m_pages; }
    int pageCount() const { return m_pages.size(); }
    int currentPage() const { return m_page; }
    void setPages(const QVector<QByteArray> &pages, int current);
    // Assume o conteúdo de um documento recém-lido (limpa o histórico).
    void adopt(const Document &other);
    int activeIndex() const { return m_active; }
    bool soloMode() const { return m_soloMode; }
    void setSoloMode(bool enabled);
    // Estados efetivos: consideram também a pasta que contém a camada.
    bool isLayerShown(int i) const;
    bool isLayerLocked(int i) const;
    const Layer &activeLayer() const { return m_layers.at(m_active); }
    void setActiveIndex(int i);
    QUndoStack *undoStack() { return &m_undo; }

    void addLayer();
    void addAdjustmentLayer();
    void duplicateLayer();
    void removeLayer();
    void moveLayer(int delta);
    // Move uma camada solta ou um bloco de pasta para antes/depois do alvo.
    bool moveLayerTo(int sourceIndex, int targetIndex, bool placeAbove);
    // Move várias camadas soltas e pastas completas como um único bloco.
    bool moveLayersTo(const QVector<int> &sourceIndices, int targetIndex, bool placeAbove,
                      QVector<int> *oldToNew = nullptr);
    // Move camadas soltas e pastas completas para o topo ou a base, mantendo o fundo fixo.
    bool moveItemsToEdge(const QVector<int> &sourceIndices, bool toTop,
                         QVector<int> *oldToNew = nullptr);
    // Desloca os blocos selecionados em uma posição, sem separar pastas.
    bool moveItemsByStep(const QVector<int> &sourceIndices, int delta,
                         QVector<int> *oldToNew = nullptr);
    void mergeDown();
    // Junta todas as camadas visíveis em uma só; as ocultas continuam acima, fora de pastas.
    void mergeVisible();
    void renameLayer(int i, const QString &name);
    void setLayerLabelColor(int i, const QColor &color);
    void setLayerVisible(int i, bool visible);
    bool setItemsVisible(const QVector<int> &layerIndices,
                         const QVector<quint32> &groupIds, bool visible);
    // Ajusta a opacidade de camadas e pastas selecionadas em uma operação.
    bool setItemsOpacity(const QVector<int> &layerIndices,
                         const QVector<quint32> &groupIds, qreal opacity);
    // Aplica recorte e bloqueio alfa a todas as camadas selecionadas, incluindo pastas.
    bool setItemsClipping(const QVector<int> &layerIndices,
                          const QVector<quint32> &groupIds, bool clipping);
    bool setItemsAlphaLock(const QVector<int> &layerIndices,
                           const QVector<quint32> &groupIds, bool locked);
    // Bloqueia/desbloqueia camadas e pastas em lote, respeitando bloqueios herdados.
    bool setItemsLocked(const QVector<int> &layerIndices,
                        const QVector<quint32> &groupIds, bool locked);
    // Aplica ou remove a etiqueta de cor das camadas e dos membros das pastas selecionadas.
    bool setItemsLabelColor(const QVector<int> &layerIndices,
                            const QVector<quint32> &groupIds, const QColor &color);
    // Aplica um modo de mesclagem comum às camadas e aos membros das pastas selecionadas.
    bool setItemsBlend(const QVector<int> &layerIndices,
                       const QVector<quint32> &groupIds, QPainter::CompositionMode blend);
    bool setItemsMaskEnabled(const QVector<int> &layerIndices,
                             const QVector<quint32> &groupIds, bool enabled);
    // Duplica camadas soltas e pastas completas em uma única operação.
    bool duplicateItems(const QVector<int> &layerIndices,
                        const QVector<quint32> &groupIds);
    // Exclui camadas soltas e pastas completas em uma única operação.
    bool removeItems(const QVector<int> &layerIndices,
                     const QVector<quint32> &groupIds);
    void setLayerOpacity(int i, qreal opacity);
    void setLayerBlend(int i, QPainter::CompositionMode blend);
    void setLayerClipping(int i, bool clipping);
    // Define uma base de recorte específica que deve estar abaixo da camada.
    bool setLayerClippingBase(int i, quint64 baseLayerId);
    void setLayerAlphaLock(int i, bool lock);
    void setLayerLocked(int i, bool locked);
    void setLayerFrameHold(int i, int hold); // duração do quadro na animação
    void setLayerAdjustments(int i, const LayerAdjustments &adjustments);
    void setLayerEffects(int i, const LayerEffects &effects);
    bool addLayerMask(int i);
    // Cria uma máscara inicial a partir de uma imagem de cobertura em tons de cinza.
    bool addLayerMask(int i, const QImage &initialMask);
    bool removeLayerMask(int i);
    void setLayerMaskEnabled(int i, bool enabled);
    bool invertLayerMask(int i);
    // Incorpora a máscara aos pixels; só para camadas raster sem efeitos ativos.
    bool applyLayerMask(int i);
    bool createGroup(const QVector<int> &layerIndices, const QString &name);
    bool ungroup(quint32 id);
    void renameGroup(quint32 id, const QString &name);
    void setGroupVisible(quint32 id, bool visible);
    void setGroupOpacity(quint32 id, qreal opacity);
    void setGroupLocked(quint32 id, bool locked);
    // Cria uma camada com "image" na posição "topLeft" (usado ao colar).
    void addImageLayer(const QImage &image, const QPoint &topLeft, const QString &name = QString(),
                       const QByteArray &object = QByteArray());
    // Redesenha uma camada de texto ou balão em uma única etapa de histórico.
    void updateObjectLayer(int index, const QImage &image, const QString &name,
                           const QByteArray &object);

    // Traço numa camada vetorial: guarda só a área alterada e os dados dos traços.
    void updateVectorLayer(int layer, const QRect &area, const QImage &pixels,
                           const QByteArray &object, const QString &text);

    // Substitui os pixels de uma área da camada, registrando no histórico.
    void replacePixels(int layer, const QRect &area, const QImage &pixels, const QString &text);
    void replaceMaskPixels(int layer, const QRect &area, const QImage &pixels, const QString &text);

    QImage composite() const;
    static QImage blankImage(const QSize &size);

signals:
    void pixelsChanged(const QRect &area);
    void layersChanged();
    void replaced(); // o documento inteiro foi trocado
    void rulerColorsChanged();
    void animationChanged();
    void pagesChanged();
    void stepDone(const AutoAction::Step &step); // para gravar ações automáticas
    void undoHistoryTrimmed(int retainedCommands);

private:
    friend class PixelCommand;
    friend class VectorCommand;
    friend class LayersCommand;
    friend class CropCommand;
    friend class RulerColorsCommand;
    friend class AnimationCommand;
    AnimationSettings m_animation;
    QVector<QByteArray> m_pages{QByteArray()};
    int m_page = 0;
    void changeLayers(const QVector<Layer> &layers, int active, const QString &text,
                      int mergeKey = -1, const QVector<LayerGroup> *groups = nullptr);
    void pushUndoCommand(QUndoCommand *command);
    void enforceUndoHistoryBudget();

    int m_undoMacroDepth = 0;
    bool m_undoMacroModified = false;
    QString m_undoMacroText;
    QVector<Layer> m_undoMacroBeforeLayers;
    QVector<LayerGroup> m_undoMacroBeforeGroups;
    int m_undoMacroBeforeActive = 0;

    QSize m_size;
    QVector<Layer> m_layers;
    QVector<LayerGroup> m_groups;
    QColor m_rulerColor = QColor(150, 90, 230);
    QColor m_symmetryRulerColor = QColor(0, 150, 255);
    quint32 m_nextGroupId = 1;
    quint64 m_nextLayerId = 1;
    int m_active = 0;
    bool m_soloMode = false; // visualização temporária; nunca altera visibilidade/histórico
    quint64 m_undoHistoryBudget = DefaultUndoHistoryBudget;
    bool m_undoHistoryTrimming = false;
    QUndoStack m_undo;
};
