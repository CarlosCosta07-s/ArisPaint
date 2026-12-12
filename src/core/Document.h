#pragma once

#include <QImage>
#include <QObject>
#include <QPainter>
#include <QUndoStack>
#include <QVector>

struct Layer {
    QString name;
    QImage image; // sempre Format_ARGB32_Premultiplied, do tamanho da tela
    bool visible = true;
    qreal opacity = 1.0;
    QPainter::CompositionMode blend = QPainter::CompositionMode_SourceOver;
};

// Imagem em edição: pilha de camadas (índice 0 = fundo) e histórico.
// Toda alteração passa pelo histórico, então pode ser desfeita.
class Document : public QObject {
    Q_OBJECT
public:
    static constexpr int MaxSide = 8192;
    static constexpr int MaxLayers = 100;
    static constexpr quint64 MaxPixels = 33554432ULL;
    static constexpr quint64 MaxDocumentBytes = 512ULL * 1024ULL * 1024ULL;

    explicit Document(QObject *parent = nullptr);

    // Substituem o documento inteiro e limpam o histórico.
    void reset(const QSize &size, const QColor &background);
    void load(const QSize &size, const QVector<Layer> &layers);
    bool cropToRect(const QRect &area);

    QSize size() const { return m_size; }
    QRect rect() const { return QRect(QPoint(0, 0), m_size); }
    int layerCount() const { return m_layers.size(); }
    const Layer &layer(int i) const { return m_layers.at(i); }
    const QVector<Layer> &layers() const { return m_layers; }
    int activeIndex() const { return m_active; }
    const Layer &activeLayer() const { return m_layers.at(m_active); }
    void setActiveIndex(int i);
    QUndoStack *undoStack() { return &m_undo; }

    void addLayer();
    void duplicateLayer();
    void removeLayer();
    void moveLayer(int delta);
    void mergeDown();
    void renameLayer(int i, const QString &name);
    void setLayerVisible(int i, bool visible);
    void setLayerOpacity(int i, qreal opacity);
    void setLayerBlend(int i, QPainter::CompositionMode blend);

    // Substitui os pixels de uma área da camada, registrando no histórico.
    void replacePixels(int layer, const QRect &area, const QImage &pixels, const QString &text);

    QImage composite() const;
    static QImage blankImage(const QSize &size);

signals:
    void pixelsChanged(const QRect &area);
    void layersChanged();

private:
    friend class PixelCommand;
    friend class LayersCommand;
    friend class CropCommand;
    void changeLayers(const QVector<Layer> &layers, int active, const QString &text, int mergeKey = -1);

    QSize m_size;
    QVector<Layer> m_layers;
    int m_active = 0;
    QUndoStack m_undo;
};
