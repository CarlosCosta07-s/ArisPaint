#include "core/Gif.h"

#include <QHash>
#include <QPainter>
#include <QSaveFile>

#include <algorithm>
#include <array>

namespace Gif {

namespace {

// Cores agrupadas em 5 bits por canal.
struct Cell {
    int r, g, b;
    quint32 count;
};

int key(QRgb c) { return ((qRed(c) >> 3) << 10) | ((qGreen(c) >> 3) << 5) | (qBlue(c) >> 3); }

struct Palette {
    QVector<QRgb> colors;
    std::vector<quint8> index; // de cada cor de 15 bits para a paleta
};

// Corte mediano: divide repetidamente a caixa com maior variação.
Palette quantize(const QImage &image)
{
    std::vector<quint32> histogram(1 << 15, 0);
    for (int y = 0; y < image.height(); ++y) {
        const QRgb *line = reinterpret_cast<const QRgb *>(image.constScanLine(y));
        for (int x = 0; x < image.width(); ++x)
            ++histogram[key(line[x])];
    }
    std::vector<Cell> cells;
    for (int k = 0; k < (1 << 15); ++k)
        if (histogram[k])
            cells.push_back({k >> 10, (k >> 5) & 31, k & 31, histogram[k]});

    struct Box {
        size_t begin, end;
    };
    std::vector<Box> boxes{{0, cells.size()}};
    auto channel = [](const Cell &c, int i) { return i == 0 ? c.r : i == 1 ? c.g : c.b; };
    while (boxes.size() < 256) {
        int best = -1, axis = 0;
        double bestScore = 0;
        for (size_t b = 0; b < boxes.size(); ++b) {
            for (int i = 0; i < 3; ++i) {
                int low = 31, high = 0;
                quint64 weight = 0;
                for (size_t c = boxes[b].begin; c < boxes[b].end; ++c) {
                    low = std::min(low, channel(cells[c], i));
                    high = std::max(high, channel(cells[c], i));
                    weight += cells[c].count;
                }
                const double score = double(high - low) * double(high - low) * std::max<quint64>(1, weight);
                if (high > low && score > bestScore) {
                    bestScore = score;
                    best = int(b);
                    axis = i;
                }
            }
        }
        if (best < 0)
            break;
        const Box box = boxes[best];
        std::sort(cells.begin() + box.begin, cells.begin() + box.end,
                  [&](const Cell &a, const Cell &b) { return channel(a, axis) < channel(b, axis); });
        quint64 total = 0;
        for (size_t c = box.begin; c < box.end; ++c)
            total += cells[c].count;
        quint64 seen = 0;
        size_t cut = box.begin + 1;
        for (; cut < box.end - 1; ++cut) {
            seen += cells[cut - 1].count;
            if (seen * 2 >= total)
                break;
        }
        boxes[best] = {box.begin, cut};
        boxes.push_back({cut, box.end});
    }

    Palette palette;
    palette.index.assign(1 << 15, 0);
    for (const Box &box : boxes) {
        quint64 r = 0, g = 0, b = 0, n = 0;
        for (size_t c = box.begin; c < box.end; ++c) {
            r += quint64(cells[c].r) * cells[c].count;
            g += quint64(cells[c].g) * cells[c].count;
            b += quint64(cells[c].b) * cells[c].count;
            n += cells[c].count;
            palette.index[(cells[c].r << 10) | (cells[c].g << 5) | cells[c].b] =
                quint8(palette.colors.size());
        }
        if (n == 0)
            continue;
        // 0..31 volta para 0..255, preservando preto e branco puros.
        auto full = [n](quint64 sum) { return int((sum * 255 + n * 31 / 2) / (n * 31)); };
        palette.colors.append(qRgb(full(r), full(g), full(b)));
    }
    return palette;
}

void put16(QByteArray &out, int value)
{
    out.append(char(value & 0xff));
    out.append(char((value >> 8) & 0xff));
}

QByteArray lzw(const QByteArray &pixels)
{
    constexpr int Clear = 256, End = 257;
    QByteArray bytes;
    quint32 buffer = 0;
    int used = 0;
    int width = 9;
    int next = 258;
    QHash<quint32, int> table;
    auto emitCode = [&](int code) {
        buffer |= quint32(code) << used;
        used += width;
        while (used >= 8) {
            bytes.append(char(buffer & 0xff));
            buffer >>= 8;
            used -= 8;
        }
    };
    emitCode(Clear);
    int prefix = uchar(pixels.at(0));
    for (qsizetype i = 1; i < pixels.size(); ++i) {
        const int value = uchar(pixels.at(i));
        const quint32 entry = (quint32(prefix) << 8) | value;
        const auto found = table.constFind(entry);
        if (found != table.constEnd()) {
            prefix = *found;
            continue;
        }
        emitCode(prefix);
        if (next < 4096) {
            table.insert(entry, next);
            // O leitor está um código atrasado em relação a quem grava.
            if (next == (1 << width) && width < 12)
                ++width;
            ++next;
        } else {
            emitCode(Clear);
            table.clear();
            next = 258;
            width = 9;
        }
        prefix = value;
    }
    emitCode(prefix);
    emitCode(End);
    if (used > 0)
        bytes.append(char(buffer & 0xff));

    QByteArray blocks;
    blocks.append(char(8));
    for (qsizetype i = 0; i < bytes.size(); i += 255) {
        const int size = int(qMin<qsizetype>(255, bytes.size() - i));
        blocks.append(char(size));
        blocks.append(bytes.constData() + i, size);
    }
    blocks.append(char(0));
    return blocks;
}

}

bool save(const QVector<QImage> &frames, int fps, const QString &path, QString *error)
{
    auto fail = [error](const QString &message) {
        if (error)
            *error = message;
        return false;
    };
    if (frames.isEmpty() || frames.first().isNull())
        return fail(QStringLiteral("Nenhum quadro para gravar."));
    const QSize size = frames.first().size();
    if (size.width() > 0xffff || size.height() > 0xffff)
        return fail(QStringLiteral("Imagem grande demais para GIF."));

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return fail(file.errorString());

    QByteArray head("GIF89a");
    put16(head, size.width());
    put16(head, size.height());
    head.append(char(0)).append(char(0)).append(char(0));
    head.append("\x21\xff\x0bNETSCAPE2.0\x03\x01", 16);
    put16(head, 0); // repete sempre
    head.append(char(0));
    file.write(head);

    const int delay = qMax(2, qRound(100.0 / qBound(1, fps, 50))); // centésimos
    for (const QImage &frame : frames) {
        QImage flat(size, QImage::Format_RGB32);
        flat.fill(Qt::white);
        QPainter(&flat).drawImage(0, 0, frame);
        const Palette palette = quantize(flat);

        QByteArray pixels(qsizetype(size.width()) * size.height(), '\0');
        char *out = pixels.data();
        for (int y = 0; y < size.height(); ++y) {
            const QRgb *line = reinterpret_cast<const QRgb *>(flat.constScanLine(y));
            for (int x = 0; x < size.width(); ++x)
                *out++ = char(palette.index[key(line[x])]);
        }

        QByteArray block("\x21\xf9\x04\x04", 4);
        put16(block, delay);
        block.append(char(0)).append(char(0));
        block.append(char(0x2c));
        put16(block, 0);
        put16(block, 0);
        put16(block, size.width());
        put16(block, size.height());
        block.append(char(0x87)); // paleta própria com 256 cores
        for (int i = 0; i < 256; ++i) {
            const QRgb c = i < palette.colors.size() ? palette.colors.at(i) : 0;
            block.append(char(qRed(c))).append(char(qGreen(c))).append(char(qBlue(c)));
        }
        block += lzw(pixels);
        if (file.write(block) != block.size())
            return fail(file.errorString());
    }
    file.write("\x3b", 1);
    if (!file.commit())
        return fail(file.errorString());
    return true;
}

}
