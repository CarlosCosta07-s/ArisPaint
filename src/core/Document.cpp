#include "core/Document.h"

#include <QUndoCommand>

#include <algorithm>

namespace {

bool validDocumentSize(const QSize &size)
{
    if (size.width() < 1 || size.height() < 1
        || size.width() > Document::MaxSide || size.height() > Document::MaxSide) {
        return false;
    }

    const quint64 pixels = static_cast<quint64>(size.width())
        * static_cast<quint64>(size.height());
    return pixels <= Document::MaxPixels;
}

bool fitsMemoryBudget(const QSize &size, qsizetype layerCount)
{
    if (layerCount < 1)
        return false;

    const quint64 pixels = static_cast<quint64>(size.width())
        * static_cast<quint64>(size.height());
    const quint64 bytesPerLayer = pixels * 4ULL;
    return bytesPerLayer <= Document::MaxDocumentBytes
        / static_cast<quint64>(layerCount);
}

}

class PixelCommand : public QUndoCommand {
public:
    PixelCommand(Document *doc, int layer, const QRect &area, const QImage &after, const QString &text)
        : QUndoCommand(text), m_doc(doc), m_layer(layer), m_area(area),
          m_before(doc->m_layers[layer].image.copy(area)), m_after(after) {}

    void undo() override { write(m_before); }
    void redo() override { write(m_after); }

private:
    void write(const QImage &pixels)
    {
        QPainter p(&m_doc->m_layers[m_layer].image);
        p.setCompositionMode(QPainter::CompositionMode_Source);
        p.drawImage(m_area.topLeft(), pixels);
        p.end();
        emit m_doc->pixelsChanged(m_area);
    }

    Document *m_doc;
    int m_layer;
    QRect m_area;
    QImage m_before;
    QImage m_after;
};

// Guarda a lista de camadas antes e depois. QImage compartilha os pixels,
// então só ocupa memória o que de fato mudou.
class LayersCommand : public QUndoCommand {
public:
    LayersCommand(Document *doc, const QVector<Layer> &after, int active, const QString &text, int mergeKey)
        : QUndoCommand(text), m_doc(doc), m_before(doc->m_layers), m_after(after),
          m_activeBefore(doc->m_active), m_activeAfter(active), m_mergeKey(mergeKey) {}

    void undo() override { apply(m_before, m_activeBefore); }
    void redo() override { apply(m_after, m_activeAfter); }

    // Junta ajustes seguidos (ex.: arrastar a opacidade) em um passo só.
    int id() const override { return m_mergeKey; }
    bool mergeWith(const QUndoCommand *other) override
    {
        const auto *next = static_cast<const LayersCommand *>(other);
        m_after = next->m_after;
        m_activeAfter = next->m_activeAfter;
        return true;
    }

private:
    void apply(const QVector<Layer> &layers, int active)
    {
        m_doc->m_layers = layers;
        m_doc->m_active = active;
        emit m_doc->layersChanged();
        emit m_doc->pixelsChanged(m_doc->rect());
    }

    Document *m_doc;
    QVector<Layer> m_before;
    QVector<Layer> m_after;
    int m_activeBefore;
    int m_activeAfter;
    int m_mergeKey;
};


// A tela e todas as camadas são armazenadas em conjunto para que o recorte
// possa ser desfeito e refeito sem perder os dados que ficaram fora da área.
class CropCommand : public QUndoCommand {
public:
    CropCommand(Document *doc, const QSize &afterSize, const QVector<Layer> &afterLayers)
        : QUndoCommand(QObject::tr("Recortar tela")), m_doc(doc),
          m_beforeSize(doc->m_size), m_afterSize(afterSize),
          m_beforeLayers(doc->m_layers), m_afterLayers(afterLayers),
          m_active(doc->m_active) {}

    void undo() override { apply(m_beforeSize, m_beforeLayers); }
    void redo() override { apply(m_afterSize, m_afterLayers); }

private:
    void apply(const QSize &size, const QVector<Layer> &layers)
    {
        m_doc->m_size = size;
        m_doc->m_layers = layers;
        m_doc->m_active = qBound(0, m_active, m_doc->m_layers.size() - 1);
        emit m_doc->layersChanged();
        emit m_doc->pixelsChanged(m_doc->rect());
    }

    Document *m_doc;
    QSize m_beforeSize;
    QSize m_afterSize;
    QVector<Layer> m_beforeLayers;
    QVector<Layer> m_afterLayers;
    int m_active;
};

int clippingBase(const QVector<Layer> &layers, int i)
{
    if (i <= 0 || !layers[i].clipping)
        return -1;
    int base = i - 1;
    while (base > 0 && layers[base].clipping)
        --base;
    return base;
}

void composeLayers(QPainter &p, const QVector<Layer> &layers, const QRect &area,
                   int replaced, const QImage *replacement)
{
    auto pixels = [&](int i) {
        return (i == replaced && replacement) ? *replacement : layers[i].image.copy(area);
    };
    for (int i = 0; i < layers.size(); ++i) {
        const Layer &l = layers[i];
        const int base = clippingBase(layers, i);
        if (!l.visible || (base >= 0 && !layers[base].visible))
            continue;
        QImage image = pixels(i);
        qreal opacity = l.opacity;
        if (base >= 0) {
            QPainter mask(&image);
            mask.setCompositionMode(QPainter::CompositionMode_DestinationIn);
            mask.drawImage(0, 0, pixels(base));
            opacity *= layers[base].opacity;
        }
        p.setOpacity(opacity);
        p.setCompositionMode(l.blend);
        p.drawImage(0, 0, image);
    }
    p.setOpacity(1);
    p.setCompositionMode(QPainter::CompositionMode_SourceOver);
}

Document::Document(QObject *parent) : QObject(parent)
{
    m_undo.setUndoLimit(60);
    reset(QSize(1600, 1200), Qt::white);
}

QImage Document::blankImage(const QSize &size)
{
    QImage image(size, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    return image;
}

void Document::reset(const QSize &size, const QColor &background)
{
    // Do not silently clamp large requests: retain the current document instead.
    if (!validDocumentSize(size) || !fitsMemoryBudget(size, 2))
        return;

    const QSize bounded = size;
    Layer base{tr("Fundo"), blankImage(bounded)};
    base.image.fill(background);
    Layer drawing{tr("Camada 1"), blankImage(bounded)};
    load(bounded, {base, drawing});
}

void Document::load(const QSize &size, const QVector<Layer> &layers)
{
    if (!validDocumentSize(size) || layers.isEmpty()
        || layers.size() > MaxLayers || !fitsMemoryBudget(size, layers.size())) {
        return;
    }

    const bool allLayersMatch = std::all_of(layers.cbegin(), layers.cend(),
        [&size](const Layer &layer) {
            return !layer.image.isNull() && layer.image.size() == size;
        });
    if (!allLayersMatch)
        return;

    m_undo.clear();
    m_size = size;
    m_layers = layers;
    m_active = m_layers.size() - 1;
    emit replaced();
    emit layersChanged();
    emit pixelsChanged(rect());
}


bool Document::cropToRect(const QRect &area)
{
    if (area.isEmpty() || !rect().contains(area) || area == rect())
        return false;

    QVector<Layer> croppedLayers = m_layers;
    for (int i = 0; i < croppedLayers.size(); ++i) {
        QImage cropped = m_layers.at(i).image.copy(area);
        if (cropped.isNull() || cropped.size() != area.size())
            return false;
        croppedLayers[i].image = cropped;
    }

    m_undo.push(new CropCommand(this, area.size(), croppedLayers));
    return true;
}

void Document::setActiveIndex(int i)
{
    if (i < 0 || i >= m_layers.size() || i == m_active)
        return;
    m_active = i;
    emit layersChanged();
}

void Document::changeLayers(const QVector<Layer> &layers, int active, const QString &text, int mergeKey)
{
    m_undo.push(new LayersCommand(this, layers, active, text, mergeKey));
}

void Document::addLayer()
{
    const qsizetype nextCount = static_cast<qsizetype>(m_layers.size()) + 1;
    if (m_layers.size() >= MaxLayers || !fitsMemoryBudget(m_size, nextCount))
        return;
    QVector<Layer> next = m_layers;
    next.insert(m_active + 1, Layer{tr("Camada %1").arg(m_layers.size()), blankImage(m_size)});
    changeLayers(next, m_active + 1, tr("Nova camada"));
}

void Document::duplicateLayer()
{
    const qsizetype nextCount = static_cast<qsizetype>(m_layers.size()) + 1;
    if (m_layers.size() >= MaxLayers || !fitsMemoryBudget(m_size, nextCount))
        return;
    QVector<Layer> next = m_layers;
    Layer copy = activeLayer();
    copy.name = tr("%1 (cópia)").arg(copy.name);
    next.insert(m_active + 1, copy);
    changeLayers(next, m_active + 1, tr("Duplicar camada"));
}

void Document::removeLayer()
{
    if (m_layers.size() <= 1)
        return;
    QVector<Layer> next = m_layers;
    next.removeAt(m_active);
    changeLayers(next, qMax(0, m_active - 1), tr("Excluir camada"));
}

void Document::moveLayer(int delta)
{
    const int target = m_active + delta;
    if (target < 0 || target >= m_layers.size() || target == m_active)
        return;
    QVector<Layer> next = m_layers;
    next.move(m_active, target);
    changeLayers(next, target, tr("Reordenar camadas"));
}

void Document::mergeDown()
{
    if (m_active == 0)
        return;
    QVector<Layer> next = m_layers;
    const Layer top = next.takeAt(m_active);
    Layer &bottom = next[m_active - 1];

    auto masked = [&](const Layer &l, const QImage &mask) {
        QImage image = l.image.copy();
        QPainter p(&image);
        p.setCompositionMode(QPainter::CompositionMode_DestinationIn);
        p.drawImage(0, 0, mask);
        return image;
    };
    // Aplica o recorte que deixaria de valer depois de juntar as duas.
    QImage topImage = top.image;
    QImage bottomImage = bottom.image;
    if (top.clipping && !bottom.clipping)
        topImage = masked(top, bottom.image);
    if (!top.clipping && bottom.clipping && m_active - 1 > 0) {
        bottomImage = masked(bottom, m_layers[clippingBase(m_layers, m_active - 1)].image);
        bottom.clipping = false;
    }

    QImage merged = blankImage(m_size);
    QPainter p(&merged);
    if (bottom.visible) {
        p.setOpacity(bottom.opacity);
        p.drawImage(0, 0, bottomImage);
    }
    if (top.visible) {
        p.setOpacity(top.opacity);
        p.setCompositionMode(top.blend);
        p.drawImage(0, 0, topImage);
    }
    p.end();

    bottom.image = merged;
    bottom.opacity = 1.0;
    bottom.visible = true;
    changeLayers(next, m_active - 1, tr("Mesclar para baixo"));
}

void Document::setLayerClipping(int i, bool clipping)
{
    if (i < 0 || i >= m_layers.size() || m_layers[i].clipping == clipping)
        return;
    QVector<Layer> next = m_layers;
    next[i].clipping = clipping;
    changeLayers(next, m_active, tr("Máscara de recorte"));
}

void Document::setLayerAlphaLock(int i, bool lock)
{
    if (i < 0 || i >= m_layers.size() || m_layers[i].alphaLock == lock)
        return;
    QVector<Layer> next = m_layers;
    next[i].alphaLock = lock;
    changeLayers(next, m_active, tr("Bloqueio de transparência"));
}

void Document::addImageLayer(const QImage &image, const QPoint &topLeft)
{
    if (m_layers.size() >= MaxLayers || image.isNull()
        || !fitsMemoryBudget(m_size, m_layers.size() + 1))
        return;
    Layer layer{tr("Colado"), blankImage(m_size)};
    QPainter(&layer.image).drawImage(topLeft, image);
    QVector<Layer> next = m_layers;
    next.insert(m_active + 1, layer);
    changeLayers(next, m_active + 1, tr("Colar"));
}

void Document::renameLayer(int i, const QString &name)
{
    if (i < 0 || i >= m_layers.size() || name.isEmpty() || m_layers[i].name == name)
        return;
    QVector<Layer> next = m_layers;
    next[i].name = name;
    changeLayers(next, m_active, tr("Renomear camada"));
}

void Document::setLayerVisible(int i, bool visible)
{
    if (i < 0 || i >= m_layers.size() || m_layers[i].visible == visible)
        return;
    QVector<Layer> next = m_layers;
    next[i].visible = visible;
    changeLayers(next, m_active, visible ? tr("Mostrar camada") : tr("Ocultar camada"));
}

void Document::setLayerOpacity(int i, qreal opacity)
{
    opacity = qBound(0.0, opacity, 1.0);
    if (i < 0 || i >= m_layers.size() || qFuzzyCompare(m_layers[i].opacity, opacity))
        return;
    QVector<Layer> next = m_layers;
    next[i].opacity = opacity;
    changeLayers(next, m_active, tr("Opacidade da camada"), 1000 + i);
}

void Document::setLayerBlend(int i, QPainter::CompositionMode blend)
{
    if (i < 0 || i >= m_layers.size() || m_layers[i].blend == blend)
        return;
    QVector<Layer> next = m_layers;
    next[i].blend = blend;
    changeLayers(next, m_active, tr("Modo de mesclagem"));
}

void Document::replacePixels(int layer, const QRect &area, const QImage &pixels, const QString &text)
{
    if (layer < 0 || layer >= m_layers.size() || area.isEmpty())
        return;
    Q_ASSERT(rect().contains(area) && pixels.size() == area.size());
    m_undo.push(new PixelCommand(this, layer, area, pixels, text));
}

QImage Document::composite() const
{
    QImage result = blankImage(m_size);
    QPainter p(&result);
    composeLayers(p, m_layers, rect());
    p.end();
    return result;
}
