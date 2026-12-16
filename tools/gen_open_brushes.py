#!/usr/bin/env python3
"""Gera src/core/OpenBrushes.cpp a partir de uma coleção de pincéis em domínio público (CC0).

Uso: tools/gen_open_brushes.py <pasta-brushes> > src/core/OpenBrushes.cpp
Só os ajustes numéricos são lidos; nenhuma imagem é copiada.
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

rows = []
seen = set()
for folder in sorted(AUTHORS):
    for path in sorted(glob.glob(os.path.join(root, folder, "*.myb"))):
        s = json.load(open(path))["settings"]
        if base(s, "eraser") > 0.5 or base(s, "opaque") < 0.02:
            continue
        if base(s, "smudge") > 0.9 and base(s, "opaque") < 0.3:
            continue
        radius = base(s, "radius_logarithmic", 2.0)
        size = clamp(2 * math.exp(radius), 1, 300)
        rin = inputs(s, "radius_logarithmic").get("pressure")
        pressure_size = bool(rin) and abs(curve_at(rin, 1) - curve_at(rin, 0)) > 0.15
        min_size = 5.0
        if pressure_size:
            ratio = math.exp(base(s, "radius_logarithmic") + curve_at(rin, 0)) / \
                    math.exp(base(s, "radius_logarithmic") + curve_at(rin, 1))
            min_size = clamp(ratio * 100, 5, 90)
        dpr = base(s, "dabs_per_actual_radius") or base(s, "dabs_per_basic_radius") or 3.0
        spacing = clamp(50.0 / max(0.5, dpr), 3, 100)
        a = clamp(base(s, "opaque"), 0.0, 1.0)
        accumulated = 1 - (1 - a) ** max(1.0, 2 * dpr)
        opacity = clamp(accumulated, 0.15, 1.0)
        pressure_opacity = bool(inputs(s, "opaque").get("pressure")
                                or inputs(s, "opaque_multiply").get("pressure"))
        hardness = clamp(base(s, "hardness", 0.8), 0.0, 1.0)
        scatter = clamp(base(s, "offset_by_random") * 100, 0, 80)
        size_var = clamp(base(s, "radius_by_random") * 60, 0, 80)
        smudge = clamp(base(s, "smudge"), 0, 0.8)
        slow = clamp(base(s, "slow_tracking") * 10, 0, 80)
        category, author = AUTHORS[folder]
        name = pretty(os.path.splitext(os.path.basename(path))[0])
        key = name.lower()
        if key in seen:
            name = f"{name} ({category})"
            key = name.lower()
        if key in seen:
            continue
        seen.add(key)
        rows.append((name, category, author, size, opacity, hardness, spacing, scatter,
                     size_var, smudge, slow, pressure_size, min_size, pressure_opacity))

def cstr(t):
    return 'QStringLiteral("%s")' % t.replace('"', '\\"')

print("// Arquivo gerado por tools/gen_open_brushes.py — não editar à mão.")
print("// Ajustes numéricos de pincéis de domínio público (CC0 1.0); créditos em docs/BRUSH_CREDITS.md.")
print('#include "core/BrushPreset.h"')
print()
print("QList<BrushPreset> BrushPresetStore::openLicensedPresets()")
print("{")
print("    struct Row { const char *name; const char *category; double size, opacity, hardness, spacing,")
print("                 scatter, sizeVar, smudge, slow; bool pressureSize; double minSize; bool pressureOpacity; };")
print("    static const Row rows[] = {")
for r in rows:
    (name, cat, author, size, op, hard, sp, sc, sv, sm, slow, ps, ms, po) = r
    print('        {"%s", "%s", %.1f, %.2f, %.2f, %.1f, %.0f, %.0f, %.2f, %.0f, %s, %.0f, %s},' %
          (name, cat, size, op, hard, sp, sc, sv, sm, slow, str(ps).lower(), ms, str(po).lower()))
print("    };")
print("    QList<BrushPreset> result;")
print("    for (const Row &row : rows) {")
print("        BrushSettings s;")
print("        s.size = row.size;")
print("        s.opacity = row.opacity;")
print("        s.hardness = row.hardness;")
print("        s.spacing = row.spacing;")
print("        s.scatterAmount = row.scatter;")
print("        s.scatterCount = row.scatter > 0 ? 2 : 1;")
print("        s.sizeVariation = row.sizeVar;")
print("        s.colorPickup = row.smudge * 100;")
print("        s.wetMix = row.smudge * 60;")
print("        s.constantStabilizer = row.slow;")
print("        s.pressureSize = row.pressureSize;")
print("        s.pressureSizeMinimum = row.minSize;")
print("        s.pressureOpacity = row.pressureOpacity;")
print("        s.pressureOpacityMinimum = 10;")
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
    "Os ajustes numéricos destes pincéis vêm de uma coleção aberta liberada em domínio público "
    "(Creative Commons CC0 1.0). Eles foram convertidos para os parâmetros do motor do ArisPaint; "
    "nenhuma imagem ou arquivo original é distribuído. Agradecemos aos autores:\n\n" +
    "".join("## %s — %s\n\n%s\n\n" % (c, a, ", ".join(n)) for (c, a), n in sorted(creds.items())))
