#include "core/Tile.h"

#include <QPainter>

#include <cstdlib>

namespace Tile {

QImage offset(const QImage &image, int dx, int dy)
{
    if (image.isNull())
        return image;
    const int w = image.width(), h = image.height();
    dx = ((dx % w) + w) % w;
    dy = ((dy % h) + h) % h;
    QImage result(image.size(), QImage::Format_ARGB32_Premultiplied);
    result.fill(Qt::transparent);
    const QImage source = image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    QPainter p(&result);
    p.setCompositionMode(QPainter::CompositionMode_Source);
    for (int ox : {dx - w, dx})
        for (int oy : {dy - h, dy})
            p.drawImage(ox, oy, source);
    return result;
}

QImage repeat(const QImage &image, int columns, int rows)
{
    columns = qBound(1, columns, 8);
    rows = qBound(1, rows, 8);
    QImage result(image.width() * columns, image.height() * rows,
                  QImage::Format_ARGB32_Premultiplied);
    result.fill(Qt::transparent);
    QPainter p(&result);
    for (int y = 0; y < rows; ++y)
        for (int x = 0; x < columns; ++x)
            p.drawImage(x * image.width(), y * image.height(), image);
    return result;
}

double seamError(const QImage &image)
{
    if (image.width() < 2 || image.height() < 2)
        return 0;
    const QImage s = image.convertToFormat(QImage::Format_ARGB32);
    qint64 total = 0;
    qint64 samples = 0;
    auto diff = [&](QRgb a, QRgb b) {
        return (qAbs(qRed(a) - qRed(b)) + qAbs(qGreen(a) - qGreen(b))
                + qAbs(qBlue(a) - qBlue(b)) + qAbs(qAlpha(a) - qAlpha(b))) / 4;
    };
    for (int y = 0; y < s.height(); ++y) {
        total += diff(s.pixel(0, y), s.pixel(s.width() - 1, y));
        ++samples;
    }
    for (int x = 0; x < s.width(); ++x) {
        total += diff(s.pixel(x, 0), s.pixel(x, s.height() - 1));
        ++samples;
    }
    return double(total) / samples;
}

}
