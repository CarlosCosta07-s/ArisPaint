#include "core/ColorSampling.h"

#include <QtGlobal>

QColor sampleAverageColor(const QImage &image, const QPoint &center, int sampleSize)
{
    if (image.isNull() || !image.rect().contains(center))
        return QColor();

    int windowSize = qBound(1, sampleSize, 31);
    if ((windowSize % 2) == 0)
        --windowSize;
    const int radius = windowSize / 2;
    const QRect area = QRect(center.x() - radius, center.y() - radius,
                             windowSize, windowSize).intersected(image.rect());
    if (area.isEmpty())
        return QColor();

    qint64 totalAlpha = 0;
    qint64 red = 0;
    qint64 green = 0;
    qint64 blue = 0;
    for (int y = area.top(); y <= area.bottom(); ++y) {
        for (int x = area.left(); x <= area.right(); ++x) {
            const QColor pixel = image.pixelColor(x, y);
            const int alpha = pixel.alpha();
            if (alpha == 0)
                continue;
            totalAlpha += alpha;
            red += qint64(pixel.red()) * alpha;
            green += qint64(pixel.green()) * alpha;
            blue += qint64(pixel.blue()) * alpha;
        }
    }

    if (totalAlpha == 0)
        return QColor();
    return QColor(int(red / totalAlpha), int(green / totalAlpha),
                  int(blue / totalAlpha));
}
