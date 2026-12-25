#include "core/Document.h"
#include "core/Filters.h"

#include <QtMath>
#include <QUndoCommand>

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>
#include <QSet>
#include <QHash>
#include <QTransform>

QImage applyToneAdjustments(QImage image, const LayerAdjustments &adjustments)
{
    if (!adjustments.enabled)
        return image;
    if (adjustments.levelsBlack != 0 || adjustments.levelsWhite != 255
        || adjustments.levelsGamma != 100)
        image = Filters::apply(image, Filters::Type::Levels, adjustments.levelsBlack,
                               adjustments.levelsWhite, adjustments.levelsGamma / 100.0);
    if (adjustments.posterize > 0)
        image = Filters::apply(image, Filters::Type::Posterize, adjustments.posterize);
    if (adjustments.gradientStrength > 0)
        image = Filters::apply(image, Filters::Type::GradientMap, adjustments.gradientStrength, 0,
                               1.0, adjustments.gradientFrom, adjustments.gradientTo);
    return image;
}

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

bool fitsMemoryBudget(const QSize &size, qsizetype layerCount, qsizetype maskCount = 0)
{
    if (layerCount < 1 || maskCount < 0)
        return false;
    const quint64 pixels = static_cast<quint64>(size.width())
        * static_cast<quint64>(size.height());
    const quint64 bytesPerRaster = pixels * 4ULL;
    const quint64 rasterCount = static_cast<quint64>(layerCount + maskCount);
    return rasterCount > 0 && bytesPerRaster <= Document::MaxDocumentBytes / rasterCount;
}

qsizetype countLayerMasks(const QVector<Layer> &layers)
{
    return std::count_if(layers.cbegin(), layers.cend(),
                         [](const Layer &layer) { return !layer.mask.isNull(); });
}

quint64 allocateLayerId(QSet<quint64> &used, quint64 &nextId)
{
    const qsizetype attempts = static_cast<qsizetype>(used.size()) + 1;
    for (qsizetype attempt = 0; attempt < attempts; ++attempt) {
        if (nextId == 0)
            nextId = 1;
        const quint64 candidate = nextId;
        nextId = candidate == std::numeric_limits<quint64>::max()
            ? 1 : candidate + 1;
        if (!used.contains(candidate)) {
            used.insert(candidate);
            return candidate;
        }
    }
    return 0;
}

// A migração também converte o recorte antigo, baseado apenas na posição,
// em uma referência persistente. Uma referência inválida volta à base padrão
// mais próxima abaixo, evitando camadas invisíveis após excluir ou mover a base.
void normalizeLayerIdentityAndClipping(QVector<Layer> &layers, quint64 &nextId)
{
    QSet<quint64> used;
    for (Layer &layer : layers) {
        if (layer.id == 0 || used.contains(layer.id)) {
            layer.id = allocateLayerId(used, nextId);
        } else {
            used.insert(layer.id);
            if (layer.id >= nextId) {
                nextId = layer.id == std::numeric_limits<quint64>::max()
                    ? 1 : layer.id + 1;
            }
        }
    }

    QHash<quint64, int> layerIndices;
    for (int i = 0; i < layers.size(); ++i) {
        if (layers.at(i).id != 0)
            layerIndices.insert(layers.at(i).id, i);
    }

    // Referências explícitas são O(1); vínculos antigos ou inválidos usam
    // a base convencional mais próxima já vista. Não percorra a pilha de novo
    // para cada camada recortada.
    int lastUsableBase = -1;
    for (int i = 0; i < layers.size(); ++i) {
        Layer &layer = layers[i];
        if (layer.adjustmentLayer) {
            layer.clipping = false;
            layer.clippingBaseId = 0;
            continue;
        }
        if (!layer.clipping) {
            layer.clippingBaseId = 0;
            lastUsableBase = i;
            continue;
        }

        int base = -1;
        if (layer.clippingBaseId != 0) {
            const int candidate = layerIndices.value(layer.clippingBaseId, -1);
            if (candidate >= 0 && candidate < i
                && !layers.at(candidate).clipping
                && !layers.at(candidate).adjustmentLayer) {
                base = candidate;
            }
        }
        if (base < 0)
            base = lastUsableBase;

        if (base < 0) {
            layer.clipping = false;
            layer.clippingBaseId = 0;
        } else {
            layer.clippingBaseId = layers.at(base).id;
        }
    }
}

bool hasColorBalance(const LayerAdjustments &adjustments)
{
    return adjustments.shadowsCyanRed != 0
        || adjustments.shadowsMagentaGreen != 0
        || adjustments.shadowsYellowBlue != 0
        || adjustments.midtonesCyanRed != 0
        || adjustments.midtonesMagentaGreen != 0
        || adjustments.midtonesYellowBlue != 0
        || adjustments.highlightsCyanRed != 0
        || adjustments.highlightsMagentaGreen != 0
        || adjustments.highlightsYellowBlue != 0;
}

QImage applyLayerAdjustments(QImage image, const LayerAdjustments &adjustments)
{
    if (!adjustments.enabled)
        return image;
    if (adjustments.brightness != 0 || adjustments.contrast != 0)
        image = Filters::apply(image, Filters::Type::BrightnessContrast,
                               adjustments.brightness, adjustments.contrast);
    if (adjustments.hue != 0 || adjustments.saturation != 0)
        image = Filters::apply(image, Filters::Type::HueSaturation,
                               adjustments.hue, adjustments.saturation);
    if (hasColorBalance(adjustments)) {
        Filters::ColorBalanceSettings balance;
        balance.shadowsCyanRed = adjustments.shadowsCyanRed;
        balance.shadowsMagentaGreen = adjustments.shadowsMagentaGreen;
        balance.shadowsYellowBlue = adjustments.shadowsYellowBlue;
        balance.midtonesCyanRed = adjustments.midtonesCyanRed;
        balance.midtonesMagentaGreen = adjustments.midtonesMagentaGreen;
        balance.midtonesYellowBlue = adjustments.midtonesYellowBlue;
        balance.highlightsCyanRed = adjustments.highlightsCyanRed;
        balance.highlightsMagentaGreen = adjustments.highlightsMagentaGreen;
        balance.highlightsYellowBlue = adjustments.highlightsYellowBlue;
        balance.preserveLuminosity = adjustments.preserveLuminosity;
        image = Filters::applyColorBalance(image, balance);
    }
    return applyToneAdjustments(image, adjustments);
}

QImage colorizeAlpha(const QImage &source, const QColor &color, int opacity)
{
    if (source.isNull() || !color.isValid())
        return {};
    const int strength = qBound(0, opacity, 100);
    QImage result(source.size(), QImage::Format_ARGB32_Premultiplied);
    if (result.isNull())
        return {};
    for (int y = 0; y < source.height(); ++y) {
        const QRgb *input = reinterpret_cast<const QRgb *>(source.constScanLine(y));
        QRgb *output = reinterpret_cast<QRgb *>(result.scanLine(y));
        for (int x = 0; x < source.width(); ++x) {
            const int alpha = (qAlpha(input[x]) * color.alpha() * strength + 12750) / 25500;
            output[x] = qPremultiply(qRgba(color.red(), color.green(), color.blue(), alpha));
        }
    }
    return result;
}

// Retícula e cor da camada: trocam a aparência dos pixels, mantendo a forma.
void applyToneAndTint(QImage &image, const LayerEffects &effects)
{
    const double cell = effects.toneSpacing;
    const double angle = qDegreesToRadians(double(effects.toneAngle));
    const double cosine = std::cos(angle), sine = std::sin(angle);
    const double frequency = 2.0 * M_PI / cell;
    for (int y = 0; y < image.height(); ++y) {
        QRgb *line = reinterpret_cast<QRgb *>(image.scanLine(y));
        for (int x = 0; x < image.width(); ++x) {
            const int alpha = qAlpha(line[x]);
            if (alpha == 0)
                continue;
            const QRgb color = qUnpremultiply(line[x]);
            int r = qRed(color), g = qGreen(color), b = qBlue(color), a = alpha;
            if (effects.toneEnabled) {
                const double darkness = 1.0 - qGray(color) / 255.0;
                const double u = x * cosine + y * sine;
                const double v = y * cosine - x * sine;
                const double distance =
                    0.5 - (std::cos(u * frequency) + std::cos(v * frequency)) / 4.0;
                double coverage = qBound(0.0, (darkness - distance) * cell / 2.0 + 0.5, 1.0);
                if (darkness < 0.004)
                    coverage = 0.0;
                else if (darkness > 0.996)
                    coverage = 1.0;
                r = g = b = 0;
                a = qRound(alpha * coverage);
            }
            if (effects.tintEnabled) {
                const int light = qGray(r, g, b);
                r = effects.tintColor.red() + (255 - effects.tintColor.red()) * light / 255;
                g = effects.tintColor.green() + (255 - effects.tintColor.green()) * light / 255;
                b = effects.tintColor.blue() + (255 - effects.tintColor.blue()) * light / 255;
            }
            line[x] = qPremultiply(qRgba(r, g, b, a));
        }
    }
}

QImage applyLayerEffects(const QImage &source, const LayerEffects &effects)
{
    if (source.isNull() || !effects.hasEffects())
        return source;
    const QImage input = source.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    if (input.isNull())
        return {};
    QImage result = Document::blankImage(input.size());
    if (result.isNull())
        return {};

    // Sombra, brilho e contorno seguem a forma original; "art" é o que se vê.
    QImage art = input;
    if (effects.toneEnabled || effects.tintEnabled)
        applyToneAndTint(art, effects);

    QPainter painter(&result);
    if (effects.shadowEnabled) {
        QImage shadow = colorizeAlpha(input, effects.shadowColor, effects.shadowOpacity);
        if (effects.shadowBlur > 0)
            shadow = Filters::apply(shadow, Filters::Type::Blur, effects.shadowBlur);
        painter.drawImage(QPoint(effects.shadowOffsetX, effects.shadowOffsetY), shadow);
    }
    if (effects.glowEnabled) {
        QImage glow = colorizeAlpha(input, effects.glowColor, effects.glowOpacity);
        if (effects.glowSize > 0)
            glow = Filters::apply(glow, Filters::Type::Blur, effects.glowSize);
        painter.drawImage(0, 0, glow);
    }
    if (effects.outlineEnabled && effects.outlineSize > 0 && effects.toneEnabled) {
        // Com retícula, o contorno fica só por fora: os vãos entre os pontos seguem vazados.
        QImage ring = Filters::apply(input, Filters::Type::Outline, effects.outlineSize, 0, 1.0,
                                     effects.outlineColor);
        for (int y = 0; y < ring.height(); ++y) {
            QRgb *line = reinterpret_cast<QRgb *>(ring.scanLine(y));
            const QRgb *inside = reinterpret_cast<const QRgb *>(input.constScanLine(y));
            for (int x = 0; x < ring.width(); ++x)
                if (qAlpha(inside[x]) >= 250)
                    line[x] = 0;
        }
        painter.drawImage(0, 0, ring);
        painter.drawImage(0, 0, art);
    } else if (effects.outlineEnabled && effects.outlineSize > 0) {
        const QImage outlined = Filters::apply(art, Filters::Type::Outline,
                                               effects.outlineSize, 0, 1.0,
                                               effects.outlineColor);
        painter.drawImage(0, 0, outlined);
    } else {
        painter.drawImage(0, 0, art);
    }
    painter.end();
    return result;
}

void applyMaskPixels(QImage &image, const QImage &mask)
{
    if (image.isNull() || mask.isNull() || image.size() != mask.size())
        return;
    for (int y = 0; y < image.height(); ++y) {
        QRgb *pixels = reinterpret_cast<QRgb *>(image.scanLine(y));
        const QRgb *maskPixels = reinterpret_cast<const QRgb *>(mask.constScanLine(y));
        for (int x = 0; x < image.width(); ++x) {
            const int factor = qRed(maskPixels[x]);
            const QRgb pixel = pixels[x];
            pixels[x] = qRgba(qRed(pixel) * factor / 255,
                              qGreen(pixel) * factor / 255,
                              qBlue(pixel) * factor / 255,
                              qAlpha(pixel) * factor / 255);
        }
    }
}

}

class UndoHistoryEntry {
public:
    virtual ~UndoHistoryEntry() = default;
    virtual QUndoCommand *cloneForHistory() const = 0;
    virtual quint64 retainedBytes(const QSet<qint64> &liveImages,
                                  QSet<qint64> &countedImages) const = 0;
};

namespace {

quint64 retainedImageBytes(const QImage &image, const QSet<qint64> &liveImages,
                           QSet<qint64> &countedImages)
{
    if (image.isNull())
        return 0;
    const qint64 key = image.cacheKey();
    if (key == 0 || liveImages.contains(key) || countedImages.contains(key))
        return 0;
    countedImages.insert(key);
    return static_cast<quint64>(qMax<qsizetype>(0, image.sizeInBytes()));
}

quint64 retainedLayerBytes(const Layer &layer, const QSet<qint64> &liveImages,
                           QSet<qint64> &countedImages)
{
    quint64 bytes = sizeof(Layer)
        + retainedImageBytes(layer.image, liveImages, countedImages)
        + retainedImageBytes(layer.mask, liveImages, countedImages);
    bytes += static_cast<quint64>(layer.object.size());
    bytes += static_cast<quint64>(layer.name.size()) * sizeof(QChar);
    return bytes;
}

quint64 retainedLayersBytes(const QVector<Layer> &layers,
                            const QSet<qint64> &liveImages,
                            QSet<qint64> &countedImages)
{
    quint64 bytes = 0;
    for (const Layer &layer : layers)
        bytes += retainedLayerBytes(layer, liveImages, countedImages);
    return bytes;
}

}

class PixelCommand : public QUndoCommand, public UndoHistoryEntry {
protected:
    struct Tile {
        QRect area;
        QImage before;
        QImage after;
    };

public:
    PixelCommand(Document *doc, int layer, const QRect &area, const QImage &after,
                 const QString &text)
        : PixelCommand(doc, layer, area, after, text, false) {}

    PixelCommand(Document *doc, int layer, const QRect &area, const QImage &after,
                 const QString &text, bool mask)
        : QUndoCommand(text), m_doc(doc), m_layer(layer), m_mask(mask),
          m_changedArea(area)
    {
        const QImage &source = mask ? doc->m_layers[layer].mask
                                    : doc->m_layers[layer].image;
        constexpr int TileSide = 128;
        bool hasChangedTile = false;

        // Guarda somente blocos que realmente mudaram. Um traço fino e comprido
        // não precisa manter todo o retângulo vazio entre seus pontos extremos.
        for (int y = 0; y < area.height(); y += TileSide) {
            for (int x = 0; x < area.width(); x += TileSide) {
                const QRect local(x, y,
                                  qMin(TileSide, area.width() - x),
                                  qMin(TileSide, area.height() - y));
                const QRect documentArea = local.translated(area.topLeft());
                QImage beforeTile = source.copy(documentArea);
                QImage afterTile = after.copy(local);
                if (beforeTile.isNull() || afterTile.isNull()
                    || beforeTile == afterTile) {
                    continue;
                }

                m_changedArea = hasChangedTile
                    ? m_changedArea.united(documentArea) : documentArea;
                hasChangedTile = true;
                m_tiles.append({documentArea, std::move(beforeTile),
                                std::move(afterTile)});
            }
        }

        // Não cria passos inúteis quando a operação não alterou nenhum pixel.
        if (m_tiles.isEmpty())
            setObsolete(true);
    }

    void undo() override { write(true); }
    void redo() override { write(false); }

    QUndoCommand *cloneForHistory() const override
    {
        return new PixelCommand(*this);
    }

    quint64 retainedBytes(const QSet<qint64> &liveImages,
                          QSet<qint64> &countedImages) const override
    {
        quint64 bytes = sizeof(*this)
            + static_cast<quint64>(text().size()) * sizeof(QChar)
            + static_cast<quint64>(m_tiles.size()) * sizeof(Tile);
        for (const Tile &tile : m_tiles) {
            bytes += retainedImageBytes(tile.before, liveImages, countedImages);
            bytes += retainedImageBytes(tile.after, liveImages, countedImages);
        }
        return bytes;
    }

protected:
    PixelCommand(const PixelCommand &other)
        : QUndoCommand(other.text()), m_doc(other.m_doc), m_layer(other.m_layer),
          m_mask(other.m_mask), m_changedArea(other.m_changedArea), m_tiles(other.m_tiles)
    {
        setObsolete(other.isObsolete());
    }

private:
    void write(bool before)
    {
        if (m_tiles.isEmpty()) {
            // Comandos vetoriais podem alterar apenas os metadados do objeto.
            emit m_doc->pixelsChanged(m_changedArea);
            return;
        }

        QImage &target = m_mask ? m_doc->m_layers[m_layer].mask
                                : m_doc->m_layers[m_layer].image;
        QPainter painter(&target);
        painter.setCompositionMode(QPainter::CompositionMode_Source);
        for (const Tile &tile : m_tiles)
            painter.drawImage(tile.area.topLeft(), before ? tile.before : tile.after);
        painter.end();
        emit m_doc->pixelsChanged(m_changedArea);
    }

    Document *m_doc;
    int m_layer;
    bool m_mask;
    QRect m_changedArea;
    QVector<Tile> m_tiles;
};

class VectorCommand : public PixelCommand {
public:
    VectorCommand(Document *doc, int layer, const QRect &area, const QImage &pixels,
                  const QByteArray &object, const QString &text)
        : PixelCommand(doc, layer, area, pixels, text), m_doc(doc), m_layer(layer),
          m_before(doc->m_layers[layer].object), m_after(object)
    {
        // Uma edição vetorial também pode alterar apenas os dados editáveis,
        // sem mudar a rasterização atual da camada.
        if (m_before != m_after)
            setObsolete(false);
    }

    QUndoCommand *cloneForHistory() const override
    {
        return new VectorCommand(*this);
    }

    quint64 retainedBytes(const QSet<qint64> &liveImages,
                          QSet<qint64> &countedImages) const override
    {
        return PixelCommand::retainedBytes(liveImages, countedImages)
            + static_cast<quint64>(m_before.size())
            + static_cast<quint64>(m_after.size());
    }

    void undo() override
    {
        m_doc->m_layers[m_layer].object = m_before;
        PixelCommand::undo();
    }
    void redo() override
    {
        m_doc->m_layers[m_layer].object = m_after;
        PixelCommand::redo();
    }

private:
    VectorCommand(const VectorCommand &other)
        : PixelCommand(other), m_doc(other.m_doc), m_layer(other.m_layer),
          m_before(other.m_before), m_after(other.m_after) {}

    Document *m_doc;
    int m_layer;
    QByteArray m_before;
    QByteArray m_after;
};

// Guarda a lista de camadas antes e depois. QImage compartilha os pixels,
// então só ocupa memória o que de fato mudou.
class LayersCommand : public QUndoCommand, public UndoHistoryEntry {
public:
    LayersCommand(Document *doc, const QVector<Layer> &after,
                  const QVector<LayerGroup> &afterGroups, int active,
                  const QString &text, int mergeKey)
        : QUndoCommand(text), m_doc(doc), m_before(doc->m_layers), m_after(after),
          m_groupsBefore(doc->m_groups), m_groupsAfter(afterGroups),
          m_activeBefore(doc->m_active), m_activeAfter(active), m_mergeKey(mergeKey) {}

    LayersCommand(Document *doc, const QVector<Layer> &before,
                  const QVector<LayerGroup> &groupsBefore, int activeBefore,
                  const QVector<Layer> &after, const QVector<LayerGroup> &groupsAfter,
                  int activeAfter, const QString &text)
        : QUndoCommand(text), m_doc(doc), m_before(before), m_after(after),
          m_groupsBefore(groupsBefore), m_groupsAfter(groupsAfter),
          m_activeBefore(activeBefore), m_activeAfter(activeAfter), m_mergeKey(-1) {}

    void undo() override { apply(m_before, m_groupsBefore, m_activeBefore); }
    void redo() override { apply(m_after, m_groupsAfter, m_activeAfter); }

    QUndoCommand *cloneForHistory() const override
    {
        return new LayersCommand(*this);
    }

    quint64 retainedBytes(const QSet<qint64> &liveImages,
                          QSet<qint64> &countedImages) const override
    {
        quint64 bytes = sizeof(*this)
            + static_cast<quint64>(text().size()) * sizeof(QChar);
        bytes += retainedLayersBytes(m_before, liveImages, countedImages);
        bytes += retainedLayersBytes(m_after, liveImages, countedImages);
        bytes += static_cast<quint64>(m_groupsBefore.size()
                                      + m_groupsAfter.size()) * sizeof(LayerGroup);
        for (const LayerGroup &group : m_groupsBefore)
            bytes += static_cast<quint64>(group.name.size()) * sizeof(QChar);
        for (const LayerGroup &group : m_groupsAfter)
            bytes += static_cast<quint64>(group.name.size()) * sizeof(QChar);
        return bytes;
    }

    // Junta ajustes seguidos (ex.: arrastar a opacidade) em um passo só.
    int id() const override { return m_mergeKey; }
    bool mergeWith(const QUndoCommand *other) override
    {
        const auto *next = static_cast<const LayersCommand *>(other);
        m_after = next->m_after;
        m_groupsAfter = next->m_groupsAfter;
        m_activeAfter = next->m_activeAfter;
        return true;
    }

private:
    LayersCommand(const LayersCommand &other)
        : QUndoCommand(other.text()), m_doc(other.m_doc), m_before(other.m_before),
          m_after(other.m_after), m_groupsBefore(other.m_groupsBefore),
          m_groupsAfter(other.m_groupsAfter), m_activeBefore(other.m_activeBefore),
          m_activeAfter(other.m_activeAfter), m_mergeKey(other.m_mergeKey)
    {
        setObsolete(other.isObsolete());
    }

    void apply(const QVector<Layer> &layers, const QVector<LayerGroup> &groups, int active)
    {
        m_doc->m_layers = layers;
        m_doc->m_groups = groups;
        m_doc->m_active = active;
        emit m_doc->layersChanged();
        emit m_doc->pixelsChanged(m_doc->rect());
    }

    Document *m_doc;
    QVector<Layer> m_before;
    QVector<Layer> m_after;
    QVector<LayerGroup> m_groupsBefore;
    QVector<LayerGroup> m_groupsAfter;
    int m_activeBefore;
    int m_activeAfter;
    int m_mergeKey;
};


// Cores das réguas fazem parte da obra e podem ser desfeitas/refeitas.
class AnimationCommand : public QUndoCommand, public UndoHistoryEntry {
public:
    AnimationCommand(Document *doc, const AnimationSettings &after)
        : QUndoCommand(Document::tr("Animação")), m_doc(doc), m_before(doc->m_animation),
          m_after(after)
    {
    }
    void undo() override { apply(m_before); }
    void redo() override { apply(m_after); }

    QUndoCommand *cloneForHistory() const override
    {
        return new AnimationCommand(*this);
    }

    quint64 retainedBytes(const QSet<qint64> &, QSet<qint64> &) const override
    {
        return sizeof(*this);
    }

private:
    AnimationCommand(const AnimationCommand &other)
        : QUndoCommand(other.text()), m_doc(other.m_doc),
          m_before(other.m_before), m_after(other.m_after)
    {
        setObsolete(other.isObsolete());
    }
    void apply(const AnimationSettings &settings)
    {
        m_doc->m_animation = settings;
        emit m_doc->animationChanged();
    }
    Document *m_doc;
    AnimationSettings m_before;
    AnimationSettings m_after;
};

class RulerColorsCommand : public QUndoCommand, public UndoHistoryEntry {
public:
    RulerColorsCommand(Document *doc, const QColor &ruler, const QColor &symmetry)
        : QUndoCommand(QObject::tr("Alterar cores das réguas")), m_doc(doc),
          m_beforeRuler(doc->m_rulerColor), m_beforeSymmetry(doc->m_symmetryRulerColor),
          m_afterRuler(ruler), m_afterSymmetry(symmetry) {}

    void undo() override { apply(m_beforeRuler, m_beforeSymmetry); }
    void redo() override { apply(m_afterRuler, m_afterSymmetry); }

    QUndoCommand *cloneForHistory() const override
    {
        return new RulerColorsCommand(*this);
    }

    quint64 retainedBytes(const QSet<qint64> &, QSet<qint64> &) const override
    {
        return sizeof(*this);
    }

private:
    RulerColorsCommand(const RulerColorsCommand &other)
        : QUndoCommand(other.text()), m_doc(other.m_doc),
          m_beforeRuler(other.m_beforeRuler), m_beforeSymmetry(other.m_beforeSymmetry),
          m_afterRuler(other.m_afterRuler), m_afterSymmetry(other.m_afterSymmetry)
    {
        setObsolete(other.isObsolete());
    }
    void apply(const QColor &ruler, const QColor &symmetry)
    {
        m_doc->m_rulerColor = ruler;
        m_doc->m_symmetryRulerColor = symmetry;
        emit m_doc->rulerColorsChanged();
    }

    Document *m_doc;
    QColor m_beforeRuler;
    QColor m_beforeSymmetry;
    QColor m_afterRuler;
    QColor m_afterSymmetry;
};

// A tela e todas as camadas são armazenadas em conjunto para que o recorte
// possa ser desfeito e refeito sem perder os dados que ficaram fora da área.
class CropCommand : public QUndoCommand, public UndoHistoryEntry {
public:
    CropCommand(Document *doc, const QSize &afterSize, const QVector<Layer> &afterLayers,
                const QString &text = QObject::tr("Recortar tela"))
        : QUndoCommand(text), m_doc(doc),
          m_beforeSize(doc->m_size), m_afterSize(afterSize),
          m_beforeLayers(doc->m_layers), m_afterLayers(afterLayers),
          m_active(doc->m_active) {}

    void undo() override { apply(m_beforeSize, m_beforeLayers); }
    void redo() override { apply(m_afterSize, m_afterLayers); }

    QUndoCommand *cloneForHistory() const override
    {
        return new CropCommand(*this);
    }

    quint64 retainedBytes(const QSet<qint64> &liveImages,
                          QSet<qint64> &countedImages) const override
    {
        return sizeof(*this) + static_cast<quint64>(text().size()) * sizeof(QChar)
            + retainedLayersBytes(m_beforeLayers, liveImages, countedImages)
            + retainedLayersBytes(m_afterLayers, liveImages, countedImages);
    }

private:
    CropCommand(const CropCommand &other)
        : QUndoCommand(other.text()), m_doc(other.m_doc),
          m_beforeSize(other.m_beforeSize), m_afterSize(other.m_afterSize),
          m_beforeLayers(other.m_beforeLayers), m_afterLayers(other.m_afterLayers),
          m_active(other.m_active)
    {
        setObsolete(other.isObsolete());
    }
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

QVector<int> clippingBases(const QVector<Layer> &layers)
{
    QVector<int> bases(layers.size(), -1);
    QHash<quint64, int> layerIndicesById;
    for (int i = 0; i < layers.size(); ++i) {
        if (layers.at(i).id != 0)
            layerIndicesById.insert(layers.at(i).id, i);
    }

    int lastUsableBase = -1;
    for (int i = 0; i < layers.size(); ++i) {
        const Layer &layer = layers.at(i);
        int base = -1;
        if (layer.clipping && !layer.adjustmentLayer) {
            if (layer.clippingBaseId != 0) {
                const int candidate = layerIndicesById.value(layer.clippingBaseId, -1);
                if (candidate >= 0 && candidate < i
                    && !layers.at(candidate).clipping
                    && !layers.at(candidate).adjustmentLayer) {
                    base = candidate;
                }
            } else {
                base = lastUsableBase;
            }
        }
        bases[i] = base;
        if (!layer.clipping && !layer.adjustmentLayer)
            lastUsableBase = i;
    }
    return bases;
}

int clippingBase(const QVector<Layer> &layers, int i)
{
    if (i < 0 || i >= layers.size() || !layers.at(i).clipping
        || layers.at(i).adjustmentLayer)
        return -1;
    return clippingBases(layers).at(i);
}

void composeLayers(QPainter &p, const QVector<Layer> &layers,
                   const QVector<LayerGroup> &groups, const QRect &area,
                   int replaced, const QImage *replacement, int soloLayer)
{
    // Uma base pode servir a muitas camadas recortadas. Renderize-a uma vez
    // por composição, mas não retenha imagens que só terão um consumidor.
    const QVector<int> clippingBaseIndices = clippingBases(layers);
    QVector<int> clippingBaseUses(layers.size(), 0);
    for (int base : clippingBaseIndices) {
        if (base >= 0)
            ++clippingBaseUses[base];
    }
    QVector<QImage> clippingBasePixels(layers.size());
    QVector<quint8> clippingBaseCached(layers.size(), 0);

    auto pixels = [&](int i) {
        const bool reusedClippingBase = clippingBaseUses.at(i) > 1;
        if (reusedClippingBase && clippingBaseCached.at(i))
            return clippingBasePixels.at(i);

        const Layer &sourceLayer = layers.at(i);
        if (sourceLayer.adjustmentLayer)
            return Document::blankImage(area.size());
        QImage image;
        if (sourceLayer.effects.hasEffects()) {
            // Renderiza o efeito na imagem integral antes de recortar a área solicitada,
            // preservando sombras e brilhos que se estendem para fora do viewport.
            // QImage usa compartilhamento implícito: a cópia profunda só ocorre se
            // substituição, ajuste ou máscara realmente modificar os pixels.
            QImage full = sourceLayer.image;
            if (i == replaced && replacement) {
                if (replacement->size() == full.size()) {
                    full = *replacement;
                } else {
                    QPainter patch(&full);
                    patch.setCompositionMode(QPainter::CompositionMode_Source);
                    patch.drawImage(area.topLeft(), *replacement);
                }
            }
            full = applyLayerAdjustments(full, sourceLayer.adjustments);
            if (!sourceLayer.mask.isNull() && sourceLayer.maskEnabled)
                applyMaskPixels(full, sourceLayer.mask);
            image = applyLayerEffects(full, sourceLayer.effects).copy(area);
        } else {
            const bool fullArea = area == QRect(QPoint(0, 0), sourceLayer.image.size());
            if (i == replaced && replacement
                && replacement->size() == sourceLayer.image.size()) {
                // Prévia de camada inteira: recorte a região antes de aplicar
                // a máscara local e compor o viewport.
                image = fullArea ? *replacement : replacement->copy(area);
            } else if (i == replaced && replacement
                       && replacement->size() == area.size()) {
                // Prévia já renderizada apenas para a região solicitada.
                image = *replacement;
            } else {
                image = fullArea ? sourceLayer.image : sourceLayer.image.copy(area);
            }
            image = applyLayerAdjustments(image, sourceLayer.adjustments);
            if (!sourceLayer.mask.isNull() && sourceLayer.maskEnabled) {
                const QImage mask = fullArea ? sourceLayer.mask
                                             : sourceLayer.mask.copy(area);
                applyMaskPixels(image, mask);
            }
        }
        if (reusedClippingBase) {
            clippingBasePixels[i] = image;
            clippingBaseCached[i] = 1;
        }
        return image;
    };
    auto findGroup = [&groups](quint32 id) -> const LayerGroup * {
        if (id == 0)
            return nullptr;
        const auto it = std::find_if(groups.cbegin(), groups.cend(),
                                     [id](const LayerGroup &group) { return group.id == id; });
        return it == groups.cend() ? nullptr : &(*it);
    };
    const bool soloAdjustment = soloLayer >= 0 && soloLayer < layers.size()
        && layers.at(soloLayer).adjustmentLayer;
    const quint32 soloGroupId = soloLayer >= 0 && soloLayer < layers.size()
        ? layers.at(soloLayer).groupId : 0;
    auto groupIsVisible = [&findGroup, soloGroupId](quint32 id) {
        const LayerGroup *group = findGroup(id);
        return !group || group->visible || (soloGroupId != 0 && id == soloGroupId);
    };

    auto drawLayer = [&](QImage &target, int index) {
        if (soloLayer >= 0 && index != soloLayer
            && !(soloAdjustment && index < soloLayer))
            return;
        const Layer &layer = layers.at(index);
        const int base = clippingBaseIndices.at(index);
        const bool soloTarget = soloLayer == index;
        if ((!soloTarget && !layer.visible) || !groupIsVisible(layer.groupId)
            || (base >= 0 && !soloTarget
                && (!layers.at(base).visible || !groupIsVisible(layers.at(base).groupId))))
            return;

        if (layer.adjustmentLayer) {
            if (!layer.adjustments.enabled)
                return;
            QImage adjusted = applyLayerAdjustments(target, layer.adjustments);
            if (adjusted.isNull())
                return;

            const QImage maskImage = !layer.mask.isNull() && layer.maskEnabled
                ? layer.mask.copy(area) : QImage();
            const QImage baseImage = base >= 0 ? pixels(base) : QImage();
            qreal baseOpacity = 1.0;
            if (base >= 0) {
                baseOpacity = layers.at(base).opacity;
                if (layers.at(base).groupId != layer.groupId) {
                    const LayerGroup *baseGroup = findGroup(layers.at(base).groupId);
                    if (baseGroup)
                        baseOpacity *= baseGroup->opacity;
                }
            }
            const int layerOpacity = qRound(qBound(qreal(0.0), layer.opacity, qreal(1.0)) * 255);
            for (int y = 0; y < target.height(); ++y) {
                QRgb *destination = reinterpret_cast<QRgb *>(target.scanLine(y));
                const QRgb *filtered = reinterpret_cast<const QRgb *>(adjusted.constScanLine(y));
                const QRgb *maskLine = maskImage.isNull() ? nullptr
                    : reinterpret_cast<const QRgb *>(maskImage.constScanLine(y));
                const QRgb *baseLine = baseImage.isNull() ? nullptr
                    : reinterpret_cast<const QRgb *>(baseImage.constScanLine(y));
                for (int x = 0; x < target.width(); ++x) {
                    int factor = layerOpacity;
                    if (maskLine)
                        factor = factor * qRed(maskLine[x]) / 255;
                    if (baseLine) {
                        factor = factor * qAlpha(baseLine[x]) / 255;
                        factor = qRound(factor * baseOpacity);
                    }
                    if (factor <= 0)
                        continue;
                    const QRgb original = destination[x];
                    const QRgb changed = filtered[x];
                    auto mix = [factor](int a, int b) {
                        return (a * (255 - factor) + b * factor + 127) / 255;
                    };
                    destination[x] = qRgba(mix(qRed(original), qRed(changed)),
                                           mix(qGreen(original), qGreen(changed)),
                                           mix(qBlue(original), qBlue(changed)),
                                           mix(qAlpha(original), qAlpha(changed)));
                }
            }
            return;
        }

        QImage image = pixels(index);
        qreal opacity = layer.opacity;
        if (base >= 0) {
            QPainter mask(&image);
            mask.setCompositionMode(QPainter::CompositionMode_DestinationIn);
            mask.drawImage(0, 0, pixels(base));
            opacity *= layers.at(base).opacity;
            // Máscaras de outra pasta também respeitam a opacidade dessa pasta.
            if (layers.at(base).groupId != layer.groupId) {
                const LayerGroup *baseGroup = findGroup(layers.at(base).groupId);
                if (baseGroup)
                    opacity *= baseGroup->opacity;
            }
        }
        QPainter targetPainter(&target);
        targetPainter.setOpacity(opacity);
        targetPainter.setCompositionMode(layer.blend);
        targetPainter.drawImage(0, 0, image);
    };

    QImage result = Document::blankImage(area.size());
    if (result.isNull())
        return;
    for (int i = 0; i < layers.size();) {
        const quint32 groupId = layers.at(i).groupId;
        if (groupId == 0) {
            drawLayer(result, i);
            ++i;
            continue;
        }

        int last = i;
        while (last + 1 < layers.size() && layers.at(last + 1).groupId == groupId)
            ++last;
        const LayerGroup *group = findGroup(groupId);
        if (group && (group->visible || groupId == soloGroupId)) {
            QImage groupImage = Document::blankImage(area.size());
            if (!groupImage.isNull()) {
                for (int member = i; member <= last; ++member)
                    drawLayer(groupImage, member);
                QPainter groupPainter(&result);
                groupPainter.setOpacity(group->opacity);
                groupPainter.setCompositionMode(QPainter::CompositionMode_SourceOver);
                groupPainter.drawImage(0, 0, groupImage);
            }
        }
        i = last + 1;
    }
    p.setOpacity(1);
    p.setCompositionMode(QPainter::CompositionMode_SourceOver);
    p.drawImage(0, 0, result);
}

Document::Document(QObject *parent) : QObject(parent)
{
    m_undo.setUndoLimit(60);
    reset(QSize(1600, 1200), Qt::white);
}

void Document::setUndoHistoryBudget(quint64 bytes)
{
    m_undoHistoryBudget = bytes;
    enforceUndoHistoryBudget();
}

void Document::beginUndoMacro(const QString &text)
{
    if (m_undoMacroDepth++ > 0)
        return;

    m_undoMacroText = text;
    m_undoMacroBeforeLayers = m_layers;
    m_undoMacroBeforeGroups = m_groups;
    m_undoMacroBeforeActive = m_active;
    m_undoMacroModified = false;
}

void Document::endUndoMacro()
{
    if (m_undoMacroDepth <= 0)
        return;
    if (--m_undoMacroDepth > 0)
        return;

    const bool modified = m_undoMacroModified;
    m_undoMacroModified = false;
    const QString text = m_undoMacroText;
    m_undoMacroText.clear();

    if (!modified) {
        m_undoMacroBeforeLayers.clear();
        m_undoMacroBeforeGroups.clear();
        return;
    }

    // O estado final já está aplicado. O comando agregado preserva o estado
    // anterior para undo e o snapshot final para redo, em uma única operação.
    pushUndoCommand(new LayersCommand(this, m_undoMacroBeforeLayers,
                                      m_undoMacroBeforeGroups, m_undoMacroBeforeActive,
                                      m_layers, m_groups, m_active, text));
    m_undoMacroBeforeLayers.clear();
    m_undoMacroBeforeGroups.clear();
}

void Document::pushUndoCommand(QUndoCommand *command)
{
    if (!command)
        return;

    if (m_undoMacroDepth > 0) {
        if (!command->isObsolete()) {
            command->redo();
            m_undoMacroModified = true;
        }
        delete command;
        return;
    }

    m_undo.push(command);
    enforceUndoHistoryBudget();
}

void Document::enforceUndoHistoryBudget()
{
    const int commandCount = m_undo.count();
    // Reconstruir o histórico enquanto há comandos para refazer mudaria o estado
    // visível. Nesse caso, o novo orçamento será aplicado na próxima edição.
    if (commandCount == 0 || m_undo.index() != commandCount)
        return;

    QSet<qint64> liveImages;
    for (const Layer &layer : m_layers) {
        if (!layer.image.isNull())
            liveImages.insert(layer.image.cacheKey());
        if (!layer.mask.isNull())
            liveImages.insert(layer.mask.cacheKey());
    }

    QVector<const UndoHistoryEntry *> entries;
    entries.reserve(commandCount);
    for (int i = 0; i < commandCount; ++i) {
        const auto *entry = dynamic_cast<const UndoHistoryEntry *>(m_undo.command(i));
        // Não descartamos comandos desconhecidos sem saber como cloná-los.
        if (!entry)
            return;
        entries.append(entry);
    }

    // Conta buffers compartilhados apenas uma vez e exclui os pixels que já
    // pertencem ao documento atual. O custo é, portanto, memória adicional do histórico.
    QSet<qint64> countedImages;
    quint64 retainedBytes = 0;
    int firstRetained = commandCount;
    for (int i = commandCount - 1; i >= 0; --i) {
        const quint64 commandBytes = entries.at(i)->retainedBytes(
            liveImages, countedImages);
        if (retainedBytes > m_undoHistoryBudget
            || commandBytes > m_undoHistoryBudget - retainedBytes) {
            break;
        }
        retainedBytes += commandBytes;
        firstRetained = i;
    }

    if (firstRetained == 0)
        return;

    QVector<QUndoCommand *> retainedCommands;
    retainedCommands.reserve(commandCount - firstRetained);
    for (int i = firstRetained; i < commandCount; ++i) {
        QUndoCommand *copy = entries.at(i)->cloneForHistory();
        if (!copy) {
            for (QUndoCommand *retained : retainedCommands)
                delete retained;
            return;
        }
        retainedCommands.append(copy);
    }

    const bool wasClean = m_undo.isClean();
    // Informa os observadores de estado limpo de que os sinais emitidos por clear()
    // são transitórios e fazem parte da reconstrução interna do histórico.
    m_undoHistoryTrimming = true;
    // O documento já contém o resultado final. Reaplicar a sequência recente é
    // idempotente e reconstrói somente o sufixo que cabe no orçamento.
    m_undo.clear();
    m_undo.resetClean();
    for (QUndoCommand *historyCommand : retainedCommands)
        m_undo.push(historyCommand);

    // O ponto salvo pode ter sido removido junto dos comandos antigos. Não marque
    // um desenho alterado como salvo só porque o histórico foi limitado.
    if (wasClean)
        m_undo.setClean();
    else
        m_undo.resetClean();
    m_undoHistoryTrimming = false;

    emit undoHistoryTrimmed(m_undo.count());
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
    Layer base{tr("Fundo"), blankImage(bounded), true, 1.0,
               QPainter::CompositionMode_SourceOver, false, false, 0, {}, true};
    base.image.fill(background);
    Layer drawing{tr("Camada 1"), blankImage(bounded), true, 1.0,
                  QPainter::CompositionMode_SourceOver, false, false, 0, {}, true};
    load(bounded, {base, drawing});
}

void Document::load(const QSize &size, const QVector<Layer> &layers,
                    const QVector<LayerGroup> &groups, const QColor &rulerColor,
                    const QColor &symmetryRulerColor)
{
    if (!validDocumentSize(size) || layers.isEmpty()
        || layers.size() > MaxLayers || groups.size() > layers.size()
        || !fitsMemoryBudget(size, layers.size())) {
        return;
    }

    const bool allLayersMatch = std::all_of(layers.cbegin(), layers.cend(),
        [&size](const Layer &layer) {
            return std::isfinite(layer.opacity) && layer.opacity >= 0.0 && layer.opacity <= 1.0
            && !layer.image.isNull() && layer.image.size() == size
            && layer.image.format() == QImage::Format_ARGB32_Premultiplied
            && (layer.mask.isNull() || (layer.mask.size() == size
                && layer.mask.format() == QImage::Format_ARGB32_Premultiplied));
        });
    if (!allLayersMatch || !fitsMemoryBudget(size, layers.size(), countLayerMasks(layers)))
        return;

    QSet<quint32> groupIds;
    for (const LayerGroup &group : groups) {
        if (group.id == 0 || group.name.trimmed().isEmpty()
            || !std::isfinite(group.opacity) || group.opacity < 0.0 || group.opacity > 1.0
            || groupIds.contains(group.id))
            return;
        groupIds.insert(group.id);
    }

    for (const Layer &layer : layers) {
        if (layer.groupId != 0 && !groupIds.contains(layer.groupId))
            return;
    }
    for (const LayerGroup &group : groups) {
        int first = -1;
        int last = -1;
        int count = 0;
        for (int i = 0; i < layers.size(); ++i) {
            if (layers.at(i).groupId != group.id)
                continue;
            if (first < 0)
                first = i;
            last = i;
            ++count;
        }
        if (count < 2 || last - first + 1 != count)
            return;
    }

    QVector<Layer> normalizedLayers = layers;
    quint64 nextLayerId = 1;
    normalizeLayerIdentityAndClipping(normalizedLayers, nextLayerId);

    m_undo.clear();
    m_size = size;
    m_layers = normalizedLayers;
    m_nextLayerId = nextLayerId;
    m_soloMode = false;
    m_groups = groups;
    m_animation = AnimationSettings();
    m_pages = {QByteArray()};
    m_page = 0;
    m_rulerColor = rulerColor.isValid() ? rulerColor : QColor(150, 90, 230);
    m_symmetryRulerColor = symmetryRulerColor.isValid()
        ? symmetryRulerColor : QColor(0, 150, 255);
    m_nextGroupId = 1;
    for (const LayerGroup &group : m_groups) {
        if (group.id >= m_nextGroupId)
            m_nextGroupId = group.id == std::numeric_limits<quint32>::max()
                ? 1 : group.id + 1;
    }
    m_active = m_layers.size() - 1;
    m_animation = AnimationSettings();
    emit replaced();
    emit rulerColorsChanged();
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
        if (!m_layers.at(i).mask.isNull()) {
            QImage croppedMask = m_layers.at(i).mask.copy(area);
            if (croppedMask.isNull() || croppedMask.size() != area.size())
                return false;
            croppedLayers[i].mask = croppedMask;
        }
    }

    pushUndoCommand(new CropCommand(this, area.size(), croppedLayers));
    return true;
}

bool Document::trimCanvas(const QRect &area, qreal angleDegrees)
{
    if (area.isEmpty() || !validDocumentSize(area.size())
        || !std::isfinite(angleDegrees)
        || !fitsMemoryBudget(area.size(), m_layers.size(), countLayerMasks(m_layers))) {
        return false;
    }

    const qreal normalizedAngle = std::remainder(angleDegrees, qreal(360.0));
    if (area == rect() && qFuzzyIsNull(normalizedAngle))
        return false;

    auto transformRaster = [&](const QImage &source) -> QImage {
        QImage result(area.size(), QImage::Format_ARGB32_Premultiplied);
        if (result.isNull())
            return {};
        result.fill(Qt::transparent);

        QPainter painter(&result);
        painter.setCompositionMode(QPainter::CompositionMode_Source);
        if (qFuzzyIsNull(normalizedAngle)) {
            // O caminho sem rotação copia pixels sem interpolação ou perda de nitidez.
            painter.drawImage(-area.x(), -area.y(), source);
        } else {
            QTransform sourceToDestination;
            sourceToDestination.translate(area.width() / 2.0, area.height() / 2.0);
            sourceToDestination.rotate(-normalizedAngle);
            sourceToDestination.translate(-area.x() - area.width() / 2.0,
                                          -area.y() - area.height() / 2.0);
            painter.setRenderHint(QPainter::Antialiasing, true);
            painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
            painter.setTransform(sourceToDestination);
            painter.drawImage(QPoint(0, 0), source);
        }
        painter.end();
        return result;
    };

    QVector<Layer> trimmedLayers = m_layers;
    for (int i = 0; i < trimmedLayers.size(); ++i) {
        QImage image = transformRaster(m_layers.at(i).image);
        if (image.isNull() || image.size() != area.size())
            return false;
        trimmedLayers[i].image = image;

        if (!m_layers.at(i).mask.isNull()) {
            QImage mask = transformRaster(m_layers.at(i).mask);
            if (mask.isNull() || mask.size() != area.size())
                return false;
            trimmedLayers[i].mask = mask;
        }
    }

    pushUndoCommand(new CropCommand(this, area.size(), trimmedLayers,
                                tr("Cortar e ajustar tela")));
    return true;
}

bool Document::setRulerColors(const QColor &ruler, const QColor &symmetry)
{
    if (!ruler.isValid() || !symmetry.isValid()
        || (ruler == m_rulerColor && symmetry == m_symmetryRulerColor))
        return false;
    pushUndoCommand(new RulerColorsCommand(this, ruler, symmetry));
    return true;
}

void Document::setPages(const QVector<QByteArray> &pages, int current)
{
    if (pages.isEmpty() || current < 0 || current >= pages.size())
        return;
    m_pages = pages;
    m_page = current;
    emit pagesChanged();
}

void Document::adopt(const Document &other)
{
    load(other.m_size, other.m_layers, other.m_groups, other.m_rulerColor,
         other.m_symmetryRulerColor);
    loadAnimation(other.m_animation);
    setPages(other.m_pages, other.m_page);
}

static AnimationSettings normalizedAnimation(AnimationSettings a)
{
    a.fps = qBound(1, a.fps, 30);
    if (a.pingPong)
        a.loop = true;
    a.onionBefore = qBound(0, a.onionBefore, AnimationSettings::MaxOnion);
    a.onionAfter = qBound(0, a.onionAfter, AnimationSettings::MaxOnion);
    if (!a.onionBeforeColor.isValid())
        a.onionBeforeColor = QColor(235, 60, 70);
    if (!a.onionAfterColor.isValid())
        a.onionAfterColor = QColor(40, 170, 90);
    a.onionBeforeOpacity = qBound(0, a.onionBeforeOpacity, 100);
    a.onionAfterOpacity = qBound(0, a.onionAfterOpacity, 100);
    a.masterVolume = qBound(0, a.masterVolume, 200);
    if (a.audio.size() > AnimationSettings::MaxAudioClips)
        a.audio.resize(AnimationSettings::MaxAudioClips);

    QVector<quint32> trackIds;
    QHash<quint32, QPair<int, bool>> trackSettings;
    quint32 nextTrackId = 1;
    for (AudioTrack &t : a.audio) {
        t.offsetMs = qBound(0, t.offsetMs, 3600000);
        t.volume = qBound(0, t.volume, 200);
        t.fadeInMs = qBound(0, t.fadeInMs, 3600000);
        t.fadeOutMs = qBound(0, t.fadeOutMs, 3600000);
        t.trimStartMs = qBound(0, t.trimStartMs, 3600000);
        t.trimEndMs = qBound(0, t.trimEndMs, 3600000);
        t.trackVolume = qBound(0, t.trackVolume, 200);
        if (t.trimEndMs > 0 && t.trimEndMs <= t.trimStartMs)
            t.trimEndMs = 0;

        if (t.trackId == 0) {
            while (trackIds.contains(nextTrackId))
                ++nextTrackId;
            t.trackId = nextTrackId++;
        }
        if (!trackIds.contains(t.trackId)) {
            trackIds.append(t.trackId);
            trackSettings.insert(t.trackId, qMakePair(t.trackVolume, t.trackMuted));
        } else {
            const auto shared = trackSettings.value(t.trackId);
            t.trackVolume = shared.first;
            t.trackMuted = shared.second;
        }
    }

    // Keep the first eight logical tracks, not merely the first eight clips.
    if (trackIds.size() > AnimationSettings::MaxAudioTracks) {
        const QVector<quint32> allowed = trackIds.mid(0, AnimationSettings::MaxAudioTracks);
        for (int i = a.audio.size() - 1; i >= 0; --i)
            if (!allowed.contains(a.audio.at(i).trackId))
                a.audio.removeAt(i);
    }
    return a;
}

void Document::setAnimation(const AnimationSettings &settings)
{
    const AnimationSettings next = normalizedAnimation(settings);
    if (!(next == m_animation))
        pushUndoCommand(new AnimationCommand(this, next));
}

void Document::loadAnimation(const AnimationSettings &settings)
{
    m_animation = normalizedAnimation(settings);
    emit animationChanged();
}

bool Document::insertBlankLayer(int position, const QString &name)
{
    if (position < 0 || position > m_layers.size() || m_layers.size() >= MaxLayers
        || !fitsMemoryBudget(m_size, m_layers.size() + 1, countLayerMasks(m_layers)))
        return false;
    QVector<Layer> next = m_layers;
    next.insert(position, Layer{name, blankImage(m_size), true, 1.0,
                                QPainter::CompositionMode_SourceOver, false, false, 0, {}, true});
    changeLayers(next, position, tr("Novo quadro"));
    return true;
}

bool Document::duplicateRange(int first, int last)
{
    if (first < 0 || last < first || last >= m_layers.size())
        return false;
    const int count = last - first + 1;
    QVector<Layer> copies = m_layers.mid(first, count);
    qsizetype masks = countLayerMasks(m_layers) + countLayerMasks(copies);
    if (m_layers.size() + count > MaxLayers
        || !fitsMemoryBudget(m_size, m_layers.size() + count, masks))
        return false;

    QSet<quint64> usedLayerIds;
    for (const Layer &existing : m_layers) {
        if (existing.id != 0)
            usedLayerIds.insert(existing.id);
    }
    quint64 nextLayerId = m_nextLayerId;
    QHash<quint64, quint64> copiedLayerIds;
    for (Layer &copy : copies) {
        const quint64 sourceId = copy.id;
        copy.id = allocateLayerId(usedLayerIds, nextLayerId);
        if (copy.id == 0)
            return false;
        copiedLayerIds.insert(sourceId, copy.id);
    }
    for (Layer &copy : copies) {
        if (copiedLayerIds.contains(copy.clippingBaseId))
            copy.clippingBaseId = copiedLayerIds.value(copy.clippingBaseId);
    }

    QVector<LayerGroup> groups = m_groups;
    if (const quint32 id = copies.first().groupId) {
        const LayerGroup *original = group(id);
        if (!original)
            return false;
        LayerGroup copy = *original;
        copy.id = m_nextGroupId++;
        for (Layer &layer : copies)
            layer.groupId = copy.id;
        groups.append(copy);
    }
    QVector<Layer> next = m_layers;
    for (int i = 0; i < count; ++i)
        next.insert(last + 1 + i, copies.at(i));
    m_nextLayerId = nextLayerId;
    changeLayers(next, last + count, tr("Duplicar quadro"), -1, &groups);
    return true;
}

void Document::removeRange(int first, int last)
{
    if (first < 0 || last < first || last >= m_layers.size() || last - first + 1 >= m_layers.size())
        return;
    QVector<Layer> next = m_layers;
    const quint32 id = next.at(first).groupId;
    next.remove(first, last - first + 1);
    QVector<LayerGroup> groups = m_groups;
    if (id != 0)
        groups.removeIf([id](const LayerGroup &g) { return g.id == id; });
    changeLayers(next, qMax(0, first - 1), tr("Excluir quadro"), -1, &groups);
}

void Document::swapRanges(int first, int middle, int last)
{
    if (first < 0 || middle < first || last <= middle || last >= m_layers.size())
        return;
    QVector<Layer> next = m_layers.mid(0, first);
    next += m_layers.mid(middle + 1, last - middle);
    next += m_layers.mid(first, middle - first + 1);
    next += m_layers.mid(last + 1);
    const int upper = last - middle;
    const int lower = middle - first + 1;
    int active = m_active;
    if (active >= first && active <= middle)
        active += upper;
    else if (active > middle && active <= last)
        active -= lower;
    changeLayers(next, active, tr("Mover quadro"));
}

void Document::setActiveIndex(int i)
{
    if (i < 0 || i >= m_layers.size() || i == m_active)
        return;
    m_active = i;
    emit layersChanged();
    if (m_soloMode)
        emit pixelsChanged(rect());
}

void Document::setSoloMode(bool enabled)
{
    const bool active = enabled && !m_layers.isEmpty();
    if (m_soloMode == active)
        return;
    m_soloMode = active;
    emit pixelsChanged(rect());
    emit layersChanged();
}

void Document::changeLayers(const QVector<Layer> &layers, int active, const QString &text,
                            int mergeKey, const QVector<LayerGroup> *groups)
{
    QVector<Layer> normalizedLayers = layers;
    normalizeLayerIdentityAndClipping(normalizedLayers, m_nextLayerId);
    const QVector<LayerGroup> afterGroups = groups ? *groups : m_groups;
    pushUndoCommand(new LayersCommand(this, normalizedLayers, afterGroups,
                                      active, text, mergeKey));
}

const LayerGroup *Document::group(quint32 id) const
{
    if (id == 0)
        return nullptr;
    const auto it = std::find_if(m_groups.cbegin(), m_groups.cend(),
                                 [id](const LayerGroup &group) { return group.id == id; });
    return it == m_groups.cend() ? nullptr : &(*it);
}

bool Document::isLayerShown(int i) const
{
    if (i < 0 || i >= m_layers.size())
        return false;
    if (m_soloMode)
        return i == m_active;
    if (!m_layers.at(i).visible)
        return false;
    const LayerGroup *folder = group(m_layers.at(i).groupId);
    return !folder || folder->visible;
}

bool Document::isLayerLocked(int i) const
{
    if (i < 0 || i >= m_layers.size())
        return false;
    const Layer &candidate = m_layers.at(i);
    if (candidate.locked)
        return true;
    const LayerGroup *folder = group(candidate.groupId);
    return folder && folder->locked;
}

bool Document::createGroup(const QVector<int> &layerIndices, const QString &name)
{
    const QString cleanName = name.trimmed();
    if (cleanName.isEmpty() || layerIndices.size() < 2 || m_groups.size() >= MaxLayers)
        return false;

    QVector<int> indices = layerIndices;
    std::sort(indices.begin(), indices.end());
    indices.erase(std::unique(indices.begin(), indices.end()), indices.end());
    if (indices.size() < 2 || indices.size() != layerIndices.size()
        || indices.last() - indices.first() + 1 != indices.size())
        return false;
    for (int index : indices) {
        if (index < 0 || index >= m_layers.size() || m_layers.at(index).groupId != 0
            || isLayerLocked(index))
            return false;
    }

    quint32 id = m_nextGroupId;
    for (int attempt = 0; attempt <= m_groups.size(); ++attempt) {
        if (id == 0)
            id = 1;
        if (!group(id))
            break;
        ++id;
    }
    if (group(id))
        return false;
    m_nextGroupId = id == std::numeric_limits<quint32>::max() ? 1 : id + 1;

    QVector<Layer> next = m_layers;
    for (int index : indices)
        next[index].groupId = id;
    QVector<LayerGroup> groups = m_groups;
    groups.append(LayerGroup{id, cleanName, true});
    changeLayers(next, m_active, tr("Agrupar camadas"), -1, &groups);
    return true;
}

bool Document::ungroup(quint32 id)
{
    const LayerGroup *existing = group(id);
    if (!existing || existing->locked)
        return false;
    for (int i = 0; i < m_layers.size(); ++i) {
        if (m_layers.at(i).groupId == id && m_layers.at(i).locked)
            return false;
    }
    const bool groupVisible = existing->visible;
    const qreal groupOpacity = existing->opacity;
    QVector<Layer> next = m_layers;
    for (Layer &layer : next) {
        if (layer.groupId == id) {
            layer.groupId = 0;
            layer.visible = layer.visible && groupVisible;
            layer.opacity *= groupOpacity;
        }
    }
    QVector<LayerGroup> groups = m_groups;
    const auto it = std::find_if(groups.begin(), groups.end(),
                                 [id](const LayerGroup &group) { return group.id == id; });
    if (it != groups.end())
        groups.erase(it);
    changeLayers(next, m_active, tr("Desagrupar camadas"), -1, &groups);
    return true;
}

void Document::renameGroup(quint32 id, const QString &name)
{
    const QString cleanName = name.trimmed();
    if (cleanName.isEmpty() || !group(id))
        return;
    QVector<LayerGroup> groups = m_groups;
    auto it = std::find_if(groups.begin(), groups.end(),
                           [id](const LayerGroup &group) { return group.id == id; });
    if (it == groups.end() || it->name == cleanName)
        return;
    it->name = cleanName;
    changeLayers(m_layers, m_active, tr("Renomear pasta"), -1, &groups);
}

void Document::setGroupVisible(quint32 id, bool visible)
{
    QVector<LayerGroup> groups = m_groups;
    auto it = std::find_if(groups.begin(), groups.end(),
                           [id](const LayerGroup &group) { return group.id == id; });
    if (it == groups.end() || it->visible == visible)
        return;
    it->visible = visible;
    if (m_soloMode && !visible && m_active >= 0 && m_active < m_layers.size()
        && m_layers.at(m_active).groupId == id)
        m_soloMode = false;
    changeLayers(m_layers, m_active,
                 visible ? tr("Mostrar pasta") : tr("Ocultar pasta"), -1, &groups);
}

void Document::setGroupLocked(quint32 id, bool locked)
{
    QVector<LayerGroup> groups = m_groups;
    auto it = std::find_if(groups.begin(), groups.end(),
                           [id](const LayerGroup &candidate) { return candidate.id == id; });
    if (it == groups.end() || it->locked == locked)
        return;
    it->locked = locked;
    changeLayers(m_layers, m_active,
                 locked ? tr("Bloquear edição da pasta") : tr("Desbloquear edição da pasta"),
                 -1, &groups);
}

bool Document::setItemsVisible(const QVector<int> &layerIndices,
                               const QVector<quint32> &groupIds, bool visible)
{
    QVector<Layer> nextLayers = m_layers;
    QVector<LayerGroup> nextGroups = m_groups;
    QSet<int> seenLayers;
    QSet<quint32> seenGroups;
    bool changed = false;

    for (int index : layerIndices) {
        if (index < 0 || index >= nextLayers.size() || seenLayers.contains(index))
            continue;
        seenLayers.insert(index);
        if (nextLayers[index].visible == visible)
            continue;
        nextLayers[index].visible = visible;
        changed = true;
    }

    for (quint32 id : groupIds) {
        if (id == 0 || seenGroups.contains(id))
            continue;
        seenGroups.insert(id);
        const auto it = std::find_if(nextGroups.begin(), nextGroups.end(),
                                     [id](const LayerGroup &group) { return group.id == id; });
        if (it == nextGroups.end() || it->visible == visible)
            continue;
        it->visible = visible;
        changed = true;
    }

    if (!changed)
        return false;
    if (m_soloMode && !visible) {
        const quint32 activeGroup = m_layers.at(m_active).groupId;
        if (seenLayers.contains(m_active)
            || (activeGroup != 0 && seenGroups.contains(activeGroup)))
            m_soloMode = false;
    }

    changeLayers(nextLayers, m_active,
                 visible ? tr("Mostrar itens selecionados")
                         : tr("Ocultar itens selecionados"),
                 -1, &nextGroups);
    return true;
}


bool Document::setItemsOpacity(const QVector<int> &layerIndices,
                               const QVector<quint32> &groupIds, qreal opacity)
{
    if (!std::isfinite(opacity))
        return false;
    opacity = qBound(qreal(0.0), opacity, qreal(1.0));

    QVector<Layer> nextLayers = m_layers;
    QVector<LayerGroup> nextGroups = m_groups;
    QSet<int> seenLayers;
    QSet<quint32> seenGroups;
    bool changed = false;

    for (quint32 id : groupIds) {
        if (id == 0 || seenGroups.contains(id))
            continue;
        seenGroups.insert(id);
        const auto it = std::find_if(nextGroups.begin(), nextGroups.end(),
                                     [id](const LayerGroup &group) { return group.id == id; });
        if (it == nextGroups.end() || qFuzzyCompare(it->opacity, opacity))
            continue;
        it->opacity = opacity;
        changed = true;
    }

    for (int index : layerIndices) {
        if (index < 0 || index >= nextLayers.size() || seenLayers.contains(index))
            continue;
        seenLayers.insert(index);
        const quint32 groupId = nextLayers.at(index).groupId;
        // O cabeçalho selecionado representa a pasta inteira.
        if (groupId != 0 && seenGroups.contains(groupId))
            continue;
        if (qFuzzyCompare(nextLayers[index].opacity, opacity))
            continue;
        nextLayers[index].opacity = opacity;
        changed = true;
    }

    if (!changed)
        return false;

    changeLayers(nextLayers, m_active, tr("Opacidade dos itens selecionados"),
                 -1, &nextGroups);
    return true;
}

bool Document::setItemsClipping(const QVector<int> &layerIndices,
                                const QVector<quint32> &groupIds, bool clipping)
{
    QSet<int> targets;
    for (int index : layerIndices) {
        if (index >= 0 && index < m_layers.size())
            targets.insert(index);
    }
    for (quint32 id : groupIds) {
        if (id == 0 || !group(id))
            continue;
        for (int i = 0; i < m_layers.size(); ++i) {
            if (m_layers.at(i).groupId == id)
                targets.insert(i);
        }
    }

    QVector<Layer> next = m_layers;
    bool changed = false;
    for (int index : targets) {
        // A camada de fundo não pode ser recortada; ajustes não armazenam pixels.
        if ((clipping && index == 0) || next.at(index).adjustmentLayer
            || next.at(index).clipping == clipping)
            continue;
        next[index].clipping = clipping;
        changed = true;
    }
    if (!changed)
        return false;

    changeLayers(next, m_active,
                 clipping ? tr("Ativar recorte nos itens selecionados")
                          : tr("Desativar recorte nos itens selecionados"));
    return true;
}

bool Document::setItemsAlphaLock(const QVector<int> &layerIndices,
                                 const QVector<quint32> &groupIds, bool locked)
{
    QSet<int> targets;
    for (int index : layerIndices) {
        if (index >= 0 && index < m_layers.size())
            targets.insert(index);
    }
    for (quint32 id : groupIds) {
        if (id == 0 || !group(id))
            continue;
        for (int i = 0; i < m_layers.size(); ++i) {
            if (m_layers.at(i).groupId == id)
                targets.insert(i);
        }
    }

    QVector<Layer> next = m_layers;
    bool changed = false;
    for (int index : targets) {
        if (next.at(index).adjustmentLayer || next.at(index).alphaLock == locked)
            continue;
        next[index].alphaLock = locked;
        changed = true;
    }
    if (!changed)
        return false;

    changeLayers(next, m_active,
                 locked ? tr("Bloquear transparência dos itens selecionados")
                        : tr("Desbloquear transparência dos itens selecionados"));
    return true;
}

bool Document::setItemsLocked(const QVector<int> &layerIndices,
                              const QVector<quint32> &groupIds, bool locked)
{
    QVector<Layer> nextLayers = m_layers;
    QVector<LayerGroup> nextGroups = m_groups;
    QSet<quint32> selectedGroups;
    QSet<int> seenLayers;
    bool changed = false;

    // Cabeçalhos de pasta representam a pasta inteira, mesmo quando seu estado
    // já corresponde ao valor solicitado. Isso evita alterar bloqueios individuais
    // dos membros ao mesmo tempo que o bloqueio herdado é ativado ou removido.
    for (quint32 id : groupIds) {
        if (id == 0 || selectedGroups.contains(id))
            continue;
        auto it = std::find_if(nextGroups.begin(), nextGroups.end(),
                               [id](const LayerGroup &candidate) {
                                   return candidate.id == id;
                               });
        if (it == nextGroups.end())
            continue;
        selectedGroups.insert(id);
        if (it->locked == locked)
            continue;
        it->locked = locked;
        changed = true;
    }

    for (int index : layerIndices) {
        if (index < 0 || index >= nextLayers.size() || seenLayers.contains(index))
            continue;
        seenLayers.insert(index);

        const Layer &candidate = nextLayers.at(index);
        if (candidate.adjustmentLayer)
            continue;

        const quint32 parentId = candidate.groupId;
        if (parentId != 0) {
            // Um cabeçalho selecionado controla o bloqueio da pasta; não modifica
            // os bloqueios individuais de seus membros.
            if (selectedGroups.contains(parentId))
                continue;
            const LayerGroup *parent = group(parentId);
            // O bloqueio herdado não pode ser removido pela seleção de um filho.
            if (parent && parent->locked)
                continue;
        }

        if (nextLayers.at(index).locked == locked)
            continue;
        nextLayers[index].locked = locked;
        changed = true;
    }

    if (!changed)
        return false;

    changeLayers(nextLayers, m_active,
                 locked ? tr("Bloquear edição dos itens selecionados")
                        : tr("Desbloquear edição dos itens selecionados"),
                 -1, &nextGroups);
    return true;
}

bool Document::setItemsLabelColor(const QVector<int> &layerIndices,
                                  const QVector<quint32> &groupIds,
                                  const QColor &color)
{
    const QColor normalized = color.isValid() ? color : QColor();
    QSet<int> targets;
    for (int index : layerIndices) {
        if (index >= 0 && index < m_layers.size())
            targets.insert(index);
    }
    for (quint32 id : groupIds) {
        if (id == 0 || !group(id))
            continue;
        for (int i = 0; i < m_layers.size(); ++i) {
            if (m_layers.at(i).groupId == id)
                targets.insert(i);
        }
    }

    QVector<Layer> next = m_layers;
    bool changed = false;
    for (int index : targets) {
        if (next.at(index).labelColor == normalized)
            continue;
        next[index].labelColor = normalized;
        changed = true;
    }
    if (!changed)
        return false;

    changeLayers(next, m_active,
                 normalized.isValid()
                     ? tr("Definir cor dos itens selecionados")
                     : tr("Remover cor dos itens selecionados"));
    return true;
}

bool Document::setItemsBlend(const QVector<int> &layerIndices,
                             const QVector<quint32> &groupIds,
                             QPainter::CompositionMode blend)
{
    QSet<int> targets;
    for (int index : layerIndices) {
        if (index >= 0 && index < m_layers.size())
            targets.insert(index);
    }
    for (quint32 id : groupIds) {
        if (id == 0 || !group(id))
            continue;
        for (int i = 0; i < m_layers.size(); ++i) {
            if (m_layers.at(i).groupId == id)
                targets.insert(i);
        }
    }

    QVector<Layer> next = m_layers;
    bool changed = false;
    for (int index : targets) {
        // Camadas de ajuste não oferecem um modo individual de mesclagem.
        if (next.at(index).adjustmentLayer || next.at(index).blend == blend)
            continue;
        next[index].blend = blend;
        changed = true;
    }
    if (!changed)
        return false;

    changeLayers(next, m_active, tr("Modo de mesclagem dos itens selecionados"));
    return true;
}

bool Document::setItemsMaskEnabled(const QVector<int> &layerIndices,
                                    const QVector<quint32> &groupIds, bool enabled)
{
    QSet<int> targets;
    for (int index : layerIndices) {
        if (index >= 0 && index < m_layers.size())
            targets.insert(index);
    }
    for (quint32 id : groupIds) {
        if (id == 0 || !group(id))
            continue;
        for (int i = 0; i < m_layers.size(); ++i) {
            if (m_layers.at(i).groupId == id)
                targets.insert(i);
        }
    }

    QVector<Layer> next = m_layers;
    bool changed = false;
    for (int index : targets) {
        if (next.at(index).mask.isNull() || next.at(index).maskEnabled == enabled)
            continue;
        next[index].maskEnabled = enabled;
        changed = true;
    }
    if (!changed)
        return false;

    changeLayers(next, m_active,
                 enabled ? tr("Ativar máscaras dos itens selecionados")
                         : tr("Desativar máscaras dos itens selecionados"));
    return true;
}

void Document::setGroupOpacity(quint32 id, qreal opacity)
{
    if (!std::isfinite(opacity))
        return;
    opacity = qBound(qreal(0.0), opacity, qreal(1.0));
    QVector<LayerGroup> groups = m_groups;
    auto it = std::find_if(groups.begin(), groups.end(),
                           [id](const LayerGroup &group) { return group.id == id; });
    if (it == groups.end() || qFuzzyCompare(it->opacity, opacity))
        return;
    it->opacity = opacity;
    const int mergeKey = 200000000 + int(id % 100000000U);
    changeLayers(m_layers, m_active, tr("Opacidade da pasta"), mergeKey, &groups);
}


bool Document::duplicateItems(const QVector<int> &layerIndices,
                              const QVector<quint32> &groupIds)
{
    QSet<quint32> selectedGroups;
    for (quint32 id : groupIds) {
        if (id != 0 && group(id))
            selectedGroups.insert(id);
    }

    QSet<int> selectedLayers;
    for (int index : layerIndices) {
        if (index < 0 || index >= m_layers.size())
            continue;
        const quint32 groupId = m_layers.at(index).groupId;
        // Uma camada agrupada só pode ser duplicada pelo cabeçalho da pasta.
        if (groupId != 0 && !selectedGroups.contains(groupId))
            return false;
        if (groupId == 0)
            selectedLayers.insert(index);
    }

    qsizetype duplicateCount = selectedLayers.size();
    for (quint32 id : selectedGroups) {
        for (const Layer &layer : m_layers) {
            if (layer.groupId == id)
                ++duplicateCount;
        }
    }

    if (duplicateCount == 0
        || duplicateCount > MaxLayers - m_layers.size()
        || selectedGroups.size() > MaxLayers - m_groups.size()
        || !fitsMemoryBudget(m_size,
            static_cast<qsizetype>(m_layers.size()) + duplicateCount,
            countLayerMasks(m_layers) + [&] {
                qsizetype copies = 0;
                for (int index : selectedLayers)
                    copies += !m_layers.at(index).mask.isNull();
                for (const Layer &layer : m_layers)
                    copies += selectedGroups.contains(layer.groupId) && !layer.mask.isNull();
                return copies;
            }())) {
        return false;
    }

    QSet<quint32> usedGroupIds;
    for (const LayerGroup &existing : m_groups)
        usedGroupIds.insert(existing.id);

    quint32 nextGroupId = m_nextGroupId;
    QHash<quint32, quint32> copiedGroupIds;
    auto allocateGroupId = [&]() -> quint32 {
        const qsizetype attempts = static_cast<qsizetype>(usedGroupIds.size()) + 1;
        for (qsizetype attempt = 0; attempt < attempts; ++attempt) {
            if (nextGroupId == 0)
                nextGroupId = 1;
            const quint32 candidate = nextGroupId;
            nextGroupId = candidate == std::numeric_limits<quint32>::max()
                ? 1 : candidate + 1;
            if (!usedGroupIds.contains(candidate)) {
                usedGroupIds.insert(candidate);
                return candidate;
            }
        }
        return 0;
    };

    QSet<quint64> usedLayerIds;
    for (const Layer &existing : m_layers) {
        if (existing.id != 0)
            usedLayerIds.insert(existing.id);
    }
    quint64 nextLayerId = m_nextLayerId;
    QHash<quint64, quint64> copiedLayerIds;

    QVector<LayerGroup> nextGroups = m_groups;
    for (const LayerGroup &existing : m_groups) {
        if (!selectedGroups.contains(existing.id))
            continue;
        const quint32 copiedId = allocateGroupId();
        if (copiedId == 0)
            return false;
        copiedGroupIds.insert(existing.id, copiedId);
        LayerGroup copy = existing;
        copy.id = copiedId;
        copy.name = tr("%1 (cópia)").arg(copy.name);
        nextGroups.append(copy);
    }

    QVector<Layer> next;
    next.reserve(m_layers.size() + static_cast<int>(duplicateCount));
    int newActive = m_active;

    for (int i = 0; i < m_layers.size();) {
        const Layer &layer = m_layers.at(i);
        if (layer.groupId == 0) {
            next.append(layer);
            if (selectedLayers.contains(i)) {
                Layer copy = layer;
                copy.name = tr("%1 (cópia)").arg(copy.name);
                copy.id = allocateLayerId(usedLayerIds, nextLayerId);
                if (copy.id == 0)
                    return false;
                copiedLayerIds.insert(layer.id, copy.id);
                if (copiedLayerIds.contains(copy.clippingBaseId))
                    copy.clippingBaseId = copiedLayerIds.value(copy.clippingBaseId);
                next.append(copy);
                newActive = next.size() - 1;
            }
            ++i;
            continue;
        }

        const quint32 originalGroupId = layer.groupId;
        int last = i;
        while (last + 1 < m_layers.size()
               && m_layers.at(last + 1).groupId == originalGroupId) {
            ++last;
        }

        for (int member = i; member <= last; ++member)
            next.append(m_layers.at(member));

        if (copiedGroupIds.contains(originalGroupId)) {
            const quint32 copiedId = copiedGroupIds.value(originalGroupId);
            for (int member = i; member <= last; ++member) {
                const Layer &source = m_layers.at(member);
                Layer copy = source;
                copy.groupId = copiedId;
                copy.name = tr("%1 (cópia)").arg(copy.name);
                copy.id = allocateLayerId(usedLayerIds, nextLayerId);
                if (copy.id == 0)
                    return false;
                copiedLayerIds.insert(source.id, copy.id);
                if (copiedLayerIds.contains(copy.clippingBaseId))
                    copy.clippingBaseId = copiedLayerIds.value(copy.clippingBaseId);
                next.append(copy);
                newActive = next.size() - 1;
            }
        }
        i = last + 1;
    }

    m_nextGroupId = nextGroupId;
    m_nextLayerId = nextLayerId;
    changeLayers(next, newActive, tr("Duplicar itens selecionados"), -1, &nextGroups);
    return true;
}

void Document::addLayer()
{
    const LayerGroup *activeGroup = group(activeLayer().groupId);
    if (activeGroup && activeGroup->locked)
        return;
    const qsizetype nextCount = static_cast<qsizetype>(m_layers.size()) + 1;
    if (m_layers.size() >= MaxLayers
        || !fitsMemoryBudget(m_size, nextCount, countLayerMasks(m_layers)))
        return;
    QVector<Layer> next = m_layers;
    Layer created{tr("Camada %1").arg(m_layers.size()), blankImage(m_size), true, 1.0,
                  QPainter::CompositionMode_SourceOver, false, false, 0, {}, true};
    created.groupId = activeLayer().groupId;
    next.insert(m_active + 1, created);
    changeLayers(next, m_active + 1, tr("Nova camada"));
    emit stepDone({AutoAction::Op::NewLayer});
}

void Document::addAdjustmentLayer()
{
    const LayerGroup *activeGroup = group(activeLayer().groupId);
    if (activeGroup && activeGroup->locked)
        return;
    const qsizetype nextCount = static_cast<qsizetype>(m_layers.size()) + 1;
    if (m_layers.size() >= MaxLayers
        || !fitsMemoryBudget(m_size, nextCount, countLayerMasks(m_layers)))
        return;
    QVector<Layer> next = m_layers;
    Layer created{tr("Ajuste %1").arg(m_layers.size()), blankImage(m_size), true, 1.0,
                  QPainter::CompositionMode_SourceOver, false, false, 0, {}, true};
    created.groupId = activeLayer().groupId;
    created.adjustmentLayer = true;
    created.adjustments.enabled = true;
    next.insert(m_active + 1, created);
    changeLayers(next, m_active + 1, tr("Nova camada de ajuste"));
}

void Document::duplicateLayer()
{
    const LayerGroup *activeGroup = group(activeLayer().groupId);
    if (activeGroup && activeGroup->locked)
        return;
    const qsizetype nextCount = static_cast<qsizetype>(m_layers.size()) + 1;
    if (m_layers.size() >= MaxLayers
        || !fitsMemoryBudget(m_size, nextCount,
                             countLayerMasks(m_layers) + !activeLayer().mask.isNull()))
        return;
    QVector<Layer> next = m_layers;
    Layer copy = activeLayer();
    copy.name = tr("%1 (cópia)").arg(copy.name);
    next.insert(m_active + 1, copy);
    changeLayers(next, m_active + 1, tr("Duplicar camada"));
    emit stepDone({AutoAction::Op::DuplicateLayer});
}


bool Document::removeItems(const QVector<int> &layerIndices,
                           const QVector<quint32> &groupIds)
{
    QSet<quint32> selectedGroups;
    for (quint32 id : groupIds) {
        const LayerGroup *selected = group(id);
        if (!selected)
            continue;
        if (selected->locked)
            return false;
        selectedGroups.insert(id);
    }

    QSet<int> selectedLayers;
    for (int index : layerIndices) {
        if (index < 0 || index >= m_layers.size())
            continue;
        const quint32 groupId = m_layers.at(index).groupId;
        // Uma pasta só pode ser removida inteira pelo seu cabeçalho.
        if (groupId != 0 && !selectedGroups.contains(groupId))
            return false;
        if (groupId == 0)
            selectedLayers.insert(index);
    }

    QVector<bool> removeMask(m_layers.size(), false);
    int removedCount = 0;
    for (int i = 0; i < m_layers.size(); ++i) {
        const Layer &layer = m_layers.at(i);
        const bool remove = selectedLayers.contains(i)
            || (layer.groupId != 0 && selectedGroups.contains(layer.groupId));
        if (remove && isLayerLocked(i))
            return false;
        removeMask[i] = remove;
        if (remove)
            ++removedCount;
    }

    // Nunca deixe um documento sem nenhuma camada.
    if (removedCount == 0 || removedCount >= m_layers.size())
        return false;

    QVector<Layer> nextLayers;
    nextLayers.reserve(m_layers.size() - removedCount);
    QVector<int> oldToNew(m_layers.size(), -1);
    for (int i = 0; i < m_layers.size(); ++i) {
        if (removeMask.at(i))
            continue;
        oldToNew[i] = nextLayers.size();
        nextLayers.append(m_layers.at(i));
    }

    QVector<LayerGroup> nextGroups;
    nextGroups.reserve(m_groups.size() - selectedGroups.size());
    for (const LayerGroup &existing : m_groups) {
        if (!selectedGroups.contains(existing.id))
            nextGroups.append(existing);
    }

    int newActive = oldToNew.at(m_active);
    if (newActive < 0) {
        for (int i = m_active - 1; i >= 0; --i) {
            if (oldToNew.at(i) >= 0) {
                newActive = oldToNew.at(i);
                break;
            }
        }
        if (newActive < 0)
            newActive = 0;
    }

    changeLayers(nextLayers, newActive, tr("Excluir itens selecionados"),
                 -1, &nextGroups);
    return true;
}

void Document::removeLayer()
{
    if (m_layers.size() <= 1 || isLayerLocked(m_active))
        return;

    const quint32 activeGroup = m_layers.at(m_active).groupId;
    if (activeGroup != 0) {
        int memberCount = 0;
        for (const Layer &candidate : m_layers)
            memberCount += candidate.groupId == activeGroup;
        if (memberCount <= 2) {
            // A remoção do último irmão dissolveria a pasta e alteraria
            // a estrutura de qualquer membro que ainda esteja bloqueado.
            for (int i = 0; i < m_layers.size(); ++i) {
                if (i != m_active && m_layers.at(i).groupId == activeGroup
                    && isLayerLocked(i))
                    return;
            }
        }
    }

    QVector<Layer> next = m_layers;
    const quint32 removedGroup = next.at(m_active).groupId;
    next.removeAt(m_active);
    QVector<LayerGroup> groups = m_groups;
    if (removedGroup != 0) {
        int remaining = -1;
        int count = 0;
        for (int i = 0; i < next.size(); ++i) {
            if (next.at(i).groupId == removedGroup) {
                remaining = i;
                ++count;
            }
        }
        if (count < 2) {
            if (remaining >= 0) {
                const LayerGroup *removed = group(removedGroup);
                next[remaining].visible = next[remaining].visible
                    && (!removed || removed->visible);
                if (removed)
                    next[remaining].opacity *= removed->opacity;
                next[remaining].groupId = 0;
            }
            const auto it = std::find_if(groups.begin(), groups.end(),
                [removedGroup](const LayerGroup &group) { return group.id == removedGroup; });
            if (it != groups.end())
                groups.erase(it);
        }
    }
    changeLayers(next, qMax(0, m_active - 1), tr("Excluir camada"), -1, &groups);
    emit stepDone({AutoAction::Op::RemoveLayer});
}

void Document::moveLayer(int delta)
{
    if (delta == 0 || m_layers.isEmpty() || isLayerLocked(m_active))
        return;

    const int direction = delta > 0 ? 1 : -1;
    const quint32 movingGroup = activeLayer().groupId;
    int first = m_active;
    int last = m_active;
    if (movingGroup != 0) {
        while (first > 0 && m_layers.at(first - 1).groupId == movingGroup)
            --first;
        while (last + 1 < m_layers.size() && m_layers.at(last + 1).groupId == movingGroup)
            ++last;
    }

    // Um membro bloqueado protege a pasta inteira contra reordenação.
    for (int i = first; i <= last; ++i) {
        if (isLayerLocked(i))
            return;
    }

    // O bloco (camada solta ou pasta) troca de lugar com o bloco vizinho.
    if (direction > 0) {
        if (last + 1 >= m_layers.size())
            return;
        const quint32 adjacentGroup = m_layers.at(last + 1).groupId;
        int adjacentLast = last + 1;
        while (adjacentGroup != 0 && adjacentLast + 1 < m_layers.size()
               && m_layers.at(adjacentLast + 1).groupId == adjacentGroup)
            ++adjacentLast;
        const int adjacentCount = adjacentLast - last;
        QVector<Layer> next = m_layers;
        const QVector<Layer> moving = next.mid(first, last - first + 1);
        next.remove(first, last - first + 1);
        for (int i = 0; i < moving.size(); ++i)
            next.insert(first + adjacentCount + i, moving.at(i));
        changeLayers(next, first + adjacentCount + (m_active - first),
                     tr("Reordenar camadas"));
    } else {
        if (first <= 0)
            return;
        const quint32 adjacentGroup = m_layers.at(first - 1).groupId;
        int adjacentFirst = first - 1;
        while (adjacentGroup != 0 && adjacentFirst > 0
               && m_layers.at(adjacentFirst - 1).groupId == adjacentGroup)
            --adjacentFirst;
        QVector<Layer> next = m_layers;
        const QVector<Layer> moving = next.mid(first, last - first + 1);
        next.remove(first, last - first + 1);
        for (int i = 0; i < moving.size(); ++i)
            next.insert(adjacentFirst + i, moving.at(i));
        changeLayers(next, adjacentFirst + (m_active - first),
                     tr("Reordenar camadas"));
    }
}

bool Document::moveLayerTo(int sourceIndex, int targetIndex, bool placeAbove)
{
    if (sourceIndex < 0 || sourceIndex >= m_layers.size()
        || targetIndex < 0 || targetIndex >= m_layers.size()
        || isLayerLocked(sourceIndex))
        return false;

    int first = sourceIndex;
    int last = sourceIndex;
    const quint32 movingGroup = m_layers.at(sourceIndex).groupId;
    if (movingGroup != 0) {
        while (first > 0 && m_layers.at(first - 1).groupId == movingGroup)
            --first;
        while (last + 1 < m_layers.size()
               && m_layers.at(last + 1).groupId == movingGroup)
            ++last;
    }

    if (targetIndex >= first && targetIndex <= last)
        return false;
    for (int i = first; i <= last; ++i) {
        if (isLayerLocked(i))
            return false;
    }

    int targetFirst = targetIndex;
    int targetLast = targetIndex;
    const quint32 targetGroup = m_layers.at(targetIndex).groupId;
    if (targetGroup != 0) {
        while (targetFirst > 0
               && m_layers.at(targetFirst - 1).groupId == targetGroup)
            --targetFirst;
        while (targetLast + 1 < m_layers.size()
               && m_layers.at(targetLast + 1).groupId == targetGroup)
            ++targetLast;
    }

    QVector<Layer> next = m_layers;
    const QVector<Layer> moving = next.mid(first, last - first + 1);
    const int movingCount = moving.size();
    next.remove(first, movingCount);

    // A remoção desloca o alvo quando a origem estava abaixo dele na pilha.
    if (first < targetFirst) {
        targetFirst -= movingCount;
        targetLast -= movingCount;
    }

    // Índices maiores ficam visualmente acima. A inserção sempre ocorre
    // na borda do alvo, portanto nunca divide uma pasta.
    const int insertion = placeAbove ? targetLast + 1 : targetFirst;
    if (insertion == first)
        return false;

    const int activeOffset = (m_active >= first && m_active <= last)
        ? m_active - first : -1;
    int newActive = m_active;
    if (activeOffset < 0 && m_active > last)
        newActive -= movingCount;
    if (activeOffset < 0 && insertion <= newActive)
        newActive += movingCount;
    if (activeOffset >= 0)
        newActive = insertion + activeOffset;

    for (int i = 0; i < movingCount; ++i)
        next.insert(insertion + i, moving.at(i));

    changeLayers(next, qBound(0, newActive, next.size() - 1),
                 tr("Reordenar camadas"));
    return true;
}


bool Document::moveLayersTo(const QVector<int> &sourceIndices,
                            int targetIndex, bool placeAbove,
                            QVector<int> *oldToNew)
{
    if (oldToNew)
        oldToNew->clear();
    if (sourceIndices.isEmpty() || targetIndex < 0 || targetIndex >= m_layers.size())
        return false;

    QSet<int> requestedIndices;
    for (int index : sourceIndices) {
        if (index < 0 || index >= m_layers.size())
            return false;
        requestedIndices.insert(index);
    }
    if (requestedIndices.isEmpty())
        return false;

    QVector<bool> movingMask(m_layers.size(), false);
    for (int index : requestedIndices) {
        const quint32 groupId = m_layers.at(index).groupId;
        if (groupId == 0) {
            movingMask[index] = true;
            continue;
        }

        int first = index;
        int last = index;
        while (first > 0 && m_layers.at(first - 1).groupId == groupId)
            --first;
        while (last + 1 < m_layers.size()
               && m_layers.at(last + 1).groupId == groupId) {
            ++last;
        }
        for (int member = first; member <= last; ++member)
            movingMask[member] = true;
    }

    if (movingMask.at(targetIndex))
        return false;
    for (int i = 0; i < movingMask.size(); ++i) {
        if (movingMask.at(i) && isLayerLocked(i))
            return false;
    }

    int targetFirst = targetIndex;
    int targetLast = targetIndex;
    const quint32 targetGroupId = m_layers.at(targetIndex).groupId;
    if (targetGroupId != 0) {
        while (targetFirst > 0
               && m_layers.at(targetFirst - 1).groupId == targetGroupId) {
            --targetFirst;
        }
        while (targetLast + 1 < m_layers.size()
               && m_layers.at(targetLast + 1).groupId == targetGroupId) {
            ++targetLast;
        }
    }

    QVector<Layer> moving;
    QVector<Layer> remaining;
    moving.reserve(m_layers.size());
    remaining.reserve(m_layers.size());
    QVector<int> movingOffset(m_layers.size(), -1);
    QVector<int> remainingOffset(m_layers.size(), -1);
    int movedBeforeTarget = 0;

    for (int i = 0; i < m_layers.size(); ++i) {
        if (movingMask.at(i)) {
            movingOffset[i] = moving.size();
            moving.append(m_layers.at(i));
            if (i < targetFirst)
                ++movedBeforeTarget;
        } else {
            remainingOffset[i] = remaining.size();
            remaining.append(m_layers.at(i));
        }
    }

    if (moving.isEmpty() || remaining.isEmpty())
        return false;

    const int adjustedTargetFirst = targetFirst - movedBeforeTarget;
    const int adjustedTargetLast = targetLast - movedBeforeTarget;
    const int insertion = placeAbove
        ? adjustedTargetLast + 1 : adjustedTargetFirst;
    if (insertion < 0 || insertion > remaining.size())
        return false;

    bool changed = false;
    int newActive = m_active;
    QVector<int> indexMap;
    if (oldToNew)
        indexMap.resize(m_layers.size());
    for (int oldIndex = 0; oldIndex < m_layers.size(); ++oldIndex) {
        int newIndex = -1;
        if (movingMask.at(oldIndex)) {
            newIndex = insertion + movingOffset.at(oldIndex);
        } else {
            const int remainingIndex = remainingOffset.at(oldIndex);
            newIndex = remainingIndex >= insertion
                ? remainingIndex + moving.size() : remainingIndex;
        }
        changed = changed || newIndex != oldIndex;
        if (oldToNew)
            indexMap[oldIndex] = newIndex;
        if (oldIndex == m_active)
            newActive = newIndex;
    }

    if (!changed)
        return false;

    for (int i = 0; i < moving.size(); ++i)
        remaining.insert(insertion + i, moving.at(i));

    if (oldToNew)
        *oldToNew = indexMap;
    changeLayers(remaining, newActive, tr("Reordenar itens selecionados"));
    return true;
}

bool Document::moveItemsToEdge(const QVector<int> &sourceIndices, bool toTop,
                               QVector<int> *oldToNew)
{
    if (oldToNew)
        oldToNew->clear();
    if (sourceIndices.isEmpty() || m_layers.size() <= 1)
        return false;

    QVector<bool> movingMask(m_layers.size(), false);
    for (int index : sourceIndices) {
        if (index <= 0 || index >= m_layers.size())
            return false;

        const quint32 groupId = m_layers.at(index).groupId;
        if (groupId == 0) {
            movingMask[index] = true;
            continue;
        }

        int first = index;
        int last = index;
        while (first > 0 && m_layers.at(first - 1).groupId == groupId)
            --first;
        while (last + 1 < m_layers.size()
               && m_layers.at(last + 1).groupId == groupId) {
            ++last;
        }
        for (int member = first; member <= last; ++member)
            movingMask[member] = true;
    }

    // Reordena unidades inteiras: uma pasta nunca é dividida, mesmo quando
    // a seleção combina membros dela com camadas soltas.
    QVector<QVector<int>> movingUnits;
    QVector<QVector<int>> remainingUnits;
    for (int first = 1; first < m_layers.size();) {
        int last = first;
        const quint32 groupId = m_layers.at(first).groupId;
        if (groupId != 0) {
            while (last + 1 < m_layers.size()
                   && m_layers.at(last + 1).groupId == groupId) {
                ++last;
            }
        }

        QVector<int> unit;
        unit.reserve(last - first + 1);
        for (int index = first; index <= last; ++index) {
            if (movingMask.at(index) && isLayerLocked(index))
                return false;
            unit.append(index);
        }
        if (movingMask.at(first))
            movingUnits.append(unit);
        else
            remainingUnits.append(unit);
        first = last + 1;
    }

    if (movingUnits.isEmpty() || remainingUnits.isEmpty())
        return false;

    QVector<QVector<int>> orderedUnits;
    orderedUnits.reserve(movingUnits.size() + remainingUnits.size());
    if (toTop) {
        orderedUnits = remainingUnits;
        for (const QVector<int> &unit : movingUnits)
            orderedUnits.append(unit);
    } else {
        orderedUnits = movingUnits;
        for (const QVector<int> &unit : remainingUnits)
            orderedUnits.append(unit);
    }

    QVector<Layer> next;
    next.reserve(m_layers.size());
    next.append(m_layers.at(0));
    QVector<int> indexMap(m_layers.size(), 0);
    for (const QVector<int> &unit : orderedUnits) {
        for (int oldIndex : unit) {
            indexMap[oldIndex] = next.size();
            next.append(m_layers.at(oldIndex));
        }
    }

    bool changed = false;
    for (int oldIndex = 1; oldIndex < indexMap.size(); ++oldIndex)
        changed = changed || indexMap.at(oldIndex) != oldIndex;
    if (!changed)
        return false;

    if (oldToNew)
        *oldToNew = indexMap;
    changeLayers(next, indexMap.at(m_active),
                 toTop ? tr("Mover itens selecionados para o topo")
                       : tr("Mover itens selecionados para a base"));
    return true;
}

bool Document::moveItemsByStep(const QVector<int> &sourceIndices, int delta,
                               QVector<int> *oldToNew)
{
    if (oldToNew)
        oldToNew->clear();
    if ((delta != -1 && delta != 1) || sourceIndices.isEmpty()
        || m_layers.size() <= 1) {
        return false;
    }

    QVector<bool> movingMask(m_layers.size(), false);
    for (int index : sourceIndices) {
        if (index <= 0 || index >= m_layers.size())
            return false;

        const quint32 groupId = m_layers.at(index).groupId;
        if (groupId == 0) {
            movingMask[index] = true;
            continue;
        }

        int first = index;
        int last = index;
        while (first > 0 && m_layers.at(first - 1).groupId == groupId)
            --first;
        while (last + 1 < m_layers.size()
               && m_layers.at(last + 1).groupId == groupId) {
            ++last;
        }
        for (int member = first; member <= last; ++member)
            movingMask[member] = true;
    }

    QVector<QVector<int>> units;
    QVector<bool> selectedUnits;
    for (int first = 1; first < m_layers.size();) {
        int last = first;
        const quint32 groupId = m_layers.at(first).groupId;
        if (groupId != 0) {
            while (last + 1 < m_layers.size()
                   && m_layers.at(last + 1).groupId == groupId) {
                ++last;
            }
        }

        QVector<int> unit;
        unit.reserve(last - first + 1);
        for (int index = first; index <= last; ++index) {
            if (movingMask.at(index) && isLayerLocked(index))
                return false;
            unit.append(index);
        }
        units.append(unit);
        selectedUnits.append(movingMask.at(first));
        first = last + 1;
    }

    if (delta > 0) {
        for (int i = units.size() - 2; i >= 0; --i) {
            if (selectedUnits.at(i) && !selectedUnits.at(i + 1)) {
                units.swapItemsAt(i, i + 1);
                const bool previous = selectedUnits.at(i);
                selectedUnits[i] = selectedUnits.at(i + 1);
                selectedUnits[i + 1] = previous;
            }
        }
    } else {
        for (int i = 1; i < units.size(); ++i) {
            if (selectedUnits.at(i) && !selectedUnits.at(i - 1)) {
                units.swapItemsAt(i, i - 1);
                const bool previous = selectedUnits.at(i);
                selectedUnits[i] = selectedUnits.at(i - 1);
                selectedUnits[i - 1] = previous;
            }
        }
    }

    QVector<Layer> next;
    next.reserve(m_layers.size());
    next.append(m_layers.at(0));
    QVector<int> indexMap(m_layers.size(), 0);
    for (const QVector<int> &unit : units) {
        for (int oldIndex : unit) {
            indexMap[oldIndex] = next.size();
            next.append(m_layers.at(oldIndex));
        }
    }

    bool changed = false;
    for (int oldIndex = 1; oldIndex < indexMap.size(); ++oldIndex)
        changed = changed || indexMap.at(oldIndex) != oldIndex;
    if (!changed)
        return false;

    if (oldToNew)
        *oldToNew = indexMap;
    changeLayers(next, indexMap.at(m_active),
                 delta > 0 ? tr("Mover seleção uma posição para cima")
                           : tr("Mover seleção uma posição para baixo"));
    return true;
}

void Document::mergeVisible()
{
    for (int i = 0; i < m_layers.size(); ++i) {
        if (isLayerLocked(i))
            return;
    }
    QVector<Layer> next;
    Layer merged = m_layers.at(0);
    merged.name = tr("Mesclada");
    merged.image = composite();
    merged.mask = QImage();
    merged.maskEnabled = true;
    merged.adjustments = {};
    merged.effects = {};
    merged.opacity = 1.0;
    merged.visible = true;
    merged.blend = QPainter::CompositionMode_SourceOver;
    merged.clipping = false;
    merged.groupId = 0;
    merged.adjustmentLayer = false;
    next.append(merged);
    for (int i = 0; i < m_layers.size(); ++i) {
        if (isLayerShown(i))
            continue;
        Layer hidden = m_layers.at(i);
        hidden.groupId = 0;
        hidden.clipping = false;
        next.append(hidden);
    }
    if (next.size() == m_layers.size() && m_layers.size() == 1)
        return; // já está tudo em uma camada
    const QVector<LayerGroup> noGroups;
    changeLayers(next, 0, tr("Mesclar camadas visíveis"), -1, &noGroups);
}

void Document::mergeDown()
{
    if (m_active == 0 || isLayerLocked(m_active) || isLayerLocked(m_active - 1)
        || m_layers.at(m_active).adjustmentLayer
        || m_layers.at(m_active - 1).adjustmentLayer
        || m_layers.at(m_active).groupId != m_layers.at(m_active - 1).groupId)
        return;
    QVector<Layer> next = m_layers;
    const quint32 mergedGroup = next.at(m_active).groupId;
    const Layer top = next.takeAt(m_active);
    Layer &bottom = next[m_active - 1];

    auto layerPixels = [](const Layer &layer) {
        QImage image = layer.image.copy();
        image = applyLayerAdjustments(image, layer.adjustments);
        if (!layer.mask.isNull() && layer.maskEnabled)
            applyMaskPixels(image, layer.mask);
        image = applyLayerEffects(image, layer.effects);
        return image;
    };
    auto clippedPixels = [&](const Layer &layer, int baseIndex) {
        QImage image = layerPixels(layer);
        if (baseIndex < 0)
            return image;
        const Layer &base = m_layers.at(baseIndex);
        const LayerGroup *baseGroup = group(base.groupId);
        if (!base.visible || (baseGroup && !baseGroup->visible)) {
            image.fill(Qt::transparent);
            return image;
        }
        QPainter painter(&image);
        painter.setCompositionMode(QPainter::CompositionMode_DestinationIn);
        painter.drawImage(0, 0, layerPixels(m_layers.at(baseIndex)));
        return image;
    };
    auto clippingOpacity = [this](int baseIndex, const Layer &layer) {
        if (baseIndex < 0)
            return qreal(1.0);
        const Layer &base = m_layers.at(baseIndex);
        qreal opacity = base.opacity;
        if (base.groupId != layer.groupId) {
            const LayerGroup *baseGroup = group(base.groupId);
            if (baseGroup)
                opacity *= baseGroup->opacity;
        }
        return opacity;
    };

    // Ao achatar, cada camada recebe sua própria base real, que pode não ser
    // a camada imediatamente inferior. A opacidade da base também faz parte
    // do fator de recorte, como na composição não destrutiva.
    const QVector<int> resolvedClippingBases = clippingBases(m_layers);
    const int topBase = resolvedClippingBases.at(m_active);
    const int bottomBase = resolvedClippingBases.at(m_active - 1);
    QImage topImage = top.clipping ? clippedPixels(top, topBase) : layerPixels(top);
    QImage bottomImage = bottom.clipping
        ? clippedPixels(bottom, bottomBase) : layerPixels(bottom);
    const qreal topOpacity = top.opacity
        * (top.clipping ? clippingOpacity(topBase, top) : qreal(1.0));
    const qreal bottomOpacity = bottom.opacity
        * (bottom.clipping ? clippingOpacity(bottomBase, bottom) : qreal(1.0));
    bottom.clipping = false;
    bottom.clippingBaseId = 0;

    QImage merged = blankImage(m_size);
    QPainter p(&merged);
    if (bottom.visible) {
        p.setOpacity(bottomOpacity);
        p.drawImage(0, 0, bottomImage);
    }
    if (top.visible) {
        p.setOpacity(topOpacity);
        p.setCompositionMode(top.blend);
        p.drawImage(0, 0, topImage);
    }
    p.end();

    bottom.image = merged;
    bottom.mask = QImage(); // as máscaras de ambas as camadas já foram aplicadas
    bottom.maskEnabled = true;
    bottom.adjustments = {}; // os ajustes já foram aplicados aos pixels mesclados
    bottom.effects = {}; // os efeitos já foram incorporados à imagem mesclada
    bottom.opacity = 1.0;
    bottom.visible = true;

    QVector<LayerGroup> groups = m_groups;
    if (mergedGroup != 0) {
        int remaining = 0;
        for (const Layer &layer : next)
            remaining += layer.groupId == mergedGroup;
        if (remaining < 2) {
            const LayerGroup *removed = group(mergedGroup);
            for (Layer &layer : next) {
                if (layer.groupId == mergedGroup) {
                    layer.visible = layer.visible && (!removed || removed->visible);
                    if (removed)
                        layer.opacity *= removed->opacity;
                    layer.groupId = 0;
                }
            }
            const auto it = std::find_if(groups.begin(), groups.end(),
                [mergedGroup](const LayerGroup &group) { return group.id == mergedGroup; });
            if (it != groups.end())
                groups.erase(it);
        }
    }
    changeLayers(next, m_active - 1, tr("Mesclar para baixo"), -1, &groups);
    emit stepDone({AutoAction::Op::MergeDown});
}

void Document::setLayerClipping(int i, bool clipping)
{
    if (i < 0 || i >= m_layers.size() || m_layers[i].adjustmentLayer
        || m_layers[i].clipping == clipping)
        return;
    QVector<Layer> next = m_layers;
    next[i].clipping = clipping;
    if (!clipping)
        next[i].clippingBaseId = 0;
    changeLayers(next, m_active, tr("Máscara de recorte"));
    emit stepDone({AutoAction::Op::Clipping, int(clipping)});
}

bool Document::setLayerClippingBase(int i, quint64 baseLayerId)
{
    if (i <= 0 || i >= m_layers.size() || m_layers.at(i).adjustmentLayer
        || baseLayerId == 0)
        return false;

    int baseIndex = -1;
    for (int candidate = 0; candidate < i; ++candidate) {
        if (m_layers.at(candidate).id == baseLayerId) {
            baseIndex = candidate;
            break;
        }
    }
    if (baseIndex < 0 || m_layers.at(baseIndex).clipping
        || m_layers.at(baseIndex).adjustmentLayer) {
        return false;
    }

    const Layer &current = m_layers.at(i);
    if (current.clipping && current.clippingBaseId == baseLayerId)
        return false;

    QVector<Layer> next = m_layers;
    next[i].clipping = true;
    next[i].clippingBaseId = baseLayerId;
    changeLayers(next, m_active, tr("Definir base da máscara de recorte"));
    AutoAction::Step step{AutoAction::Op::ClippingBase};
    step.clippingBaseId = baseLayerId;
    emit stepDone(step);
    return true;
}

void Document::setLayerAlphaLock(int i, bool lock)
{
    if (i < 0 || i >= m_layers.size() || m_layers[i].alphaLock == lock)
        return;
    QVector<Layer> next = m_layers;
    next[i].alphaLock = lock;
    changeLayers(next, m_active, tr("Bloqueio de transparência"));
    emit stepDone({AutoAction::Op::AlphaLock, int(lock)});
}

void Document::setLayerLocked(int i, bool locked)
{
    if (i < 0 || i >= m_layers.size() || m_layers.at(i).locked == locked)
        return;
    QVector<Layer> next = m_layers;
    next[i].locked = locked;
    changeLayers(next, m_active, locked ? tr("Bloquear edição da camada")
                                        : tr("Desbloquear edição da camada"));
}

void Document::setLayerFrameHold(int i, int hold)
{
    hold = qBound(1, hold, AnimationSettings::MaxHold);
    if (i < 0 || i >= m_layers.size() || m_layers.at(i).frameHold == hold)
        return;
    QVector<Layer> next = m_layers;
    next[i].frameHold = hold;
    changeLayers(next, m_active, tr("Duração do quadro"));
}

void Document::setLayerAdjustments(int i, const LayerAdjustments &adjustments)
{
    if (i < 0 || i >= m_layers.size() || isLayerLocked(i))
        return;
    LayerAdjustments normalized = adjustments;
    normalized.brightness = qBound(-100, normalized.brightness, 100);
    normalized.contrast = qBound(-100, normalized.contrast, 100);
    normalized.hue = qBound(-180, normalized.hue, 180);
    normalized.saturation = qBound(-100, normalized.saturation, 100);
    normalized.shadowsCyanRed = qBound(-100, normalized.shadowsCyanRed, 100);
    normalized.shadowsMagentaGreen = qBound(-100, normalized.shadowsMagentaGreen, 100);
    normalized.shadowsYellowBlue = qBound(-100, normalized.shadowsYellowBlue, 100);
    normalized.midtonesCyanRed = qBound(-100, normalized.midtonesCyanRed, 100);
    normalized.midtonesMagentaGreen = qBound(-100, normalized.midtonesMagentaGreen, 100);
    normalized.midtonesYellowBlue = qBound(-100, normalized.midtonesYellowBlue, 100);
    normalized.highlightsCyanRed = qBound(-100, normalized.highlightsCyanRed, 100);
    normalized.highlightsMagentaGreen = qBound(-100, normalized.highlightsMagentaGreen, 100);
    normalized.highlightsYellowBlue = qBound(-100, normalized.highlightsYellowBlue, 100);
    normalized.levelsBlack = qBound(0, normalized.levelsBlack, 254);
    normalized.levelsWhite = qBound(normalized.levelsBlack + 1, normalized.levelsWhite, 255);
    normalized.levelsGamma = qBound(10, normalized.levelsGamma, 300);
    normalized.posterize = normalized.posterize <= 0 ? 0 : qBound(2, normalized.posterize, 16);
    normalized.gradientStrength = qBound(0, normalized.gradientStrength, 100);
    if (!normalized.gradientFrom.isValid())
        normalized.gradientFrom = Qt::black;
    if (!normalized.gradientTo.isValid())
        normalized.gradientTo = Qt::white;
    if (m_layers.at(i).adjustments == normalized)
        return;
    QVector<Layer> next = m_layers;
    next[i].adjustments = normalized;
    changeLayers(next, m_active, tr("Ajustes não destrutivos da camada"));
}

void Document::setLayerEffects(int i, const LayerEffects &effects)
{
    if (i < 0 || i >= m_layers.size() || isLayerLocked(i)
        || m_layers.at(i).adjustmentLayer)
        return;
    LayerEffects normalized = effects;
    const LayerEffects defaults;
    if (!normalized.outlineColor.isValid())
        normalized.outlineColor = defaults.outlineColor;
    if (!normalized.shadowColor.isValid())
        normalized.shadowColor = defaults.shadowColor;
    if (!normalized.glowColor.isValid())
        normalized.glowColor = defaults.glowColor;
    normalized.outlineSize = qBound(1, normalized.outlineSize, 64);
    normalized.shadowOffsetX = qBound(-256, normalized.shadowOffsetX, 256);
    normalized.shadowOffsetY = qBound(-256, normalized.shadowOffsetY, 256);
    normalized.shadowBlur = qBound(0, normalized.shadowBlur, 64);
    normalized.shadowOpacity = qBound(0, normalized.shadowOpacity, 100);
    normalized.glowSize = qBound(0, normalized.glowSize, 64);
    normalized.glowOpacity = qBound(0, normalized.glowOpacity, 100);
    if (!normalized.tintColor.isValid())
        normalized.tintColor = defaults.tintColor;
    normalized.toneSpacing = qBound(3, normalized.toneSpacing, 64);
    normalized.toneAngle = qBound(0, normalized.toneAngle, 90);
    if (m_layers.at(i).effects == normalized)
        return;
    QVector<Layer> next = m_layers;
    next[i].effects = normalized;
    changeLayers(next, m_active, tr("Efeitos não destrutivos da camada"));
}

bool Document::addLayerMask(int i)
{
    return addLayerMask(i, QImage());
}

bool Document::addLayerMask(int i, const QImage &initialMask)
{
    if (i < 0 || i >= m_layers.size() || isLayerLocked(i)
        || !m_layers.at(i).mask.isNull()
        || (!initialMask.isNull() && initialMask.size() != m_size)
        || !fitsMemoryBudget(m_size, m_layers.size(), countLayerMasks(m_layers) + 1))
        return false;

    QImage mask;
    if (initialMask.isNull()) {
        mask = blankImage(m_size);
        if (mask.isNull())
            return false;
        mask.fill(Qt::white);
    } else if (initialMask.format() == QImage::Format_ARGB32_Premultiplied) {
        // A seleção já fornece uma máscara opaca em cinza neste formato.
        // Compartilhar o buffer evita outra alocação do tamanho do documento.
        mask = initialMask;
    } else {
        const QImage source = initialMask.convertToFormat(QImage::Format_ARGB32);
        if (source.isNull())
            return false;
        mask = blankImage(m_size);
        if (mask.isNull())
            return false;
        for (int y = 0; y < mask.height(); ++y) {
            QRgb *destination = reinterpret_cast<QRgb *>(mask.scanLine(y));
            const QRgb *input = reinterpret_cast<const QRgb *>(source.constScanLine(y));
            for (int x = 0; x < mask.width(); ++x) {
                const int coverage = qGray(input[x]) * qAlpha(input[x]) / 255;
                destination[x] = qRgba(coverage, coverage, coverage, 255);
            }
        }
    }

    QVector<Layer> next = m_layers;
    next[i].mask = mask;
    next[i].maskEnabled = true;
    changeLayers(next, m_active,
                 initialMask.isNull() ? tr("Adicionar máscara de camada")
                                      : tr("Criar máscara a partir da seleção"));
    return true;
}

bool Document::removeLayerMask(int i)
{
    if (i < 0 || i >= m_layers.size() || isLayerLocked(i)
        || m_layers.at(i).mask.isNull())
        return false;
    QVector<Layer> next = m_layers;
    next[i].mask = QImage();
    next[i].maskEnabled = true;
    changeLayers(next, m_active, tr("Remover máscara de camada"));
    return true;
}

void Document::setLayerMaskEnabled(int i, bool enabled)
{
    if (i < 0 || i >= m_layers.size() || m_layers.at(i).mask.isNull()
        || m_layers.at(i).maskEnabled == enabled)
        return;
    QVector<Layer> next = m_layers;
    next[i].maskEnabled = enabled;
    changeLayers(next, m_active, enabled ? tr("Ativar máscara de camada")
                                         : tr("Desativar máscara de camada"));
}

bool Document::invertLayerMask(int i)
{
    if (i < 0 || i >= m_layers.size() || isLayerLocked(i)
        || m_layers.at(i).mask.isNull())
        return false;
    QImage inverted = m_layers.at(i).mask.copy();
    for (int y = 0; y < inverted.height(); ++y) {
        QRgb *line = reinterpret_cast<QRgb *>(inverted.scanLine(y));
        for (int x = 0; x < inverted.width(); ++x) {
            const int value = 255 - qRed(line[x]);
            line[x] = qRgba(value, value, value, 255);
        }
    }
    QVector<Layer> next = m_layers;
    next[i].mask = inverted;
    changeLayers(next, m_active, tr("Inverter máscara de camada"));
    return true;
}

bool Document::applyLayerMask(int i)
{
    if (i < 0 || i >= m_layers.size() || isLayerLocked(i))
        return false;

    const Layer &source = m_layers.at(i);
    // Aplicar a máscara sobre objetos, ajustes ou efeitos ativos mudaria a
    // semântica desses sistemas. Nesses casos, a máscara deve permanecer editável.
    if (source.mask.isNull() || !source.maskEnabled || source.adjustmentLayer
        || !source.object.isEmpty() || source.adjustments.enabled
        || source.effects.hasEffects() || source.image.isNull()
        || source.image.size() != m_size || source.mask.size() != m_size)
        return false;

    QVector<Layer> next = m_layers;
    applyMaskPixels(next[i].image, next[i].mask);
    next[i].mask = QImage();
    next[i].maskEnabled = true;
    changeLayers(next, m_active, tr("Aplicar máscara de camada"));
    return true;
}

void Document::updateObjectLayer(int index, const QImage &image, const QString &name,
                                 const QByteArray &object)
{
    if (index < 0 || index >= m_layers.size() || image.size() != m_size
        || isLayerLocked(index) || m_layers.at(index).adjustmentLayer)
        return;
    QVector<Layer> next = m_layers;
    next[index].image = image;
    next[index].name = name;
    next[index].object = object;
    changeLayers(next, m_active, tr("Editar texto ou balão"));
}

void Document::addImageLayer(const QImage &image, const QPoint &topLeft, const QString &name,
                             const QByteArray &object)
{
    const LayerGroup *activeGroup = group(activeLayer().groupId);
    if ((activeGroup && activeGroup->locked)
        || m_layers.size() >= MaxLayers || image.isNull()
        || !fitsMemoryBudget(m_size, m_layers.size() + 1, countLayerMasks(m_layers)))
        return;
    Layer layer{name.isEmpty() ? tr("Colado") : name, blankImage(m_size), true, 1.0,
                QPainter::CompositionMode_SourceOver, false, false, 0, {}, true};
    layer.groupId = activeLayer().groupId;
    layer.object = object;
    QPainter(&layer.image).drawImage(topLeft, image);
    QVector<Layer> next = m_layers;
    next.insert(m_active + 1, layer);
    changeLayers(next, m_active + 1, name.isEmpty() ? tr("Colar") : tr("Nova camada"));
}

void Document::renameLayer(int i, const QString &name)
{
    if (i < 0 || i >= m_layers.size() || name.isEmpty() || m_layers[i].name == name)
        return;
    QVector<Layer> next = m_layers;
    next[i].name = name;
    changeLayers(next, m_active, tr("Renomear camada"));
}

void Document::setLayerLabelColor(int i, const QColor &color)
{
    if (i < 0 || i >= m_layers.size())
        return;
    const QColor normalized = color.isValid() ? color : QColor();
    if (m_layers.at(i).labelColor == normalized)
        return;
    QVector<Layer> next = m_layers;
    next[i].labelColor = normalized;
    changeLayers(next, m_active, normalized.isValid()
                 ? tr("Definir cor da camada") : tr("Remover cor da camada"));
}

void Document::setLayerVisible(int i, bool visible)
{
    if (i < 0 || i >= m_layers.size() || m_layers[i].visible == visible)
        return;
    QVector<Layer> next = m_layers;
    next[i].visible = visible;
    if (m_soloMode && i == m_active && !visible)
        m_soloMode = false;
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
    emit stepDone({AutoAction::Op::Opacity, qRound(opacity * 100)});
}

void Document::setLayerBlend(int i, QPainter::CompositionMode blend)
{
    if (i < 0 || i >= m_layers.size() || m_layers[i].blend == blend)
        return;
    QVector<Layer> next = m_layers;
    next[i].blend = blend;
    changeLayers(next, m_active, tr("Modo de mesclagem"));
    emit stepDone({AutoAction::Op::Blend, int(blend)});
}

void Document::updateVectorLayer(int layer, const QRect &area, const QImage &pixels,
                                 const QByteArray &object, const QString &text)
{
    if (layer < 0 || layer >= m_layers.size() || isLayerLocked(layer)
        || m_layers.at(layer).adjustmentLayer || area.isEmpty() || !rect().contains(area)
        || pixels.size() != area.size())
        return;
    pushUndoCommand(new VectorCommand(this, layer, area, pixels, object, text));
}

void Document::replacePixels(int layer, const QRect &area, const QImage &pixels, const QString &text)
{
    if (layer < 0 || layer >= m_layers.size() || isLayerLocked(layer)
        || m_layers.at(layer).adjustmentLayer || area.isEmpty())
        return;
    Q_ASSERT(rect().contains(area) && pixels.size() == area.size());
    pushUndoCommand(new PixelCommand(this, layer, area, pixels, text));
}

void Document::replaceMaskPixels(int layer, const QRect &area, const QImage &pixels,
                                 const QString &text)
{
    if (layer < 0 || layer >= m_layers.size() || isLayerLocked(layer)
        || m_layers.at(layer).mask.isNull() || area.isEmpty()
        || !rect().contains(area) || pixels.size() != area.size())
        return;
    QImage prepared = pixels.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    if (prepared.isNull())
        return;
    pushUndoCommand(new PixelCommand(this, layer, area, prepared, text, true));
}

QImage Document::composite() const
{
    QImage result = blankImage(m_size);
    QPainter p(&result);
    composeLayers(p, m_layers, m_groups, rect(), -1, nullptr,
                  m_soloMode ? m_active : -1);
    p.end();
    return result;
}
