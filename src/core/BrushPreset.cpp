#include "core/BrushPreset.h"

#include <QBuffer>
#include <QImageReader>
#include <QSettings>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

#include <algorithm>
#include <cmath>

namespace {
constexpr int MaxCustomPresets = 30;
constexpr int MaxCustomCategories = 20;
constexpr int MaxPresetNameLength = 32;
constexpr int MaxCategoryNameLength = 24;
constexpr auto PresetsKey = "brushPresets/custom";
constexpr auto CategoriesKey = "brushPresets/categories";

bool normalizeName(QString &name)
{
    name = name.trimmed();
    if (name.isEmpty() || name.size() > MaxPresetNameLength)
        return false;

    for (const QChar character : name) {
        if (character.isNull() || character.unicode() < 0x20
            || character.unicode() == 0x7f) {
            return false;
        }
    }
    return true;
}

bool sameName(const QString &left, const QString &right)
{
    return left.compare(right, Qt::CaseInsensitive) == 0;
}

bool normalizeCategoryName(QString &category)
{
    category = category.trimmed();
    if (category.isEmpty() || category.size() > MaxCategoryNameLength)
        return false;

    for (const QChar character : category) {
        if (character.isNull() || character.unicode() < 0x20
            || character.unicode() == 0x7f) {
            return false;
        }
    }
    return true;
}

QString normalizedCategory(const QString &category)
{
    QString result = category;
    return normalizeCategoryName(result) ? result : QStringLiteral("Personalizados");
}

BrushSettings normalizedSettings(const BrushSettings &source)
{
    BrushSettings result = source;
    result.size = std::isfinite(source.size)
        ? qBound(qreal(1.0), source.size, qreal(500.0)) : qreal(12.0);
    result.opacity = std::isfinite(source.opacity)
        ? qBound(qreal(0.0), source.opacity, qreal(1.0)) : qreal(1.0);
    result.hardness = std::isfinite(source.hardness)
        ? qBound(qreal(0.0), source.hardness, qreal(1.0)) : qreal(0.8);
    result.spacing = std::isfinite(source.spacing)
        ? qBound(qreal(5.0), source.spacing, qreal(300.0)) : qreal(8.0);
    result.scatterAmount = std::isfinite(source.scatterAmount)
        ? qBound(qreal(0.0), source.scatterAmount, qreal(100.0)) : qreal(0.0);
    result.sizeVariation = std::isfinite(source.sizeVariation)
        ? qBound(qreal(0.0), source.sizeVariation, qreal(100.0)) : qreal(0.0);
    result.rotationVariation = std::isfinite(source.rotationVariation)
        ? qBound(qreal(0.0), source.rotationVariation, qreal(180.0)) : qreal(0.0);
    result.hueVariation = std::isfinite(source.hueVariation)
        ? qBound(qreal(0.0), source.hueVariation, qreal(180.0)) : qreal(0.0);
    result.saturationVariation = std::isfinite(source.saturationVariation)
        ? qBound(qreal(0.0), source.saturationVariation, qreal(100.0)) : qreal(0.0);
    result.valueVariation = std::isfinite(source.valueVariation)
        ? qBound(qreal(0.0), source.valueVariation, qreal(100.0)) : qreal(0.0);
    result.colorPickup = std::isfinite(source.colorPickup)
        ? qBound(qreal(0.0), source.colorPickup, qreal(100.0)) : qreal(0.0);
    result.wetMix = std::isfinite(source.wetMix)
        ? qBound(qreal(0.0), source.wetMix, qreal(100.0)) : qreal(0.0);
    result.fadeStart = std::isfinite(source.fadeStart)
        ? qBound(qreal(0.0), source.fadeStart, qreal(500.0)) : qreal(0.0);
    result.fadeEnd = std::isfinite(source.fadeEnd)
        ? qBound(qreal(0.0), source.fadeEnd, qreal(500.0)) : qreal(0.0);
    result.stabilizer = std::isfinite(source.stabilizer)
        ? qBound(qreal(0.0), source.stabilizer, qreal(0.95)) : qreal(0.2);
    result.constantStabilizer = std::isfinite(source.constantStabilizer)
        ? qBound(qreal(0.0), source.constantStabilizer, qreal(100.0)) : qreal(0.0);
    result.fastStabilizer = std::isfinite(source.fastStabilizer)
        ? qBound(qreal(0.0), source.fastStabilizer, qreal(100.0)) : qreal(0.0);
    result.pressureSizeMinimum = std::isfinite(source.pressureSizeMinimum)
        ? qBound(qreal(0.0), source.pressureSizeMinimum, qreal(100.0)) : qreal(5.0);
    result.pressureOpacityMinimum = std::isfinite(source.pressureOpacityMinimum)
        ? qBound(qreal(0.0), source.pressureOpacityMinimum, qreal(100.0)) : qreal(0.0);
    result.pressureHardnessMinimum = std::isfinite(source.pressureHardnessMinimum)
        ? qBound(qreal(0.0), source.pressureHardnessMinimum, qreal(100.0)) : qreal(0.0);
    result.tiltShapeMinimum = std::isfinite(source.tiltShapeMinimum)
        ? qBound(qreal(10.0), source.tiltShapeMinimum, qreal(100.0)) : qreal(35.0);
    result.scatterCount = qBound(1, source.scatterCount, 16);
    result.textureIntensity = std::isfinite(source.textureIntensity)
        ? qBound(qreal(0.0), source.textureIntensity, qreal(100.0)) : qreal(0.0);
    result.textureScale = std::isfinite(source.textureScale)
        ? qBound(qreal(25.0), source.textureScale, qreal(400.0)) : qreal(100.0);
    const int texturePattern = static_cast<int>(source.texturePattern);
    if (texturePattern < static_cast<int>(BrushTexturePattern::None)
        || texturePattern > static_cast<int>(BrushTexturePattern::Dots)) {
        result.texturePattern = BrushTexturePattern::None;
    }
    result.tipRotation = std::isfinite(source.tipRotation)
        ? qBound(qreal(0.0), source.tipRotation, qreal(359.0)) : qreal(0.0);
    const int shape = static_cast<int>(source.tipShape);
    if (shape < static_cast<int>(BrushTipShape::Round)
        || shape > static_cast<int>(BrushTipShape::Diamond)) {
        result.tipShape = BrushTipShape::Round;
    }
    const int pressureCurve = static_cast<int>(source.pressureCurve);
    if (pressureCurve < static_cast<int>(PressureCurve::Linear)
        || pressureCurve > static_cast<int>(PressureCurve::S)) {
        result.pressureCurve = PressureCurve::Linear;
    }
    if (!source.customTip.isNull()
        && source.customTip.width() <= 256 && source.customTip.height() <= 256
        && source.customTip.width() * source.customTip.height() <= 65536) {
        result.customTip = source.customTip.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    } else {
        result.customTip = QImage();
    }
    result.customTexture = normalizeBrushTextureImage(source.customTexture);
    result.pressureSizeCurve = normalizeBrushPressureCurve(source.pressureSizeCurve);
    result.pressureOpacityCurve = normalizeBrushPressureCurve(source.pressureOpacityCurve);
    return result;
}

QVariantList pressureCurveToVariantList(const QVector<QPointF> &curve)
{
    QVariantList points;
    for (const QPointF &point : curve) {
        points.append(QVariantMap{
            {QStringLiteral("x"), point.x()},
            {QStringLiteral("y"), point.y()}
        });
    }
    return points;
}

QVector<QPointF> pressureCurveFromVariantList(const QVariantList &stored)
{
    QVector<QPointF> points;
    for (const QVariant &entry : stored) {
        const QVariantMap point = entry.toMap();
        if (!point.contains(QStringLiteral("x")) || !point.contains(QStringLiteral("y")))
            continue;
        points.append(QPointF(point.value(QStringLiteral("x")).toDouble(),
                              point.value(QStringLiteral("y")).toDouble()));
    }
    return normalizeBrushPressureCurve(points);
}

QVariantMap toVariantMap(const QString &name, const BrushSettings &source,
                         const QString &category)
{
    const BrushSettings settings = normalizedSettings(source);
    QByteArray customTipData;
    if (!settings.customTip.isNull()) {
        QBuffer buffer(&customTipData);
        if (buffer.open(QIODevice::WriteOnly))
            settings.customTip.save(&buffer, "PNG");
    }
    QByteArray customTextureData;
    if (!settings.customTexture.isNull()) {
        QBuffer buffer(&customTextureData);
        if (buffer.open(QIODevice::WriteOnly))
            settings.customTexture.save(&buffer, "PNG");
    }
    return {
        {QStringLiteral("name"), name},
        {QStringLiteral("category"), normalizedCategory(category)},
        {QStringLiteral("size"), settings.size},
        {QStringLiteral("opacity"), settings.opacity},
        {QStringLiteral("hardness"), settings.hardness},
        {QStringLiteral("spacing"), settings.spacing},
        {QStringLiteral("scatterAmount"), settings.scatterAmount},
        {QStringLiteral("sizeVariation"), settings.sizeVariation},
        {QStringLiteral("rotationVariation"), settings.rotationVariation},
        {QStringLiteral("hueVariation"), settings.hueVariation},
        {QStringLiteral("saturationVariation"), settings.saturationVariation},
        {QStringLiteral("valueVariation"), settings.valueVariation},
        {QStringLiteral("colorPickup"), settings.colorPickup},
        {QStringLiteral("colorPickupVisibleLayers"), settings.colorPickupVisibleLayers},
        {QStringLiteral("wetMix"), settings.wetMix},
        {QStringLiteral("fadeStart"), settings.fadeStart},
        {QStringLiteral("fadeEnd"), settings.fadeEnd},
        {QStringLiteral("stabilizer"), settings.stabilizer},
        {QStringLiteral("constantStabilizer"), settings.constantStabilizer},
        {QStringLiteral("fastStabilizer"), settings.fastStabilizer},
        {QStringLiteral("disableStrokePrediction"), settings.disableStrokePrediction},
        {QStringLiteral("scatterCount"), settings.scatterCount},
        {QStringLiteral("texturePattern"), static_cast<int>(settings.texturePattern)},
        {QStringLiteral("textureIntensity"), settings.textureIntensity},
        {QStringLiteral("textureScale"), settings.textureScale},
        {QStringLiteral("tipRotation"), settings.tipRotation},
        {QStringLiteral("tipShape"), static_cast<int>(settings.tipShape)},
        {QStringLiteral("customTipPng"), customTipData},
        {QStringLiteral("customTexturePng"), customTextureData},
        {QStringLiteral("pressureSize"), settings.pressureSize},
        {QStringLiteral("pressureOpacity"), settings.pressureOpacity},
        {QStringLiteral("pressureHardness"), settings.pressureHardness},
        {QStringLiteral("pressureSizeMinimum"), settings.pressureSizeMinimum},
        {QStringLiteral("pressureOpacityMinimum"), settings.pressureOpacityMinimum},
        {QStringLiteral("pressureHardnessMinimum"), settings.pressureHardnessMinimum},
        {QStringLiteral("tiltAffectsShape"), settings.tiltAffectsShape},
        {QStringLiteral("tiltShapeMinimum"), settings.tiltShapeMinimum},
        {QStringLiteral("pressureCurve"), static_cast<int>(settings.pressureCurve)},
        {QStringLiteral("pressureSizeCurve"),
         pressureCurveToVariantList(settings.pressureSizeCurve)},
        {QStringLiteral("pressureOpacityCurve"),
         pressureCurveToVariantList(settings.pressureOpacityCurve)},
        {QStringLiteral("rotationFollowsStylus"), settings.rotationFollowsStylus},
        {QStringLiteral("rotationFollowsTilt"), settings.rotationFollowsTilt},
        {QStringLiteral("rotationFollowsDirection"), settings.rotationFollowsDirection},
        {QStringLiteral("antialias"), settings.antialias},
        {QStringLiteral("mirror"), settings.mirror},
        {QStringLiteral("dynamics"), settings.dynamics ? settings.dynamics->toText() : QString()}
    };
}

BrushPreset fromVariantMap(const QVariantMap &map)
{
    BrushSettings settings;
    settings.size = map.value(QStringLiteral("size"), 12.0).toDouble();
    settings.opacity = map.value(QStringLiteral("opacity"), 1.0).toDouble();
    settings.hardness = map.value(QStringLiteral("hardness"), 0.8).toDouble();
    settings.spacing = map.value(QStringLiteral("spacing"), 8.0).toDouble();
    settings.scatterAmount = map.value(QStringLiteral("scatterAmount"), 0.0).toDouble();
    settings.sizeVariation = map.value(QStringLiteral("sizeVariation"), 0.0).toDouble();
    settings.rotationVariation = map.value(QStringLiteral("rotationVariation"), 0.0).toDouble();
    settings.hueVariation = map.value(QStringLiteral("hueVariation"), 0.0).toDouble();
    settings.saturationVariation = map.value(QStringLiteral("saturationVariation"), 0.0).toDouble();
    settings.valueVariation = map.value(QStringLiteral("valueVariation"), 0.0).toDouble();
    settings.colorPickup = map.value(QStringLiteral("colorPickup"), 0.0).toDouble();
    {
        const QString dynamicsText = map.value(QStringLiteral("dynamics")).toString();
        if (!dynamicsText.isEmpty())
            settings.dynamics = BrushDynamics::fromText(dynamicsText);
    }
    settings.colorPickupVisibleLayers = map.value(
        QStringLiteral("colorPickupVisibleLayers"), false).toBool();
    settings.wetMix = map.value(QStringLiteral("wetMix"), 0.0).toDouble();
    settings.fadeStart = map.value(QStringLiteral("fadeStart"), 0.0).toDouble();
    settings.fadeEnd = map.value(QStringLiteral("fadeEnd"), 0.0).toDouble();
    settings.stabilizer = map.value(QStringLiteral("stabilizer"), 0.2).toDouble();
    settings.constantStabilizer = map.value(QStringLiteral("constantStabilizer"), 0.0).toDouble();
    settings.fastStabilizer = map.value(QStringLiteral("fastStabilizer"), 0.0).toDouble();
    settings.disableStrokePrediction =
        map.value(QStringLiteral("disableStrokePrediction"), false).toBool();
    settings.scatterCount = map.value(QStringLiteral("scatterCount"), 1).toInt();
    const int texturePattern = map.value(QStringLiteral("texturePattern"), 0).toInt();
    settings.texturePattern = texturePattern >= 0 && texturePattern <= 4
        ? static_cast<BrushTexturePattern>(texturePattern) : BrushTexturePattern::None;
    settings.textureIntensity = map.value(QStringLiteral("textureIntensity"), 0.0).toDouble();
    settings.textureScale = map.value(QStringLiteral("textureScale"), 100.0).toDouble();
    settings.tipRotation = map.value(QStringLiteral("tipRotation"), 0.0).toDouble();
    const int shape = map.value(QStringLiteral("tipShape"), 0).toInt();
    settings.tipShape = shape >= 0 && shape <= 2
        ? static_cast<BrushTipShape>(shape) : BrushTipShape::Round;
    const QByteArray customTipData = map.value(QStringLiteral("customTipPng")).toByteArray();
    if (!customTipData.isEmpty()) {
        const QImage image = QImage::fromData(customTipData, "PNG");
        if (!image.isNull() && image.width() <= 256 && image.height() <= 256
            && image.width() * image.height() <= 65536) {
            settings.customTip = image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
        }
    }
    const QByteArray customTextureData =
        map.value(QStringLiteral("customTexturePng")).toByteArray();
    if (!customTextureData.isEmpty() && customTextureData.size() <= 262144) {
        QBuffer buffer;
        buffer.setData(customTextureData);
        if (buffer.open(QIODevice::ReadOnly)) {
            QImageReader reader(&buffer, "png");
            const QSize size = reader.size();
            if (size.isValid() && size.width() <= 256 && size.height() <= 256
                && static_cast<qint64>(size.width()) * size.height() <= 65536) {
                settings.customTexture = normalizeBrushTextureImage(reader.read());
            }
        }
    }
    settings.pressureSize = map.value(QStringLiteral("pressureSize"), true).toBool();
    settings.pressureOpacity = map.value(QStringLiteral("pressureOpacity"), false).toBool();
    settings.pressureHardness =
        map.value(QStringLiteral("pressureHardness"), false).toBool();
    settings.pressureSizeMinimum =
        map.value(QStringLiteral("pressureSizeMinimum"), 5.0).toDouble();
    settings.pressureOpacityMinimum =
        map.value(QStringLiteral("pressureOpacityMinimum"), 0.0).toDouble();
    settings.pressureHardnessMinimum =
        map.value(QStringLiteral("pressureHardnessMinimum"), 0.0).toDouble();
    settings.tiltAffectsShape =
        map.value(QStringLiteral("tiltAffectsShape"), false).toBool();
    settings.tiltShapeMinimum =
        map.value(QStringLiteral("tiltShapeMinimum"), 35.0).toDouble();
    const int pressureCurve = map.value(QStringLiteral("pressureCurve"),
                                       int(PressureCurve::Linear)).toInt();
    settings.pressureCurve = pressureCurve >= int(PressureCurve::Linear)
        && pressureCurve <= int(PressureCurve::S)
        ? static_cast<PressureCurve>(pressureCurve) : PressureCurve::Linear;
    settings.pressureSizeCurve = pressureCurveFromVariantList(
        map.value(QStringLiteral("pressureSizeCurve")).toList());
    settings.pressureOpacityCurve = pressureCurveFromVariantList(
        map.value(QStringLiteral("pressureOpacityCurve")).toList());
    settings.rotationFollowsStylus = map.value(QStringLiteral("rotationFollowsStylus"), false).toBool();
    settings.rotationFollowsTilt = map.value(QStringLiteral("rotationFollowsTilt"), false).toBool();
    settings.rotationFollowsDirection =
        map.value(QStringLiteral("rotationFollowsDirection"), false).toBool();
    settings.antialias = map.value(QStringLiteral("antialias"), true).toBool();
    settings.mirror = map.value(QStringLiteral("mirror"), false).toBool();
    return {map.value(QStringLiteral("name")).toString(),
            normalizedSettings(settings), false,
            normalizedCategory(map.value(QStringLiteral("category"),
                                         QStringLiteral("Personalizados")).toString())};
}
} // namespace

BrushPresetStore::BrushPresetStore(QSettings &settings)
    : m_settings(settings)
{
}

QList<BrushPreset> BrushPresetStore::builtInPresets()
{
    BrushSettings basic;
    basic.size = 12;
    basic.opacity = 1.0;
    basic.hardness = 0.8;
    basic.pressureSize = true;
    // O pincel inicial aplica suavização moderada para evitar traços ásperos
    // sem introduzir a latência de valores altos de estabilização.
    basic.stabilizer = 0.35;

    BrushSettings hard = basic;
    hard.size = 8;
    hard.hardness = 1.0;

    BrushSettings airbrush = basic;
    airbrush.size = 80;
    airbrush.opacity = 0.35;
    airbrush.hardness = 0.1;

    BrushSettings pixel = basic;
    pixel.size = 1;
    pixel.hardness = 1.0;
    pixel.pressureSize = false;
    pixel.antialias = false;
    pixel.tipShape = BrushTipShape::Square;

    BrushSettings square = basic;
    square.size = 16;
    square.hardness = 1.0;
    square.spacing = 95;
    square.tipShape = BrushTipShape::Square;

    BrushSettings diamond = square;
    diamond.size = 18;
    diamond.tipShape = BrushTipShape::Diamond;

    BrushSettings paper = basic;
    paper.size = 42;
    paper.hardness = 0.92;
    paper.spacing = 12;
    paper.texturePattern = BrushTexturePattern::Paper;
    paper.textureIntensity = 72;
    paper.textureScale = 125;

    BrushSettings canvas = basic;
    canvas.size = 46;
    canvas.hardness = 0.95;
    canvas.spacing = 16;
    canvas.texturePattern = BrushTexturePattern::Canvas;
    canvas.textureIntensity = 82;
    canvas.textureScale = 150;

    BrushSettings grain = basic;
    grain.size = 38;
    grain.hardness = 0.88;
    grain.spacing = 10;
    grain.texturePattern = BrushTexturePattern::Grain;
    grain.textureIntensity = 68;
    grain.textureScale = 75;

    BrushSettings dots = basic;
    dots.size = 40;
    dots.hardness = 1.0;
    dots.spacing = 14;
    dots.texturePattern = BrushTexturePattern::Dots;
    dots.textureIntensity = 90;
    dots.textureScale = 100;


    // --- Lápis ---
    BrushSettings pencilHb = basic;
    pencilHb.size = 5;
    pencilHb.opacity = 0.85;
    pencilHb.hardness = 0.7;
    pencilHb.spacing = 6;
    pencilHb.pressureOpacity = true;
    pencilHb.pressureOpacityMinimum = 25;
    pencilHb.pressureSizeMinimum = 40;
    pencilHb.texturePattern = BrushTexturePattern::Paper;
    pencilHb.textureIntensity = 55;
    pencilHb.textureScale = 60;

    BrushSettings pencil6b = pencilHb;
    pencil6b.size = 9;
    pencil6b.opacity = 0.9;
    pencil6b.hardness = 0.55;
    pencil6b.textureIntensity = 70;
    pencil6b.pressureOpacityMinimum = 15;
    pencil6b.pressureCurve = PressureCurve::Sensitive;

    BrushSettings mechanical = basic;
    mechanical.size = 2.5;
    mechanical.hardness = 1.0;
    mechanical.spacing = 5;
    mechanical.pressureSizeMinimum = 70;
    mechanical.stabilizer = 0.3;

    BrushSettings colored = pencilHb;
    colored.size = 7;
    colored.opacity = 0.75;
    colored.texturePattern = BrushTexturePattern::Grain;
    colored.textureIntensity = 62;
    colored.textureScale = 70;
    colored.sizeVariation = 6;

    // --- Tinta ---
    BrushSettings gPen = basic;
    gPen.size = 7;
    gPen.hardness = 1.0;
    gPen.spacing = 4;
    gPen.pressureSizeMinimum = 12;
    gPen.pressureCurve = PressureCurve::Sensitive;
    gPen.fadeStart = 30;
    gPen.fadeEnd = 120;
    gPen.stabilizer = 0.45;
    gPen.constantStabilizer = 20;

    BrushSettings roundPen = gPen;
    roundPen.size = 5;
    roundPen.pressureSizeMinimum = 35;
    roundPen.fadeStart = 0;
    roundPen.fadeEnd = 60;

    BrushSettings technical = basic;
    technical.size = 3;
    technical.hardness = 1.0;
    technical.spacing = 4;
    technical.pressureSize = false;
    technical.stabilizer = 0.6;
    technical.constantStabilizer = 35;

    BrushSettings inkBrush = gPen;
    inkBrush.size = 18;
    inkBrush.pressureSizeMinimum = 4;
    inkBrush.fadeStart = 40;
    inkBrush.fadeEnd = 220;
    inkBrush.constantStabilizer = 30;
    inkBrush.fastStabilizer = 20;

    BrushSettings marker = basic;
    marker.size = 22;
    marker.opacity = 0.6;
    marker.hardness = 0.95;
    marker.spacing = 4;
    marker.pressureSize = false;
    marker.tipShape = BrushTipShape::Square;
    marker.tipRotation = 35;

    // --- Pintura ---
    BrushSettings watercolor = basic;
    watercolor.size = 44;
    watercolor.opacity = 0.35;
    watercolor.hardness = 0.35;
    watercolor.spacing = 7;
    watercolor.wetMix = 45;
    watercolor.colorPickup = 35;
    watercolor.pressureOpacity = true;
    watercolor.pressureOpacityMinimum = 20;
    watercolor.texturePattern = BrushTexturePattern::Paper;
    watercolor.textureIntensity = 40;
    watercolor.textureScale = 140;

    BrushSettings oil = basic;
    oil.size = 36;
    oil.opacity = 0.95;
    oil.hardness = 0.75;
    oil.spacing = 5;
    oil.colorPickup = 55;
    oil.wetMix = 35;
    oil.texturePattern = BrushTexturePattern::Canvas;
    oil.textureIntensity = 35;
    oil.textureScale = 120;
    oil.rotationFollowsDirection = true;

    BrushSettings gouache = oil;
    gouache.size = 30;
    gouache.hardness = 0.9;
    gouache.colorPickup = 20;
    gouache.wetMix = 15;
    gouache.textureIntensity = 20;

    BrushSettings blender = basic;
    blender.size = 40;
    blender.opacity = 0.5;
    blender.hardness = 0.3;
    blender.spacing = 6;
    blender.colorPickup = 90;
    blender.wetMix = 70;
    blender.pressureOpacity = true;

    // --- Carvão e pastel ---
    BrushSettings charcoal = basic;
    charcoal.size = 26;
    charcoal.opacity = 0.8;
    charcoal.hardness = 0.6;
    charcoal.spacing = 9;
    charcoal.texturePattern = BrushTexturePattern::Grain;
    charcoal.textureIntensity = 85;
    charcoal.textureScale = 65;
    charcoal.sizeVariation = 12;
    charcoal.rotationVariation = 180;
    charcoal.pressureOpacity = true;
    charcoal.pressureOpacityMinimum = 20;

    BrushSettings pastel = charcoal;
    pastel.size = 34;
    pastel.opacity = 0.7;
    pastel.texturePattern = BrushTexturePattern::Canvas;
    pastel.textureIntensity = 78;
    pastel.textureScale = 90;

    BrushSettings chalk = charcoal;
    chalk.size = 30;
    chalk.opacity = 0.9;
    chalk.hardness = 0.8;
    chalk.texturePattern = BrushTexturePattern::Dots;
    chalk.textureIntensity = 70;
    chalk.textureScale = 55;

    // --- Efeitos ---
    BrushSettings spray = airbrush;
    spray.size = 60;
    spray.opacity = 0.5;
    spray.hardness = 0.0;
    spray.scatterAmount = 70;
    spray.scatterCount = 6;
    spray.spacing = 18;
    spray.pressureSize = false;

    BrushSettings splatter = basic;
    splatter.size = 10;
    splatter.hardness = 1.0;
    splatter.spacing = 220;
    splatter.scatterAmount = 380;
    splatter.scatterCount = 3;
    splatter.sizeVariation = 70;
    splatter.pressureSize = false;

    BrushSettings foliage = basic;
    foliage.size = 34;
    foliage.hardness = 0.85;
    foliage.spacing = 60;
    foliage.scatterAmount = 140;
    foliage.scatterCount = 4;
    foliage.sizeVariation = 45;
    foliage.rotationVariation = 360;
    foliage.hueVariation = 14;
    foliage.saturationVariation = 12;
    foliage.valueVariation = 18;
    foliage.pressureSize = false;

    BrushSettings soft = airbrush;
    soft.size = 120;
    soft.opacity = 0.2;
    soft.hardness = 0.0;
    soft.spacing = 10;


    QList<BrushPreset> result = {
        {QStringLiteral("Pincel básico"), basic, true, QStringLiteral("Básico")},
        {QStringLiteral("Pincel duro"), hard, true, QStringLiteral("Básico")},
        {QStringLiteral("Lápis HB"), pencilHb, true, QStringLiteral("Lápis")},
        {QStringLiteral("Lápis 6B"), pencil6b, true, QStringLiteral("Lápis")},
        {QStringLiteral("Lapiseira"), mechanical, true, QStringLiteral("Lápis")},
        {QStringLiteral("Lápis de cor"), colored, true, QStringLiteral("Lápis")},
        {QStringLiteral("Caneta G"), gPen, true, QStringLiteral("Tinta")},
        {QStringLiteral("Caneta redonda"), roundPen, true, QStringLiteral("Tinta")},
        {QStringLiteral("Caneta técnica"), technical, true, QStringLiteral("Tinta")},
        {QStringLiteral("Pincel de nanquim"), inkBrush, true, QStringLiteral("Tinta")},
        {QStringLiteral("Marcador"), marker, true, QStringLiteral("Tinta")},
        {QStringLiteral("Aquarela"), watercolor, true, QStringLiteral("Pintura")},
        {QStringLiteral("Óleo"), oil, true, QStringLiteral("Pintura")},
        {QStringLiteral("Guache"), gouache, true, QStringLiteral("Pintura")},
        {QStringLiteral("Mistura"), blender, true, QStringLiteral("Pintura")},
        {QStringLiteral("Carvão"), charcoal, true, QStringLiteral("Carvão")},
        {QStringLiteral("Pastel seco"), pastel, true, QStringLiteral("Carvão")},
        {QStringLiteral("Giz"), chalk, true, QStringLiteral("Carvão")},
        {QStringLiteral("Aerógrafo"), airbrush, true, QStringLiteral("Efeitos")},
        {QStringLiteral("Spray"), spray, true, QStringLiteral("Efeitos")},
        {QStringLiteral("Respingos"), splatter, true, QStringLiteral("Efeitos")},
        {QStringLiteral("Folhagem"), foliage, true, QStringLiteral("Efeitos")},
        {QStringLiteral("Névoa suave"), soft, true, QStringLiteral("Efeitos")},
        {QStringLiteral("Lápis de pixel"), pixel, true, QStringLiteral("Pixel")},
        {QStringLiteral("Pincel quadrado"), square, true, QStringLiteral("Formas")},
        {QStringLiteral("Pincel diamante"), diamond, true, QStringLiteral("Formas")},
        {QStringLiteral("Textura de papel"), paper, true, QStringLiteral("Texturas")},
        {QStringLiteral("Textura de tela"), canvas, true, QStringLiteral("Texturas")},
        {QStringLiteral("Textura de grãos"), grain, true, QStringLiteral("Texturas")},
        {QStringLiteral("Textura de pontos"), dots, true, QStringLiteral("Texturas")}
    };
    for (const BrushPreset &open : openLicensedPresets()) {
        const bool taken = std::any_of(result.cbegin(), result.cend(), [&open](const BrushPreset &p) {
            return sameName(p.name, open.name);
        });
        if (!taken)
            result.append(open);
    }
    return result;
}

QList<BrushPreset> BrushPresetStore::presets() const
{
    QList<BrushPreset> result = builtInPresets();
    m_settings.sync();

    const QVariantList stored = m_settings.value(QString::fromLatin1(PresetsKey)).toList();
    QList<BrushPreset> custom;
    for (const QVariant &entry : stored) {
        BrushPreset preset = fromVariantMap(entry.toMap());
        if (!normalizeName(preset.name))
            continue;

        const bool conflictsWithBuiltIn = std::any_of(
            result.cbegin(), result.cend(), [&preset](const BrushPreset &existing) {
                return sameName(existing.name, preset.name);
            });
        const bool duplicateCustom = std::any_of(
            custom.cbegin(), custom.cend(), [&preset](const BrushPreset &existing) {
                return sameName(existing.name, preset.name);
            });
        if (!conflictsWithBuiltIn && !duplicateCustom)
            custom.append(preset);
    }

    std::sort(custom.begin(), custom.end(), [](const BrushPreset &left,
                                                const BrushPreset &right) {
        return QString::localeAwareCompare(left.name, right.name) < 0;
    });
    result.append(custom);
    return result;
}

QStringList BrushPresetStore::categories() const
{
    QStringList result = {
        QStringLiteral("Básico"),
        QStringLiteral("Lápis"),
        QStringLiteral("Tinta"),
        QStringLiteral("Pintura"),
        QStringLiteral("Carvão"),
        QStringLiteral("Efeitos"),
        QStringLiteral("Pixel"),
        QStringLiteral("Formas"),
        QStringLiteral("Texturas"),
        QStringLiteral("Personalizados")
    };

    m_settings.sync();
    QStringList storedCategories =
        m_settings.value(QString::fromLatin1(CategoriesKey)).toStringList();
    for (const BrushPreset &preset : presets())
        storedCategories.append(preset.category);

    QStringList extras;
    for (QString category : storedCategories) {
        if (!normalizeCategoryName(category))
            continue;
        const bool known = std::any_of(result.cbegin(), result.cend(),
            [&category](const QString &existing) { return sameName(existing, category); });
        const bool duplicate = std::any_of(extras.cbegin(), extras.cend(),
            [&category](const QString &existing) { return sameName(existing, category); });
        if (!known && !duplicate)
            extras.append(category);
    }

    std::sort(extras.begin(), extras.end(), [](const QString &left, const QString &right) {
        return QString::localeAwareCompare(left, right) < 0;
    });
    result.append(extras);
    return result;
}

bool BrushPresetStore::addCategory(const QString &rawName)
{
    QString name = rawName;
    if (!normalizeCategoryName(name))
        return false;

    const QStringList existing = categories();
    if (std::any_of(existing.cbegin(), existing.cend(), [&name](const QString &category) {
            return sameName(category, name);
        })) {
        return false;
    }

    m_settings.sync();
    QStringList stored = m_settings.value(QString::fromLatin1(CategoriesKey)).toStringList();
    if (stored.size() >= MaxCustomCategories)
        return false;

    stored.append(name);
    m_settings.setValue(QString::fromLatin1(CategoriesKey), stored);
    m_settings.sync();
    return m_settings.status() == QSettings::NoError;
}

bool BrushPresetStore::setCategory(const QString &rawPresetName, const QString &rawCategory)
{
    QString presetName = rawPresetName;
    QString category = rawCategory;
    if (!normalizeName(presetName) || !normalizeCategoryName(category))
        return false;

    QString canonicalCategory;
    for (const QString &existing : categories()) {
        if (sameName(existing, category)) {
            canonicalCategory = existing;
            break;
        }
    }
    if (canonicalCategory.isEmpty())
        return false;

    for (const BrushPreset &preset : presets()) {
        if (sameName(preset.name, presetName)) {
            if (preset.builtIn)
                return false;
            return save(preset.name, preset.settings, canonicalCategory);
        }
    }
    return false;
}

bool BrushPresetStore::save(const QString &rawName, const BrushSettings &settings,
                            const QString &rawCategory)
{
    QString name = rawName;
    const QString category = normalizedCategory(rawCategory);
    if (!normalizeName(name))
        return false;

    const QList<BrushPreset> builtIns = builtInPresets();
    if (std::any_of(builtIns.cbegin(), builtIns.cend(), [&name](const BrushPreset &preset) {
            return sameName(preset.name, name);
        })) {
        return false;
    }

    m_settings.sync();
    const QVariantList stored = m_settings.value(QString::fromLatin1(PresetsKey)).toList();
    QVariantList updated;
    bool replaced = false;
    for (const QVariant &entry : stored) {
        const QVariantMap map = entry.toMap();
        if (sameName(map.value(QStringLiteral("name")).toString(), name)) {
            if (!replaced) {
                updated.append(toVariantMap(name, settings, category));
                replaced = true;
            }
            continue;
        }
        updated.append(entry);
    }

    if (!replaced && updated.size() >= MaxCustomPresets)
        return false;
    if (!replaced)
        updated.append(toVariantMap(name, settings, category));

    m_settings.setValue(QString::fromLatin1(PresetsKey), updated);
    m_settings.sync();
    return m_settings.status() == QSettings::NoError;
}

bool BrushPresetStore::remove(const QString &rawName)
{
    QString name = rawName;
    if (!normalizeName(name))
        return false;

    const QList<BrushPreset> builtIns = builtInPresets();
    if (std::any_of(builtIns.cbegin(), builtIns.cend(), [&name](const BrushPreset &preset) {
            return sameName(preset.name, name);
        })) {
        return false;
    }

    m_settings.sync();
    const QVariantList stored = m_settings.value(QString::fromLatin1(PresetsKey)).toList();
    QVariantList updated;
    bool removed = false;
    for (const QVariant &entry : stored) {
        if (sameName(entry.toMap().value(QStringLiteral("name")).toString(), name)) {
            removed = true;
            continue;
        }
        updated.append(entry);
    }

    if (!removed)
        return false;

    m_settings.setValue(QString::fromLatin1(PresetsKey), updated);
    m_settings.sync();
    return m_settings.status() == QSettings::NoError;
}
