#!/usr/bin/env python3
"""Gera src/core/OpenBrushes.cpp a partir de uma coleção de pincéis em domínio público (CC0).

Uso: tools/gen_open_brushes.py <pasta-brushes> > src/core/OpenBrushes.cpp
Os ajustes e curvas de entrada são lidos por inteiro; nenhuma imagem é copiada.
"""
import glob, json, math, os, sys

root = sys.argv[1]
AUTHORS = {
    "classic": ("Clássicos", "Equipe original da coleção"),
    "deevad": ("Revoy", "David Revoy"),
    "ramon": ("Miranda", "Ramón Miranda"),
    "tanda": ("Tanda", "Marcelo Cerviño"),
    "kaerhon_v1": ("Kaerhon", "Guillaume Loussarévian"),
    "Dieterle": ("Dieterle", "Brien Dieterle"),
    "experimental": ("Experimentais", "Equipe original da coleção"),
}

def base(s, k, d=0.0):
    return s.get(k, {}).get("base_value", d)

def inputs(s, k):
    return s.get(k, {}).get("inputs", {})

def curve_at(points, x):
    for (x0, y0), (x1, y1) in zip(points, points[1:]):
        if x0 <= x <= x1:
            return y0 + (y1 - y0) * (x - x0) / max(1e-9, x1 - x0)
    return points[-1][1]

def clamp(v, lo, hi):
    return max(lo, min(hi, v))

def pretty(name):
    import re
    name = re.sub(r"#\d+", "", name)
    return re.sub(r"\s+", " ", name.replace("_", " ").replace("+", " e ").replace("-", " ")).strip()

PARAMS = ["opaque","opaque_multiply","opaque_linearize","radius_logarithmic","hardness",
 "dabs_per_basic_radius","dabs_per_actual_radius","dabs_per_second","radius_by_random",
 "speed1_slowness","speed1_gamma","speed2_slowness","speed2_gamma",
 "offset_by_speed","offset_by_speed_slowness","offset_by_random","offset_x","offset_y","offset_multiplier",
 "tracking_noise","smudge","smudge_length","smudge_radius_log","smudge_transparency",
 "stroke_threshold","stroke_duration_logarithmic","stroke_holdtime","direction_filter",
 "custom_input","custom_input_slowness","elliptical_dab_ratio","elliptical_dab_angle","snap_to_pixel",
 "change_color_h","change_color_l","change_color_v","change_color_hsl_s","change_color_hsv_s","anti_aliasing"]
INPUTS = {"pressure","speed1","speed2","random","stroke","direction","direction_angle",
 "tilt_declination","tilt_ascension","attack_angle","custom","brush_radius","viewzoom"}

def fmt(v):
    return ("%.6g" % v)

def blob(s):
    parts = ["ref=%s" % fmt(clamp(2 * math.exp(base(s, "radius_logarithmic", 2.0)), 1, 500))]
    for k in PARAMS:
        if k not in s:
            continue
        e = "%s=%s" % (k, fmt(s[k]["base_value"]))
        for name, pts in sorted(s[k]["inputs"].items()):
            if name in INPUTS and len(pts) >= 2:
                e += " %s:%s" % (name, ";".join("%s,%s" % (fmt(x), fmt(y)) for x, y in pts))
        parts.append(e)
    return "|".join(parts)

rows = []
seen = set()
for folder in sorted(AUTHORS):
    for path in sorted(glob.glob(os.path.join(root, folder, "*.myb"))):
        s = json.load(open(path))["settings"]
        if base(s, "eraser") > 0.5:
            continue
        category, author = AUTHORS[folder]
        name = pretty(os.path.splitext(os.path.basename(path))[0])
        key = name.lower()
        if key in seen:
            name = f"{name} ({category})"
            key = name.lower()
        if key in seen:
            continue
        seen.add(key)
        smudgy = base(s, "smudge") > 0 or bool(inputs(s, "smudge"))
        rows.append((name, category, author, blob(s), smudgy,
                     clamp(base(s, "slow_tracking") * 10, 0, 80)))

print("// Arquivo gerado por tools/gen_open_brushes.py — não editar à mão.")
print("// Pincéis de domínio público (CC0 1.0) convertidos por inteiro; créditos em docs/BRUSH_CREDITS.md.")
print('#include "core/BrushPreset.h"')
print()
print("QList<BrushPreset> BrushPresetStore::openLicensedPresets()")
print("{")
print("    struct Row { const char *name; const char *category; const char *dynamics; bool smudge; double slow; };")
print("    static const Row rows[] = {")
for (name, cat, author, text, smudgy, slow) in rows:
    print('        {"%s", "%s",\n         "%s", %s, %.0f},' % (name, cat, text, str(smudgy).lower(), slow))
print("    };")
print("    QList<BrushPreset> result;")
print("    for (const Row &row : rows) {")
print("        const auto dynamics = BrushDynamics::fromText(QString::fromLatin1(row.dynamics));")
print("        if (!dynamics)")
print("            continue;")
print("        BrushSettings s;")
print("        s.dynamics = dynamics;")
print("        s.size = dynamics->referenceSize;")
print("        s.opacity = 1.0;")
print("        s.colorPickup = row.smudge ? 100.0 : 0.0;")
print("        s.constantStabilizer = row.slow;")
print("        s.stabilizer = 0.0;")
print("        result.append({QString::fromUtf8(row.name), s, true, QString::fromUtf8(row.category)});")
print("    }")
print("    return result;")
print("}")
sys.stderr.write("%d pincéis\n" % len(rows))
creds = {}
for r in rows:
    creds.setdefault((r[1], r[2]), []).append(r[0])
open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "docs", "BRUSH_CREDITS.md"), "w").write(
    "# Créditos dos pincéis de coleção aberta\n\n"
    "Os ajustes e as curvas de resposta destes pincéis vêm de uma coleção aberta liberada em domínio público "
    "(Creative Commons CC0 1.0) e são executados pelo motor de dinâmica do ArisPaint; "
    "nenhuma imagem ou arquivo original é distribuído. Agradecemos aos autores:\n\n" +
    "".join("## %s — %s\n\n%s\n\n" % (c, a, ", ".join(n)) for (c, a), n in sorted(creds.items())))
