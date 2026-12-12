#include "core/FloodFill.h"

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
