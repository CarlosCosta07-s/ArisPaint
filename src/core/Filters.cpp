#include "core/Filters.h"

#include <QColor>
#include <QVector>
#include <QtMath>

#include <algorithm>
#include <cmath>

namespace {

// Média móvel em uma direção (linhas ou colunas).
void blurPass(QImage &image, int radius, bool horizontal)
{
    const int length = horizontal ? image.width() : image.height();
    const int lines = horizontal ? image.height() : image.width();
    const qsizetype stride = image.bytesPerLine() / 4;
    QRgb *bits = reinterpret_cast<QRgb *>(image.bits());
    QVector<QRgb> line(length);
    const int window = radius * 2 + 1;
    for (int n = 0; n < lines; ++n) {
        QRgb *first = bits + (horizontal ? n * stride : n);
        const qsizetype step = horizontal ? 1 : stride;
        for (int i = 0; i < length; ++i)
            line[i] = first[i * step];
        int r = 0, g = 0, b = 0, a = 0;
        auto add = [&](int i, int sign) {
            const QRgb c = line[qBound(0, i, length - 1)];
            r += sign * qRed(c);
            g += sign * qGreen(c);
            b += sign * qBlue(c);
            a += sign * qAlpha(c);
        };
        for (int i = -radius; i <= radius; ++i)
            add(i, 1);
        for (int i = 0; i < length; ++i) {
            first[i * step] = qRgba(r / window, g / window, b / window, a / window);
            add(i + radius + 1, 1);
            add(i - radius, -1);
        }
    }
}

}

namespace Filters {

QImage apply(const QImage &source, Type type, int a, int b, qreal c)
{
    QImage image = source.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    if (image.isNull())
        return image;

    if (type == Type::Blur) {
        const int radius = qBound(0, a, 100);
        for (int pass = 0; radius > 0 && pass < 3; ++pass) { // 3 passes ≈ gaussiano
            blurPass(image, radius, true);
            blurPass(image, radius, false);
        }
        return image;
    }

    if (type == Type::Pixelate) {
        const int block = qBound(1, a, 256);
        for (int top = 0; top < image.height(); top += block) {
            for (int left = 0; left < image.width(); left += block) {
                const QRect cell = QRect(left, top, block, block) & image.rect();
                qint64 r = 0, g = 0, blue = 0, alpha = 0;
                for (int y = cell.top(); y <= cell.bottom(); ++y) {
                    const QRgb *line = reinterpret_cast<const QRgb *>(image.constScanLine(y));
                    for (int x = cell.left(); x <= cell.right(); ++x) {
                        r += qRed(line[x]);
                        g += qGreen(line[x]);
                        blue += qBlue(line[x]);
                        alpha += qAlpha(line[x]);
                    }
                }
                const qint64 n = qint64(cell.width()) * cell.height();
                const QRgb mean = qRgba(int(r / n), int(g / n), int(blue / n), int(alpha / n));
                for (int y = cell.top(); y <= cell.bottom(); ++y) {
                    QRgb *line = reinterpret_cast<QRgb *>(image.scanLine(y));
                    std::fill(line + cell.left(), line + cell.right() + 1, mean);
                }
            }
        }
        return image;
    }

    if (type == Type::Sharpen) {
        // Máscara de nitidez: reforça a diferença em relação a uma versão borrada.
        const qreal amount = qBound(0, a, 100) / 50.0;
        QImage soft = image.copy();
        blurPass(soft, 1, true);
        blurPass(soft, 1, false);
        for (int y = 0; y < image.height(); ++y) {
            QRgb *line = reinterpret_cast<QRgb *>(image.scanLine(y));
            const QRgb *blurred = reinterpret_cast<const QRgb *>(soft.constScanLine(y));
            for (int x = 0; x < image.width(); ++x) {
                const int alpha = qAlpha(line[x]);
                auto boost = [&](int value, int smooth) {
                    return qBound(0, qRound(value + amount * (value - smooth)), alpha);
                };
                line[x] = qRgba(boost(qRed(line[x]), qRed(blurred[x])),
                                boost(qGreen(line[x]), qGreen(blurred[x])),
                                boost(qBlue(line[x]), qBlue(blurred[x])), alpha);
            }
        }
        return image;
    }

    const int blackPoint = qBound(0, a, 254);
    const int whitePoint = qBound(blackPoint + 1, b, 255);
    const qreal gamma = std::isfinite(c) ? qBound(qreal(0.1), c, qreal(3.0)) : qreal(1.0);
    const qreal brightness = qBound(-100, a, 100) * 2.55;
    const qreal contrast = std::pow((qBound(-100, b, 100) + 100) / 100.0, 2);
    for (int y = 0; y < image.height(); ++y) {
        QRgb *line = reinterpret_cast<QRgb *>(image.scanLine(y));
        for (int x = 0; x < image.width(); ++x) {
            if (qAlpha(line[x]) == 0)
                continue;
            const QRgb c = qUnpremultiply(line[x]);
            int r = qRed(c), g = qGreen(c), blue = qBlue(c);
            switch (type) {
            case Type::BrightnessContrast: {
                auto adjust = [&](int v) { return qBound(0, qRound((v - 128) * contrast + 128 + brightness), 255); };
                r = adjust(r);
                g = adjust(g);
                blue = adjust(blue);
                break;
            }
            case Type::HueSaturation: {
                int h, s, v;
                QColor(r, g, blue).getHsv(&h, &s, &v);
                if (h >= 0)
                    h = (h + a + 360) % 360;
                s = qBound(0, qRound(s * (qBound(-100, b, 100) + 100) / 100.0), 255);
                QColor::fromHsv(h, s, v).getRgb(&r, &g, &blue);
                break;
            }
            case Type::Levels: {
                auto adjust = [&](int value) {
                    const qreal normalized = qBound(qreal(0.0),
                        (value - blackPoint) / qreal(whitePoint - blackPoint), qreal(1.0));
                    return qBound(0, qRound(std::pow(normalized, 1.0 / gamma) * 255.0), 255);
                };
                r = adjust(r);
                g = adjust(g);
                blue = adjust(blue);
                break;
            }
            case Type::Grayscale:
                r = g = blue = qGray(r, g, blue);
                break;
            case Type::Invert:
                r = 255 - r;
                g = 255 - g;
                blue = 255 - blue;
                break;
            case Type::Sepia: {
                const int sr = qMin(255, qRound(0.393 * r + 0.769 * g + 0.189 * blue));
                const int sg = qMin(255, qRound(0.349 * r + 0.686 * g + 0.168 * blue));
                const int sb = qMin(255, qRound(0.272 * r + 0.534 * g + 0.131 * blue));
                r = sr;
                g = sg;
                blue = sb;
                break;
            }
            case Type::Posterize: {
                const int steps = qBound(2, a, 64) - 1;
                auto snap = [steps](int v) { return qRound(qRound(v * steps / 255.0) * 255.0 / steps); };
                r = snap(r);
                g = snap(g);
                blue = snap(blue);
                break;
            }
            case Type::Blur:
            case Type::Sharpen:
            case Type::Pixelate:
                break;
            }
            line[x] = qPremultiply(qRgba(r, g, blue, qAlpha(c)));
        }
    }
    return image;
}

}
