#include "core/FloodFill.h"

#include <QHash>
#include <QPainter>
#include <QVector>
#include <algorithm>
#include <cstdlib>

FillResult floodFill(const QImage &target, const QImage &reference, const QPoint &seed,
                     const QColor &color, int tolerance)
{
    if (!reference.rect().contains(seed) || target.size() != reference.size())
        return {};

    const int w = reference.width();
    const int h = reference.height();
    const QRgb wanted = reinterpret_cast<const QRgb *>(reference.constScanLine(seed.y()))[seed.x()];

    QImage mask(reference.size(), QImage::Format_ARGB32_Premultiplied);
    mask.fill(Qt::transparent);
    const QRgb paint = qPremultiply(color.rgba());

    QVector<quint8> visited(qsizetype(w) * h, 0);
    auto matches = [&](int x, int y) {
        if (visited[qsizetype(y) * w + x])
            return false;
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

QPainterPath regionOutline(const QImage &reference, const QPoint &seed, int tolerance)
{
    QImage blank(reference.size(), QImage::Format_ARGB32_Premultiplied);
    blank.fill(Qt::transparent);
    const FillResult region = floodFill(blank, reference, seed, Qt::black, tolerance);
    QPainterPath path;
    if (region.area.isEmpty())
        return path;

    const QImage &mask = region.pixels;
    auto inside = [&mask](int x, int y) {
        return mask.rect().contains(x, y)
            && qAlpha(reinterpret_cast<const QRgb *>(mask.constScanLine(y))[x]) != 0;
    };
    // Arestas entre dentro e fora, orientadas no sentido horário, depois encadeadas.
    auto key = [](const QPoint &p) { return (quint64(quint32(p.y())) << 32) | quint32(p.x()); };
    QHash<quint64, QVector<QPoint>> edges;
    auto edge = [&](int x1, int y1, int x2, int y2) { edges[key({x1, y1})].append({x2, y2}); };
    for (int y = 0; y < mask.height(); ++y) {
        for (int x = 0; x < mask.width(); ++x) {
            if (!inside(x, y))
                continue;
            if (!inside(x, y - 1)) edge(x, y, x + 1, y);
            if (!inside(x + 1, y)) edge(x + 1, y, x + 1, y + 1);
            if (!inside(x, y + 1)) edge(x + 1, y + 1, x, y + 1);
            if (!inside(x - 1, y)) edge(x, y + 1, x, y);
        }
    }
    while (!edges.isEmpty()) {
        const quint64 first = edges.constBegin().key();
        const QPoint start(int(first & 0xffffffffU), int(first >> 32));
        QPoint at = start, direction;
        path.moveTo(start + region.area.topLeft());
        do {
            auto it = edges.find(key(at));
            if (it == edges.end())
                break;
            const QPoint next = it->takeLast();
            if (it->isEmpty())
                edges.erase(it);
            if (!direction.isNull() && next - at != direction)
                path.lineTo(at + region.area.topLeft()); // só guarda os cantos
            direction = next - at;
            at = next;
        } while (at != start);
        path.closeSubpath();
    }
    return path;
}
