#pragma once

#include "core/BrushPreset.h"
#include "core/ColorPalette.h"
#include "core/Document.h"
#include "core/Filters.h"
#include "core/AutoSave.h"
#include "core/ProcessRecorder.h"
#include "ui/Canvas.h"
#include "ui/Icons.h"

#include <QElapsedTimer>
#include <QMainWindow>
#include <QSettings>
#include <QTimer>

class QCheckBox;
class QLabel;
class QLineEdit;
class ColorPicker;
class ReferencePanel;
class ColorSliders;
class QComboBox;
class QFrame;
class QListView;
class QListWidget;
class QMenu;
class QDockWidget;
class QToolBar;
class QToolButton;
class QActionGroup;
class QUndoView;
class QHBoxLayout;
class QGridLayout;
class QPushButton;
class QSlider;
class BrushPreviewWidget;
class QuickToolWheel;
class QShortcut;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    enum class Panel { Tools, Brush, Color, Layers, Symmetry, Navigator };
    static constexpr int PanelCount = 6;

    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;
    void openPath(const QString &path);
    // Preparos extras para um documento novo criado pela galeria.
    void startAnimation(int framesPerSecond);
    void startManuscript();
    void showReferencePanel();
    void showViewOptions(QWidget *anchor);
    void showCommandPalette();
    void initializeNewDocument(const QSize &size, const QColor &background);
    // Mostra o botão de retorno quando o editor foi aberto pela galeria.
    void setGalleryAvailable(bool available);
    // Fixa cor, pincéis, navegador e camadas à direita quando a janela é larga.
    void openStudioColumn();
    void setDefaultProjectFolder(const QString &folder) { m_defaultProjectFolder = folder; }
    // Liga a cópia de recuperação periódica na pasta indicada.
    void startAutoSave(const QString &folder, int intervalMs = 60000);
    // Oferece recuperar o que sobrou de uma sessão encerrada de forma inesperada.
    void offerRecovery();
    // Pasta onde ficam os padrões importados pelo usuário.
    void setMaterialFolder(const QString &folder) { m_materialFolder = folder; }
    bool recover(const QString &recoveryPath);
    Document *document() { return m_doc; }
    int recordedFrames() const { return m_recorder.frameCount(); }
    int recordedProjectSnapshots() const { return m_recorder.projectSnapshotCount(); }
    Canvas *canvas() { return m_canvas; }
    void togglePanel(Panel panel);
    void closePanels();
    void setWorkspace(int index);

protected:
    void closeEvent(QCloseEvent *) override;
    void resizeEvent(QResizeEvent *) override;
    bool eventFilter(QObject *, QEvent *) override;

private:
    void openReferenceFile();
    void pasteReferenceImage();
    bool useReferenceImage(const QImage &image, const QString &name);
    void clearReferenceImage();
    void syncReferenceActions();
    ReferencePanel *m_referencePanel = nullptr;
    ColorSliders *m_colorSliders = nullptr;
    QMenu *buildMenus();
    void buildTools();
    void buildToolRail();
    QWidget *buildTopBar();
    QWidget *buildSliders();
    QWidget *buildToolOptions();
    void buildMenuBar();
    QWidget *buildBottomBar(QWidget *sliders);
    void buildPanels();
    QFrame *buildActionBar(bool transform);
    void placeOverlays();
    void updateResponsiveLayout();
    void updateOverlayBars();
    void showSizePreview(bool visible);
    void showToolState(Canvas::Tool tool);
    void updateLayerCount();
    void updateTitle();
    void updateUnsavedIndicator();
    void addRecentColor(const QColor &color);
    void refreshRecentColors();
    void reloadColorPalettes(const QString &preferredName = QString());
    void refreshColorPalette();
    void createColorPalette();
    void addColorToPalette();
    void removeLastPaletteColor();
    void deleteColorPalette();
    void generatePaletteHarmony();
    void importColorPalette();
    void exportColorPalette();
    void buildRecordingMenu(QMenu *root);
    void buildRulerMenu(QMenu *root);
    void buildRulerBar();
    void setRulerType(DrawingRuler::Type type);
    void frameDialog();
    void materialDialog();
    void trimDialog();
    void liquifyDialog();
    void editObjectLayer(int layer);
    void balloonDialog(const QRect &area, int editing = -1);
    void setRecording(bool on);
    void captureFrame(bool preserveFrame = false);
    void scheduleRecoverySave();
    void captureProjectSnapshot(bool initial = false);
    void finishCaptureSegment();
    qint64 recordingTimelineMs() const;
    void exportRecording();
    void viewSpeedpaint();
    void refreshRecordingActions();
    void discardRecording();
    void copy();
    void paste();
    bool importDroppedImage(const QString &path, const QPointF &widgetPosition);
    void runFilter(Filters::Type type, const QString &title);
    void filterLibraryDialog();
    void textDialog(const QPoint &position, int editing = -1);
    void newDocument();
    void open();
    bool save(bool *projectSaved = nullptr);
    bool saveAs();
    void exportAs();
    bool confirmDiscard();
    void setProjectPath(const QString &path);
    void setColor(const QColor &color);
    void setSecondaryColor(const QColor &color);
    void swapColors();
    void resetColors();
    void reloadBrushPresetCategories();
    void reloadBrushPresets(const QString &preferredName = QString());
    void activateBrushPreset(int index);
    void applyBrushSettings(const BrushSettings &settings);
    void refreshBrushPreview();
    void refreshFavoriteTools();
    void showQuickWheelSettings();
    void showShortcutSettings();
    void initializeShortcutActions();
    void applyShortcutOverrides();
    void updateQuickWheelEntries();
    void beginQuickWheel();
    void endQuickWheel(bool commitSelection);
    void recordToolUsage(Canvas::Tool tool);
    void setQuickWheelUsageScope(const QString &projectPath, bool inheritCurrent);
    bool canOpenQuickWheel() const;

    Document *m_doc = nullptr;
    bool m_recordingSteps = false;
    QVector<AutoAction::Step> m_steps;
    QMenu *m_actionsMenu = nullptr;
    void newVectorLayer();
    void editStrokes();
    void pageDialog();
    void turnPage(int delta);
    void afterPageChange();
    void buildActionsMenu(QMenu *root);
    void refreshActionsMenu();
    void setRecordingSteps(bool on);
    void recordFilter(Filters::Type type, int a = 0, int b = 0, double c = 1.0);
    void playAction(const QVector<AutoAction::Step> &steps);
    QMenu *m_rulerMenu = nullptr;
    QFrame *m_rulerBar = nullptr;
    class Timeline *m_timeline = nullptr;
    QFrame *m_optionsBar = nullptr; // opções da ferramenta atual
    QList<std::pair<QWidget *, QList<Canvas::Tool>>> m_toolOptions;
    QLabel *m_sizePreview = nullptr;
    QSlider *m_rulerAngle = nullptr;
    QSlider *m_rulerRatio = nullptr;
    QLabel *m_rulerName = nullptr;
    QWidget *m_rulerAngleBox = nullptr;
    QWidget *m_rulerRatioBox = nullptr;
    AutoSave *m_autoSave = nullptr;
    QString m_recoveryFolder;
    QString m_materialFolder;
    ProcessRecorder m_recorder;
    QTimer m_captureTimer;   // junta mudanças seguidas em um quadro só
    QTimer m_recoverySaveTimer; // persiste o Speedpaint pouco após cada operação concluída
    QElapsedTimer m_captureSegmentTimer;
    qint64 m_recordingActiveElapsedMs = 0;
    QAction *m_recordAction = nullptr;
    QAction *m_viewSpeedpaintAction = nullptr;
    bool m_recordingSaved = true;
    bool m_projectSnapshotLimitWarned = false;
    Canvas *m_canvas;
    BrushPreviewWidget *m_brushPreview = nullptr;
    ColorPicker *m_picker = nullptr;
    QPushButton *m_swatch = nullptr;
    QPushButton *m_secondarySwatch = nullptr;
    QSlider *m_size = nullptr;
    QSlider *m_opacity = nullptr;
    QSlider *m_hardness = nullptr;
    QSlider *m_rotation = nullptr;
    QSlider *m_spacing = nullptr;
    QSlider *m_scatterAmount = nullptr;
    QSlider *m_scatterCount = nullptr;
    QSlider *m_sizeVariation = nullptr;
    QSlider *m_rotationVariation = nullptr;
    QSlider *m_hueVariation = nullptr;
    QSlider *m_saturationVariation = nullptr;
    QSlider *m_valueVariation = nullptr;
    QSlider *m_colorPickup = nullptr;
    QCheckBox *m_colorPickupVisibleLayers = nullptr;
    QSlider *m_wetMix = nullptr;
    QSlider *m_fadeStart = nullptr;
    QSlider *m_fadeEnd = nullptr;
    QSlider *m_stabilizer = nullptr;
    QSlider *m_constantStabilizer = nullptr;
    QSlider *m_fastStabilizer = nullptr;
    QCheckBox *m_disableStrokePrediction = nullptr;
    QComboBox *m_texturePattern = nullptr;
    QSlider *m_textureIntensity = nullptr;
    QSlider *m_textureScale = nullptr;
    QPushButton *m_loadCustomTextureButton = nullptr;
    QPushButton *m_invertCustomTextureButton = nullptr;
    QPushButton *m_clearCustomTextureButton = nullptr;
    QLabel *m_customTextureInfo = nullptr;
    QComboBox *m_tipShape = nullptr;
    QLabel *m_customTipInfo = nullptr;
    QToolButton *m_editCustomTipButton = nullptr;
    QPushButton *m_clearCustomTipButton = nullptr;
    QCheckBox *m_pressureSize = nullptr;
    QCheckBox *m_pressureOpacity = nullptr;
    QSlider *m_pressureSizeMinimum = nullptr;
    QSlider *m_pressureOpacityMinimum = nullptr;
    QCheckBox *m_pressureHardness = nullptr;
    QSlider *m_pressureHardnessMinimum = nullptr;
    QCheckBox *m_tiltAffectsShape = nullptr;
    QSlider *m_tiltShapeMinimum = nullptr;
    QComboBox *m_pressureCurve = nullptr;
    QPushButton *m_pressureSizeCurveButton = nullptr;
    QPushButton *m_pressureOpacityCurveButton = nullptr;
    QPushButton *m_pressureSizeCurveResetButton = nullptr;
    QPushButton *m_pressureOpacityCurveResetButton = nullptr;
    QCheckBox *m_rotationFollowsDirection = nullptr;
    QCheckBox *m_rotationFollowsStylus = nullptr;
    QCheckBox *m_rotationFollowsTilt = nullptr;
    QCheckBox *m_antialias = nullptr;
    QCheckBox *m_mirror = nullptr;
    QLineEdit *m_brushPresetSearch = nullptr;
    QLabel *m_brushPresetCount = nullptr;
    QLabel *m_activeBrushPresetLabel = nullptr;
    QString m_activeBrushPresetName;
    QComboBox *m_brushPresetCategory = nullptr;
    QListWidget *m_brushCategoryList = nullptr;
    QComboBox *m_brushPresetAssignmentCategory = nullptr;
    QComboBox *m_brushPresets = nullptr;
    QPushButton *m_saveBrushPresetButton = nullptr;
    QPushButton *m_duplicateBrushPresetButton = nullptr;
    QPushButton *m_updateBrushPresetButton = nullptr;
    QPushButton *m_moveBrushPresetButton = nullptr;
    QPushButton *m_addBrushPresetCategoryButton = nullptr;
    QPushButton *m_deleteBrushPresetButton = nullptr;
    QComboBox *m_colorSampleSize = nullptr;
    QComboBox *m_colorSampleSource = nullptr;
    QComboBox *m_colorPaletteCombo = nullptr;
    QWidget *m_paletteSwatchWidget = nullptr;
    QGridLayout *m_paletteSwatchesLayout = nullptr;
    QPushButton *m_createPaletteButton = nullptr;
    QPushButton *m_addPaletteColorButton = nullptr;
    QPushButton *m_removePaletteColorButton = nullptr;
    QPushButton *m_deletePaletteButton = nullptr;
    QPushButton *m_importPaletteButton = nullptr;
    QPushButton *m_exportPaletteButton = nullptr;
    QComboBox *m_colorHarmonyCombo = nullptr;
    QPushButton *m_generateHarmonyButton = nullptr;
    QColor m_secondary = Qt::white;
    QString m_path; // vazio = ainda não salvo como .aris
    QString m_defaultProjectFolder;
    QSettings m_settings;
    BrushPresetStore m_brushPresetStore;
    ColorPaletteStore m_colorPaletteStore;

    QMenu *m_menu = nullptr;
    QActionGroup *m_toolActions = nullptr;
    QAction *m_gridAction = nullptr;
    QFrame *m_panels[PanelCount] = {};
    QDockWidget *m_panelDocks[PanelCount] = {};
    QDockWidget *m_historyDock = nullptr;
    QUndoView *m_historyView = nullptr;
    bool m_compactDockVisibility[PanelCount] = {};
    bool m_compactResponsiveLayout = false;
    bool m_updatingResponsiveLayout = false;
    QToolBar *m_toolRail = nullptr;
    QShortcut *m_quickWheelShortcut = nullptr;
    QuickToolWheel *m_quickToolWheel = nullptr;
    QString m_quickWheelUsageScope;
    QTimer m_quickWheelTrackingTimer;
    bool m_quickWheelActive = false;
    QToolButton *m_panelButtons[PanelCount] = {};
    QToolButton *m_galleryButton = nullptr;
    QWidget *m_brushOptions = nullptr;
    QLabel *m_toolName = nullptr;
    QAction *m_studioColumnAction = nullptr;
    QComboBox *m_workspaceSelector = nullptr;
    QWidget *m_advancedWorkspaceTools = nullptr;
    QWidget *m_comicWorkspaceTools = nullptr;
    QWidget *m_favoritesArea = nullptr;
    QList<QToolButton *> m_favoriteToolButtons;
    QToolButton *m_brushButton = nullptr;
    QToolButton *m_eraserButton = nullptr;
    QFrame *m_transformBar = nullptr;
    QFrame *m_selectionBar = nullptr;
    QListView *m_presetList = nullptr;
    QGridLayout *m_recentLayout = nullptr;
    QList<QColor> m_recent;
    bool m_recordColorHistory = false; // ignora a cor padrão aplicada durante a inicialização.
    QLabel *m_title = nullptr;
    QLabel *m_zoomLabel = nullptr;
};
