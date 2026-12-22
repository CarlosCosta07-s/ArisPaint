#include "core/Brush.h"

#include "core/Document.h"

#include <QLineF>
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>
#include <QTransform>
#include <QtMath>

#include <algorithm>
#include <cmath>
#include <limits>

namespace {
qreal interpolateAngle(qreal from, qreal to, qreal progress)
{
    qreal delta = std::fmod(to - from, qreal(360.0));
    if (delta > 180.0)
        delta -= 360.0;
    else if (delta < -180.0)
        delta += 360.0;
    return from + delta * progress;
}

qreal finiteAngle(qreal angle)
{
    return std::isfinite(angle) ? angle : qreal(0.0);
}

QColor blendOpaqueColors(const QColor &first, const QColor &second, qreal amount)
{
    const qreal t = qBound(qreal(0.0), amount, qreal(1.0));
    return QColor::fromRgb(
        qRound(first.red() * (1.0 - t) + second.red() * t),
        qRound(first.green() * (1.0 - t) + second.green() * t),
        qRound(first.blue() * (1.0 - t) + second.blue() * t));
}

struct OklabColor {
    qreal lightness;
    qreal a;
    qreal b;
};

qreal srgbToLinear(qreal value)
{
    const qreal channel = qBound(qreal(0.0), value, qreal(1.0));
    return channel <= 0.04045
        ? channel / 12.92
        : std::pow((channel + 0.055) / 1.055, 2.4);
}

qreal linearToSrgb(qreal value)
{
    const qreal channel = qBound(qreal(0.0), value, qreal(1.0));
    return channel <= 0.0031308
        ? channel * 12.92
        : 1.055 * std::pow(channel, 1.0 / 2.4) - 0.055;
}

OklabColor toOklab(const QColor &color)
{
    const qreal red = srgbToLinear(color.redF());
    const qreal green = srgbToLinear(color.greenF());
    const qreal blue = srgbToLinear(color.blueF());

    const qreal l = std::cbrt(0.4122214708 * red
                              + 0.5363325363 * green + 0.0514459929 * blue);
    const qreal m = std::cbrt(0.2119034982 * red
                              + 0.6806995451 * green + 0.1073969566 * blue);
    const qreal s = std::cbrt(0.0883024619 * red
                              + 0.2817188376 * green + 0.6299787005 * blue);
    return {
        0.2104542553 * l + 0.7936177850 * m - 0.0040720468 * s,
        1.9779984951 * l - 2.4285922050 * m + 0.4505937099 * s,
        0.0259040371 * l + 0.7827717662 * m - 0.8086757660 * s
    };
}

QColor fromOklab(const OklabColor &color, qreal alpha)
{
    const qreal l = color.lightness + 0.3963377774 * color.a
        + 0.2158037573 * color.b;
    const qreal m = color.lightness - 0.1055613458 * color.a
        - 0.0638541728 * color.b;
    const qreal s = color.lightness - 0.0894841775 * color.a
        - 1.2914855480 * color.b;

    const qreal l3 = l * l * l;
    const qreal m3 = m * m * m;
    const qreal s3 = s * s * s;
    const qreal red = 4.0767416621 * l3 - 3.3077115913 * m3
        + 0.2309699292 * s3;
    const qreal green = -1.2684380046 * l3 + 2.6097574011 * m3
        - 0.3413193965 * s3;
    const qreal blue = -0.0041960863 * l3 - 0.7034186147 * m3
        + 1.7076147010 * s3;

    return QColor::fromRgbF(linearToSrgb(red), linearToSrgb(green),
                            linearToSrgb(blue),
                            qBound(qreal(0.0), alpha, qreal(1.0)));
}

qreal pressureResponse(qreal pressure, PressureCurve curve)
{
    const qreal value = qBound(qreal(0.0), pressure, qreal(1.0));
    switch (curve) {
    case PressureCurve::Sensitive:
        return qSqrt(value);
    case PressureCurve::Firm:
        return value * value;
    case PressureCurve::S:
        return value * value * (3.0 - 2.0 * value);
    case PressureCurve::Linear:
    default:
        return value;
    }
}

BrushSettings normalizedBrushSettings(const BrushSettings &source)
{
    BrushSettings settings = source;
    settings.size = std::isfinite(source.size)
        ? qBound(qreal(1.0), source.size, qreal(500.0)) : qreal(12.0);
    settings.opacity = std::isfinite(source.opacity)
        ? qBound(qreal(0.0), source.opacity, qreal(1.0)) : qreal(1.0);
    settings.hardness = std::isfinite(source.hardness)
        ? qBound(qreal(0.0), source.hardness, qreal(1.0)) : qreal(0.8);
    settings.spacing = std::isfinite(source.spacing)
        ? qBound(qreal(5.0), source.spacing, qreal(300.0)) : qreal(8.0);
    settings.scatterAmount = std::isfinite(source.scatterAmount)
        ? qBound(qreal(0.0), source.scatterAmount, qreal(100.0)) : qreal(0.0);
    settings.sizeVariation = std::isfinite(source.sizeVariation)
        ? qBound(qreal(0.0), source.sizeVariation, qreal(100.0)) : qreal(0.0);
    settings.rotationVariation = std::isfinite(source.rotationVariation)
        ? qBound(qreal(0.0), source.rotationVariation, qreal(180.0)) : qreal(0.0);
    settings.hueVariation = std::isfinite(source.hueVariation)
        ? qBound(qreal(0.0), source.hueVariation, qreal(180.0)) : qreal(0.0);
    settings.saturationVariation = std::isfinite(source.saturationVariation)
        ? qBound(qreal(0.0), source.saturationVariation, qreal(100.0)) : qreal(0.0);
    settings.valueVariation = std::isfinite(source.valueVariation)
        ? qBound(qreal(0.0), source.valueVariation, qreal(100.0)) : qreal(0.0);
    settings.colorPickup = std::isfinite(source.colorPickup)
        ? qBound(qreal(0.0), source.colorPickup, qreal(100.0)) : qreal(0.0);
    settings.wetMix = std::isfinite(source.wetMix)
        ? qBound(qreal(0.0), source.wetMix, qreal(100.0)) : qreal(0.0);
    settings.pressureSizeMinimum = std::isfinite(source.pressureSizeMinimum)
        ? qBound(qreal(0.0), source.pressureSizeMinimum, qreal(100.0)) : qreal(5.0);
    settings.pressureOpacityMinimum = std::isfinite(source.pressureOpacityMinimum)
        ? qBound(qreal(0.0), source.pressureOpacityMinimum, qreal(100.0)) : qreal(0.0);
    settings.pressureHardnessMinimum = std::isfinite(source.pressureHardnessMinimum)
        ? qBound(qreal(0.0), source.pressureHardnessMinimum, qreal(100.0)) : qreal(0.0);
    settings.fadeStart = std::isfinite(source.fadeStart)
        ? qBound(qreal(0.0), source.fadeStart, qreal(500.0)) : qreal(0.0);
    settings.fadeEnd = std::isfinite(source.fadeEnd)
        ? qBound(qreal(0.0), source.fadeEnd, qreal(500.0)) : qreal(0.0);
    settings.stabilizer = std::isfinite(source.stabilizer)
        ? qBound(qreal(0.0), source.stabilizer, qreal(0.95)) : qreal(0.2);
    settings.constantStabilizer = std::isfinite(source.constantStabilizer)
        ? qBound(qreal(0.0), source.constantStabilizer, qreal(100.0)) : qreal(0.0);
    settings.fastStabilizer = std::isfinite(source.fastStabilizer)
        ? qBound(qreal(0.0), source.fastStabilizer, qreal(100.0)) : qreal(0.0);
    settings.scatterCount = qBound(1, source.scatterCount, 16);
    settings.textureIntensity = std::isfinite(source.textureIntensity)
        ? qBound(qreal(0.0), source.textureIntensity, qreal(100.0)) : qreal(0.0);
    settings.textureScale = std::isfinite(source.textureScale)
        ? qBound(qreal(25.0), source.textureScale, qreal(400.0)) : qreal(100.0);
    const int texturePattern = static_cast<int>(source.texturePattern);
    if (texturePattern < static_cast<int>(BrushTexturePattern::None)
        || texturePattern > static_cast<int>(BrushTexturePattern::Dots)) {
        settings.texturePattern = BrushTexturePattern::None;
    }
    settings.tipRotation = std::isfinite(source.tipRotation)
        ? qBound(qreal(0.0), source.tipRotation, qreal(359.0)) : qreal(0.0);

    if (!source.customTip.isNull()
        && (source.customTip.width() > 256 || source.customTip.height() > 256
            || source.customTip.width() * source.customTip.height() > 65536)) {
        settings.customTip = QImage();
    }
    settings.customTexture = normalizeBrushTextureImage(source.customTexture);
    settings.pressureSizeCurve = normalizeBrushPressureCurve(source.pressureSizeCurve);
    settings.pressureOpacityCurve = normalizeBrushPressureCurve(source.pressureOpacityCurve);

    const int shape = static_cast<int>(source.tipShape);
    if (shape < static_cast<int>(BrushTipShape::Round)
        || shape > static_cast<int>(BrushTipShape::Diamond)) {
        settings.tipShape = BrushTipShape::Round;
    }
    const int pressureCurve = static_cast<int>(source.pressureCurve);
    if (pressureCurve < static_cast<int>(PressureCurve::Linear)
        || pressureCurve > static_cast<int>(PressureCurve::S)) {
        settings.pressureCurve = PressureCurve::Linear;
    }
    return settings;
}

} // namespace

QVector<QPointF> normalizeBrushPressureCurve(const QVector<QPointF> &source)
{
    if (source.isEmpty())
        return {};

    QVector<QPointF> points;
    points.reserve(qMin(16, source.size()));
    for (const QPointF &point : source) {
        if (!std::isfinite(point.x()) || !std::isfinite(point.y()))
            continue;
        points.append(QPointF(qBound(qreal(0.0), point.x(), qreal(255.0)),
                              qBound(qreal(0.0), point.y(), qreal(255.0))));
    }
    std::sort(points.begin(), points.end(),
              [](const QPointF &a, const QPointF &b) { return a.x() < b.x(); });

    QVector<QPointF> unique;
    unique.reserve(points.size() + 2);
    for (const QPointF &point : points) {
        if (!unique.isEmpty() && point.x() - unique.constLast().x() < 5.0)
            unique.last().setY(point.y());
        else
            unique.append(point);
    }
    if (unique.size() < 2)
        return {};
    if (unique.first().x() > 0.0)
        unique.prepend(QPointF(0.0, 0.0));
    else
        unique.first().setX(0.0);
    if (unique.last().x() < 255.0)
        unique.append(QPointF(255.0, 255.0));
    else
        unique.last().setX(255.0);
    while (unique.size() > 16)
        unique.removeAt(unique.size() - 2);
    return unique;
}

qreal brushPressureResponse(qreal pressure, PressureCurve fallback,
                            const QVector<QPointF> &customCurve)
{
    const qreal value = std::isfinite(pressure)
        ? qBound(qreal(0.0), pressure, qreal(1.0)) : qreal(1.0);
    if (customCurve.size() < 2)
        return pressureResponse(value, fallback);

    const qreal x = value * 255.0;
    if (x <= customCurve.first().x())
        return qBound(qreal(0.0), customCurve.first().y() / 255.0, qreal(1.0));
    if (x >= customCurve.last().x())
        return qBound(qreal(0.0), customCurve.last().y() / 255.0, qreal(1.0));

    for (int i = 1; i < customCurve.size(); ++i) {
        const QPointF &right = customCurve.at(i);
        if (x > right.x())
            continue;
        const QPointF &left = customCurve.at(i - 1);
        const qreal span = qMax(qreal(1e-6), right.x() - left.x());
        const qreal t = qBound(qreal(0.0), (x - left.x()) / span, qreal(1.0));
        const qreal y = left.y() + (right.y() - left.y()) * t;
        return qBound(qreal(0.0), y / 255.0, qreal(1.0));
    }
    return value;
}

QColor blendWetColorsPerceptually(const QColor &first, const QColor &second,
                                  qreal amount)
{
    if (!first.isValid())
        return second;
    if (!second.isValid())
        return first;

    const qreal t = std::isfinite(amount)
        ? qBound(qreal(0.0), amount, qreal(1.0)) : qreal(0.0);
    if (t <= 0.0)
        return first;
    if (t >= 1.0)
        return second;

    const OklabColor from = toOklab(first);
    const OklabColor to = toOklab(second);
    const OklabColor mixed{
        from.lightness + (to.lightness - from.lightness) * t,
        from.a + (to.a - from.a) * t,
        from.b + (to.b - from.b) * t
    };
    const qreal alpha = first.alphaF()
        + (second.alphaF() - first.alphaF()) * t;
    return fromOklab(mixed, alpha);
}

qreal strokeStabilizerAlpha(qreal legacyAmount, qreal constantCorrection,
                            qreal fastCorrection, qreal speedPixelsPerMs)
{
    const qreal legacy = std::isfinite(legacyAmount)
        ? qBound(qreal(0.0), legacyAmount, qreal(0.95)) : qreal(0.2);
    const qreal constant = std::isfinite(constantCorrection)
        ? qBound(qreal(0.0), constantCorrection, qreal(100.0)) / 100.0 : qreal(0.0);
    const qreal fast = std::isfinite(fastCorrection)
        ? qBound(qreal(0.0), fastCorrection, qreal(100.0)) / 100.0 : qreal(0.0);
    const qreal speed = std::isfinite(speedPixelsPerMs)
        ? qMax(qreal(0.0), speedPixelsPerMs) : qreal(0.0);
    // A correção rápida cresce suavemente entre 0,2 e 1,5 px/ms.
    const qreal speedFactor = qBound(qreal(0.0), (speed - 0.2) / 1.3, qreal(1.0));
    const qreal constantStrength = constant * 0.78;
    const qreal fastStrength = fast * speedFactor * 0.78;
    const qreal combined = 1.0 - (1.0 - constantStrength) * (1.0 - fastStrength);
    return qBound(qreal(0.02), (1.0 - legacy) * (1.0 - combined), qreal(1.0));
}

qreal timeAdjustedStrokeStabilizerAlpha(qreal alphaAt60Hz, qreal elapsedMs)
{
    if (!std::isfinite(alphaAt60Hz) || !std::isfinite(elapsedMs) || elapsedMs <= 0.0)
        return 0.0;

    const qreal referenceAlpha = qBound(qreal(0.0), alphaAt60Hz, qreal(1.0));
    if (referenceAlpha >= 1.0)
        return 1.0;

    // A resposta base é definida para 60 eventos por segundo. Reescalar a
    // parte restante do filtro por potência mantém a mesma resposta temporal
    // quando o tablet envia mais ou menos eventos no mesmo intervalo.
    constexpr qreal ReferenceFrameMs = 1000.0 / 60.0;
    const qreal elapsed = qBound(qreal(0.0), elapsedMs, qreal(250.0));
    const qreal remaining = std::pow(1.0 - referenceAlpha,
                                     elapsed / ReferenceFrameMs);
    return qBound(qreal(0.0), 1.0 - remaining, qreal(1.0));
}

qreal smoothStrokePressure(qreal previousPressure, qreal inputPressure,
                           qreal alphaAt60Hz, qreal elapsedMs)
{
    const qreal previous = std::isfinite(previousPressure)
        ? qBound(qreal(0.0), previousPressure, qreal(1.0)) : qreal(1.0);
    const qreal current = std::isfinite(inputPressure)
        ? qBound(qreal(0.0), inputPressure, qreal(1.0)) : previous;
    const qreal alpha = timeAdjustedStrokeStabilizerAlpha(alphaAt60Hz, elapsedMs);
    return previous + (current - previous) * alpha;
}

qreal smoothStrokeAngle(qreal previousAngle, qreal inputAngle,
                        qreal alphaAt60Hz, qreal elapsedMs)
{
    const qreal previous = std::isfinite(previousAngle) ? previousAngle
        : (std::isfinite(inputAngle) ? inputAngle : qreal(0.0));
    const qreal current = std::isfinite(inputAngle) ? inputAngle : previous;
    const qreal alpha = timeAdjustedStrokeStabilizerAlpha(alphaAt60Hz, elapsedMs);

    qreal delta = std::fmod(current - previous, qreal(360.0));
    if (delta > 180.0)
        delta -= 360.0;
    else if (delta < -180.0)
        delta += 360.0;
    return previous + delta * alpha;
}

QPointF predictStrokePoint(const QPointF &previous, const QPointF &current,
                           qreal elapsedMs, qreal horizonMs, qreal maxDistance)
{
    if (!std::isfinite(elapsedMs) || !std::isfinite(horizonMs)
        || !std::isfinite(maxDistance) || elapsedMs <= 0.0
        || horizonMs <= 0.0 || maxDistance <= 0.0) {
        return current;
    }

    const QPointF movement = current - previous;
    const qreal distance = std::hypot(movement.x(), movement.y());
    if (!std::isfinite(distance) || distance <= 0.001)
        return current;

    const qreal factor = qBound(qreal(0.0), horizonMs / elapsedMs, qreal(3.0));
    QPointF projected = movement * factor;
    const qreal projectedLength = std::hypot(projected.x(), projected.y());
    if (!std::isfinite(projectedLength) || projectedLength <= 0.001)
        return current;
    if (projectedLength > maxDistance)
        projected *= maxDistance / projectedLength;
    return current + projected;
}

QVector<QPointF> symmetryPoints(const QPointF &point, const QSize &canvas, const BrushSettings &settings)
{
    QVector<QPointF> points{point};
    auto add = [&points](const QPointF &p) {
        for (const QPointF &q : points)
            if (qAbs(q.x() - p.x()) < 0.001 && qAbs(q.y() - p.y()) < 0.001)
                return;
        points.append(p);
    };

    const qreal centerX = std::isfinite(settings.symmetryCenter.x())
        ? qBound(qreal(0.0), settings.symmetryCenter.x(), qreal(1.0)) : qreal(0.5);
    const qreal centerY = std::isfinite(settings.symmetryCenter.y())
        ? qBound(qreal(0.0), settings.symmetryCenter.y(), qreal(1.0)) : qreal(0.5);
    const QPointF center(canvas.width() * centerX, canvas.height() * centerY);
    const qreal axisAngle = std::isfinite(settings.symmetryAngle)
        ? settings.symmetryAngle : qreal(0.0);

    auto reflectAcross = [&center](const QPointF &value, qreal degrees) {
        const qreal radians = qDegreesToRadians(degrees);
        const QPointF axis(std::cos(radians), std::sin(radians));
        const QPointF delta = value - center;
        return center + axis * (2.0 * QPointF::dotProduct(delta, axis)) - delta;
    };

    if (settings.mirror)
        add(reflectAcross(point, axisAngle + 90.0));
    if (settings.mirrorVertical) {
        const QVector<QPointF> current = points;
        for (const QPointF &p : current)
            add(reflectAcross(p, axisAngle));
    }

    const int radial = qBound(1, settings.radial, 32);
    if (radial > 1) {
        const QVector<QPointF> current = points;
        for (int i = 1; i < radial; ++i) {
            QTransform turn;
            turn.rotate(360.0 * i / radial);
            for (const QPointF &p : current)
                add(center + turn.map(p - center));
        }
    }

    if ((settings.tileX || settings.tileY) && canvas.width() > 0 && canvas.height() > 0) {
        // Cópias deslocadas por uma tela inteira; só as que ainda tocam a tela valem a pena.
        const qreal reach = qMax(qreal(1.0), settings.size) * 1.5 + 2.0;
        const QRectF area = QRectF(QPointF(0, 0), QSizeF(canvas)).adjusted(-reach, -reach, reach, reach);
        const QVector<QPointF> current = points;
        for (const QPointF &p : current) {
            for (int dy = settings.tileY ? -1 : 0; dy <= (settings.tileY ? 1 : 0); ++dy) {
                for (int dx = settings.tileX ? -1 : 0; dx <= (settings.tileX ? 1 : 0); ++dx) {
                    if (dx == 0 && dy == 0)
                        continue;
                    const QPointF shifted = p + QPointF(dx * canvas.width(), dy * canvas.height());
                    if (area.contains(shifted))
                        add(shifted);
                }
            }
        }
    }
    return points;
}

QImage brushTextureMask(BrushTexturePattern pattern)
{
    if (pattern == BrushTexturePattern::None)
        return {};

    constexpr int TileSize = 32;
    QImage mask(TileSize, TileSize, QImage::Format_Grayscale8);
    if (mask.isNull())
        return {};
    mask.fill(255);

    for (int y = 0; y < TileSize; ++y) {
        uchar *row = mask.scanLine(y);
        for (int x = 0; x < TileSize; ++x) {
            quint32 noise = static_cast<quint32>(x)
                ^ (static_cast<quint32>(y) * 0x9e3779b9U);
            noise ^= noise >> 16;
            noise *= 0x7feb352dU;
            noise ^= noise >> 15;
            noise *= 0x846ca68bU;
            noise ^= noise >> 16;

            int value = 255;
            switch (pattern) {
            case BrushTexturePattern::Paper:
                value = 195 + static_cast<int>(noise % 61U);
                if (y % 8 == 4)
                    value = qMin(value, 190);
                break;
            case BrushTexturePattern::Canvas: {
                const bool warp = x % 8 == 0;
                const bool weft = y % 8 == 0;
                value = warp && weft ? 72 : (warp || weft ? 132 : 246);
                break;
            }
            case BrushTexturePattern::Grain:
                value = 82 + static_cast<int>(noise % 174U);
                break;
            case BrushTexturePattern::Dots: {
                const int dx = x % 8 - 4;
                const int dy = y % 8 - 4;
                value = dx * dx + dy * dy <= 2 ? 42 : 255;
                break;
            }
            case BrushTexturePattern::None:
            default:
                value = 255;
                break;
            }
            row[x] = static_cast<uchar>(value);
        }
    }
    return mask;
}

QImage scaleBrushTextureMask(const QImage &mask, qreal scalePercent)
{
    if (mask.isNull() || mask.width() > 1024 || mask.height() > 1024)
        return {};
    const qreal safeScale = std::isfinite(scalePercent)
        ? qBound(qreal(25.0), scalePercent, qreal(400.0)) : qreal(100.0);
    if (qAbs(safeScale - 100.0) < 0.001)
        return mask;

    const QSize targetSize(
        qBound(1, qRound(mask.width() * safeScale / 100.0), 1024),
        qBound(1, qRound(mask.height() * safeScale / 100.0), 1024));
    return mask.scaled(targetSize, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
        .convertToFormat(QImage::Format_Grayscale8);
}

QImage normalizeBrushTextureImage(const QImage &source)
{
    if (source.isNull() || source.width() > 256 || source.height() > 256
        || static_cast<qint64>(source.width()) * source.height() > 65536) {
        return {};
    }

    const QImage argb = source.convertToFormat(QImage::Format_ARGB32);
    QImage mask(argb.size(), QImage::Format_Grayscale8);
    if (argb.isNull() || mask.isNull())
        return {};

    for (int y = 0; y < argb.height(); ++y) {
        const QRgb *sourceRow = reinterpret_cast<const QRgb *>(argb.constScanLine(y));
        uchar *targetRow = mask.scanLine(y);
        for (int x = 0; x < argb.width(); ++x) {
            const QRgb pixel = sourceRow[x];
            const int luminance = (qRed(pixel) * 54 + qGreen(pixel) * 183
                                   + qBlue(pixel) * 19 + 128) / 256;
            targetRow[x] = static_cast<uchar>(
                (luminance * qAlpha(pixel) + 127) / 255);
        }
    }
    return mask;
}

QImage invertBrushTextureMask(const QImage &source)
{
    QImage mask = normalizeBrushTextureImage(source);
    if (mask.isNull())
        return {};

    for (int y = 0; y < mask.height(); ++y) {
        uchar *row = mask.scanLine(y);
        for (int x = 0; x < mask.width(); ++x)
            row[x] = static_cast<uchar>(255 - row[x]);
    }
    return mask;
}

QImage cropBrushTipTransparentMargins(const QImage &source)
{
    if (source.isNull() || source.width() > 2048 || source.height() > 2048
        || static_cast<qint64>(source.width()) * source.height() > 4194304) {
        return {};
    }

    const QImage argb = source.convertToFormat(QImage::Format_ARGB32);
    if (argb.isNull())
        return {};

    int left = argb.width();
    int top = argb.height();
    int right = -1;
    int bottom = -1;
    for (int y = 0; y < argb.height(); ++y) {
        const QRgb *row = reinterpret_cast<const QRgb *>(argb.constScanLine(y));
        for (int x = 0; x < argb.width(); ++x) {
            if (qAlpha(row[x]) == 0)
                continue;
            left = qMin(left, x);
            top = qMin(top, y);
            right = qMax(right, x);
            bottom = qMax(bottom, y);
        }
    }

    if (right < left || bottom < top)
        return {};

    QImage cropped = source.copy(QRect(QPoint(left, top), QPoint(right, bottom)));
    if (cropped.isNull())
        return {};
    if (cropped.width() > 256 || cropped.height() > 256) {
        cropped = cropped.scaled(QSize(256, 256), Qt::KeepAspectRatio,
                                 Qt::SmoothTransformation);
    }
    return cropped.convertToFormat(QImage::Format_ARGB32_Premultiplied);
}

QImage invertBrushTipAlphaMask(const QImage &source)
{
    if (source.isNull() || source.width() > 256 || source.height() > 256
        || static_cast<qint64>(source.width()) * source.height() > 65536) {
        return {};
    }

    const QImage argb = source.convertToFormat(QImage::Format_ARGB32);
    QImage inverted(argb.size(), QImage::Format_ARGB32_Premultiplied);
    if (argb.isNull() || inverted.isNull())
        return {};

    for (int y = 0; y < argb.height(); ++y) {
        const QRgb *src = reinterpret_cast<const QRgb *>(argb.constScanLine(y));
        QRgb *dst = reinterpret_cast<QRgb *>(inverted.scanLine(y));
        for (int x = 0; x < argb.width(); ++x) {
            const QRgb pixel = src[x];
            dst[x] = qPremultiply(qRgba(qRed(pixel), qGreen(pixel), qBlue(pixel),
                                         255 - qAlpha(pixel)));
        }
    }
    return inverted;
}

QPainterPath brushTipPath(BrushTipShape shape, qreal diameter)
{
    const qreal radius = qMax(0.5, diameter / 2.0);
    QPainterPath path;
    switch (shape) {
    case BrushTipShape::Square:
        path.addRect(QRectF(-radius, -radius, radius * 2, radius * 2));
        break;
    case BrushTipShape::Diamond:
        path.moveTo(0, -radius);
        path.lineTo(radius, 0);
        path.lineTo(0, radius);
        path.lineTo(-radius, 0);
        path.closeSubpath();
        break;
    case BrushTipShape::Round:
    default:
        path.addEllipse(QRectF(-radius, -radius, radius * 2, radius * 2));
        break;
    }
    return path;
}

QImage tintBrushTipImage(const QImage &alphaMask, const QColor &color)
{
    if (alphaMask.isNull() || alphaMask.width() > 256 || alphaMask.height() > 256
        || alphaMask.width() * alphaMask.height() > 65536) {
        return {};
    }

    const QImage source = alphaMask.convertToFormat(QImage::Format_ARGB32);
    QImage tinted(source.size(), QImage::Format_ARGB32_Premultiplied);
    if (tinted.isNull())
        return {};

    const int colorAlpha = color.alpha();
    for (int y = 0; y < source.height(); ++y) {
        const QRgb *src = reinterpret_cast<const QRgb *>(source.constScanLine(y));
        QRgb *dst = reinterpret_cast<QRgb *>(tinted.scanLine(y));
        for (int x = 0; x < source.width(); ++x) {
            const int alpha = qAlpha(src[x]) * colorAlpha / 255;
            dst[x] = qPremultiply(qRgba(color.red(), color.green(), color.blue(), alpha));
        }
    }
    return tinted;
}

namespace {

QRect brushTipAlphaBounds(const QImage &image)
{
    if (image.isNull())
        return {};

    int left = image.width();
    int top = image.height();
    int right = -1;
    int bottom = -1;
    for (int y = 0; y < image.height(); ++y) {
        const QRgb *row = reinterpret_cast<const QRgb *>(image.constScanLine(y));
        for (int x = 0; x < image.width(); ++x) {
            if (qAlpha(row[x]) == 0)
                continue;
            left = qMin(left, x);
            top = qMin(top, y);
            right = qMax(right, x);
            bottom = qMax(bottom, y);
        }
    }

    // Uma máscara vazia não pinta nada; usar a imagem completa evita passo nulo.
    return right < left || bottom < top
        ? image.rect() : QRect(QPoint(left, top), QPoint(right, bottom));
}

// Recolore a máscara já preparada em um buffer reutilizável, sem alocar uma
// nova imagem para cada carimbo quando a mistura de tinta muda de cor.
void tintBrushTipImageInto(const QImage &alphaSource, const QColor &color, QImage &target)
{
    if (alphaSource.isNull())
        return;
    if (target.size() != alphaSource.size()
        || target.format() != QImage::Format_ARGB32_Premultiplied) {
        target = QImage(alphaSource.size(), QImage::Format_ARGB32_Premultiplied);
    }
    if (target.isNull())
        return;

    const int colorAlpha = color.alpha();
    for (int y = 0; y < alphaSource.height(); ++y) {
        const QRgb *sourceRow = reinterpret_cast<const QRgb *>(
            alphaSource.constScanLine(y));
        QRgb *targetRow = reinterpret_cast<QRgb *>(target.scanLine(y));
        for (int x = 0; x < alphaSource.width(); ++x) {
            const int alpha = qAlpha(sourceRow[x]) * colorAlpha / 255;
            targetRow[x] = qPremultiply(qRgba(color.red(), color.green(),
                                               color.blue(), alpha));
        }
    }
}

} // namespace

Stroke::Stroke(const QSize &canvas, const BrushSettings &settings, const QColor &color,
               const QImage &pickupSource)
    : m_settings(normalizedBrushSettings(settings)),
      m_color(color),
      m_pickupSource(m_settings.colorPickup > 0.0 && !pickupSource.isNull()
          ? pickupSource.convertToFormat(QImage::Format_ARGB32_Premultiplied) : QImage()),
      m_buffer(Document::blankImage(canvas))
{
    m_color.setAlpha(255);
    if (m_settings.dynamics)
        m_settings.antialias = m_settings.dynamics->params[int(BrushParam::AntiAliasing)].base > 0.5;
    m_wetColor = m_color;
    m_customTip = tintBrushTipImage(m_settings.customTip, m_color);
    m_customTipAlphaBounds = brushTipAlphaBounds(m_customTip);
    if (m_settings.textureIntensity > 0.0) {
        const QImage sourceTexture = m_settings.customTexture.isNull()
            ? brushTextureMask(m_settings.texturePattern)
            : m_settings.customTexture;
        const int strength = qBound(0, qRound(m_settings.textureIntensity), 100);
        if (strength > 0) {
            m_textureAlphaMask = scaleBrushTextureMask(sourceTexture, m_settings.textureScale);
            for (int y = 0; y < m_textureAlphaMask.height(); ++y) {
                uchar *row = m_textureAlphaMask.scanLine(y);
                for (int x = 0; x < m_textureAlphaMask.width(); ++x) {
                    const int texture = row[x];
                    row[x] = static_cast<uchar>(
                        255 - ((255 - texture) * strength / 100));
                }
            }
        }
    }
}

QRect Stroke::addPoint(const QPointF &pos, qreal pressure,
                       qreal stylusRotation, qreal tiltAngle, qreal tiltMagnitude)
{
    if (m_finished)
        return {};

    // Eventos inválidos não podem contaminar a geometria ou a semente aleatória.
    if (!std::isfinite(pos.x()) || !std::isfinite(pos.y()))
        return {};

    // O rasterizador e os limites retornados pelo traço usam coordenadas
    // inteiras. Rejeita valores finitos fora de uma faixa representável antes
    // da quantização subpixel e das conversões internas do Qt.
    constexpr qreal MaxSafeCoordinate = qreal(std::numeric_limits<int>::max()) / 4.0;
    if (qAbs(pos.x()) > MaxSafeCoordinate || qAbs(pos.y()) > MaxSafeCoordinate)
        return {};

    // Alguns dispositivos enviam pressão não finita em eventos intermediários.
    // Nesse caso, mantém a última pressão válida em vez de criar um salto no pincel.
    pressure = std::isfinite(pressure)
        ? qBound(qreal(0.0), pressure, qreal(1.0))
        : (m_started ? m_lastPressure : qreal(1.0));
    stylusRotation = finiteAngle(stylusRotation);
    tiltAngle = finiteAngle(tiltAngle);
    tiltMagnitude = std::isfinite(tiltMagnitude)
        ? qBound(qreal(0.0), tiltMagnitude, qreal(1.0)) : qreal(0.0);
    // Reuse one painter for all stamps generated by this input event.
    // This removes repeated QPainter setup without reducing brush spacing or quality.
    QPainter strokePainter(&m_buffer);
    m_activePainter = strokePainter.isActive() ? &strokePainter : nullptr;
    if (m_settings.dynamics) {
        const QRect dynamicDirty = addPointDynamic(pos, pressure, tiltAngle, tiltMagnitude);
        m_activePainter = nullptr;
        m_bounds |= dynamicDirty;
        return dynamicDirty;
    }
    const bool taperEnabled = m_settings.fadeStart > 0.0 || m_settings.fadeEnd > 0.0;
    const auto spacingForPressure = [this](qreal value, qreal directionDegrees,
                                               qreal stylusRotation, qreal tiltAngle,
                                               qreal tiltMagnitude) {
        const qreal sizeScale = m_settings.pressureSize
            ? qMax(m_settings.pressureSizeMinimum / 100.0,
                   brushPressureResponse(value, m_settings.pressureCurve,
                                         m_settings.pressureSizeCurve))
            : qreal(1.0);
        const qreal diameter = qMax(qreal(1.0), m_settings.size * sizeScale);
        qreal footprintAlongPath = diameter;

        const qreal baseRotation = m_settings.tipRotation
            + (m_settings.rotationFollowsDirection ? directionDegrees : 0.0)
            + (m_settings.rotationFollowsStylus ? stylusRotation : 0.0);
        const qreal stampRotation = baseRotation
            + (m_settings.rotationFollowsTilt ? tiltAngle : 0.0);

        if (!m_customTip.isNull()) {
            // Pontas personalizadas podem ser muito mais largas em um eixo.
            // O passo acompanha a projeção real da imagem na direção do traço,
            // não apenas seu maior lado.
            const QRect tipBounds = m_customTipAlphaBounds.isEmpty()
                ? m_customTip.rect() : m_customTipAlphaBounds;
            const qreal scaleToSize = diameter
                / qMax(m_customTip.width(), m_customTip.height());
            const qreal width = tipBounds.width() * scaleToSize;
            const qreal height = tipBounds.height() * scaleToSize;
            const qreal angle = qDegreesToRadians(directionDegrees - stampRotation);
            footprintAlongPath = qAbs(qCos(angle)) * width
                + qAbs(qSin(angle)) * height;
        } else {
            const qreal shapeTilt = m_settings.tiltAffectsShape
                ? qBound(qreal(0.0), tiltMagnitude, qreal(1.0)) : qreal(0.0);
            const qreal flattening = 1.0 - shapeTilt
                * (1.0 - m_settings.tiltShapeMinimum / 100.0);
            const qreal shapeRotation = shapeTilt > 0.0
                ? baseRotation + tiltAngle + 90.0 : stampRotation;
            const qreal angle = qDegreesToRadians(directionDegrees - shapeRotation);
            const qreal alongX = qAbs(qCos(angle));
            const qreal alongY = qAbs(qSin(angle));

            switch (m_settings.tipShape) {
            case BrushTipShape::Square:
                footprintAlongPath = diameter * (alongX + flattening * alongY);
                break;
            case BrushTipShape::Diamond:
                footprintAlongPath = diameter * qMax(alongX, flattening * alongY);
                break;
            case BrushTipShape::Round:
            default:
                footprintAlongPath = diameter
                    * qSqrt(alongX * alongX
                            + flattening * flattening * alongY * alongY);
                break;
            }
        }

        return qMax(qreal(0.5),
                    footprintAlongPath * m_settings.spacing / 100.0);
    };
    QRect dirty;
    if (!m_started) {
        m_started = true;
        const quint32 xSeed = static_cast<quint32>(qRound64(pos.x() * 1024.0));
        const quint32 ySeed = static_cast<quint32>(qRound64(pos.y() * 1024.0));
        const quint32 sizeSeed = static_cast<quint32>(qRound64(m_settings.size * 4096.0));
        m_randomState = xSeed ^ (ySeed * 0x85ebca6bU)
            ^ (sizeSeed * 0xc2b2ae35U) ^ 0x9e3779b9U;
        if (m_randomState == 0)
            m_randomState = 0x9e3779b9U;
        m_randomSeed = m_randomState;
        if (taperEnabled)
            m_dabs.append({pos, pressure, 0.0, stylusRotation,
                           tiltAngle, tiltMagnitude, 0.0});
        const qreal startScale = m_settings.fadeStart > 0.0 ? qreal(0.1) : qreal(1.0);
        dirty = dab(pos, pressure, 0.0, stylusRotation, tiltAngle,
                    tiltMagnitude, startScale);
        m_nextDabSpacing = spacingForPressure(
            pressure, 0.0, stylusRotation, tiltAngle, tiltMagnitude);
    } else {
        // A distância entre carimbos acompanha o diâmetro real do pincel:
        // reduzir a pressão reduz também o passo, evitando falhas em linhas finas.
        const QPointF delta = pos - m_last;
        const qreal length = QLineF(m_last, pos).length();
        const qreal directionDegrees = length > 0.0001
            ? qRadiansToDegrees(std::atan2(delta.y(), delta.x())) : m_lastDirectionDegrees;
        // Uma queda abrupta de pressão pode reduzir o próximo espaçamento
        // abaixo da distância já acumulada. Nesse caso, o próximo carimbo deve
        // ficar no início do segmento atual, nunca retroceder antes de m_last.
        qreal at = qMax(qreal(0.0), m_nextDabSpacing - m_carry);
        qreal lastDabAt = -1.0;
        // Segmentos curtos podem acumular erro de ponto flutuante. Sem uma
        // tolerância proporcional à escala, um carimbo matematicamente situado
        // na extremidade pode ser ignorado apenas quando a entrada chega em
        // muitos eventos pequenos, tornando o traço dependente da taxa do tablet.
        const qreal segmentTolerance = std::numeric_limits<qreal>::epsilon()
            * qMax(qreal(1.0), qMax(length, qAbs(at))) * 32.0;
        while (at <= length + segmentTolerance) {
            const qreal dabAt = qMin(at, length);
            const qreal t = length > 0.0001 ? dabAt / length : 0.0;
            const QPointF dabPosition = m_last + delta * t;
            const qreal dabDistance = m_strokeLength + dabAt;
            const qreal dabPressure = m_lastPressure + (pressure - m_lastPressure) * t;
            const qreal dabStylusRotation =
                interpolateAngle(m_lastStylusRotation, stylusRotation, t);
            const qreal dabTiltAngle = interpolateAngle(m_lastTiltAngle, tiltAngle, t);
            const qreal dabTiltMagnitude =
                m_lastTiltMagnitude + (tiltMagnitude - m_lastTiltMagnitude) * t;
            if (taperEnabled) {
                m_dabs.append({dabPosition, dabPressure, directionDegrees,
                               dabStylusRotation, dabTiltAngle,
                               dabTiltMagnitude, dabDistance});
            }
            const qreal startLength = m_settings.size * m_settings.fadeStart / 100.0;
            const qreal startScale = startLength > 0.0
                ? qBound(qreal(0.1), dabDistance / startLength, qreal(1.0))
                : qreal(1.0);
            dirty |= dab(dabPosition, dabPressure, directionDegrees,
                         dabStylusRotation, dabTiltAngle, dabTiltMagnitude,
                         startScale);
            lastDabAt = dabAt;
            m_nextDabSpacing = spacingForPressure(
                dabPressure, directionDegrees, dabStylusRotation,
                dabTiltAngle, dabTiltMagnitude);
            at = dabAt + m_nextDabSpacing;
        }
        if (lastDabAt >= 0.0)
            m_carry = length - lastDabAt;
        else
            m_carry += length;
        m_strokeLength += length;
        if (length > 0.0001)
            m_lastDirectionDegrees = directionDegrees;
    }
    m_last = pos;
    m_lastPressure = pressure;
    m_lastStylusRotation = stylusRotation;
    m_lastTiltAngle = tiltAngle;
    m_lastTiltMagnitude = tiltMagnitude;
    m_activePainter = nullptr;
    m_bounds |= dirty;
    return dirty;
}

QRect Stroke::finish()
{
    if (m_finished)
        return {};
    m_finished = true;

    if (!m_started)
        return {};

    if (m_settings.dynamics)
        return {};

    if (m_settings.fadeStart <= 0.0 && m_settings.fadeEnd <= 0.0) {
        // Sem afunilamento, o espaçamento pode terminar entre dois carimbos.
        // Completa a ponta do traço no ponto real de soltura da caneta.
        if (m_strokeLength <= 0.5 || m_carry <= 0.01)
            return {};
        const QRect dirty = dab(m_last, m_lastPressure, m_lastDirectionDegrees,
                                m_lastStylusRotation, m_lastTiltAngle,
                                m_lastTiltMagnitude, 1.0);
        m_bounds |= dirty;
        return dirty;
    }

    // Garante um carimbo no ponto final, para que o afilamento alcance a ponta
    // mesmo quando o espaçamento não coincide com o último evento da caneta.
    if (m_strokeLength > 0.5
        && (m_dabs.isEmpty() || m_dabs.constLast().distance < m_strokeLength - 0.01)) {
        m_dabs.append({m_last, m_lastPressure, m_lastDirectionDegrees,
                       m_lastStylusRotation, m_lastTiltAngle,
                       m_lastTiltMagnitude, m_strokeLength});
    }

    m_buffer.fill(Qt::transparent);
    m_bounds = QRect();
    m_randomState = m_randomSeed;
    m_wetColor = m_color;
    m_wetColorStarted = false;
    QRect dirty;
    QPainter strokePainter(&m_buffer);
    m_activePainter = strokePainter.isActive() ? &strokePainter : nullptr;

    // Toques e cliques sem deslocamento continuam sendo pontos cheios.
    const bool hasUsableLength = m_strokeLength > 0.5;
    const qreal startLength = m_settings.size * m_settings.fadeStart / 100.0;
    const qreal endLength = m_settings.size * m_settings.fadeEnd / 100.0;
    for (const DabPoint &point : m_dabs) {
        qreal taperScale = 1.0;
        if (hasUsableLength && startLength > 0.0)
            taperScale = qMin(taperScale,
                qBound(qreal(0.1), point.distance / startLength, qreal(1.0)));
        if (hasUsableLength && endLength > 0.0)
            taperScale = qMin(taperScale,
                qBound(qreal(0.1),
                       (m_strokeLength - point.distance) / endLength, qreal(1.0)));
        dirty |= dab(point.position, point.pressure, point.directionDegrees,
                     point.stylusRotation, point.tiltAngle,
                     point.tiltMagnitude, taperScale);
    }
    m_activePainter = nullptr;
    m_bounds = dirty;
    m_dabs.clear();
    return dirty;
}

quint32 Stroke::nextRandom()
{
    // Xorshift32: deterministic and inexpensive; each Stroke owns its sequence.
    m_randomState ^= m_randomState << 13;
    m_randomState ^= m_randomState >> 17;
    m_randomState ^= m_randomState << 5;
    return m_randomState;
}

QRect Stroke::dab(const QPointF &pos, qreal pressure, qreal directionDegrees,
                  qreal stylusRotation, qreal tiltAngle, qreal tiltMagnitude,
                  qreal taperScale)
{
    // Uma mesma trajetória pode ser subdividida em eventos de tamanhos
    // diferentes. Canoniza os centros em uma grade subpixel para impedir que
    // resíduos de arredondamento alterem limites, textura ou cobertura raster.
    constexpr qreal SubpixelScale = 1024.0;
    const QPointF stablePosition(
        qRound64(pos.x() * SubpixelScale) / SubpixelScale,
        qRound64(pos.y() * SubpixelScale) / SubpixelScale);
    const qreal response = pressureResponse(pressure, m_settings.pressureCurve);
    const qreal baseHardness = m_settings.hardness;
    const qreal minimumHardness = qMin(
        baseHardness, m_settings.pressureHardnessMinimum / 100.0);
    const qreal effectiveHardness = m_override ? m_override->hardness
        : m_settings.pressureHardness
        ? minimumHardness + (baseHardness - minimumHardness) * response
        : baseHardness;
    const qreal minimumSizeScale = m_settings.pressureSizeMinimum / 100.0;
    const qreal sizeResponse = brushPressureResponse(
        pressure, m_settings.pressureCurve, m_settings.pressureSizeCurve);
    const qreal scale = m_settings.pressureSize
        ? qMax(minimumSizeScale, sizeResponse) : 1.0;
    qreal randomSizeScale = 1.0;
    if (m_settings.sizeVariation > 0.0) {
        const qreal random = nextRandom() / qreal(4294967295.0);
        randomSizeScale += (random * 2.0 - 1.0) * m_settings.sizeVariation / 100.0;
    }
    qreal randomRotation = 0.0;
    if (m_settings.rotationVariation > 0.0) {
        const qreal random = nextRandom() / qreal(4294967295.0);
        randomRotation = (random * 2.0 - 1.0) * m_settings.rotationVariation;
    }
    taperScale = qBound(qreal(0.1), taperScale, qreal(1.0));
    const qreal radius = m_override ? m_override->radius : qMax(0.5,
        m_settings.size * scale * randomSizeScale * taperScale / 2.0);
    const qreal extent = m_settings.tipShape == BrushTipShape::Round
        ? radius : radius * qSqrt(2.0);
    const qreal baseStampRotation = m_settings.tipRotation
        + (m_settings.rotationFollowsDirection ? directionDegrees : 0.0)
        + (m_settings.rotationFollowsStylus ? stylusRotation : 0.0)
        + randomRotation;
    const qreal stampRotation = baseStampRotation
        + (m_settings.rotationFollowsTilt ? tiltAngle : 0.0);
    const bool ellipse = m_override && m_override->ratio > 1.001;
    const qreal shapeTilt = ellipse ? qreal(1.0)
        : m_settings.tiltAffectsShape && m_customTip.isNull()
        ? qBound(qreal(0.0), tiltMagnitude, qreal(1.0)) : qreal(0.0);
    const qreal minimumTiltScale = m_settings.tiltShapeMinimum / 100.0;
    const qreal tiltFlattening = ellipse ? 1.0 / m_override->ratio
        : 1.0 - shapeTilt * (1.0 - minimumTiltScale);
    const qreal shapeRotation = ellipse ? m_override->angle
        : shapeTilt > 0.0
        ? baseStampRotation + tiltAngle + 90.0 : stampRotation;
    const qreal minimumOpacity = m_settings.pressureOpacityMinimum / 100.0;
    const qreal opacityResponse = brushPressureResponse(
        pressure, m_settings.pressureCurve, m_settings.pressureOpacityCurve);
    const qreal stampOpacity = m_override ? m_override->opacity
        : m_settings.pressureOpacity
        ? qMax(minimumOpacity, opacityResponse) : qreal(1.0);
    const bool textureEnabled = !m_textureAlphaMask.isNull();
    QColor stampColor = m_color;
    const QImage *stampCustomTip = &m_customTip;

    auto samplePickupColor = [&](const QPointF &center) {
        if (m_override || m_pickupSource.isNull() || m_settings.colorPickup <= 0.0)
            return QColor();

        const int sampleRadius = qBound(1, qRound(m_settings.size / 12.0), 8);
        const int centerX = qRound(center.x());
        const int centerY = qRound(center.y());
        const QRect sampleArea = QRect(centerX - sampleRadius, centerY - sampleRadius,
                                       sampleRadius * 2 + 1, sampleRadius * 2 + 1)
            & m_pickupSource.rect();
        if (sampleArea.isEmpty())
            return QColor();

        qint64 red = 0;
        qint64 green = 0;
        qint64 blue = 0;
        qint64 alpha = 0;
        // O buffer já está em ARGB32 premultiplicado: os canais RGB
        // já contêm o peso do alfa. Ler QRgb diretamente evita criar uma
        // QColor por pixel em cada carimbo de coleta de tinta.
        for (int y = sampleArea.top(); y <= sampleArea.bottom(); ++y) {
            const QRgb *line = reinterpret_cast<const QRgb *>(
                m_pickupSource.constScanLine(y));
            for (int x = sampleArea.left(); x <= sampleArea.right(); ++x) {
                const QRgb pixel = line[x];
                red += qint64(qRed(pixel)) * 255;
                green += qint64(qGreen(pixel)) * 255;
                blue += qint64(qBlue(pixel)) * 255;
                alpha += qAlpha(pixel);
            }
        }
        if (alpha <= 0)
            return QColor();

        const QColor sampled(
            int(red / alpha), int(green / alpha), int(blue / alpha));
        const qreal coverage = alpha
            / qreal(255 * sampleArea.width() * sampleArea.height());
        return blendOpaqueColors(m_color, sampled,
            (m_settings.colorPickup / 100.0) * coverage);
    };

    QPainter localPainter;
    QPainter &painter = m_activePainter ? *m_activePainter : localPainter;
    if (!m_activePainter && !painter.begin(&m_buffer))
        return {};
    painter.setRenderHint(QPainter::Antialiasing, m_settings.antialias);
    painter.setPen(Qt::NoPen);

    auto stampBounds = [&](const QPointF &center, const QImage &tipImage) {
        if (!tipImage.isNull()) {
            const qreal scaleToSize = (radius * 2.0)
                / qMax(tipImage.width(), tipImage.height());
            const qreal halfWidth = tipImage.width() * scaleToSize / 2.0;
            const qreal halfHeight = tipImage.height() * scaleToSize / 2.0;
            const qreal radians = qDegreesToRadians(stampRotation);
            const qreal extentX = qAbs(qCos(radians)) * halfWidth
                + qAbs(qSin(radians)) * halfHeight;
            const qreal extentY = qAbs(qSin(radians)) * halfWidth
                + qAbs(qCos(radians)) * halfHeight;
            return QRectF(center.x() - extentX, center.y() - extentY,
                          extentX * 2.0, extentY * 2.0)
                .toAlignedRect().adjusted(-1, -1, 1, 1) & m_buffer.rect();
        }
        return QRectF(center.x() - extent, center.y() - extent,
                      extent * 2.0, extent * 2.0)
            .toAlignedRect().adjusted(-1, -1, 1, 1) & m_buffer.rect();
    };

    auto renderStamp = [&](QPainter &target, const QPointF &center,
                           const QColor &color, const QImage &tipImage) {
        target.save();
        target.setOpacity(target.opacity() * stampOpacity);
        if (!tipImage.isNull()) {
            const qreal scaleToSize = (radius * 2.0)
                / qMax(tipImage.width(), tipImage.height());
            const qreal width = tipImage.width() * scaleToSize;
            const qreal height = tipImage.height() * scaleToSize;
            const qreal halfWidth = width / 2.0;
            const qreal halfHeight = height / 2.0;
            const qreal radians = qDegreesToRadians(stampRotation);

            target.save();
            target.translate(center);
            target.rotate(stampRotation);
            target.setRenderHint(QPainter::SmoothPixmapTransform, m_settings.antialias);
            target.drawImage(QRectF(-halfWidth, -halfHeight, width, height), tipImage);
            target.restore();

            const qreal extentX = qAbs(qCos(radians)) * halfWidth
                + qAbs(qSin(radians)) * halfHeight;
            const qreal extentY = qAbs(qSin(radians)) * halfWidth
                + qAbs(qCos(radians)) * halfHeight;
            const QRect bounds = QRectF(center.x() - extentX, center.y() - extentY,
                                         extentX * 2.0, extentY * 2.0)
                .toAlignedRect().adjusted(-1, -1, 1, 1) & m_buffer.rect();
            target.restore();
            return bounds;
        }

        QPainterPath path = brushTipPath(m_settings.tipShape, radius * 2.0);
        QTransform transform;
        transform.translate(center.x(), center.y());
        transform.rotate(shapeRotation);
        if (shapeTilt > 0.0)
            transform.scale(1.0, tiltFlattening);
        path = transform.map(path);

        if (!m_settings.antialias || effectiveHardness >= 0.99) {
            target.fillPath(path, color);
        } else {
            QRadialGradient gradient(center, extent);
            QColor transparent = color;
            transparent.setAlpha(0);
            gradient.setColorAt(0.0, color);
            gradient.setColorAt(effectiveHardness, color);
            gradient.setColorAt(1.0, transparent);
            target.fillPath(path, gradient);
        }

        const QRect bounds = QRectF(center.x() - extent, center.y() - extent,
                                    extent * 2, extent * 2)
            .toAlignedRect().adjusted(-1, -1, 1, 1) & m_buffer.rect();
        target.restore();
        return bounds;
    };

    auto paintAt = [&](const QPointF &center, const QColor &color,
                       const QImage &tipImage) {
        if (!textureEnabled)
            return renderStamp(painter, center, color, tipImage);

        const QRect area = stampBounds(center, tipImage);
        if (area.isEmpty())
            return QRect();

        const QRect stampRect(QPoint(0, 0), area.size());
        if (m_stampBuffer.width() < area.width()
            || m_stampBuffer.height() < area.height()) {
            const QSize requiredSize(qMax(m_stampBuffer.width(), area.width()),
                                     qMax(m_stampBuffer.height(), area.height()));
            m_stampBuffer = QImage(requiredSize, QImage::Format_ARGB32_Premultiplied);
            if (m_stampBuffer.isNull())
                return QRect();
        }

        {
            QPainter stampPainter(&m_stampBuffer);
            stampPainter.setCompositionMode(QPainter::CompositionMode_Source);
            stampPainter.fillRect(stampRect, Qt::transparent);
            stampPainter.setCompositionMode(QPainter::CompositionMode_SourceOver);
            stampPainter.setRenderHint(QPainter::Antialiasing, m_settings.antialias);
            stampPainter.setPen(Qt::NoPen);
            const QPointF localCenter = center - QPointF(area.topLeft());
            renderStamp(stampPainter, localCenter, color, tipImage);
        }

        const int maskWidth = m_textureAlphaMask.width();
        const int maskHeight = m_textureAlphaMask.height();
        int textureY = area.y() % maskHeight;
        for (int y = 0; y < stampRect.height(); ++y) {
            QRgb *pixels = reinterpret_cast<QRgb *>(m_stampBuffer.scanLine(y));
            const uchar *textureRow = m_textureAlphaMask.constScanLine(textureY);
            int textureX = area.x() % maskWidth;
            for (int x = 0; x < stampRect.width(); ++x) {
                const int alphaScale = textureRow[textureX];
                if (alphaScale == 0) {
                    pixels[x] = 0;
                } else if (alphaScale != 255) {
                    const QRgb pixel = pixels[x];
                    pixels[x] = qRgba(qRed(pixel) * alphaScale / 255,
                                      qGreen(pixel) * alphaScale / 255,
                                      qBlue(pixel) * alphaScale / 255,
                                      qAlpha(pixel) * alphaScale / 255);
                }
                if (++textureX == maskWidth)
                    textureX = 0;
            }
            if (++textureY == maskHeight)
                textureY = 0;
        }
        painter.drawImage(area.topLeft(), m_stampBuffer, stampRect);
        return area;
    };

    QRect dirty;
    const qreal maxScatter = m_settings.size * scale * taperScale
        * m_settings.scatterAmount / 100.0;
    constexpr qreal TwoPi = 6.28318530717958647692;
    const int stampCount = maxScatter > 0.0 ? m_settings.scatterCount : 1;
    // Evita construir um QVector e calcular reflexões para o caso comum:
    // um pincel sem espelhamento, repetição radial ou ladrilhamento.
    const bool usesSymmetry = m_settings.mirror || m_settings.mirrorVertical
        || m_settings.radial > 1 || m_settings.tileX || m_settings.tileY;
    for (int stamp = 0; stamp < stampCount; ++stamp) {
        QPointF center = stablePosition;
        if (stamp > 0 && maxScatter > 0.0) {
            const qreal angle = (nextRandom() / qreal(4294967295.0)) * TwoPi;
            const qreal distance = std::sqrt(nextRandom() / qreal(4294967295.0))
                * maxScatter;
            center += QPointF(std::cos(angle) * distance,
                              std::sin(angle) * distance);
        }

        stampColor = samplePickupColor(center);
        if (!stampColor.isValid())
            stampColor = m_color;
        if (m_wetColorStarted && m_settings.wetMix > 0.0)
            stampColor = blendWetColorsPerceptually(
                stampColor, m_wetColor, m_settings.wetMix / 100.0);
        if (m_override && m_override->color.isValid())
            stampColor = m_override->color;
        const bool varyColor = m_settings.hueVariation > 0.0
            || m_settings.saturationVariation > 0.0
            || m_settings.valueVariation > 0.0;
        if (varyColor) {
            int hue = stampColor.hsvHue();
            int saturation = stampColor.hsvSaturation();
            int value = stampColor.value();
            const int alpha = stampColor.alpha();
            if (hue < 0)
                hue = 0;
            auto randomSigned = [this] {
                return (nextRandom() / qreal(4294967295.0)) * 2.0 - 1.0;
            };
            if (m_settings.hueVariation > 0.0) {
                hue = (hue + qRound(randomSigned() * m_settings.hueVariation)) % 360;
                if (hue < 0)
                    hue += 360;
            }
            if (m_settings.saturationVariation > 0.0) {
                saturation = qBound(0, saturation + qRound(
                    randomSigned() * m_settings.saturationVariation * 255.0 / 100.0), 255);
            }
            if (m_settings.valueVariation > 0.0) {
                value = qBound(0, value + qRound(
                    randomSigned() * m_settings.valueVariation * 255.0 / 100.0), 255);
            }
            stampColor = QColor::fromHsv(hue, saturation, value, alpha);
        }

        m_wetColor = stampColor;
        m_wetColorStarted = true;
        stampCustomTip = &m_customTip;
        if (!m_customTip.isNull() && stampColor != m_color) {
            tintBrushTipImageInto(m_customTip, stampColor, m_tintedTipBuffer);
            if (!m_tintedTipBuffer.isNull())
                stampCustomTip = &m_tintedTipBuffer;
        }

        if (usesSymmetry) {
            for (const QPointF &copy : symmetryPoints(center, m_buffer.size(), m_settings))
                dirty |= paintAt(copy, stampColor, *stampCustomTip);
        } else {
            dirty |= paintAt(center, stampColor, *stampCustomTip);
        }
    }
    return dirty;
}
