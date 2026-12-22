// Motor por carimbo com curvas de entrada: cada parâmetro do pincel é calculado a cada
// carimbo a partir de pressão, velocidade, aleatório, progresso do traço, direção e inclinação.
#include "core/Brush.h"

#include <QElapsedTimer>
#include <QLineF>

#include <algorithm>
#include <cmath>
#include <limits>

struct Stroke::DynamicState {
    QElapsedTimer timer;
    QPointF lastPos;
    qreal lastPressure = 0.0;
    qreal speed1 = 0.0;
    qreal speed2 = 0.0;
    QPointF dirSlow;
    QPointF speedDirSlow;
    qreal custom = 0.0;
    qreal strokeProgress = 0.0;
    bool strokeStarted = false;
    qreal dabAccum = 0.0;
    bool bucketReady = false;
    qreal bucketR = 0, bucketG = 0, bucketB = 0, bucketA = 1;
    qreal lastDirectionDegrees = 0.0;
    qreal tiltDeclination = 0.0;
    qreal tiltAscension = 0.0;
};

namespace {

constexpr qreal Pi = 3.14159265358979323846;

qreal interpolateAngle(qreal from, qreal to, qreal progress)
{
    qreal delta = std::fmod(to - from, qreal(360.0));
    if (delta > 180.0)
        delta -= 360.0;
    else if (delta < -180.0)
        delta += 360.0;
    return from + delta * progress;
}

qreal clamp01(qreal v)
{
    return std::clamp<qreal>(v, 0.0, 1.0);
}

qreal nonnegativeSaturated(qreal value, qreal limit)
{
    if (!(value > 0.0))
        return 0.0;
    return std::isfinite(value) ? std::min(value, limit) : limit;
}

qreal saturatedAddPositive(qreal a, qreal b, qreal limit)
{
    a = nonnegativeSaturated(a, limit);
    b = nonnegativeSaturated(b, limit);
    return a >= limit - b ? limit : a + b;
}

qreal saturatedMultiplyPositive(qreal a, qreal b, qreal limit)
{
    a = nonnegativeSaturated(a, limit);
    b = nonnegativeSaturated(b, limit);
    if (a <= 0.0 || b <= 0.0)
        return 0.0;
    return a > limit / b ? limit : a * b;
}

// Entrada de velocidade: logaritmo normalizado, 0 parado e ~4 em traço rápido.
qreal speedInput(qreal pixelsPerMs, qreal gammaSetting)
{
    const qreal gamma = std::exp(std::clamp<qreal>(gammaSetting, -8.0, 8.0));
    const qreal low = std::log(gamma);
    const qreal high = std::log(gamma + 250.0);
    return 4.0 * (std::log(gamma + pixelsPerMs * 50.0) - low) / std::max(1e-6, high - low);
}

} // namespace

QRect Stroke::addPointDynamic(const QPointF &pos, qreal pressure, qreal tiltAngle,
                              qreal tiltMagnitude)
{
    const BrushDynamics &dyn = *m_settings.dynamics;
    if (!m_dyn)
        m_dyn = std::make_shared<DynamicState>();
    DynamicState &st = *m_dyn;
    // Keep the previous sensor state before updating the inputs for this event.
    // Intermediate dabs can then follow the physical tilt transition smoothly.
    const qreal previousTiltAngle = st.tiltAscension;
    const qreal previousTiltMagnitude = st.tiltDeclination / 90.0;
    const qreal sizeScale = m_settings.size / std::max<qreal>(0.5, dyn.referenceSize);
    // Imported presets may contain a finite logarithm whose exponential overflows.
    // Keep the base radius within the same bounds used for evaluated dab radii.
    const qreal baseRadius = std::clamp(
        std::exp(dyn[BrushParam::RadiusLog].base) * sizeScale, 0.5, 1500.0);

    qreal elapsed = 8.0;
    if (st.timer.isValid()) {
        const qreal real = st.timer.nsecsElapsed() / 1.0e6;
        elapsed = real < 2.0 ? 8.0 : std::min<qreal>(real, 60.0);
    }
    st.timer.restart();

    const bool first = !m_started;
    const QPointF delta = first ? QPointF() : pos - st.lastPos;
    const qreal distance = std::hypot(delta.x(), delta.y());
    m_started = true;
    if (first) {
        const quint32 xSeed = static_cast<quint32>(qRound64(pos.x() * 1024.0));
        const quint32 ySeed = static_cast<quint32>(qRound64(pos.y() * 1024.0));
        m_randomState = xSeed ^ (ySeed * 0x85ebca6bU) ^ 0x9e3779b9U;
        if (m_randomState == 0)
            m_randomState = 0x9e3779b9U;
    }

    qreal inputs[BrushInputCount] = {};
    auto filterAlpha = [&](qreal timeConstantMs) {
        return timeConstantMs <= 0.5 ? 1.0 : 1.0 - std::exp(-elapsed / timeConstantMs);
    };

    // Velocidade (px/ms) com dois filtros de lentidão distintos.
    const qreal rawSpeed = first ? 0.0 : distance / elapsed;
    st.speed1 += (rawSpeed - st.speed1) * filterAlpha(dyn[BrushParam::Speed1Slowness].base * 1000.0);
    st.speed2 += (rawSpeed - st.speed2) * filterAlpha(dyn[BrushParam::Speed2Slowness].base * 1000.0);

    // Direção suavizada.
    if (distance > 0.01) {
        const QPointF unit = delta / distance;
        const qreal a = filterAlpha(10.0 * std::exp(dyn[BrushParam::DirectionFilter].base));
        st.dirSlow += (unit - st.dirSlow) * a;
        const qreal b = filterAlpha(std::exp(dyn[BrushParam::OffsetBySpeedSlowness].base) * 20.0);
        st.speedDirSlow += (unit * std::min<qreal>(1.0, rawSpeed * 2.0) - st.speedDirSlow) * b;
    }
    qreal directionDegrees = std::hypot(st.dirSlow.x(), st.dirSlow.y()) > 0.001
        ? std::atan2(st.dirSlow.y(), st.dirSlow.x()) * 180.0 / Pi : st.lastDirectionDegrees;
    st.lastDirectionDegrees = directionDegrees;
    st.tiltDeclination = std::clamp<qreal>(tiltMagnitude, 0.0, 1.0) * 90.0;
    st.tiltAscension = tiltAngle;

    inputs[int(BrushInput::Speed1)] = speedInput(st.speed1, dyn[BrushParam::Speed1Gamma].base);
    inputs[int(BrushInput::Speed2)] = speedInput(st.speed2, dyn[BrushParam::Speed2Gamma].base);
    inputs[int(BrushInput::Direction)] = std::fmod(directionDegrees + 360.0, 180.0);
    inputs[int(BrushInput::DirectionAngle)] = std::fmod(directionDegrees + 360.0, 360.0);
    inputs[int(BrushInput::TiltDeclination)] = st.tiltDeclination;
    inputs[int(BrushInput::TiltAscension)] = st.tiltAscension;
    {
        qreal attack = std::fabs(std::fmod(st.tiltAscension - directionDegrees + 540.0, 360.0) - 180.0);
        inputs[int(BrushInput::AttackAngle)] = attack > 90.0 ? 180.0 - attack : attack;
    }
    inputs[int(BrushInput::ViewZoom)] = 0.0;
    inputs[int(BrushInput::BrushRadius)] = dyn[BrushParam::RadiusLog].base;

    // Progresso do traço (0..1) com limiar de pressão e tempo de espera.
    const qreal threshold = dyn[BrushParam::StrokeThreshold].base;
    if (pressure > threshold) {
        if (!st.strokeStarted) {
            st.strokeStarted = true;
            st.strokeProgress = 0.0;
        }
        const qreal duration = std::exp(dyn[BrushParam::StrokeDurationLog].base);
        st.strokeProgress += distance / std::max<qreal>(0.5, baseRadius) / std::max(0.01, duration);
        const qreal hold = dyn[BrushParam::StrokeHoldtime].base;
        if (hold < 9.9 && st.strokeProgress >= 1.0 + hold)
            st.strokeProgress = 0.0;
    } else {
        st.strokeStarted = false;
        st.strokeProgress = 0.0;
    }
    inputs[int(BrushInput::Stroke)] = std::min<qreal>(1.0, st.strokeProgress);

    auto gauss = [this] {
        qreal sum = 0.0;
        for (int i = 0; i < 4; ++i)
            sum += nextRandom() / qreal(4294967295.0);
        return (sum - 2.0) * 1.7320508;
    };

    QRect dirty;
    DabOverride override;
    qreal vals[BrushParamCount];

    auto placeDab = [&](QPointF where, qreal dabPressure,
                        qreal dabTiltAngle, qreal dabTiltMagnitude) {
        dabTiltMagnitude = clamp01(dabTiltMagnitude);
        inputs[int(BrushInput::Pressure)] = clamp01(dabPressure);
        inputs[int(BrushInput::TiltDeclination)] = dabTiltMagnitude * 90.0;
        inputs[int(BrushInput::TiltAscension)] = dabTiltAngle;
        const qreal attack = std::fabs(
            std::fmod(dabTiltAngle - directionDegrees + 540.0, 360.0) - 180.0);
        inputs[int(BrushInput::AttackAngle)] = attack > 90.0 ? 180.0 - attack : attack;
        inputs[int(BrushInput::Random)] = nextRandom() / qreal(4294967295.0);
        // O valor "custom" segue o alvo da própria curva com um filtro de lentidão.
        inputs[int(BrushInput::Custom)] = st.custom;
        qreal parameterInputs[BrushInputCount];
        for (int i = 0; i < BrushParamCount; ++i) {
            std::copy(inputs, inputs + BrushInputCount, parameterInputs);
            const BrushParam parameter = static_cast<BrushParam>(i);
            const bool sizeParameter = parameter == BrushParam::RadiusLog
                || parameter == BrushParam::RadiusByRandom
                || parameter == BrushParam::DabsPerBasicRadius
                || parameter == BrushParam::DabsPerActualRadius;
            const bool opacityParameter = parameter == BrushParam::Opaque
                || parameter == BrushParam::OpaqueMultiply
                || parameter == BrushParam::OpaqueLinearize
                || parameter == BrushParam::SmudgeTransparency;
            if (sizeParameter && m_settings.pressureSize
                && !m_settings.pressureSizeCurve.isEmpty()) {
                parameterInputs[int(BrushInput::Pressure)] = brushPressureResponse(
                    dabPressure, m_settings.pressureCurve, m_settings.pressureSizeCurve);
            } else if (opacityParameter && m_settings.pressureOpacity
                       && !m_settings.pressureOpacityCurve.isEmpty()) {
                parameterInputs[int(BrushInput::Pressure)] = brushPressureResponse(
                    dabPressure, m_settings.pressureCurve, m_settings.pressureOpacityCurve);
            }
            vals[i] = dyn.params[i].eval(parameterInputs);
        }
        {
            const qreal target = vals[int(BrushParam::CustomInput)];
            st.custom += (target - st.custom)
                * filterAlpha(std::max<qreal>(0.0, vals[int(BrushParam::CustomInputSlowness)]) * 1000.0);
        }

        qreal radiusLog = vals[int(BrushParam::RadiusLog)];
        if (vals[int(BrushParam::RadiusByRandom)] > 0.0)
            radiusLog += gauss() * vals[int(BrushParam::RadiusByRandom)];
        const qreal radius = std::clamp(std::exp(radiusLog) * sizeScale, 0.5, 1500.0);

        // Deslocamentos: aleatório, velocidade e fixos, proporcionais ao raio base.
        const qreal offsetUnit = baseRadius;
        if (vals[int(BrushParam::OffsetByRandom)] > 0.0) {
            where += QPointF(gauss(), gauss())
                * (vals[int(BrushParam::OffsetByRandom)] * offsetUnit * 0.5);
        }
        if (vals[int(BrushParam::TrackingNoise)] > 0.0) {
            where += QPointF(gauss(), gauss())
                * (vals[int(BrushParam::TrackingNoise)] * offsetUnit * 0.25);
        }
        if (std::fabs(vals[int(BrushParam::OffsetBySpeed)]) > 1e-6)
            where += st.speedDirSlow * (vals[int(BrushParam::OffsetBySpeed)] * offsetUnit * 0.5);
        where += QPointF(vals[int(BrushParam::OffsetX)], vals[int(BrushParam::OffsetY)]) * offsetUnit;
        const qreal snap = clamp01(vals[int(BrushParam::SnapToPixel)]);
        if (snap > 0.0) {
            const QPointF snapped(std::floor(where.x()) + 0.5, std::floor(where.y()) + 0.5);
            where += (snapped - where) * snap;
        }

        // Opacidade por carimbo, com compensação de sobreposição.
        qreal opaque = clamp01(vals[int(BrushParam::Opaque)])
            * clamp01(vals[int(BrushParam::OpaqueMultiply)]);
        const qreal linearize = clamp01(vals[int(BrushParam::OpaqueLinearize)]);
        if (linearize > 0.0 && opaque > 0.0 && opaque < 1.0) {
            qreal perPixel = (std::max<qreal>(0.0, vals[int(BrushParam::DabsPerActualRadius)])
                              + std::max<qreal>(0.0, vals[int(BrushParam::DabsPerBasicRadius)])) * 2.0;
            perPixel = 1.0 + linearize * (std::max<qreal>(1.0, perPixel) - 1.0);
            opaque = 1.0 - std::pow(1.0 - opaque, 1.0 / perPixel);
        }

        // Cor do carimbo: variações relativas e mistura com a cor coletada (borrão).
        QColor color = m_color;
        const qreal dh = vals[int(BrushParam::ChangeColorH)];
        const qreal dl = vals[int(BrushParam::ChangeColorL)];
        const qreal dv = vals[int(BrushParam::ChangeColorV)];
        const qreal dsHsl = vals[int(BrushParam::ChangeColorHslS)];
        const qreal dsHsv = vals[int(BrushParam::ChangeColorHsvS)];
        if (std::fabs(dh) + std::fabs(dl) + std::fabs(dv) + std::fabs(dsHsl) + std::fabs(dsHsv) > 1e-6) {
            qreal h = color.hsvHueF() < 0 ? 0.0 : color.hsvHueF();
            qreal s = color.hsvSaturationF();
            qreal v = color.valueF();
            h = std::fmod(h + dh + 2.0, 1.0);
            s = clamp01(s + dsHsv);
            v = clamp01(v + dv);
            color = QColor::fromHsvF(h, s, v);
            if (std::fabs(dl) + std::fabs(dsHsl) > 1e-6) {
                qreal hh = color.hslHueF() < 0 ? 0.0 : color.hslHueF();
                qreal ss = clamp01(color.hslSaturationF() + dsHsl);
                qreal ll = clamp01(color.lightnessF() + dl);
                color = QColor::fromHslF(hh, ss, ll);
            }
        }
        const qreal smudge = clamp01(vals[int(BrushParam::Smudge)]);
        if (smudge > 0.0 && !m_pickupSource.isNull()) {
            const int sr = std::clamp(qRound(radius * std::exp(vals[int(BrushParam::SmudgeRadiusLog)]) * 0.5),
                                      1, 10);
            const QRect area = QRect(qRound(where.x()) - sr, qRound(where.y()) - sr, sr * 2 + 1, sr * 2 + 1)
                & m_pickupSource.rect();
            qreal r = 0, g = 0, b = 0, a = 0;
            if (!area.isEmpty()) {
                for (int y = area.top(); y <= area.bottom(); ++y) {
                    const QRgb *line = reinterpret_cast<const QRgb *>(m_pickupSource.constScanLine(y));
                    for (int x = area.left(); x <= area.right(); ++x) {
                        r += qRed(line[x]);
                        g += qGreen(line[x]);
                        b += qBlue(line[x]);
                        a += qAlpha(line[x]);
                    }
                }
            }
            const qreal count = std::max(1, area.width() * area.height());
            qreal sampleA = a / (255.0 * count);
            qreal sampleR = a > 0 ? r * 255.0 / a : color.red();
            qreal sampleG = a > 0 ? g * 255.0 / a : color.green();
            qreal sampleB = a > 0 ? b * 255.0 / a : color.blue();
            if (!st.bucketReady) {
                st.bucketReady = true;
                st.bucketR = sampleR; st.bucketG = sampleG; st.bucketB = sampleB; st.bucketA = sampleA;
            } else {
                const qreal keep = clamp01(vals[int(BrushParam::SmudgeLength)]);
                st.bucketR = st.bucketR * keep + sampleR * (1 - keep);
                st.bucketG = st.bucketG * keep + sampleG * (1 - keep);
                st.bucketB = st.bucketB * keep + sampleB * (1 - keep);
                st.bucketA = st.bucketA * keep + sampleA * (1 - keep);
            }
            color = QColor(qBound(0, qRound(color.red() * (1 - smudge) + st.bucketR * smudge), 255),
                           qBound(0, qRound(color.green() * (1 - smudge) + st.bucketG * smudge), 255),
                           qBound(0, qRound(color.blue() * (1 - smudge) + st.bucketB * smudge), 255));
            const qreal transparency = 1.0 - smudge * (1.0 - st.bucketA);
            opaque *= std::clamp<qreal>(transparency, 0.0, 1.0);
        }

        override.radius = radius;
        override.hardness = clamp01(vals[int(BrushParam::Hardness)]);
        override.opacity = opaque;
        override.ratio = std::max<qreal>(1.0, vals[int(BrushParam::EllipticalRatio)]);
        override.angle = vals[int(BrushParam::EllipticalAngle)] + (override.ratio > 1.0 ? 0.0 : 0.0);
        override.color = color;
        if (opaque <= 0.0005)
            return;
        m_override = &override;
        dirty |= dab(where, dabPressure, directionDegrees, 0.0,
                     dabTiltAngle, dabTiltMagnitude, 1.0);
        m_override = nullptr;
    };

    if (first) {
        placeDab(pos, pressure, tiltAngle, tiltMagnitude);
    } else if (distance > 1e-6 || elapsed > 0.0) {
        inputs[int(BrushInput::Pressure)] = clamp01(pressure);

        // A densidade varia ao longo do segmento quando pressão/inclinação são
        // mapeadas para o espaçamento. Integramos essa densidade em vez de usar
        // apenas o valor do último evento, que superestimava ou subestimava dabs
        // quando a taxa de eventos do tablet mudava.
        const qreal densityLimit = std::numeric_limits<qreal>::max() / 4.0;
        // Inputs that do not vary within this segment are copied once.
        // Reusing this stack buffer avoids a per-sample allocation/copy loop.
        qreal densityInputs[BrushInputCount];
        std::copy(inputs, inputs + BrushInputCount, densityInputs);
        auto densityAt = [&](qreal t) {
            const qreal samplePressure = clamp01(
                st.lastPressure + (pressure - st.lastPressure) * t);
            const qreal sampleTiltAngle = interpolateAngle(previousTiltAngle, tiltAngle, t);
            const qreal sampleTiltMagnitude = clamp01(
                previousTiltMagnitude + (tiltMagnitude - previousTiltMagnitude) * t);
            densityInputs[int(BrushInput::Pressure)] = samplePressure;
            densityInputs[int(BrushInput::TiltDeclination)] = sampleTiltMagnitude * 90.0;
            densityInputs[int(BrushInput::TiltAscension)] = sampleTiltAngle;

            qreal attack = std::fabs(
                std::fmod(sampleTiltAngle - directionDegrees + 540.0, 360.0) - 180.0);
            densityInputs[int(BrushInput::AttackAngle)] = attack > 90.0
                ? 180.0 - attack : attack;
            qreal sizeInputs[BrushInputCount];
            std::copy(densityInputs, densityInputs + BrushInputCount, sizeInputs);
            if (m_settings.pressureSize && !m_settings.pressureSizeCurve.isEmpty()) {
                sizeInputs[int(BrushInput::Pressure)] = brushPressureResponse(
                    samplePressure, m_settings.pressureCurve, m_settings.pressureSizeCurve);
            }

            const qreal radiusLog = dyn[BrushParam::RadiusLog].eval(sizeInputs);
            const qreal sampledRadius = std::clamp(
                std::exp(radiusLog) * sizeScale, 0.5, 1500.0);
            const qreal basicDensity = nonnegativeSaturated(
                dyn[BrushParam::DabsPerBasicRadius].eval(sizeInputs), densityLimit)
                / std::max<qreal>(0.5, baseRadius);
            const qreal actualDensity = nonnegativeSaturated(
                dyn[BrushParam::DabsPerActualRadius].eval(sizeInputs), densityLimit)
                / sampledRadius;
            const qreal perPixel = saturatedAddPositive(
                basicDensity, actualDensity, densityLimit);
            const qreal perSecond = nonnegativeSaturated(
                dyn[BrushParam::DabsPerSecond].eval(densityInputs), densityLimit);
            const qreal pixelDabs = saturatedMultiplyPositive(distance, perPixel, densityLimit);
            const qreal timeDabs = saturatedMultiplyPositive(
                elapsed / 1000.0, perSecond, densityLimit);
            return saturatedAddPositive(pixelDabs, timeDabs, densityLimit);
        };

        // O passo limitado mantém o custo previsível mesmo em segmentos enormes.
        // Os nós da integração juntam essa malha uniforme (que cobre curvas suaves
        // e a direção do ataque) com os pontos de quebra das curvas lineares por
        // trechos de pressão e declinação. Entre dois nós consecutivos esses
        // mapeamentos são lineares, então a regra trapezoidal é exata e um pico
        // estreito não depende mais de a malha acertá-lo: um evento esparso que
        // cobre o pico inteiro produz os mesmos carimbos que vários eventos densos.
        const qreal desiredSteps = std::ceil(
            distance / std::max<qreal>(1.0, baseRadius * 0.25));
        constexpr int MaxDensitySteps = 256;
        constexpr int MaxCurveKnotNodes = 128;
        constexpr int MaxDensityNodes = MaxDensitySteps + MaxCurveKnotNodes + 1;
        const int steps = desiredSteps >= qreal(MaxDensitySteps)
            ? MaxDensitySteps : qMax(1, int(desiredSteps));
        qreal nodes[MaxDensityNodes];
        int nodeCount = 0;
        for (int i = 0; i <= steps; ++i)
            nodes[nodeCount++] = qreal(i) / steps;

        // "startValue" e "endValue" estão na unidade da curva; "lowest" e "highest"
        // são os limites onde a amostra é saturada, que também quebram a linearidade.
        auto addCurveKnots = [&](BrushInput input, qreal startValue, qreal endValue,
                                 qreal lowest, qreal highest) {
            const qreal change = endValue - startValue;
            if (!(std::fabs(change) > 1e-12) || !std::isfinite(change))
                return;
            auto addAt = [&](qreal x) {
                const qreal t = (x - startValue) / change;
                if (t > 1e-9 && t < 1.0 - 1e-9 && nodeCount < MaxDensityNodes)
                    nodes[nodeCount++] = t;
            };
            addAt(lowest);
            addAt(highest);
            for (BrushParam param : {BrushParam::RadiusLog, BrushParam::DabsPerBasicRadius,
                                     BrushParam::DabsPerActualRadius,
                                     BrushParam::DabsPerSecond}) {
                for (const QPointF &knot : dyn[param].curves[int(input)])
                    addAt(knot.x());
            }
        };
        addCurveKnots(BrushInput::Pressure, st.lastPressure, pressure, 0.0, 1.0);
        addCurveKnots(BrushInput::TiltDeclination, previousTiltMagnitude * 90.0,
                      tiltMagnitude * 90.0, 0.0, 90.0);
        if (nodeCount > steps + 1) {
            std::sort(nodes, nodes + nodeCount);
            int unique = 1;
            for (int i = 1; i < nodeCount; ++i) {
                if (nodes[i] - nodes[unique - 1] > 1e-12)
                    nodes[unique++] = nodes[i];
            }
            nodeCount = unique;
        }

        // Sem pontos de quebra a malha é uniforme e mantém a aritmética original.
        const bool uniformNodes = nodeCount == steps + 1;
        const qreal uniformWidth = 1.0 / steps;
        auto widthOf = [&](int node) {
            return uniformNodes ? uniformWidth : nodes[node] - nodes[node - 1];
        };

        qreal densities[MaxDensityNodes];
        qreal cumulative[MaxDensityNodes];
        densities[0] = densityAt(0.0);
        cumulative[0] = 0.0;
        for (int i = 1; i < nodeCount; ++i) {
            densities[i] = densityAt(nodes[i]);
            const qreal average = densities[i - 1] * 0.5 + densities[i] * 0.5;
            const qreal intervalDabs = saturatedMultiplyPositive(
                average, widthOf(i), densityLimit);
            cumulative[i] = saturatedAddPositive(
                cumulative[i - 1], intervalDabs, densityLimit);
        }
        const int lastNode = nodeCount - 1;

        const qreal fraction = cumulative[lastNode];
        if (fraction > 1e-9) {
            const qreal before = st.dabAccum;
            const qreal total = before + fraction;
            const qreal wholeDabs = std::floor(total);
            // Limite de custo por evento sem truncar o caminho: quando a entrada
            // pede mais de 400 carimbos, distribuímos a amostra permitida por
            // toda a fração percorrida em vez de pintar apenas o começo do traço.
            const int count = wholeDabs >= 400.0 ? 400 : int(wholeDabs);

            auto positionAtDensity = [&](qreal target) {
                if (target <= 0.0)
                    return qreal(0.0);
                if (target >= fraction) {
                    // O último carimbo fica onde a integral termina, não no fim do
                    // segmento: depois de um pico estreito a densidade volta a zero
                    // e nenhum carimbo pode ser colocado nessa cauda.
                    int reached = 1;
                    while (reached < lastNode && cumulative[reached] < fraction)
                        ++reached;
                    return nodes[reached];
                }

                int segment = 1;
                while (segment <= lastNode && cumulative[segment] < target)
                    ++segment;
                if (segment > lastNode)
                    return qreal(1.0);

                const qreal wanted = target - cumulative[segment - 1];
                const qreal firstDensity = densities[segment - 1];
                const qreal lastDensity = densities[segment];
                const qreal intervalWidth = widthOf(segment);
                qreal low = 0.0;
                qreal high = 1.0;
                // Resolve a integral local de uma densidade linear com busca
                // binária; isso mantém a posição precisa quando a pressão muda.
                for (int iteration = 0; iteration < 20; ++iteration) {
                    const qreal middle = (low + high) * 0.5;
                    const qreal local = intervalWidth
                        * (firstDensity * middle
                           + (lastDensity - firstDensity) * 0.5 * middle * middle);
                    if (local < wanted)
                        low = middle;
                    else
                        high = middle;
                }
                const qreal within = (low + high) * 0.5;
                return uniformNodes ? (segment - 1 + within) * uniformWidth
                                    : nodes[segment - 1] + within * intervalWidth;
            };

            for (int i = 1; i <= count; ++i) {
                // Divide first: multiplying i * wholeDabs can overflow even
                // when the final interpolated index is finite.
                const qreal dabIndex = wholeDabs > 400.0
                    ? std::ceil(wholeDabs * (qreal(i) / count)) : qreal(i);
                const qreal target = std::clamp(dabIndex - before, 0.0, fraction);
                const qreal t = positionAtDensity(target);
                const qreal dabTiltAngle = interpolateAngle(
                    previousTiltAngle, tiltAngle, t);
                const qreal dabTiltMagnitude = previousTiltMagnitude
                    + (tiltMagnitude - previousTiltMagnitude) * t;
                placeDab(st.lastPos + delta * t,
                         st.lastPressure + (pressure - st.lastPressure) * t,
                         dabTiltAngle, dabTiltMagnitude);
            }
            st.dabAccum = total - wholeDabs;
        }
    }
    st.lastPos = pos;
    st.lastPressure = pressure;
    m_last = pos;
    m_lastPressure = pressure;
    return dirty;
}
