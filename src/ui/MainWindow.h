#pragma once

#include "core/BrushPreset.h"
#include "core/Document.h"
#include "ui/Canvas.h"

#include <QMainWindow>
#include <QSettings>

class QCheckBox;
class QLabel;
class QLineEdit;
class ColorPicker;
class QComboBox;
class QPushButton;
class QSlider;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    void openPath(const QString &path);
    Document *document() { return &m_doc; }
    Canvas *canvas() { return m_canvas; }

protected:
    void closeEvent(QCloseEvent *) override;

private:
    void buildMenus();
    void buildTools();
    void buildPanels();
    void newDocument();
    void open();
    bool save();
    bool saveAs();
    void exportAs();
    bool confirmDiscard();
    void setProjectPath(const QString &path);
    void setColor(const QColor &color);
    void swapColors();
    void reloadBrushPresetCategories();
    void reloadBrushPresets(const QString &preferredName = QString());
    void activateBrushPreset(int index);
    void applyBrushSettings(const BrushSettings &settings);

    Document m_doc;
    Canvas *m_canvas;
    ColorPicker *m_picker = nullptr;
    QPushButton *m_swatch = nullptr;
    QSlider *m_size = nullptr;
    QSlider *m_opacity = nullptr;
    QSlider *m_hardness = nullptr;
    QSlider *m_rotation = nullptr;
    QSlider *m_spacing = nullptr;
    QSlider *m_scatterAmount = nullptr;
    QSlider *m_scatterCount = nullptr;
    QComboBox *m_texturePattern = nullptr;
    QSlider *m_textureIntensity = nullptr;
    QSlider *m_textureScale = nullptr;
    QPushButton *m_loadCustomTextureButton = nullptr;
    QPushButton *m_clearCustomTextureButton = nullptr;
    QLabel *m_customTextureInfo = nullptr;
    QComboBox *m_tipShape = nullptr;
    QLabel *m_customTipInfo = nullptr;
    QPushButton *m_clearCustomTipButton = nullptr;
    QCheckBox *m_pressureSize = nullptr;
    QCheckBox *m_antialias = nullptr;
    QCheckBox *m_mirror = nullptr;
    QLineEdit *m_brushPresetSearch = nullptr;
    QString m_activeBrushPresetName;
    QComboBox *m_brushPresetCategory = nullptr;
    QComboBox *m_brushPresetAssignmentCategory = nullptr;
    QComboBox *m_brushPresets = nullptr;
    QPushButton *m_saveBrushPresetButton = nullptr;
    QPushButton *m_duplicateBrushPresetButton = nullptr;
    QPushButton *m_updateBrushPresetButton = nullptr;
    QPushButton *m_moveBrushPresetButton = nullptr;
    QPushButton *m_addBrushPresetCategoryButton = nullptr;
    QPushButton *m_deleteBrushPresetButton = nullptr;
    QColor m_secondary = Qt::white;
    QString m_path; // vazio = ainda não salvo como .aris
    QSettings m_settings;
    BrushPresetStore m_brushPresetStore;
};
