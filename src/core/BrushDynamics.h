#pragma once

#include <QPointF>
#include <QString>
#include <QVector>

#include <memory>

// Entradas dinâmicas que podem alterar cada parâmetro do pincel.
enum class BrushInput {
    Pressure, Speed1, Speed2, Random, Stroke, Direction, DirectionAngle,
    TiltDeclination, TiltAscension, AttackAngle, Custom, BrushRadius, ViewZoom, Count
};

// Parâmetros do motor por carimbo. Os nomes de texto (paramName) são os do formato de troca.
enum class BrushParam {
    Opaque, OpaqueMultiply, OpaqueLinearize, RadiusLog, Hardness,
    DabsPerBasicRadius, DabsPerActualRadius, DabsPerSecond, RadiusByRandom,
    Speed1Slowness, Speed1Gamma, Speed2Slowness, Speed2Gamma,
    OffsetBySpeed, OffsetBySpeedSlowness, OffsetByRandom, OffsetX, OffsetY, OffsetMultiplier,
    TrackingNoise, Smudge, SmudgeLength, SmudgeRadiusLog, SmudgeTransparency,
    StrokeThreshold, StrokeDurationLog, StrokeHoldtime, DirectionFilter,
    CustomInput, CustomInputSlowness, EllipticalRatio, EllipticalAngle, SnapToPixel,
    ChangeColorH, ChangeColorL, ChangeColorV, ChangeColorHslS, ChangeColorHsvS,
    AntiAliasing, Count
};

constexpr int BrushParamCount = int(BrushParam::Count);
constexpr int BrushInputCount = int(BrushInput::Count);

// valor = base + soma das curvas lineares por trechos de cada entrada.
struct BrushMapping {
    qreal base = 0.0;
    QVector<QPointF> curves[BrushInputCount];

    bool isConstant() const;
    qreal eval(const qreal inputs[BrushInputCount]) const;
};

struct BrushDynamics {
    BrushMapping params[BrushParamCount];
    qreal referenceSize = 12.0; // diâmetro (px) que corresponde ao raio base do conjunto

    BrushDynamics(); // valores padrão do motor
    static const char *paramName(BrushParam param);
    static std::shared_ptr<const BrushDynamics> fromText(const QString &text);
    QString toText() const;
    const BrushMapping &operator[](BrushParam p) const { return params[int(p)]; }
    BrushMapping &operator[](BrushParam p) { return params[int(p)]; }
};
