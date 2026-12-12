#pragma once

#include "core/Brush.h"

#include <QList>
#include <QString>
#include <QStringList>

class QSettings;

struct BrushPreset {
    QString name;
    BrushSettings settings;
    bool builtIn = false;
    QString category = QStringLiteral("Personalizados");
};

class BrushPresetStore {
public:
    explicit BrushPresetStore(QSettings &settings);

    QList<BrushPreset> presets() const;
    QStringList categories() const;
    bool addCategory(const QString &name);
    bool setCategory(const QString &presetName, const QString &category);
    bool save(const QString &name, const BrushSettings &settings,
              const QString &category = QString());
    bool remove(const QString &name);

    static QList<BrushPreset> builtInPresets();

private:
    QSettings &m_settings;
};
