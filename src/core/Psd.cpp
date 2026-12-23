#include "core/Psd.h"

#include "core/Document.h"
#include "core/Filters.h"

#include <QDataStream>
#include <QFile>
#include <QPainter>
#include <QSaveFile>

#include <algorithm>

namespace Psd {

namespace {

constexpr qint64 MaxFileBytes = qint64(1) << 30; // 1 GiB

struct Blend {
    QPainter::CompositionMode mode;
    const char *key;
};
constexpr Blend Blends[] = {
    {QPainter::CompositionMode_SourceOver, "norm"}, {QPainter::CompositionMode_Multiply, "mul "},
    {QPainter::CompositionMode_Screen, "scrn"},     {QPainter::CompositionMode_Overlay, "over"},
    {QPainter::CompositionMode_Darken, "dark"},     {QPainter::CompositionMode_Lighten, "lite"},
    {QPainter::CompositionMode_Plus, "lddg"},       {QPainter::CompositionMode_ColorDodge, "div "},
    {QPainter::CompositionMode_ColorBurn, "idiv"},  {QPainter::CompositionMode_HardLight, "hLit"},
    {QPainter::CompositionMode_SoftLight, "sLit"},  {QPainter::CompositionMode_Difference, "diff"},
    {QPainter::CompositionMode_Exclusion, "smud"},
};

bool fail(QString *error, const QString &message)
{
    if (error)
        *error = message;
    return false;
}

// ---------------------------------------------------------------- gravação

void put8(QByteArray &out, int value) { out.append(char(value)); }
void put16(QByteArray &out, int value)
{
    put8(out, value >> 8);
    put8(out, value);
}
void put32(QByteArray &out, qint64 value)
{
    put16(out, int(value >> 16));
    put16(out, int(value & 0xffff));
}
void putBlock(QByteArray &out, const QByteArray &block)
{
    put32(out, block.size());
    out += block;
}

// PackBits: repetições viram (contagem, byte); o resto é copiado.
QByteArray packRow(const uchar *row, int length)
{
    QByteArray out;
    int i = 0;
    while (i < length) {
        int run = 1;
        while (i + run < length && run < 128 && row[i + run] == row[i])
            ++run;
        if (run >= 3) {
            put8(out, 1 - run);
            put8(out, row[i]);
            i += run;
            continue;
        }
        int literal = i;
        while (literal < length && literal - i < 128
               && !(literal + 2 < length && row[literal] == row[literal + 1]
                    && row[literal] == row[literal + 2]))
            ++literal;
        put8(out, literal - i - 1);
        out.append(reinterpret_cast<const char *>(row + i), literal - i);
        i = literal;
    }
    return out;
}

// Um canal: compressão, tamanho de cada linha e as linhas.
struct Packed {
    QByteArray counts;
    QByteArray data;
};

Packed packPlane(const QByteArray &plane, int width, int height)
{
    Packed packed;
    for (int y = 0; y < height; ++y) {
        const QByteArray row = packRow(
            reinterpret_cast<const uchar *>(plane.constData()) + qint64(y) * width, width);
        put16(packed.counts, row.size());
        packed.data += row;
    }
    return packed;
}

QByteArray channelData(const QByteArray &plane, int width, int height)
{
    QByteArray out;
    put16(out, 1); // RLE
    const Packed packed = packPlane(plane, width, height);
    out += packed.counts;
    out += packed.data;
    return out;
}

// Separa uma imagem em planos R, G, B e A sem premultiplicação.
QVector<QByteArray> planes(const QImage &image)
{
    const QImage plain = image.convertToFormat(QImage::Format_ARGB32);
    QVector<QByteArray> result(4, QByteArray(plain.width() * plain.height(), '\0'));
    for (int y = 0; y < plain.height(); ++y) {
        const QRgb *line = reinterpret_cast<const QRgb *>(plain.constScanLine(y));
        const int start = y * plain.width();
        for (int x = 0; x < plain.width(); ++x) {
            result[0][start + x] = char(qRed(line[x]));
            result[1][start + x] = char(qGreen(line[x]));
            result[2][start + x] = char(qBlue(line[x]));
            result[3][start + x] = char(qAlpha(line[x]));
        }
    }
    return result;
}

QRect contentBounds(const QImage &image)
{
    int left = image.width(), top = image.height(), right = -1, bottom = -1;
    for (int y = 0; y < image.height(); ++y) {
        const QRgb *line = reinterpret_cast<const QRgb *>(image.constScanLine(y));
        for (int x = 0; x < image.width(); ++x) {
            if (qAlpha(line[x]) == 0)
                continue;
            left = qMin(left, x);
            right = qMax(right, x);
            top = qMin(top, y);
            bottom = y;
        }
    }
    return right < 0 ? QRect() : QRect(QPoint(left, top), QPoint(right, bottom));
}

struct Record {
    QByteArray header;
    QByteArray pixels;
};

// section: 0 camada comum, 1 pasta, 3 marcador do fim da pasta.
Record record(const QString &name, const Layer *layer, const char *blend, qreal opacity,
              bool visible, int section)
{
    Record result;
    const QRect bounds = layer ? contentBounds(layer->image) : QRect();
    const bool hasMask = layer && !layer->mask.isNull();

    QVector<std::pair<int, QByteArray>> channels;
    const QVector<QByteArray> color = bounds.isEmpty() ? QVector<QByteArray>(4)
                                                       : planes(layer->image.copy(bounds));
    for (const int id : {-1, 0, 1, 2})
        channels.append({id, channelData(color.at(id < 0 ? 3 : id), bounds.isEmpty() ? 0 : bounds.width(),
                                         bounds.isEmpty() ? 0 : bounds.height())});
    if (hasMask) {
        const QVector<QByteArray> mask = planes(layer->mask);
        channels.append({-2, channelData(mask.at(0), layer->mask.width(), layer->mask.height())});
    }

    QByteArray &out = result.header;
    put32(out, bounds.isEmpty() ? 0 : bounds.top());
    put32(out, bounds.isEmpty() ? 0 : bounds.left());
    put32(out, bounds.isEmpty() ? 0 : bounds.bottom() + 1);
    put32(out, bounds.isEmpty() ? 0 : bounds.right() + 1);
    put16(out, channels.size());
    for (const auto &[id, data] : channels) {
        put16(out, id);
        put32(out, data.size());
        result.pixels += data;
    }
    out += "8BIM";
    out += blend;
    put8(out, qRound(qBound(0.0, opacity, 1.0) * 255));
    put8(out, layer && layer->clipping ? 1 : 0);
    put8(out, (layer && layer->alphaLock ? 0x01 : 0) | (visible ? 0 : 0x02));
    put8(out, 0);

    QByteArray extra;
    if (hasMask) {
        put32(extra, 20);
        put32(extra, 0);
        put32(extra, 0);
        put32(extra, layer->mask.height());
        put32(extra, layer->mask.width());
        put8(extra, 255);
        put8(extra, layer->maskEnabled ? 0 : 0x02);
        put16(extra, 0);
    } else {
        put32(extra, 0);
    }
    put32(extra, 0); // faixas de mesclagem

    // Nome antigo (Latin-1) e nome completo em Unicode.
    const QByteArray latin = name.toLatin1().left(255);
    put8(extra, latin.size());
    extra += latin;
    while ((1 + latin.size()) % 4 != 0 && (extra.size() % 4) != 0)
        put8(extra, 0);
    QByteArray unicode;
    put32(unicode, name.size());
    for (const QChar c : name)
        put16(unicode, c.unicode());
    while (unicode.size() % 4 != 0)
        put8(unicode, 0);
    extra += "8BIMluni";
    putBlock(extra, unicode);
    if (section != 0) {
        QByteArray divider;
        put32(divider, section);
        extra += "8BIMlsct";
        putBlock(extra, divider);
    }
    putBlock(out, extra);
    return result;
}

const char *blendKey(QPainter::CompositionMode mode)
{
    for (const Blend &blend : Blends)
        if (blend.mode == mode)
            return blend.key;
    return "norm";
}

// ---------------------------------------------------------------- leitura

// Lê números e blocos sem nunca passar do fim do arquivo.
struct Reader {
    const QByteArray &data;
    qint64 pos = 0;
    bool ok = true;

    const uchar *take(qint64 length)
    {
        if (!ok || length < 0 || length > data.size() - pos) {
            ok = false;
            return nullptr;
        }
        const uchar *at = reinterpret_cast<const uchar *>(data.constData()) + pos;
        pos += length;
        return at;
    }
    quint32 number(int bytes)
    {
        const uchar *at = take(bytes);
        quint32 value = 0;
        for (int i = 0; at && i < bytes; ++i)
            value = (value << 8) | at[i];
        return value;
    }
    int u8() { return int(number(1)); }
    int u16() { return int(number(2)); }
    int i16() { return qint16(number(2)); }
    quint32 u32() { return number(4); }
    qint32 i32() { return qint32(number(4)); }
    void skip(qint64 length) { take(length); }
    QByteArray bytes(int length)
    {
        const uchar *at = take(length);
        return at ? QByteArray(reinterpret_cast<const char *>(at), length) : QByteArray();
    }
    void seek(qint64 to)
    {
        if (to < pos || to > data.size())
            ok = false;
        else
            pos = to;
    }
};

bool unpackRow(Reader &in, qint64 packedLength, uchar *row, int width)
{
    const qint64 end = in.pos + packedLength;
    int x = 0;
    while (in.ok && x < width && in.pos < end) {
        const int header = qint8(in.u8());
        if (header >= 0) {
            const int count = header + 1;
            const uchar *at = in.take(count);
            if (!at || x + count > width)
                return false;
            std::copy(at, at + count, row + x);
            x += count;
        } else if (header != -128) {
            const int count = 1 - header;
            const int value = in.u8();
            if (x + count > width)
                return false;
            std::fill(row + x, row + x + count, uchar(value));
            x += count;
        }
    }
    in.seek(end);
    return in.ok && x == width;
}

// Lê um plano de width × height; "compression" 0 é cru e 1 é RLE.
bool readPlane(Reader &in, int compression, int width, int height, QByteArray &plane)
{
    plane = QByteArray(qsizetype(width) * height, '\0');
    uchar *out = reinterpret_cast<uchar *>(plane.data());
    if (compression == 0) {
        const uchar *at = in.take(plane.size());
        if (!at)
            return false;
        std::copy(at, at + plane.size(), out);
        return true;
    }
    if (compression != 1)
        return false;
    QVector<int> counts(height);
    for (int &count : counts)
        count = in.u16();
    for (int y = 0; y < height; ++y)
        if (!unpackRow(in, counts.at(y), out + qint64(y) * width, width))
            return false;
    return true;
}

struct Source {
    QRect bounds;
    QRect maskBounds;
    int maskDefault = 255;
    bool maskDisabled = false;
    QVector<std::pair<int, quint32>> channels;
    QString name;
    QPainter::CompositionMode blend = QPainter::CompositionMode_SourceOver;
    qreal opacity = 1.0;
    bool visible = true;
    bool clipping = false;
    bool alphaLock = false;
    int section = 0;
    QImage image;
    QImage mask;
};

bool validRect(const QRect &r)
{
    return r.width() >= 0 && r.height() >= 0 && r.width() <= 30000 && r.height() <= 30000
        && qint64(r.width()) * r.height() <= qint64(Document::MaxPixels) * 2
        && qAbs(r.left()) <= 100000 && qAbs(r.top()) <= 100000;
}

QRect readRect(Reader &in)
{
    const qint32 top = in.i32(), left = in.i32(), bottom = in.i32(), right = in.i32();
    const qint64 w = qint64(right) - left, h = qint64(bottom) - top;
    if (w < 0 || h < 0 || w > 30000 || h > 30000) {
        in.ok = false;
        return QRect();
    }
    return QRect(left, top, int(w), int(h));
}

bool readRecord(Reader &in, Source &layer)
{
    layer.bounds = readRect(in);
    const int channels = in.u16();
    if (channels > 60)
        return false;
    for (int i = 0; i < channels; ++i) {
        const int id = in.i16();
        layer.channels.append({id, in.u32()});
    }
    if (in.bytes(4) != "8BIM")
        return false;
    const QByteArray key = in.bytes(4);
    for (const Blend &blend : Blends)
        if (key == blend.key)
            layer.blend = blend.mode;
    layer.opacity = in.u8() / 255.0;
    layer.clipping = in.u8() != 0;
    const int flags = in.u8();
    layer.alphaLock = flags & 0x01;
    layer.visible = !(flags & 0x02);
    in.skip(1);

    const qint64 extraLength = in.u32();
    const qint64 extraEnd = in.pos + extraLength;
    const qint64 maskLength = in.u32();
    const qint64 maskEnd = in.pos + maskLength;
    if (maskLength >= 18) {
        layer.maskBounds = readRect(in);
        layer.maskDefault = in.u8();
        layer.maskDisabled = in.u8() & 0x02;
    }
    in.seek(maskEnd);
    in.skip(in.u32()); // faixas de mesclagem
    const int nameLength = in.u8();
    layer.name = QString::fromLatin1(in.bytes(nameLength));
    in.skip((4 - (1 + nameLength) % 4) % 4);
    while (in.ok && in.pos + 12 <= extraEnd) {
        const QByteArray signature = in.bytes(4);
        if (signature != "8BIM" && signature != "8B64")
            break;
        const QByteArray tag = in.bytes(4);
        const qint64 length = in.u32();
        const qint64 end = in.pos + length;
        if (end > extraEnd)
            break;
        if (tag == "luni" && length >= 4) {
            const qint64 count = in.u32();
            if (count <= (length - 4) / 2 && count < 1000) {
                QString name;
                for (int i = 0; i < count; ++i)
                    name.append(QChar(ushort(in.u16())));
                while (name.endsWith(QChar(0)))
                    name.chop(1);
                layer.name = name;
            }
        } else if ((tag == "lsct" || tag == "lsdk") && length >= 4) {
            layer.section = int(in.u32());
        }
        in.seek(end);
    }
    in.seek(extraEnd);
    return in.ok && validRect(layer.bounds) && (layer.maskBounds.isNull() || validRect(layer.maskBounds));
}

// Monta a imagem da camada no tamanho da tela a partir dos planos.
QImage toCanvas(const QSize &canvas, const QRect &bounds, const QByteArray (&plane)[4])
{
    QImage result = Document::blankImage(canvas);
    const QRect visible = bounds & QRect(QPoint(), canvas);
    if (result.isNull())
        return result;
    for (int y = visible.top(); y <= visible.bottom(); ++y) {
        QRgb *line = reinterpret_cast<QRgb *>(result.scanLine(y));
        for (int x = visible.left(); x <= visible.right(); ++x) {
            const qsizetype i = qsizetype(y - bounds.top()) * bounds.width() + (x - bounds.left());
            auto value = [&](int c, int fallback) {
                return plane[c].isEmpty() ? fallback : uchar(plane[c].at(i));
            };
            line[x] = qPremultiply(qRgba(value(0, 0), value(1, value(0, 0)),
                                         value(2, value(0, 0)), value(3, 255)));
        }
    }
    return result;
}

bool readPixels(Reader &in, const QSize &canvas, Source &layer)
{
    QByteArray plane[4];
    for (const auto &[id, length] : std::as_const(layer.channels)) {
        const qint64 end = in.pos + length;
        const bool isMask = id == -2;
        const bool wanted = isMask || (id >= -1 && id <= 2);
        const QRect area = isMask ? layer.maskBounds : layer.bounds;
        if (wanted && length >= 2 && !area.isEmpty()) {
            const int compression = in.u16();
            QByteArray data;
            if (!readPlane(in, compression, area.width(), area.height(), data) || in.pos > end)
                return false;
            if (isMask) {
                QImage mask(canvas, QImage::Format_ARGB32_Premultiplied);
                if (mask.isNull())
                    return false;
                const int d = layer.maskDefault;
                mask.fill(qRgb(d, d, d));
                const QRect visible = area & mask.rect();
                for (int y = visible.top(); y <= visible.bottom(); ++y) {
                    QRgb *line = reinterpret_cast<QRgb *>(mask.scanLine(y));
                    for (int x = visible.left(); x <= visible.right(); ++x) {
                        const int v = uchar(data.at(qsizetype(y - area.top()) * area.width()
                                                    + (x - area.left())));
                        line[x] = qRgb(v, v, v);
                    }
                }
                layer.mask = mask;
            } else {
                plane[id < 0 ? 3 : id] = data;
            }
        }
        in.seek(end);
        if (!in.ok)
            return false;
    }
    if (layer.section == 0)
        layer.image = toCanvas(canvas, layer.bounds, plane);
    return true;
}

} // namespace

bool save(const Document &doc, const QString &path, QString *error)
{
    const QSize size = doc.size();
    QVector<Record> records; // de baixo para cima
    bool requiresFlattening = false;
    const QVector<int> resolvedClippingBases = clippingBases(doc.layers());
    for (int i = 0; i < doc.layerCount(); ++i) {
        const Layer &layer = doc.layer(i);
        requiresFlattening = requiresFlattening
            || layer.adjustmentLayer || layer.effects.hasEffects();
        if (!layer.clipping)
            continue;

        // PSD representa apenas o recorte convencional da base não recortada
        // mais próxima. Uma base independente exige achatar para manter o visual.
        const int actualBase = resolvedClippingBases.at(i);
        int adjacentBase = i - 1;
        while (adjacentBase > 0
               && (doc.layer(adjacentBase).clipping
                   || doc.layer(adjacentBase).adjustmentLayer)) {
            --adjacentBase;
        }
        if (doc.layer(adjacentBase).adjustmentLayer)
            adjacentBase = -1;
        const bool crossesGroupBoundary = actualBase >= 0
            && doc.layer(actualBase).groupId != layer.groupId;
        requiresFlattening = requiresFlattening
            || actualBase != adjacentBase || crossesGroupBoundary;
    }

    if (requiresFlattening) {
        // PSD não representa bases de recorte independentes, ajustes nem efeitos editáveis; achata para manter a aparência.
        Layer flattened;
        flattened.name = Document::tr("Composição");
        flattened.image = doc.composite();
        records.append(record(flattened.name, &flattened, "norm", 1.0, true, 0));
    } else {
        quint32 open = 0;
        for (int i = 0; i < doc.layerCount(); ++i) {
            const Layer &layer = doc.layer(i);
            if (layer.groupId != 0 && layer.groupId != open) {
                records.append(record(QStringLiteral("</Layer group>"), nullptr, "norm", 1.0, true, 3));
                open = layer.groupId;
            }
            Layer exported = layer;
            if (exported.adjustments.enabled) {
                if (exported.adjustments.brightness != 0 || exported.adjustments.contrast != 0)
                    exported.image = Filters::apply(exported.image, Filters::Type::BrightnessContrast,
                                                    exported.adjustments.brightness,
                                                    exported.adjustments.contrast);
                if (exported.adjustments.hue != 0 || exported.adjustments.saturation != 0)
                    exported.image = Filters::apply(exported.image, Filters::Type::HueSaturation,
                                                    exported.adjustments.hue,
                                                    exported.adjustments.saturation);
                exported.adjustments = {};
            }
            const LayerAdjustments &balanceAdjustment = layer.adjustments;
            const bool hasBalance = balanceAdjustment.shadowsCyanRed != 0
                || balanceAdjustment.shadowsMagentaGreen != 0
                || balanceAdjustment.shadowsYellowBlue != 0
                || balanceAdjustment.midtonesCyanRed != 0
                || balanceAdjustment.midtonesMagentaGreen != 0
                || balanceAdjustment.midtonesYellowBlue != 0
                || balanceAdjustment.highlightsCyanRed != 0
                || balanceAdjustment.highlightsMagentaGreen != 0
                || balanceAdjustment.highlightsYellowBlue != 0;
            if (balanceAdjustment.enabled && hasBalance) {
                Filters::ColorBalanceSettings balance;
                balance.shadowsCyanRed = balanceAdjustment.shadowsCyanRed;
                balance.shadowsMagentaGreen = balanceAdjustment.shadowsMagentaGreen;
                balance.shadowsYellowBlue = balanceAdjustment.shadowsYellowBlue;
                balance.midtonesCyanRed = balanceAdjustment.midtonesCyanRed;
                balance.midtonesMagentaGreen = balanceAdjustment.midtonesMagentaGreen;
                balance.midtonesYellowBlue = balanceAdjustment.midtonesYellowBlue;
                balance.highlightsCyanRed = balanceAdjustment.highlightsCyanRed;
                balance.highlightsMagentaGreen = balanceAdjustment.highlightsMagentaGreen;
                balance.highlightsYellowBlue = balanceAdjustment.highlightsYellowBlue;
                balance.preserveLuminosity = balanceAdjustment.preserveLuminosity;
                exported.image = Filters::applyColorBalance(exported.image, balance);
            }
            exported.image = applyToneAdjustments(exported.image, layer.adjustments);
            records.append(record(exported.name, &exported, blendKey(exported.blend),
                                  exported.opacity, exported.visible, 0));
            const bool last = i + 1 == doc.layerCount()
                || doc.layer(i + 1).groupId != layer.groupId;
            if (layer.groupId != 0 && last) {
                const LayerGroup *group = doc.group(layer.groupId);
                if (group)
                    records.append(record(group->name, nullptr, "norm", group->opacity,
                                          group->visible, 1));
                open = 0;
            }
        }
    }
    QByteArray layerInfo;
    put16(layerInfo, -int(records.size())); // negativo: a composição tem transparência
    for (const Record &r : records)
        layerInfo += r.header;
    for (const Record &r : records)
        layerInfo += r.pixels;
    if (layerInfo.size() % 2 != 0)
        put8(layerInfo, 0);
    QByteArray layerSection;
    putBlock(layerSection, layerInfo);
    put32(layerSection, 0);

    QByteArray out("8BPS");
    put16(out, 1);
    out += QByteArray(6, '\0');
    put16(out, 4);
    put32(out, size.height());
    put32(out, size.width());
    put16(out, 8);
    put16(out, 3);
    put32(out, 0);
    put32(out, 0);
    putBlock(out, layerSection);

    // Composição, sobre branco onde é transparente, para leitores sem camadas.
    const QImage composite = doc.composite();
    QVector<QByteArray> merged = planes(composite);
    for (int c = 0; c < 3; ++c)
        for (qsizetype i = 0; i < merged[c].size(); ++i) {
            const int alpha = uchar(merged[3].at(i));
            merged[c][i] = char((uchar(merged[c].at(i)) * alpha + 255 * (255 - alpha) + 127) / 255);
        }
    put16(out, 1);
    QByteArray rows;
    for (const QByteArray &plane : std::as_const(merged)) {
        const Packed packed = packPlane(plane, size.width(), size.height());
        out += packed.counts;
        rows += packed.data;
    }
    out += rows;

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(out) != out.size() || !file.commit())
        return fail(error, file.errorString());
    return true;
}

bool load(Document &doc, const QString &path, QString *error)
{
    const QString invalid = Document::tr("Arquivo PSD inválido ou corrompido.");
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return fail(error, file.errorString());
    if (file.size() > MaxFileBytes)
        return fail(error, Document::tr("Arquivo PSD grande demais."));
    const QByteArray data = file.readAll();
    Reader in{data};

    if (in.bytes(4) != "8BPS" || in.u16() != 1)
        return fail(error, invalid);
    in.skip(6);
    const int channels = in.u16();
    const quint32 height = in.u32();
    const quint32 width = in.u32();
    const int depth = in.u16();
    const int mode = in.u16();
    if (!in.ok || channels < 1 || channels > 56)
        return fail(error, invalid);
    if (depth != 8 || (mode != 1 && mode != 3))
        return fail(error, Document::tr("Só são aceitos PSD de 8 bits em RGB ou tons de cinza."));
    if (width < 1 || height < 1 || width > quint32(Document::MaxSide)
        || height > quint32(Document::MaxSide)
        || quint64(width) * height > quint64(Document::MaxPixels))
        return fail(error, Document::tr("Imagem grande demais (máximo de %1 px por lado).")
                               .arg(Document::MaxSide));
    const QSize canvas(static_cast<int>(width), static_cast<int>(height));
    in.skip(in.u32()); // paleta
    in.skip(in.u32()); // recursos

    const qint64 sectionLength = in.u32();
    const qint64 sectionEnd = in.pos + sectionLength;
    QVector<Source> sources;
    if (sectionLength >= 6) {
        const qint64 infoLength = in.u32();
        if (infoLength >= 2) {
            const int count = qAbs(in.i16());
            if (count > Document::MaxLayers * 3)
                return fail(error, Document::tr("O PSD tem camadas demais."));
            sources.resize(count);
            for (Source &layer : sources)
                if (!readRecord(in, layer))
                    return fail(error, invalid);
            // Limite de memória antes de criar as imagens.
            const qint64 images = std::count_if(sources.cbegin(), sources.cend(),
                                                [](const Source &s) { return s.section == 0; });
            quint64 rasterCount = quint64(images);
            quint64 maxDecodeScratchBytes = 0;
            for (const Source &source : std::as_const(sources)) {
                const bool hasMask = !source.maskBounds.isEmpty()
                    && std::any_of(source.channels.cbegin(), source.channels.cend(),
                                   [](const auto &channel) {
                                       return channel.first == -2 && channel.second >= 2;
                                   });
                if (hasMask)
                    ++rasterCount;

                // readPixels mantém até quatro planos de cor em memória antes de
                // montar a imagem RGBA. A máscara também mantém seu plano decodificado
                // enquanto a imagem em escala de cinza é criada.
                const quint64 layerPixels = source.bounds.isEmpty()
                    ? 0
                    : quint64(source.bounds.width()) * quint64(source.bounds.height());
                const quint64 maskPixels = hasMask
                    ? quint64(source.maskBounds.width()) * quint64(source.maskBounds.height())
                    : 0;
                const quint64 scratchBytes = layerPixels * 4ULL + maskPixels;
                maxDecodeScratchBytes = qMax(maxDecodeScratchBytes, scratchBytes);
            }
            const quint64 bytesPerRaster = quint64(canvas.width())
                * quint64(canvas.height()) * 4ULL;
            const quint64 retainedRasterBytes = rasterCount * bytesPerRaster;
            if (images > Document::MaxLayers
                || bytesPerRaster == 0
                || retainedRasterBytes > Document::MaxDocumentBytes
                || maxDecodeScratchBytes > Document::MaxDocumentBytes - retainedRasterBytes) {
                return fail(error, Document::tr(
                    "As camadas, máscaras e dados temporários do PSD excedem o limite de memória de 512 MiB."));
            }
            for (Source &layer : sources)
                if (!readPixels(in, canvas, layer))
                    return fail(error, Document::tr("Não foi possível ler uma camada do PSD."));
        }
    }
    in.seek(sectionEnd);
    if (!in.ok)
        return fail(error, invalid);

    // As pastas vêm como: marcador (3), conteúdo, pasta (1 ou 2).
    QVector<Layer> layers;
    QVector<LayerGroup> groups;
    QVector<int> open; // onde começa cada pasta aberta
    quint32 nextGroup = 1;
    for (const Source &source : std::as_const(sources)) {
        if (source.section == 3) {
            open.append(layers.size());
        } else if (source.section == 1 || source.section == 2) {
            if (open.isEmpty())
                continue;
            const int first = open.takeLast();
            const int members = layers.size() - first;
            if (open.isEmpty() && members >= 2) {
                LayerGroup group{nextGroup++,
                                 source.name.trimmed().isEmpty() ? Document::tr("Pasta") : source.name,
                                 source.visible, source.opacity};
                for (int i = first; i < layers.size(); ++i)
                    layers[i].groupId = group.id;
                groups.append(group);
            } else {
                // Sem pasta própria: visibilidade e opacidade passam para as camadas.
                for (int i = first; i < layers.size(); ++i) {
                    layers[i].visible = layers[i].visible && source.visible;
                    layers[i].opacity *= source.opacity;
                }
            }
        } else if (source.section == 0) {
            Layer layer;
            layer.name = source.name.trimmed().isEmpty() ? Document::tr("Camada") : source.name;
            layer.image = source.image;
            layer.visible = source.visible;
            layer.opacity = source.opacity;
            layer.blend = source.blend;
            layer.clipping = source.clipping;
            layer.alphaLock = source.alphaLock;
            layer.mask = source.mask;
            layer.maskEnabled = !source.maskDisabled;
            if (layer.image.isNull())
                return fail(error, Document::tr("Não há memória para abrir este PSD."));
            layers.append(layer);
        }
    }

    if (layers.isEmpty()) { // PSD sem camadas: usa a composição
        const int compression = in.u16();
        const int used = qMin(channels, mode == 3 ? 3 : 1);
        QByteArray plane[4];
        if (compression == 1) {
            QVector<int> counts(qsizetype(channels) * canvas.height());
            for (int &count : counts)
                count = in.u16();
            for (int c = 0; c < used; ++c) {
                plane[c] = QByteArray(qsizetype(canvas.width()) * canvas.height(), '\0');
                for (int y = 0; y < canvas.height(); ++y)
                    if (!unpackRow(in, counts.at(c * canvas.height() + y),
                                   reinterpret_cast<uchar *>(plane[c].data())
                                       + qint64(y) * canvas.width(),
                                   canvas.width()))
                        return fail(error, invalid);
            }
        } else {
            for (int c = 0; c < used; ++c)
                if (!readPlane(in, compression, canvas.width(), canvas.height(), plane[c]))
                    return fail(error, invalid);
        }
        Layer layer;
        layer.name = Document::tr("Fundo");
        layer.image = toCanvas(canvas, QRect(QPoint(), canvas), plane);
        layers.append(layer);
    }

    doc.load(canvas, layers, groups);
    if (doc.size() != canvas || doc.layerCount() != layers.size())
        return fail(error, Document::tr("O PSD ultrapassa os limites de camadas ou de memória."));
    return true;
}

}
