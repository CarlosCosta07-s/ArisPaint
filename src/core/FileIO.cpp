#include "core/FileIO.h"

#include "core/Document.h"
#include "core/Pages.h"
#include "core/Psd.h"
#include "core/SvgExport.h"

#include <QBuffer>
#include <QDataStream>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QImageReader>
#include <QImageWriter>
#include <QSaveFile>
#include <QSet>
#include <cmath>
#include <utility>

namespace {

constexpr quint32 Magic = 0x41524953; // "ARIS"
constexpr quint32 Version = 29; // 29: identidades persistentes de camadas e bases de recorte

bool fail(QString *error, const QString &message)
{
    if (error)
        *error = message;
    return false;
}

bool validSize(const QSize &s)
{
    if (s.width() <= 0 || s.height() <= 0
        || s.width() > Document::MaxSide || s.height() > Document::MaxSide) {
        return false;
    }

    const quint64 pixels = static_cast<quint64>(s.width())
        * static_cast<quint64>(s.height());
    return pixels <= Document::MaxPixels;
}

// Lê QByteArray sem confiar no tamanho declarado pelo arquivo. QDataStream
// normalmente aloca o payload antes de sabermos se os bytes estão presentes.
bool readBoundedByteArray(QDataStream &in, QIODevice &device,
                          QByteArray *value, quint64 maximumLength)
{
    if (!value)
        return false;

    quint32 length = 0;
    in >> length;
    if (in.status() != QDataStream::Ok)
        return false;

    // QDataStream representa QByteArray nulo com 0xffffffff.
    if (length == 0xffffffffU) {
        *value = QByteArray();
        return true;
    }

    if (quint64(length) > maximumLength)
        return false;

    const qint64 available = device.bytesAvailable();
    if (available < 0 || quint64(available) < quint64(length))
        return false;

    QByteArray candidate;
    candidate.resize(int(length));
    if (length > 0
        && in.readRawData(candidate.data(), int(length)) != int(length)) {
        return false;
    }

    *value = std::move(candidate);
    return true;
}

bool readBoundedString(QDataStream &in, QIODevice &device,
                       QString *value, quint32 maximumBytes)
{
    if (!value)
        return false;

    quint32 byteLength = 0;
    in >> byteLength;
    if (in.status() != QDataStream::Ok)
        return false;

    // QString serializa a quantidade de bytes UTF-16; 0xffffffff representa null.
    if (byteLength == 0xffffffffU) {
        *value = QString();
        return true;
    }

    if (byteLength > maximumBytes || (byteLength % 2U) != 0U)
        return false;

    const qint64 available = device.bytesAvailable();
    if (available < 0 || quint64(available) < quint64(byteLength))
        return false;

    QString candidate;
    candidate.reserve(int(byteLength / 2U));
    for (quint32 i = 0; i < byteLength / 2U; ++i) {
        quint16 codeUnit = 0;
        in >> codeUnit;
        if (in.status() != QDataStream::Ok)
            return false;
        candidate.append(QChar(codeUnit));
    }

    *value = std::move(candidate);
    return true;
}

}

namespace {

bool writeProject(const Document &doc, QIODevice &device, bool withPages, QString *error)
{
    QDataStream out(&device);
    out.setVersion(QDataStream::Qt_6_4);
    out << Magic << Version << doc.size() << qint32(doc.layerCount());
    for (const Layer &l : doc.layers()) {
        QByteArray png;
        QBuffer buffer(&png);
        buffer.open(QIODevice::WriteOnly);
        if (!l.image.save(&buffer, "PNG"))
            return fail(error, Document::tr("Não foi possível codificar uma camada."));
        out << l.name << l.visible << double(l.opacity) << qint32(l.blend)
            << png << l.clipping << l.alphaLock << l.groupId;
        const bool hasMask = !l.mask.isNull();
        QByteArray maskPng;
        if (hasMask) {
            QBuffer maskBuffer(&maskPng);
            maskBuffer.open(QIODevice::WriteOnly);
            if (!l.mask.save(&maskBuffer, "PNG"))
                return fail(error, Document::tr("Não foi possível codificar uma máscara de camada."));
        }
        out << hasMask << l.maskEnabled;
        if (hasMask)
            out << maskPng;
        out << l.labelColor << l.locked << l.object << l.adjustmentLayer
            << l.adjustments.enabled << qint32(l.adjustments.brightness)
            << qint32(l.adjustments.contrast) << qint32(l.adjustments.hue)
            << qint32(l.adjustments.saturation)
            << qint32(l.adjustments.shadowsCyanRed)
            << qint32(l.adjustments.shadowsMagentaGreen)
            << qint32(l.adjustments.shadowsYellowBlue)
            << qint32(l.adjustments.midtonesCyanRed)
            << qint32(l.adjustments.midtonesMagentaGreen)
            << qint32(l.adjustments.midtonesYellowBlue)
            << qint32(l.adjustments.highlightsCyanRed)
            << qint32(l.adjustments.highlightsMagentaGreen)
            << qint32(l.adjustments.highlightsYellowBlue)
            << l.adjustments.preserveLuminosity;
        out << l.effects.outlineEnabled << l.effects.outlineColor
            << qint32(l.effects.outlineSize)
            << l.effects.shadowEnabled << l.effects.shadowColor
            << qint32(l.effects.shadowOffsetX) << qint32(l.effects.shadowOffsetY)
            << qint32(l.effects.shadowBlur) << qint32(l.effects.shadowOpacity)
            << l.effects.glowEnabled << l.effects.glowColor
            << qint32(l.effects.glowSize) << qint32(l.effects.glowOpacity);
        out << l.effects.toneEnabled << qint32(l.effects.toneSpacing)
            << qint32(l.effects.toneAngle) << l.effects.tintEnabled << l.effects.tintColor;
        out << qint32(l.adjustments.levelsBlack) << qint32(l.adjustments.levelsWhite)
            << qint32(l.adjustments.levelsGamma) << qint32(l.adjustments.posterize)
            << qint32(l.adjustments.gradientStrength) << l.adjustments.gradientFrom
            << l.adjustments.gradientTo << l.id << l.clippingBaseId;
    }
    out << qint32(doc.groups().size());
    for (const LayerGroup &group : doc.groups())
        out << group.id << group.name << group.visible << double(group.opacity) << group.locked;
    out << doc.rulerColor() << doc.symmetryRulerColor();
    out << doc.animation().enabled << qint32(doc.animation().fps) << doc.animation().background;
    {
        const AnimationSettings &a = doc.animation();
        out << a.loop << a.pingPong << qint32(a.onionBefore) << qint32(a.onionAfter);
        out << a.onionBeforeColor << a.onionAfterColor
            << qint32(a.onionBeforeOpacity) << qint32(a.onionAfterOpacity)
            << a.onionEnabled;
        out << qint32(a.audio.size());
        for (const AudioTrack &t : a.audio)
            out << t.path << qint32(t.offsetMs) << qint32(t.volume)
                << qint32(t.fadeInMs) << qint32(t.fadeOutMs)
                << qint32(t.trimStartMs) << qint32(t.trimEndMs) << t.muted
                << t.trackId << qint32(t.trackVolume) << t.trackMuted;
        out << qint32(a.masterVolume) << a.snapClips;
        for (int i = 0; i < doc.layerCount(); ++i)
            out << qint32(doc.layer(i).frameHold);
    }
    if (withPages) {
        out << qint32(doc.pageCount()) << qint32(doc.currentPage());
        for (int i = 0; i < doc.pageCount(); ++i)
            if (i != doc.currentPage())
                out << doc.pages().at(i);
    } else {
        out << qint32(1) << qint32(0);
    }

    return out.status() == QDataStream::Ok || fail(error, device.errorString());
}

}

namespace FileIO {

bool saveProject(const Document &doc, const QString &path, QString *error)
{
    // QSaveFile só substitui o arquivo antigo se a gravação inteira der certo.
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return fail(error, file.errorString());
    if (!writeProject(doc, file, true, error))
        return false;
    if (!file.commit())
        return fail(error, file.errorString());
    return true;
}

QByteArray projectData(const Document &doc, bool withPages, QString *error)
{
    QBuffer buffer;
    buffer.open(QIODevice::WriteOnly);
    return writeProject(doc, buffer, withPages, error) ? buffer.data() : QByteArray();
}

static bool readProject(Document &doc, QIODevice &file, QString *error);

bool loadProject(Document &doc, const QString &path, QString *error)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return fail(error, file.errorString());
    return readProject(doc, file, error);
}

bool loadData(Document &doc, const QByteArray &data, QString *error)
{
    QBuffer buffer;
    buffer.setData(data);
    buffer.open(QIODevice::ReadOnly);
    return readProject(doc, buffer, error);
}

static bool readProject(Document &doc, QIODevice &file, QString *error)
{
    if (file.size() < 0
        || static_cast<quint64>(file.size()) > Document::MaxDocumentBytes) {
        return fail(error, Document::tr("Arquivo de projeto excede o limite de 512 MiB."));
    }

    const QString invalid = Document::tr("O arquivo não é um projeto ArisPaint válido.");
    QDataStream in(&file);
    in.setVersion(QDataStream::Qt_6_4);

    quint32 magic = 0, version = 0;
    in >> magic >> version;
    if (magic != Magic)
        return fail(error, invalid);
    if (version < 1 || version > Version)
        return fail(error, Document::tr("Projeto criado por outra versão do ArisPaint."));

    QSize size;
    qint32 count = 0;
    in >> size >> count;
    if (!validSize(size) || count < 1 || count > Document::MaxLayers)
        return fail(error, invalid);

    const quint64 pixels = static_cast<quint64>(size.width())
        * static_cast<quint64>(size.height());
    const quint64 bytesPerLayer = pixels * 4ULL;
    if (bytesPerLayer > Document::MaxDocumentBytes / static_cast<quint64>(count)) {
        return fail(error, Document::tr("As camadas do projeto excedem o limite de memória de 512 MiB."));
    }

    QVector<Layer> layers;
    QSet<quint64> layerIds;
    qsizetype maskCount = 0;
    for (int i = 0; i < count; ++i) {
        Layer l;
        double opacity = 1;
        qint32 blend = 0;
        QByteArray png;
        if (!readBoundedString(in, file, &l.name, 64U * 1024U))
            return fail(error, invalid);
        in >> l.visible >> opacity >> blend;
        if (in.status() != QDataStream::Ok
            || !readBoundedByteArray(in, file, &png, Document::MaxDocumentBytes)
            || png.isEmpty()) {
            return fail(error, invalid);
        }
        if (version >= 2)
            in >> l.clipping >> l.alphaLock;
        if (version >= 3)
            in >> l.groupId;
        if (version >= 5) {
            bool hasMask = false;
            in >> hasMask >> l.maskEnabled;
            if (hasMask) {
                // Verifica o orçamento antes da decodificação para evitar alocação acima de 512 MiB.
                if (bytesPerLayer > Document::MaxDocumentBytes
                    / static_cast<quint64>(count + maskCount + 1)) {
                    return fail(error, Document::tr(
                        "Camadas e máscaras excedem o limite de memória de 512 MiB."));
                }
                QByteArray maskPng;
                if (!readBoundedByteArray(in, file, &maskPng, Document::MaxDocumentBytes)
                    || maskPng.isEmpty()) {
                    return fail(error, invalid);
                }
                QBuffer maskBuffer(&maskPng);
                maskBuffer.open(QIODevice::ReadOnly);
                QImageReader maskReader(&maskBuffer, "PNG");
                if (maskReader.size() != size)
                    return fail(error, invalid);
                l.mask = maskReader.read().convertToFormat(QImage::Format_ARGB32_Premultiplied);
                if (l.mask.isNull())
                    return fail(error, invalid);
                ++maskCount;
            }
        }
        if (version >= 6)
            in >> l.labelColor;
        if (version >= 8)
            in >> l.locked;
        if (version >= 9
            && !readBoundedByteArray(in, file, &l.object, Document::MaxDocumentBytes)) {
            return fail(error, invalid);
        }
        if (version >= 12)
            in >> l.adjustmentLayer;
        if (version >= 11) {
            qint32 brightness = 0, contrast = 0, hue = 0, saturation = 0;
            in >> l.adjustments.enabled >> brightness >> contrast >> hue >> saturation;
            if (brightness < -100 || brightness > 100 || contrast < -100 || contrast > 100
                || hue < -180 || hue > 180 || saturation < -100 || saturation > 100)
                return fail(error, invalid);
            l.adjustments.brightness = brightness;
            l.adjustments.contrast = contrast;
            l.adjustments.hue = hue;
            l.adjustments.saturation = saturation;
        }
        if (version >= 13) {
            qint32 shadowsCyanRed = 0, shadowsMagentaGreen = 0, shadowsYellowBlue = 0;
            qint32 midtonesCyanRed = 0, midtonesMagentaGreen = 0, midtonesYellowBlue = 0;
            qint32 highlightsCyanRed = 0, highlightsMagentaGreen = 0, highlightsYellowBlue = 0;
            in >> shadowsCyanRed >> shadowsMagentaGreen >> shadowsYellowBlue
               >> midtonesCyanRed >> midtonesMagentaGreen >> midtonesYellowBlue
               >> highlightsCyanRed >> highlightsMagentaGreen >> highlightsYellowBlue
               >> l.adjustments.preserveLuminosity;
            const auto validBalance = [](qint32 value) { return value >= -100 && value <= 100; };
            if (!validBalance(shadowsCyanRed) || !validBalance(shadowsMagentaGreen)
                || !validBalance(shadowsYellowBlue) || !validBalance(midtonesCyanRed)
                || !validBalance(midtonesMagentaGreen) || !validBalance(midtonesYellowBlue)
                || !validBalance(highlightsCyanRed) || !validBalance(highlightsMagentaGreen)
                || !validBalance(highlightsYellowBlue))
                return fail(error, invalid);
            l.adjustments.shadowsCyanRed = shadowsCyanRed;
            l.adjustments.shadowsMagentaGreen = shadowsMagentaGreen;
            l.adjustments.shadowsYellowBlue = shadowsYellowBlue;
            l.adjustments.midtonesCyanRed = midtonesCyanRed;
            l.adjustments.midtonesMagentaGreen = midtonesMagentaGreen;
            l.adjustments.midtonesYellowBlue = midtonesYellowBlue;
            l.adjustments.highlightsCyanRed = highlightsCyanRed;
            l.adjustments.highlightsMagentaGreen = highlightsMagentaGreen;
            l.adjustments.highlightsYellowBlue = highlightsYellowBlue;
        }
        if (version >= 14) {
            const qint64 effectsPosition = file.pos();
            auto readExpandedEffects = [&]() {
                qint32 outlineSize = 0, shadowX = 0, shadowY = 0;
                qint32 shadowBlur = 0, shadowOpacity = 0, glowSize = 0, glowOpacity = 0;
                in >> l.effects.outlineEnabled >> l.effects.outlineColor >> outlineSize
                   >> l.effects.shadowEnabled >> l.effects.shadowColor
                   >> shadowX >> shadowY >> shadowBlur >> shadowOpacity
                   >> l.effects.glowEnabled >> l.effects.glowColor >> glowSize >> glowOpacity;
                if (in.status() != QDataStream::Ok || !l.effects.outlineColor.isValid()
                    || !l.effects.shadowColor.isValid() || !l.effects.glowColor.isValid()
                    || outlineSize < 0 || outlineSize > 64
                    || shadowX < -256 || shadowX > 256 || shadowY < -256 || shadowY > 256
                    || shadowBlur < 0 || shadowBlur > 64
                    || shadowOpacity < 0 || shadowOpacity > 100
                    || glowSize < 0 || glowSize > 64 || glowOpacity < 0 || glowOpacity > 100)
                    return false;
                l.effects.outlineSize = outlineSize;
                l.effects.shadowOffsetX = shadowX;
                l.effects.shadowOffsetY = shadowY;
                l.effects.shadowBlur = shadowBlur;
                l.effects.shadowOpacity = shadowOpacity;
                l.effects.glowSize = glowSize;
                l.effects.glowOpacity = glowOpacity;
                return true;
            };

            if (version >= 15) {
                if (!readExpandedEffects())
                    return fail(error, invalid);
            } else if (!readExpandedEffects()) {
                // Layout v14 anterior ao brilho: sombra primeiro e contorno depois.
                if (!file.seek(effectsPosition))
                    return fail(error, invalid);
                in.resetStatus();
                l.effects = LayerEffects{};
                qint32 shadowX = 0, shadowY = 0, shadowBlur = 0;
                qint32 shadowOpacity = 0, outlineSize = 0;
                in >> l.effects.shadowEnabled >> l.effects.shadowColor
                   >> shadowX >> shadowY >> shadowBlur >> shadowOpacity
                   >> l.effects.outlineEnabled >> l.effects.outlineColor >> outlineSize;
                if (in.status() != QDataStream::Ok || !l.effects.shadowColor.isValid()
                    || !l.effects.outlineColor.isValid()
                    || shadowX < -200 || shadowX > 200 || shadowY < -200 || shadowY > 200
                    || shadowBlur < 0 || shadowBlur > 50 || shadowOpacity < 0
                    || shadowOpacity > 100 || outlineSize < 0 || outlineSize > 100)
                    return fail(error, invalid);
                l.effects.shadowOffsetX = shadowX;
                l.effects.shadowOffsetY = shadowY;
                l.effects.shadowBlur = shadowBlur;
                l.effects.shadowOpacity = shadowOpacity;
                l.effects.outlineSize = outlineSize;
            }
        }
        if (version >= 16) {
            qint32 spacing = 0, angle = 0;
            in >> l.effects.toneEnabled >> spacing >> angle
               >> l.effects.tintEnabled >> l.effects.tintColor;
            if (in.status() != QDataStream::Ok || spacing < 3 || spacing > 64 || angle < 0
                || angle > 90 || !l.effects.tintColor.isValid())
                return fail(error, invalid);
            l.effects.toneSpacing = spacing;
            l.effects.toneAngle = angle;
        }
        if (version >= 17) {
            qint32 black = 0, white = 0, gamma = 0, posterize = 0, strength = 0;
            in >> black >> white >> gamma >> posterize >> strength
               >> l.adjustments.gradientFrom >> l.adjustments.gradientTo;
            if (in.status() != QDataStream::Ok || black < 0 || white > 255 || black >= white
                || gamma < 10 || gamma > 300 || posterize < 0 || posterize == 1 || posterize > 16
                || strength < 0 || strength > 100 || !l.adjustments.gradientFrom.isValid()
                || !l.adjustments.gradientTo.isValid())
                return fail(error, invalid);
            l.adjustments.levelsBlack = black;
            l.adjustments.levelsWhite = white;
            l.adjustments.levelsGamma = gamma;
            l.adjustments.posterize = posterize;
            l.adjustments.gradientStrength = strength;
        }
        if (version >= 29) {
            in >> l.id >> l.clippingBaseId;
            if (in.status() != QDataStream::Ok || l.id == 0 || layerIds.contains(l.id))
                return fail(error, invalid);
            layerIds.insert(l.id);
        }
        if (in.status() != QDataStream::Ok || !std::isfinite(opacity)
            || opacity < 0.0 || opacity > 1.0
            || blend < 0 || blend > QPainter::CompositionMode_Exclusion) {
            return fail(error, invalid);
        }

        QBuffer buffer(&png);
        buffer.open(QIODevice::ReadOnly);
        QImageReader reader(&buffer, "PNG");
        if (reader.size() != size) // confere antes de decodificar
            return fail(error, invalid);
        l.image = reader.read().convertToFormat(QImage::Format_ARGB32_Premultiplied);
        if (l.image.isNull())
            return fail(error, invalid);
        l.opacity = qBound(0.0, opacity, 1.0);
        l.blend = static_cast<QPainter::CompositionMode>(blend);
        layers.append(l);
    }

    if (version >= 29) {
        QHash<quint64, int> layerIndices;
        for (int i = 0; i < layers.size(); ++i)
            layerIndices.insert(layers.at(i).id, i);
        for (int i = 0; i < layers.size(); ++i) {
            const Layer &layer = layers.at(i);
            if (!layer.clipping) {
                if (layer.clippingBaseId != 0)
                    return fail(error, invalid);
                continue;
            }
            if (layer.adjustmentLayer)
                return fail(error, invalid);
            const int base = layerIndices.value(layer.clippingBaseId, -1);
            if (base < 0 || base >= i || layers.at(base).clipping
                || layers.at(base).adjustmentLayer) {
                return fail(error, invalid);
            }
        }
    }

    if (bytesPerLayer > Document::MaxDocumentBytes
        / static_cast<quint64>(count + maskCount)) {
        return fail(error, Document::tr("Camadas e máscaras excedem o limite de memória de 512 MiB."));
    }

    QVector<LayerGroup> groups;
    if (version >= 3) {
        qint32 groupCount = 0;
        in >> groupCount;
        if (in.status() != QDataStream::Ok || groupCount < 0 || groupCount > count)
            return fail(error, invalid);
        QSet<quint32> ids;
        for (int i = 0; i < groupCount; ++i) {
            LayerGroup group;
            in >> group.id;
            if (in.status() != QDataStream::Ok
                || !readBoundedString(in, file, &group.name, 64U * 1024U)) {
                return fail(error, invalid);
            }
            in >> group.visible;
            double opacity = 1.0;
            if (version >= 4)
                in >> opacity;
            if (version >= 20)
                in >> group.locked;
            if (in.status() != QDataStream::Ok || group.id == 0
                || group.name.trimmed().isEmpty() || !std::isfinite(opacity)
                || opacity < 0.0 || opacity > 1.0 || ids.contains(group.id))
                return fail(error, invalid);
            ids.insert(group.id);
            group.opacity = opacity;
            groups.append(group);
        }

        for (const Layer &layer : layers) {
            if (layer.groupId != 0 && !ids.contains(layer.groupId))
                return fail(error, invalid);
        }
        for (const LayerGroup &group : groups) {
            int first = -1;
            int last = -1;
            int members = 0;
            for (int i = 0; i < layers.size(); ++i) {
                if (layers.at(i).groupId != group.id)
                    continue;
                if (first < 0)
                    first = i;
                last = i;
                ++members;
            }
            if (members < 2 || last - first + 1 != members)
                return fail(error, invalid);
        }
    } else {
        for (Layer &layer : layers)
            layer.groupId = 0;
    }

    QColor rulerColor(150, 90, 230);
    QColor symmetryRulerColor(0, 150, 255);
    if (version >= 7)
        in >> rulerColor >> symmetryRulerColor;
    AnimationSettings animation;
    if (version >= 10) {
        qint32 fps = 8;
        in >> animation.enabled >> fps >> animation.background;
        animation.fps = fps;
    }
    if (version >= 19) {
        qint32 before = 1, after = 1, tracks = 0;
        in >> animation.loop;
        if (version >= 21)
            in >> animation.pingPong;
        in >> before >> after;
        if (version >= 22) {
            qint32 beforeOpacity = 32, afterOpacity = 22;
            in >> animation.onionBeforeColor >> animation.onionAfterColor
               >> beforeOpacity >> afterOpacity;
            animation.onionBeforeOpacity = beforeOpacity;
            animation.onionAfterOpacity = afterOpacity;
        }
        if (version >= 23)
            in >> animation.onionEnabled;
        in >> tracks;
        if (in.status() != QDataStream::Ok || tracks < 0
            || tracks > AnimationSettings::MaxAudioClips) {
            return fail(error, invalid);
        }
        animation.onionBefore = before;
        animation.onionAfter = after;
        for (int i = 0; i < tracks; ++i) {
            AudioTrack t;
            qint32 offset = 0, volume = 100;
            qint32 fadeIn = 0, fadeOut = 0;
            qint32 trimStart = 0, trimEnd = 0;
            in >> t.path >> offset >> volume;
            if (version >= 24)
                in >> fadeIn >> fadeOut;
            if (version >= 25)
                in >> trimStart >> trimEnd;
            if (version >= 26)
                in >> t.muted;
            if (version >= 27) {
                qint32 trackVolume = 100;
                in >> t.trackId >> trackVolume >> t.trackMuted;
                t.trackVolume = trackVolume;
            } else {
                t.trackId = quint32(i + 1);
            }
            t.offsetMs = offset;
            t.volume = volume;
            t.fadeInMs = fadeIn;
            t.fadeOutMs = fadeOut;
            t.trimStartMs = trimStart;
            t.trimEndMs = trimEnd;
            animation.audio.append(t);
        }
        if (version >= 26) {
            qint32 masterVolume = 100;
            in >> masterVolume;
            animation.masterVolume = masterVolume;
        }
        if (version >= 28)
            in >> animation.snapClips;
        for (Layer &layer : layers) {
            qint32 hold = 1;
            in >> hold;
            layer.frameHold = qBound(1, int(hold), AnimationSettings::MaxHold);
        }
    }
    if (in.status() != QDataStream::Ok
        || !rulerColor.isValid() || !symmetryRulerColor.isValid())
        return fail(error, invalid);

    QVector<QByteArray> pages{QByteArray()};
    qint32 current = 0;
    if (version >= 18) {
        qint32 pageCount = 0;
        in >> pageCount >> current;
        if (in.status() != QDataStream::Ok || pageCount < 1 || pageCount > Pages::Max
            || current < 0 || current >= pageCount)
            return fail(error, invalid);
        pages.resize(pageCount);
        for (int i = 0; i < pageCount; ++i) {
            if (i == current)
                continue;
            if (!readBoundedByteArray(in, file, &pages[i], Document::MaxDocumentBytes)
                || pages.at(i).isEmpty()) {
                return fail(error, invalid);
            }
        }
    }

    // O formato .aris não permite bytes extras após a última página.
    // Rejeitar dados residuais evita aceitar arquivos parcialmente corrompidos
    // ou extensões não reconhecidas como se fossem projetos íntegros.
    if (in.status() != QDataStream::Ok || !file.atEnd())
        return fail(error, invalid);

    doc.load(size, layers, groups, rulerColor, symmetryRulerColor);
    doc.loadAnimation(animation);
    doc.setPages(pages, current);
    return true;
}

bool importImage(Document &doc, const QString &path, QString *error)
{
    if (QFileInfo(path).suffix().compare("psd", Qt::CaseInsensitive) == 0)
        return Psd::load(doc, path, error);
    QImageReader reader(path);
    reader.setAutoTransform(true);
    if (reader.size().isValid() && !validSize(reader.size()))
        return fail(error, Document::tr("Imagem grande demais (máximo de %1 px por lado).").arg(Document::MaxSide));
    const QImage image = reader.read();
    if (image.isNull())
        return fail(error, reader.errorString());
    if (!validSize(image.size()))
        return fail(error, Document::tr("Imagem grande demais (máximo de %1 px por lado).").arg(Document::MaxSide));
    doc.load(image.size(), {Layer{QFileInfo(path).completeBaseName(),
                                  image.convertToFormat(QImage::Format_ARGB32_Premultiplied),
                                  true, 1.0, QPainter::CompositionMode_SourceOver,
                                  false, false, 0, {}, true}});
    return true;
}

bool exportImage(const Document &doc, const QString &path, QString *error)
{
    const QString suffix = QFileInfo(path).suffix().toLower();
    if (suffix == "psd") // mantém as camadas
        return Psd::save(doc, path, error);
    if (suffix == "svg") // só o conteúdo vetorial
        return SvgExport::save(doc, path, error);
    QImage image = doc.composite();
    if (suffix != "png") { // sem transparência: usa fundo branco
        QImage flat(image.size(), QImage::Format_RGB32);
        flat.fill(Qt::white);
        QPainter(&flat).drawImage(0, 0, image);
        image = flat;
    }
    QImageWriter writer(path);
    writer.setQuality(95);
    if (!writer.write(image))
        return fail(error, writer.errorString());
    return true;
}

}
