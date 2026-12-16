#include "core/BrushDynamics.h"

#include <QStringList>

#include <algorithm>
#include <cmath>

namespace {

struct ParamInfo {
    const char *name;
    qreal fallback;
};

const ParamInfo ParamTable[BrushParamCount] = {
    {"opaque", 1.0}, {"opaque_multiply", 0.0}, {"opaque_linearize", 0.9},
    {"radius_logarithmic", 2.0}, {"hardness", 0.8},
    {"dabs_per_basic_radius", 0.0}, {"dabs_per_actual_radius", 2.0}, {"dabs_per_second", 0.0},
    {"radius_by_random", 0.0},
    {"speed1_slowness", 0.04}, {"speed1_gamma", 4.0}, {"speed2_slowness", 0.8}, {"speed2_gamma", 4.0},
    {"offset_by_speed", 0.0}, {"offset_by_speed_slowness", 1.0}, {"offset_by_random", 0.0},
    {"offset_x", 0.0}, {"offset_y", 0.0}, {"offset_multiplier", 0.0},
    {"tracking_noise", 0.0}, {"smudge", 0.0}, {"smudge_length", 0.5},
    {"smudge_radius_log", 0.0}, {"smudge_transparency", 0.0},
    {"stroke_threshold", 0.0}, {"stroke_duration_logarithmic", 4.0}, {"stroke_holdtime", 0.0},
    {"direction_filter", 2.0},
    {"custom_input", 0.0}, {"custom_input_slowness", 0.0},
    {"elliptical_dab_ratio", 1.0}, {"elliptical_dab_angle", 90.0}, {"snap_to_pixel", 0.0},
    {"change_color_h", 0.0}, {"change_color_l", 0.0}, {"change_color_v", 0.0},
    {"change_color_hsl_s", 0.0}, {"change_color_hsv_s", 0.0},
    {"anti_aliasing", 1.0},
};

const char *const InputNames[BrushInputCount] = {
    "pressure", "speed1", "speed2", "random", "stroke", "direction", "direction_angle",
    "tilt_declination", "tilt_ascension", "attack_angle", "custom", "brush_radius", "viewzoom",
};

} // namespace

bool BrushMapping::isConstant() const
{
    for (const auto &curve : curves)
        if (!curve.isEmpty())
            return false;
    return true;
}

qreal BrushMapping::eval(const qreal inputs[BrushInputCount]) const
{
    qreal value = base;
    for (int i = 0; i < BrushInputCount; ++i) {
        const QVector<QPointF> &curve = curves[i];
        if (curve.isEmpty())
            continue;
        const qreal x = inputs[i];
        if (x <= curve.first().x()) {
            value += curve.first().y();
        } else if (x >= curve.last().x()) {
            value += curve.last().y();
        } else {
            for (int p = 1; p < curve.size(); ++p) {
                if (x <= curve[p].x()) {
                    const qreal span = curve[p].x() - curve[p - 1].x();
                    const qreal t = span > 1e-9 ? (x - curve[p - 1].x()) / span : 0.0;
                    value += curve[p - 1].y() + (curve[p].y() - curve[p - 1].y()) * t;
                    break;
                }
            }
        }
    }
    return value;
}

BrushDynamics::BrushDynamics()
{
    for (int i = 0; i < BrushParamCount; ++i)
        params[i].base = ParamTable[i].fallback;
}

const char *BrushDynamics::paramName(BrushParam param)
{
    return ParamTable[int(param)].name;
}

// Formato: "nome=base entrada:x,y;x,y entrada:x,y|nome=base|..." e "ref=<tamanho>" no início.
std::shared_ptr<const BrushDynamics> BrushDynamics::fromText(const QString &text)
{
    auto result = std::make_shared<BrushDynamics>();
    bool any = false;
    for (const QString &entry : text.split(QLatin1Char('|'), Qt::SkipEmptyParts)) {
        const QStringList words = entry.trimmed().split(QLatin1Char(' '), Qt::SkipEmptyParts);
        if (words.isEmpty())
            continue;
        const QStringList head = words.first().split(QLatin1Char('='));
        if (head.size() != 2)
            continue;
        bool ok = false;
        const qreal base = head.at(1).toDouble(&ok);
        if (!ok || !std::isfinite(base))
            continue;
        if (head.at(0) == QLatin1String("ref")) {
            result->referenceSize = std::clamp<qreal>(base, 1.0, 500.0);
            any = true;
            continue;
        }
        int index = -1;
        for (int i = 0; i < BrushParamCount; ++i)
            if (head.at(0) == QLatin1String(ParamTable[i].name))
                index = i;
        if (index < 0)
            continue;
        BrushMapping &mapping = result->params[index];
        mapping.base = base;
        any = true;
        for (int w = 1; w < words.size(); ++w) {
            const int colon = words.at(w).indexOf(QLatin1Char(':'));
            if (colon < 0)
                continue;
            const QString inputName = words.at(w).left(colon);
            int input = -1;
            for (int i = 0; i < BrushInputCount; ++i)
                if (inputName == QLatin1String(InputNames[i]))
                    input = i;
            if (input < 0)
                continue;
            QVector<QPointF> points;
            for (const QString &pair : words.at(w).mid(colon + 1).split(QLatin1Char(';'))) {
                const QStringList xy = pair.split(QLatin1Char(','));
                if (xy.size() != 2)
                    continue;
                bool okx = false, oky = false;
                const qreal x = xy.at(0).toDouble(&okx);
                const qreal y = xy.at(1).toDouble(&oky);
                if (okx && oky && std::isfinite(x) && std::isfinite(y))
                    points.append(QPointF(x, y));
            }
            if (points.size() >= 2) {
                std::sort(points.begin(), points.end(),
                          [](const QPointF &a, const QPointF &b) { return a.x() < b.x(); });
                mapping.curves[input] = points;
            }
        }
    }
    if (!any)
        return nullptr;
    return result;
}

QString BrushDynamics::toText() const
{
    QStringList entries;
    entries << QStringLiteral("ref=%1").arg(referenceSize, 0, 'g', 6);
    for (int i = 0; i < BrushParamCount; ++i) {
        const BrushMapping &m = params[i];
        QString entry = QStringLiteral("%1=%2").arg(QLatin1String(ParamTable[i].name))
                            .arg(m.base, 0, 'g', 6);
        bool changed = !qFuzzyCompare(1.0 + m.base, 1.0 + ParamTable[i].fallback);
        for (int in = 0; in < BrushInputCount; ++in) {
            if (m.curves[in].isEmpty())
                continue;
            changed = true;
            QStringList pts;
            for (const QPointF &p : m.curves[in])
                pts << QStringLiteral("%1,%2").arg(p.x(), 0, 'g', 6).arg(p.y(), 0, 'g', 6);
            entry += QStringLiteral(" %1:%2").arg(QLatin1String(InputNames[in]), pts.join(QLatin1Char(';')));
        }
        if (changed)
            entries << entry;
    }
    return entries.join(QLatin1Char('|'));
}
