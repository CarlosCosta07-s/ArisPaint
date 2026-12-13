#include "core/Filters.h"

#include <QColor>
#include <QVector>
#include <QtMath>

#include <algorithm>
#include <array>
#include <cstddef>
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


QImage oilPaint(const QImage &source, int radius, int levels)
{
    const QImage input = source.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    if (input.isNull())
        return {};

    radius = qBound(1, radius, 8);
    levels = qBound(2, levels, 32);
    QImage output = input.copy();
    if (output.isNull())
        return {};

    struct Bucket {
        qint64 alpha = 0;
        qint64 red = 0;
        qint64 green = 0;
        qint64 blue = 0;
    };

    const int width = input.width();
    const int height = input.height();
    for (int y = 0; y < height; ++y) {
        QVector<Bucket> histogram(levels);
        auto addColumn = [&](int column, int sign) {
            const int x = qBound(0, column, width - 1);
            for (int offsetY = -radius; offsetY <= radius; ++offsetY) {
                const int sampleY = qBound(0, y + offsetY, height - 1);
                const QRgb pixel = reinterpret_cast<const QRgb *>(
                    input.constScanLine(sampleY))[x];
                const int alpha = qAlpha(pixel);
                if (alpha <= 0)
                    continue;

                const QRgb straight = qUnpremultiply(pixel);
                const int intensity = qGray(straight);
                const int bucketIndex = qBound(0, intensity * levels / 256, levels - 1);
                Bucket &bucket = histogram[bucketIndex];
                const qint64 weight = qint64(sign) * alpha;
                bucket.alpha += weight;
                bucket.red += weight * qRed(straight);
                bucket.green += weight * qGreen(straight);
                bucket.blue += weight * qBlue(straight);
            }
        };

        for (int column = -radius; column <= radius; ++column)
            addColumn(column, 1);

        for (int x = 0; x < width; ++x) {
            const QRgb center = reinterpret_cast<const QRgb *>(
                input.constScanLine(y))[x];
            int dominant = -1;
            qint64 dominantAlpha = 0;
            for (int bucket = 0; bucket < levels; ++bucket) {
                if (histogram[bucket].alpha > dominantAlpha) {
                    dominantAlpha = histogram[bucket].alpha;
                    dominant = bucket;
                }
            }

            if (dominant >= 0 && qAlpha(center) > 0) {
                const Bucket &bucket = histogram[dominant];
                const int red = int(bucket.red / bucket.alpha);
                const int green = int(bucket.green / bucket.alpha);
                const int blue = int(bucket.blue / bucket.alpha);
                reinterpret_cast<QRgb *>(output.scanLine(y))[x] =
                    qPremultiply(qRgba(red, green, blue, qAlpha(center)));
            } else {
                reinterpret_cast<QRgb *>(output.scanLine(y))[x] = center;
            }

            if (x + 1 < width) {
                addColumn(x - radius, -1);
                addColumn(x + radius + 1, 1);
            }
        }
    }
    return output;
}

}

namespace Filters {

QImage apply(const QImage &source, Type type, int a, int b, qreal c)
{
    QImage image = source.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    if (image.isNull())
        return image;

    if (type == Type::Curves)
        return applyCurves(source, CurveChannel::RGB,
                           {{0.0, 0.0}, {128.0, 128.0}, {255.0, 255.0}});

    if (type == Type::OilPaint)
        return oilPaint(image, a, b);

    if (type == Type::Blur) {
        const int radius = qBound(0, a, 100);
        for (int pass = 0; radius > 0 && pass < 3; ++pass) { // 3 passes ≈ gaussiano
            blurPass(image, radius, true);
            blurPass(image, radius, false);
        }
        return image;
    }

    if (type == Type::Halftone) {
        const qreal cell = qBound(3, a, 64);
        const qreal angle = qDegreesToRadians(qreal(b));
        const qreal cosine = std::cos(angle), sine = std::sin(angle);
        const qreal frequency = 2.0 * M_PI / cell;
        for (int y = 0; y < image.height(); ++y) {
            QRgb *line = reinterpret_cast<QRgb *>(image.scanLine(y));
            for (int x = 0; x < image.width(); ++x) {
                const int alpha = qAlpha(line[x]);
                if (alpha == 0)
                    continue;
                const qreal darkness = 1.0 - qGray(qUnpremultiply(line[x])) / 255.0;
                const qreal u = x * cosine + y * sine;
                const qreal v = y * cosine - x * sine;
                // Vale 0 no centro do ponto e 1 no ponto mais distante dele.
                const qreal distance = 0.5 - (std::cos(u * frequency) + std::cos(v * frequency)) / 4.0;
                qreal coverage = qBound(0.0, (darkness - distance) * cell / 2.0 + 0.5, 1.0);
                if (darkness < 0.004)
                    coverage = 0.0;
                else if (darkness > 0.996)
                    coverage = 1.0;
                line[x] = qRgba(0, 0, 0, qRound(alpha * coverage));
            }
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
            case Type::Curves:
            case Type::Blur:
            case Type::Sharpen:
            case Type::Halftone:
            case Type::Pixelate:
            case Type::OilPaint:
            case Type::ColorBalance:
                break;
            }
            line[x] = qPremultiply(qRgba(r, g, blue, qAlpha(c)));
        }
    }
    return image;
}


namespace {

QVector<QPointF> normalizeCurvePoints(QVector<QPointF> points)
{
    points.erase(std::remove_if(points.begin(), points.end(), [](const QPointF &point) {
        return !std::isfinite(point.x()) || !std::isfinite(point.y());
    }), points.end());
    for (QPointF &point : points) {
        point.setX(qBound(0.0, point.x(), 255.0));
        point.setY(qBound(0.0, point.y(), 255.0));
    }
    std::sort(points.begin(), points.end(), [](const QPointF &left, const QPointF &right) {
        return left.x() < right.x();
    });

    QVector<QPointF> unique;
    for (const QPointF &point : points) {
        if (!unique.isEmpty() && point.x() - unique.last().x() < 1.0)
            unique.last().setY(point.y());
        else
            unique.append(point);
    }
    if (unique.isEmpty() || unique.first().x() > 0.0)
        unique.prepend(QPointF(0.0, 0.0));
    else
        unique.first().setX(0.0);
    if (unique.last().x() < 255.0)
        unique.append(QPointF(255.0, 255.0));
    else
        unique.last().setX(255.0);
    return unique;
}

std::array<quint8, 256> buildCurveLut(const QVector<QPointF> &input)
{
    const QVector<QPointF> points = normalizeCurvePoints(input);
    const int count = points.size();
    QVector<qreal> intervals(count - 1);
    QVector<qreal> slopes(count - 1);
    QVector<qreal> tangents(count);
    for (int i = 0; i < count - 1; ++i) {
        intervals[i] = points.at(i + 1).x() - points.at(i).x();
        slopes[i] = (points.at(i + 1).y() - points.at(i).y()) / intervals.at(i);
    }
    tangents[0] = slopes.first();
    tangents[count - 1] = slopes.last();
    for (int i = 1; i < count - 1; ++i) {
        const qreal previous = slopes.at(i - 1);
        const qreal next = slopes.at(i);
        if (previous * next <= 0.0) {
            tangents[i] = 0.0;
        } else {
            const qreal hPrevious = intervals.at(i - 1);
            const qreal hNext = intervals.at(i);
            const qreal w1 = 2.0 * hNext + hPrevious;
            const qreal w2 = hNext + 2.0 * hPrevious;
            tangents[i] = (w1 + w2) / (w1 / previous + w2 / next);
        }
    }
    // Limita as tangentes para impedir oscilações artificiais entre os pontos.
    for (int i = 0; i < count - 1; ++i) {
        const qreal slope = slopes.at(i);
        if (qFuzzyIsNull(slope)) {
            tangents[i] = 0.0;
            tangents[i + 1] = 0.0;
            continue;
        }
        const qreal alpha = tangents.at(i) / slope;
        const qreal beta = tangents.at(i + 1) / slope;
        const qreal magnitude = alpha * alpha + beta * beta;
        if (magnitude > 9.0) {
            const qreal scale = 3.0 / std::sqrt(magnitude);
            tangents[i] = scale * alpha * slope;
            tangents[i + 1] = scale * beta * slope;
        }
    }

    std::array<quint8, 256> lut{};
    int segment = 0;
    for (int value = 0; value <= 255; ++value) {
        while (segment < count - 2 && value > points.at(segment + 1).x())
            ++segment;
        const qreal x0 = points.at(segment).x();
        const qreal x1 = points.at(segment + 1).x();
        const qreal h = x1 - x0;
        const qreal t = qBound(0.0, (value - x0) / h, 1.0);
        const qreal t2 = t * t;
        const qreal t3 = t2 * t;
        const qreal y0 = points.at(segment).y();
        const qreal y1 = points.at(segment + 1).y();
        const qreal result = (2.0 * t3 - 3.0 * t2 + 1.0) * y0
            + (t3 - 2.0 * t2 + t) * h * tangents.at(segment)
            + (-2.0 * t3 + 3.0 * t2) * y1
            + (t3 - t2) * h * tangents.at(segment + 1);
        lut[static_cast<std::size_t>(value)] = quint8(qBound(0, qRound(result), 255));
    }
    return lut;
}

} // namespace

QImage applyCurves(const QImage &source, CurveChannel channel,
                   const QVector<QPointF> &controlPoints)
{
    QImage image = source.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    if (image.isNull())
        return image;
    const std::array<quint8, 256> lut = buildCurveLut(controlPoints);

    for (int y = 0; y < image.height(); ++y) {
        QRgb *line = reinterpret_cast<QRgb *>(image.scanLine(y));
        for (int x = 0; x < image.width(); ++x) {
            const int alpha = qAlpha(line[x]);
            if (alpha == 0)
                continue;
            const QRgb color = qUnpremultiply(line[x]);
            int red = qRed(color);
            int green = qGreen(color);
            int blue = qBlue(color);
            switch (channel) {
            case CurveChannel::RGB:
                red = lut[static_cast<std::size_t>(red)];
                green = lut[static_cast<std::size_t>(green)];
                blue = lut[static_cast<std::size_t>(blue)];
                break;
            case CurveChannel::Red:
                red = lut[size_t(red)];
                break;
            case CurveChannel::Green:
                green = lut[size_t(green)];
                break;
            case CurveChannel::Blue:
                blue = lut[size_t(blue)];
                break;
            }
            line[x] = qPremultiply(qRgba(red, green, blue, alpha));
        }
    }
    return image;
}


QImage applyColorBalance(const QImage &source, const ColorBalanceSettings &settings)
{
    QImage image = source.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    if (image.isNull())
        return image;

    auto smoothStep = [](qreal edge0, qreal edge1, qreal value) {
        const qreal t = qBound(qreal(0.0), (value - edge0) / (edge1 - edge0), qreal(1.0));
        return t * t * (3.0 - 2.0 * t);
    };
    auto bounded = [](int value) { return qBound(-100, value, 100); };

    for (int y = 0; y < image.height(); ++y) {
        QRgb *line = reinterpret_cast<QRgb *>(image.scanLine(y));
        for (int x = 0; x < image.width(); ++x) {
            if (qAlpha(line[x]) == 0)
                continue;

            const QRgb straight = qUnpremultiply(line[x]);
            const int originalRed = qRed(straight);
            const int originalGreen = qGreen(straight);
            const int originalBlue = qBlue(straight);
            const qreal luminance = qGray(originalRed, originalGreen, originalBlue) / 255.0;

            qreal shadows = 1.0 - smoothStep(0.0, 0.66, luminance);
            qreal highlights = smoothStep(0.34, 1.0, luminance);
            qreal midtones = qMax(qreal(0.0), 1.0 - shadows - highlights);
            const qreal total = shadows + midtones + highlights;
            if (total > 0.0) {
                shadows /= total;
                midtones /= total;
                highlights /= total;
            }

            const qreal redShift =
                (shadows * bounded(settings.shadowsCyanRed)
                 + midtones * bounded(settings.midtonesCyanRed)
                 + highlights * bounded(settings.highlightsCyanRed)) * 1.275;
            const qreal greenShift =
                (shadows * bounded(settings.shadowsMagentaGreen)
                 + midtones * bounded(settings.midtonesMagentaGreen)
                 + highlights * bounded(settings.highlightsMagentaGreen)) * 1.275;
            const qreal blueShift =
                (shadows * bounded(settings.shadowsYellowBlue)
                 + midtones * bounded(settings.midtonesYellowBlue)
                 + highlights * bounded(settings.highlightsYellowBlue)) * 1.275;

            qreal red = qBound(qreal(0.0), originalRed + redShift, qreal(255.0));
            qreal green = qBound(qreal(0.0), originalGreen + greenShift, qreal(255.0));
            qreal blue = qBound(qreal(0.0), originalBlue + blueShift, qreal(255.0));

            if (settings.preserveLuminosity) {
                const qreal originalLuminance = qGray(originalRed, originalGreen, originalBlue);
                const qreal adjustedLuminance = qGray(qRound(red), qRound(green), qRound(blue));
                if (adjustedLuminance > 0.0) {
                    const qreal scale = originalLuminance / adjustedLuminance;
                    red = qBound(qreal(0.0), red * scale, qreal(255.0));
                    green = qBound(qreal(0.0), green * scale, qreal(255.0));
                    blue = qBound(qreal(0.0), blue * scale, qreal(255.0));
                }
            }

            line[x] = qPremultiply(qRgba(qRound(red), qRound(green), qRound(blue),
                                         qAlpha(straight)));
        }
    }
    return image;
}

}
