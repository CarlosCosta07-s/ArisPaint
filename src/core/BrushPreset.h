#pragma once

#include "core/Brush.h"

#include <QList>
#include <QString>

class QSettings;

struct BrushPreset {
    QString name;
    BrushSettings settings;
    bool builtIn = false;
};

class BrushPresetStore {
public:
    explicit BrushPresetStore(QSettings &settings);

    QList<BrushPreset> presets() const;
    bool save(const QString &name, const BrushSettings &settings);
    bool remove(const QString &name);

    static QList<BrushPreset> builtInPresets();

private:
    QSettings &m_settings;
};
