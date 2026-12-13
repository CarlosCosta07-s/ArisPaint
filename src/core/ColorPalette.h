#pragma once

#include <QColor>
#include <QList>
#include <QSettings>
#include <QString>

enum class ColorHarmony {
    Complementary,
    Analogous,
    Triadic,
    Tetradic,
    Monochromatic
};

QList<QColor> generateColorHarmony(const QColor &base, ColorHarmony harmony);

struct ColorPalette {
    QString name;
    QList<QColor> colors;
    bool builtIn = false;
};

class ColorPaletteStore {
public:
    explicit ColorPaletteStore(QSettings &settings);

    QList<ColorPalette> palettes() const;
    bool create(const QString &name);
    bool addColor(const QString &paletteName, const QColor &color);
    bool addColors(const QString &paletteName, const QList<QColor> &colors);
    bool removeColor(const QString &paletteName, int index);
    bool remove(const QString &paletteName);
    bool importGpl(const QString &path, QString *importedName = nullptr);
    bool exportGpl(const QString &paletteName, const QString &path) const;

    static constexpr int MaxColorsPerPalette = 64;

private:
    QSettings &m_settings;
};
