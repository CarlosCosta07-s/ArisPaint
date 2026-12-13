#include "core/FloodFill.h"

#include <QHash>
#include <QPainter>
#include <QVector>
#include <algorithm>
#include <cstdlib>

namespace {

void horizontalMorph(const QVector<quint8> &source, QVector<quint8> &destination,
                     int width, int height, int radius, bool dilation)
{
    const int window = radius * 2 + 1;
    for (int y = 0; y < height; ++y) {
        const qsizetype row = qsizetype(y) * width;
        int active = 0;
        for (int x = 0; x <= radius && x < width; ++x)
            active += source.at(row + x) != 0;
        for (int x = 0; x < width; ++x) {
            const int missing = qMax(0, radius - x) + qMax(0, x + radius - (width - 1));
            const bool set = dilation ? active > 0 : active + missing == window;
            destination[row + x] = set ? 255 : 0;
            const int remove = x - radius;
            const int add = x + radius + 1;
            if (remove >= 0)
                active -= source.at(row + remove) != 0;
            if (add < width)
                active += source.at(row + add) != 0;
        }
    }
}

void verticalMorph(const QVector<quint8> &source, QVector<quint8> &destination,
                   int width, int height, int radius, bool dilation)
{
    const int window = radius * 2 + 1;
    for (int x = 0; x < width; ++x) {
        int active = 0;
        for (int y = 0; y <= radius && y < height; ++y)
            active += source.at(qsizetype(y) * width + x) != 0;
        for (int y = 0; y < height; ++y) {
            const int missing = qMax(0, radius - y) + qMax(0, y + radius - (height - 1));
            const bool set = dilation ? active > 0 : active + missing == window;
            destination[qsizetype(y) * width + x] = set ? 255 : 0;
            const int remove = y - radius;
            const int add = y + radius + 1;
            if (remove >= 0)
                active -= source.at(qsizetype(remove) * width + x) != 0;
            if (add < height)
                active += source.at(qsizetype(add) * width + x) != 0;
        }
    }
}

void closeBarrierGaps(QVector<quint8> &barrier, QVector<quint8> &work,
                      int width, int height, int radius)
{
    // Fechamento morfológico: dilata e depois erode o contorno. O filtro é separável,
    // portanto percorre a imagem em tempo linear, sem janelas quadradas por pixel.
    horizontalMorph(barrier, work, width, height, radius, true);
    verticalMorph(work, barrier, width, height, radius, true);
    horizontalMorph(barrier, work, width, height, radius, false);
    verticalMorph(work, barrier, width, height, radius, false);
}

QPainterPath outlineFromMask(const QImage &mask, const QPoint &offset)
{
    QPainterPath path;
    if (mask.isNull())
        return path;

    auto inside = [&mask](int x, int y) {
        if (!mask.rect().contains(x, y))
            return false;
        if (mask.format() == QImage::Format_Alpha8)
            return mask.constScanLine(y)[x] != 0;
        return qAlpha(reinterpret_cast<const QRgb *>(mask.constScanLine(y))[x]) != 0;
    };

    auto key = [](const QPoint &point) {
        return (quint64(quint32(point.y())) << 32) | quint32(point.x());
    };
    QHash<quint64, QVector<QPoint>> edges;
    constexpr qsizetype MaxBoundaryEdges = 250000;
    qsizetype edgeCount = 0;
    bool tooComplex = false;
    auto edge = [&](int x1, int y1, int x2, int y2) {
        if (++edgeCount > MaxBoundaryEdges) {
            tooComplex = true;
            return;
        }
        edges[key({x1, y1})].append({x2, y2});
    };

    for (int y = 0; y < mask.height() && !tooComplex; ++y) {
        for (int x = 0; x < mask.width(); ++x) {
            if (!inside(x, y))
                continue;
            if (!inside(x, y - 1)) edge(x, y, x + 1, y);
            if (!inside(x + 1, y)) edge(x + 1, y, x + 1, y + 1);
            if (!inside(x, y + 1)) edge(x + 1, y + 1, x, y + 1);
            if (!inside(x - 1, y)) edge(x, y + 1, x, y);
            if (tooComplex)
                break;
        }
    }
    if (tooComplex)
        return {};

    while (!edges.isEmpty()) {
        const quint64 first = edges.constBegin().key();
        const QPoint start(int(first & 0xffffffffU), int(first >> 32));
        QPoint at = start;
        QPoint direction;
        path.moveTo(start + offset);
        do {
            auto it = edges.find(key(at));
            if (it == edges.end())
                break;
            const QPoint next = it->takeLast();
            if (it->isEmpty())
                edges.erase(it);
            if (!direction.isNull() && next - at != direction)
                path.lineTo(at + offset);
            direction = next - at;
            at = next;
        } while (at != start);
        path.closeSubpath();
    }
    return path;
}

} // namespace

FillResult floodFill(const QImage &target, const QImage &reference, const QPoint &seed,
                     const QColor &color, int tolerance, int gapClosure)
{
    if (!reference.rect().contains(seed) || target.size() != reference.size())
        return {};

    const int w = reference.width();
    const int h = reference.height();
    const QRgb wanted = reinterpret_cast<const QRgb *>(reference.constScanLine(seed.y()))[seed.x()];

    QImage mask(reference.size(), QImage::Format_ARGB32_Premultiplied);
    mask.fill(Qt::transparent);
    const QRgb paint = qPremultiply(color.rgba());

    const qsizetype pixelCount = qsizetype(w) * h;
    QVector<quint8> visited(pixelCount, 0);
    const int closureRadius = qBound(0, gapClosure, 3);
    QVector<quint8> barrier;
    QVector<quint8> work;
    if (closureRadius > 0) {
        barrier.resize(pixelCount);
        work.resize(pixelCount);
        for (int y = 0; y < h; ++y) {
            const QRgb *line = reinterpret_cast<const QRgb *>(reference.constScanLine(y));
            const qsizetype row = qsizetype(y) * w;
            for (int x = 0; x < w; ++x) {
                const QRgb c = line[x];
                const bool same = std::abs(qRed(c) - qRed(wanted)) <= tolerance
                    && std::abs(qGreen(c) - qGreen(wanted)) <= tolerance
                    && std::abs(qBlue(c) - qBlue(wanted)) <= tolerance
                    && std::abs(qAlpha(c) - qAlpha(wanted)) <= tolerance;
                barrier[row + x] = same ? 0 : 255;
            }
        }
        closeBarrierGaps(barrier, work, w, h, closureRadius);
        // Nunca permita que o fechamento morfológico elimine o ponto inicial.
        barrier[qsizetype(seed.y()) * w + seed.x()] = 0;
    }
    auto matches = [&](int x, int y) {
        const qsizetype index = qsizetype(y) * w + x;
        if (visited[index])
            return false;
        if (closureRadius > 0)
            return barrier.at(index) == 0;
        const QRgb c = reinterpret_cast<const QRgb *>(reference.constScanLine(y))[x];
        return std::abs(qRed(c) - qRed(wanted)) <= tolerance
            && std::abs(qGreen(c) - qGreen(wanted)) <= tolerance
            && std::abs(qBlue(c) - qBlue(wanted)) <= tolerance
            && std::abs(qAlpha(c) - qAlpha(wanted)) <= tolerance;
    };

    int minX = seed.x(), maxX = seed.x(), minY = seed.y(), maxY = seed.y();
    QVector<QPoint> pending{seed};

    // Preenchimento por linhas: evita recursão e é rápido em áreas grandes.
    while (!pending.isEmpty()) {
        const QPoint point = pending.takeLast();
        const int y = point.y();
        if (!matches(point.x(), y))
            continue;
        int left = point.x(), right = point.x();
        while (left > 0 && matches(left - 1, y))
            --left;
        while (right < w - 1 && matches(right + 1, y))
            ++right;

        QRgb *line = reinterpret_cast<QRgb *>(mask.scanLine(y));
        for (int x = left; x <= right; ++x) {
            visited[qsizetype(y) * w + x] = 1;
            line[x] = paint;
        }
        minX = std::min(minX, left);
        maxX = std::max(maxX, right);
        minY = std::min(minY, y);
        maxY = std::max(maxY, y);

        for (int next : {y - 1, y + 1}) {
            if (next < 0 || next >= h)
                continue;
            bool inSpan = false;
            for (int x = left; x <= right; ++x) {
                const bool ok = matches(x, next);
                if (ok && !inSpan)
                    pending.append(QPoint(x, next));
                inSpan = ok;
            }
        }
    }

    // Bordas suavizadas ficam fora da tolerância e formariam um halo. Avança até
    // 2 px, somente sobre pixels semitransparentes, pintando por baixo deles.
    QImage fringe(reference.size(), QImage::Format_ARGB32_Premultiplied);
    fringe.fill(Qt::transparent);
    const QRect limit = QRect(QPoint(minX - 2, minY - 2), QPoint(maxX + 2, maxY + 2)) & reference.rect();
    for (int pass = 1; pass <= 2; ++pass) {
        QVector<QPoint> found;
        for (int y = limit.top(); y <= limit.bottom(); ++y) {
            const QRgb *line = reinterpret_cast<const QRgb *>(target.constScanLine(y));
            for (int x = limit.left(); x <= limit.right(); ++x) {
                const qsizetype i = qsizetype(y) * w + x;
                const int alpha = qAlpha(line[x]);
                if (visited[i] || alpha == 0 || alpha == 255)
                    continue;
                if ((x > 0 && visited[i - 1]) || (x < w - 1 && visited[i + 1])
                    || (y > 0 && visited[i - w]) || (y < h - 1 && visited[i + w]))
                    found.append(QPoint(x, y));
            }
        }
        for (const QPoint &pt : found) {
            visited[qsizetype(pt.y()) * w + pt.x()] = 1;
            reinterpret_cast<QRgb *>(fringe.scanLine(pt.y()))[pt.x()] = paint;
        }
    }

    FillResult result;
    result.area = limit;
    result.pixels = target.copy(result.area);
    QPainter p(&result.pixels);
    p.drawImage(QPoint(0, 0), mask, result.area);
    p.setCompositionMode(QPainter::CompositionMode_DestinationOver);
    p.drawImage(QPoint(0, 0), fringe, result.area);
    return result;
}

QPainterPath regionOutline(const QImage &reference, const QPoint &seed, int tolerance,
                           int gapClosure)
{
    QImage blank(reference.size(), QImage::Format_ARGB32_Premultiplied);
    blank.fill(Qt::transparent);
    const FillResult region = floodFill(blank, reference, seed, Qt::black, tolerance, gapClosure);
    if (region.area.isEmpty())
        return {};
    return outlineFromMask(region.pixels, region.area.topLeft());
}

QPainterPath colorRangeOutline(const QImage &reference, const QPoint &seed, int tolerance)
{
    if (!reference.rect().contains(seed))
        return {};

    const QImage source = reference.format() == QImage::Format_ARGB32_Premultiplied
        ? reference : reference.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    if (source.isNull())
        return {};

    const QRgb wanted = reinterpret_cast<const QRgb *>(source.constScanLine(seed.y()))[seed.x()];
    const int allowed = qBound(0, tolerance, 255);
    QImage mask(source.size(), QImage::Format_Alpha8);
    if (mask.isNull())
        return {};
    mask.fill(0);

    for (int y = 0; y < source.height(); ++y) {
        const QRgb *input = reinterpret_cast<const QRgb *>(source.constScanLine(y));
        uchar *output = mask.scanLine(y);
        for (int x = 0; x < source.width(); ++x) {
            const QRgb pixel = input[x];
            const bool matches = std::abs(qRed(pixel) - qRed(wanted)) <= allowed
                && std::abs(qGreen(pixel) - qGreen(wanted)) <= allowed
                && std::abs(qBlue(pixel) - qBlue(wanted)) <= allowed
                && std::abs(qAlpha(pixel) - qAlpha(wanted)) <= allowed;
            output[x] = matches ? 255 : 0;
        }
    }
    return outlineFromMask(mask, QPoint());
}
