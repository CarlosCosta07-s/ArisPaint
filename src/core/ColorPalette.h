#pragma once

#include <QColor>
#include <QList>
#include <QSettings>
#include <QString>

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
    bool removeColor(const QString &paletteName, int index);
    bool remove(const QString &paletteName);
    bool importGpl(const QString &path, QString *importedName = nullptr);
    bool exportGpl(const QString &paletteName, const QString &path) const;

    static constexpr int MaxColorsPerPalette = 64;

private:
    QSettings &m_settings;
};
