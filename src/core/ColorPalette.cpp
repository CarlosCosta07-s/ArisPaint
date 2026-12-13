#include "core/ColorPalette.h"

#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QTextStream>
#include <QStringList>
#include <QVariantMap>

#include <algorithm>
#include <cmath>

namespace {
const QString PalettesKey = QStringLiteral("color/palettes");

bool sameName(const QString &left, const QString &right)
{
    return left.compare(right, Qt::CaseInsensitive) == 0;
}

QString normalizedName(const QString &name)
{
    return name.trimmed().left(64);
}

bool isBuiltInName(const QString &name)
{
    return sameName(name, QStringLiteral("Básica"))
        || sameName(name, QStringLiteral("Pastéis"));
}

QVariantList readStoredPalettes(QSettings &settings)
{
    settings.sync();
    return settings.value(PalettesKey).toList();
}

bool writeStoredPalettes(QSettings &settings, const QVariantList &palettes)
{
    settings.setValue(PalettesKey, palettes);
    settings.sync();
    return settings.status() == QSettings::NoError;
}

QVariantMap paletteMap(const QString &name, const QStringList &colors)
{
    return {{QStringLiteral("name"), name},
            {QStringLiteral("colors"), colors}};
}

QColor parseColor(const QVariant &value)
{
    const QColor color(value.toString());
    return color.isValid() ? color : QColor();
}
}

QList<QColor> generateColorHarmony(const QColor &base, ColorHarmony harmony)
{
    if (!base.isValid())
        return {};

    qreal hue = base.hsvHueF();
    if (hue < 0.0)
        hue = 0.0;
    const qreal saturation = base.hsvSaturationF();
    const qreal value = base.valueF();
    const qreal alpha = base.alphaF();
    const qreal vividSaturation = qMax(saturation, qreal(0.45));

    QList<QColor> result;
    auto append = [&result](const QColor &color) {
        if (!color.isValid())
            return;
        for (const QColor &existing : result) {
            if (existing.rgba() == color.rgba())
                return;
        }
        result.append(color);
    };
    auto hueColor = [&](qreal offset) {
        qreal adjustedHue = std::fmod(hue + offset, 1.0);
        if (adjustedHue < 0.0)
            adjustedHue += 1.0;
        return QColor::fromHsvF(adjustedHue, vividSaturation, value, alpha);
    };

    append(base);
    switch (harmony) {
    case ColorHarmony::Complementary:
        append(hueColor(0.5));
        break;
    case ColorHarmony::Analogous:
        append(hueColor(-1.0 / 6.0));
        append(hueColor(-1.0 / 12.0));
        append(hueColor(1.0 / 12.0));
        append(hueColor(1.0 / 6.0));
        break;
    case ColorHarmony::Triadic:
        append(hueColor(1.0 / 3.0));
        append(hueColor(2.0 / 3.0));
        break;
    case ColorHarmony::Tetradic:
        append(hueColor(0.25));
        append(hueColor(0.5));
        append(hueColor(0.75));
        break;
    case ColorHarmony::Monochromatic:
        append(QColor::fromHsvF(hue, saturation * 0.45, qMin(1.0, value * 1.25), alpha));
        append(QColor::fromHsvF(hue, saturation * 0.7, qMin(1.0, value * 1.1), alpha));
        append(QColor::fromHsvF(hue, qMin(1.0, saturation * 1.15), value * 0.78, alpha));
        append(QColor::fromHsvF(hue, saturation, value * 0.55, alpha));
        break;
    }
    return result;
}

ColorPaletteStore::ColorPaletteStore(QSettings &settings)
    : m_settings(settings)
{
}

QList<ColorPalette> ColorPaletteStore::palettes() const
{
    QList<ColorPalette> result{
        {QStringLiteral("Básica"),
         {QColor("#202027"), QColor("#ffffff"), QColor("#f44336"),
          QColor("#ff9800"), QColor("#ffeb3b"), QColor("#4caf50"),
          QColor("#00bcd4"), QColor("#2196f3"), QColor("#3f51b5"),
          QColor("#9c27b0"), QColor("#795548"), QColor("#9e9e9e")}, true},
        {QStringLiteral("Pastéis"),
         {QColor("#f4cccc"), QColor("#fce5cd"), QColor("#fff2cc"),
          QColor("#d9ead3"), QColor("#d0e0e3"), QColor("#cfe2f3"),
          QColor("#d9d2e9"), QColor("#ead1dc")}, true}
    };

    QList<ColorPalette> custom;
    QSet<QString> names;
    for (const ColorPalette &builtIn : result)
        names.insert(builtIn.name.toCaseFolded());

    for (const QVariant &entry : readStoredPalettes(m_settings)) {
        const QVariantMap map = entry.toMap();
        const QString name = normalizedName(map.value(QStringLiteral("name")).toString());
        const QString key = name.toCaseFolded();
        if (name.isEmpty() || names.contains(key) || isBuiltInName(name))
            continue;

        ColorPalette palette;
        palette.name = name;
        QSet<QRgb> seenColors;
        const QStringList colorStrings = map.value(QStringLiteral("colors")).toStringList();
        for (const QString &value : colorStrings) {
            const QColor color = parseColor(value);
            if (!color.isValid() || seenColors.contains(color.rgba()))
                continue;
            seenColors.insert(color.rgba());
            palette.colors.append(color);
            if (palette.colors.size() >= MaxColorsPerPalette)
                break;
        }
        names.insert(key);
        custom.append(palette);
    }

    std::sort(custom.begin(), custom.end(), [](const ColorPalette &left,
                                                const ColorPalette &right) {
        return QString::localeAwareCompare(left.name, right.name) < 0;
    });
    result.append(custom);
    return result;
}

bool ColorPaletteStore::create(const QString &requestedName)
{
    const QString name = normalizedName(requestedName);
    if (name.isEmpty() || isBuiltInName(name))
        return false;
    for (const ColorPalette &palette : palettes()) {
        if (sameName(palette.name, name))
            return false;
    }

    QVariantList stored = readStoredPalettes(m_settings);
    stored.append(paletteMap(name, {}));
    return writeStoredPalettes(m_settings, stored);
}

bool ColorPaletteStore::addColor(const QString &paletteName, const QColor &color)
{
    return addColors(paletteName, {color});
}

bool ColorPaletteStore::addColors(const QString &paletteName, const QList<QColor> &colors)
{
    if (colors.isEmpty())
        return false;
    const QString name = normalizedName(paletteName);
    const QList<ColorPalette> all = palettes();
    const auto paletteIt = std::find_if(all.cbegin(), all.cend(),
        [&name](const ColorPalette &palette) { return sameName(palette.name, name); });
    if (paletteIt == all.cend() || paletteIt->builtIn
        || paletteIt->colors.size() >= MaxColorsPerPalette)
        return false;

    QVariantList stored = readStoredPalettes(m_settings);
    for (QVariant &entry : stored) {
        QVariantMap map = entry.toMap();
        if (!sameName(normalizedName(map.value(QStringLiteral("name")).toString()), name))
            continue;

        QStringList serialized = map.value(QStringLiteral("colors")).toStringList();
        QSet<QRgb> seen;
        for (const QString &value : serialized) {
            const QColor existing(value);
            if (existing.isValid())
                seen.insert(existing.rgba());
        }
        bool changed = false;
        for (const QColor &color : colors) {
            if (!color.isValid() || seen.contains(color.rgba())
                || serialized.size() >= MaxColorsPerPalette)
                continue;
            seen.insert(color.rgba());
            serialized.append(color.name(QColor::HexArgb));
            changed = true;
        }
        if (!changed)
            return false;
        map.insert(QStringLiteral("colors"), serialized);
        entry = map;
        return writeStoredPalettes(m_settings, stored);
    }
    return false;
}

bool ColorPaletteStore::removeColor(const QString &paletteName, int index)
{
    const QString name = normalizedName(paletteName);
    const QList<ColorPalette> all = palettes();
    const auto paletteIt = std::find_if(all.cbegin(), all.cend(),
        [&name](const ColorPalette &palette) { return sameName(palette.name, name); });
    if (paletteIt == all.cend() || paletteIt->builtIn
        || index < 0 || index >= paletteIt->colors.size())
        return false;

    QVariantList stored = readStoredPalettes(m_settings);
    for (QVariant &entry : stored) {
        QVariantMap map = entry.toMap();
        if (!sameName(normalizedName(map.value(QStringLiteral("name")).toString()), name))
            continue;
        QStringList colors = map.value(QStringLiteral("colors")).toStringList();
        if (index >= colors.size())
            return false;
        colors.removeAt(index);
        map.insert(QStringLiteral("colors"), colors);
        entry = map;
        return writeStoredPalettes(m_settings, stored);
    }
    return false;
}


bool ColorPaletteStore::importGpl(const QString &path, QString *importedName)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return false;

    QTextStream input(&file);
    QString firstLine = input.readLine();
    if (!firstLine.isEmpty() && firstLine.front() == QChar::ByteOrderMark)
        firstLine.remove(0, 1);
    if (firstLine.trimmed() != QStringLiteral("GIMP Palette"))
        return false;

    QString name;
    QList<QColor> colors;
    QSet<QRgb> seenColors;
    while (!input.atEnd()) {
        const QString line = input.readLine().trimmed();
        if (line.isEmpty() || line.startsWith(QLatin1Char('#')))
            continue;
        if (line.startsWith(QStringLiteral("Name:"), Qt::CaseInsensitive)) {
            name = line.mid(5).trimmed();
            continue;
        }
        if (line.startsWith(QStringLiteral("Columns:"), Qt::CaseInsensitive))
            continue;

        const QStringList values = line.split(QRegularExpression(QStringLiteral("\\s+")),
                                               Qt::SkipEmptyParts);
        if (values.size() < 3)
            return false;
        bool redOk = false, greenOk = false, blueOk = false;
        const int red = values.at(0).toInt(&redOk);
        const int green = values.at(1).toInt(&greenOk);
        const int blue = values.at(2).toInt(&blueOk);
        if (!redOk || !greenOk || !blueOk
            || red < 0 || red > 255 || green < 0 || green > 255
            || blue < 0 || blue > 255)
            return false;
        const QColor color(red, green, blue);
        if (seenColors.contains(color.rgba()))
            continue;
        seenColors.insert(color.rgba());
        colors.append(color);
        if (colors.size() > MaxColorsPerPalette)
            return false;
    }
    file.close();

    if (colors.isEmpty())
        return false;
    if (name.isEmpty())
        name = QFileInfo(path).completeBaseName();
    name = normalizedName(name);
    if (name.isEmpty() || isBuiltInName(name))
        return false;
    for (const ColorPalette &existing : palettes()) {
        if (sameName(existing.name, name))
            return false;
    }

    QStringList serializedColors;
    for (const QColor &color : colors)
        serializedColors.append(color.name(QColor::HexArgb));
    QVariantList stored = readStoredPalettes(m_settings);
    stored.append(paletteMap(name, serializedColors));
    if (!writeStoredPalettes(m_settings, stored))
        return false;
    if (importedName)
        *importedName = name;
    return true;
}

bool ColorPaletteStore::exportGpl(const QString &paletteName, const QString &path) const
{
    const QString name = normalizedName(paletteName);
    const QList<ColorPalette> all = palettes();
    const auto found = std::find_if(all.cbegin(), all.cend(),
        [&name](const ColorPalette &palette) { return sameName(palette.name, name); });
    if (found == all.cend() || found->colors.isEmpty() || path.isEmpty())
        return false;

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
        return false;
    QTextStream output(&file);
    QString safeName = found->name;
    safeName.replace(QLatin1Char('\n'), QLatin1Char(' '));
    safeName.replace(QLatin1Char('\r'), QLatin1Char(' '));
    output << "GIMP Palette\nName: " << safeName << "\nColumns: 8\n#\n";
    for (int i = 0; i < found->colors.size(); ++i) {
        const QColor color = found->colors.at(i);
        output << color.red() << ' ' << color.green() << ' ' << color.blue()
               << " Color " << (i + 1) << '\n';
    }
    output.flush();
    if (output.status() != QTextStream::Ok) {
        file.cancelWriting();
        return false;
    }
    return file.commit();
}

bool ColorPaletteStore::remove(const QString &paletteName)
{
    const QString name = normalizedName(paletteName);
    if (name.isEmpty() || isBuiltInName(name))
        return false;
    QVariantList stored = readStoredPalettes(m_settings);
    const int originalCount = stored.size();
    stored.erase(std::remove_if(stored.begin(), stored.end(),
        [&name](const QVariant &entry) {
            return sameName(normalizedName(entry.toMap()
                .value(QStringLiteral("name")).toString()), name);
        }), stored.end());
    return stored.size() != originalCount && writeStoredPalettes(m_settings, stored);
}
