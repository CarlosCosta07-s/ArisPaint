#pragma once

#include <QString>

// Identidade visual do ArisPaint: grafite neutro, superfícies bem separadas,
// contornos discretos e azul frio reservado para ações e estados importantes.
// Galeria, editor, diálogos e painéis compartilham esta mesma base.
namespace ArisUiMetrics {
inline constexpr int ControlHeight = 36;
inline constexpr int ToolButtonTarget = 46;
inline constexpr int ContextToolbarHeight = 42;
inline constexpr int CompactMotionMs = 120;
inline constexpr int StandardMotionMs = 180;
inline constexpr int SpaciousMotionMs = 240;
}

namespace ArisColors {
inline constexpr const char *Base = "#151d29";     // fundo em volta do desenho
inline constexpr const char *Chrome = "#1c2836";   // barras e cabeçalhos
inline constexpr const char *Card = "#253649";     // painéis e superfícies elevadas
inline constexpr const char *Line = "#3c5268";      // divisórias e contornos
inline constexpr const char *Text = "#ecf4fc";
inline constexpr const char *Muted = "#a9bbce";
inline constexpr const char *Accent = "#53b5df";    // azul de identidade
}

inline QString arisStyleSheet()
{
    QString style = QStringLiteral(R"(
QWidget { color: #ecf4fc; font-size: 13px; font-family: "Segoe UI", "Noto Sans", sans-serif; }
QMainWindow, QDialog { background: #1c2836; }
#bar { background: #1c2836; border: none; }
QToolTip { background: #303943; color: #ffffff; border: 1px solid #6385a3; padding: 5px 8px; border-radius: 6px; }
QStatusBar { background: #1c2836; color: #a9bbce; border-top: 1px solid #3d4047; }

QToolButton { background: transparent; border: 1px solid transparent; border-radius: 10px; padding: 7px; }
QToolButton:hover { background: #2b4055; border-color: #40566c; }
QToolButton:pressed, QToolButton:checked { background: #1c4964; border-color: #68c6ec; }
QToolButton:disabled { color: #90a5b8; }
#layerSelectionRow { background: #2c2f35; border: 1px solid #3c5268; border-radius: 12px; }
#layerSelectionRow QToolButton { background: #2b4055; border: 1px solid #3c5268; border-radius: 8px; padding: 2px 6px; }
#layerSelectionRow QToolButton:hover { background: #30475e; border-color: #68c6ec; }
#layerSelectionRow QToolButton:disabled { color: #8297aa; background: #2a2c31; }
#layerSelectionPreview { padding: 0; border-radius: 8px; }
QToolButton[sliderStep="true"], QToolButton#colorSliderMinus0, QToolButton#colorSliderPlus0, QToolButton#colorSliderMinus1, QToolButton#colorSliderPlus1, QToolButton#colorSliderMinus2, QToolButton#colorSliderPlus2, QToolButton#colorSliderMinus3, QToolButton#colorSliderPlus3 { background: #162232; border: 1px solid #3c5268; border-radius: 13px; padding: 0; font-size: 15px; font-weight: 600; }
QToolButton[sliderStep="true"]:hover { background: #30475e; border-color: #68c6ec; }
QToolButton#recordButton:checked { background: #a83950; border-color: #e0667d; }
QToolButton:focus, QPushButton:focus, QComboBox:focus, QLineEdit:focus { border: 1px solid #68c6ec; }

QPushButton { background: #2b4055; border: 1px solid #3c5268; border-radius: 10px; padding: 7px 14px; min-height: 20px; }
QPushButton:hover { background: #30475e; border-color: #5f7f9a; }
QPushButton:pressed { background: #315d7a; }
QPushButton:checked { background: #1c4964; border-color: #68c6ec; }
QPushButton:disabled { color: #90a5b8; background: #1a2939; border-color: #2f2d43; }
QPushButton[primary="true"] { background: qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 #287fa8, stop:1 #45b1dc); border: 1px solid #68c6ec; color: #ffffff; font-weight: 600; }
QPushButton[primary="true"]:hover { background: qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 #63adff, stop:1 #64c6e9); }
QPushButton[primary="true"]:pressed { background: #245c91; }
QDialogButtonBox QPushButton { min-width: 72px; }

/* Barra superior e doca de estúdio */
QMenuBar { background: #1c2836; border-bottom: 1px solid #3d4047; padding: 2px 6px; }
QMenuBar::item { background: transparent; padding: 5px 8px; border-radius: 7px; }
QMenuBar::item:selected, QMenuBar::item:pressed { background: #1c4964; }
#toolOptionsRow { background: #1a2939; border-top: 1px solid #3d4047; border-bottom: 1px solid #3d4047; }
#toolOptionsRow QLabel { color: #a9bbce; font-size: 12px; }
#toolOptionsRow QLabel#toolOptionsName { color: #f4f8fd; font-weight: 700; }
#toolOptionsRow QToolButton { padding: 3px 10px; border-radius: 8px; }
#studioDock { background: #253649; border: 1px solid #3c5268; border-radius: 20px; }
#studioDock QLabel { color: #a9bbce; font-size: 12px; }
#studioDock QToolButton { border-radius: 14px; }
#dockDivider { background: #3c5268; border: none; }
QToolButton#galleryButton { background: #253649; border: 1px solid #3c5268; border-radius: 12px; padding: 7px 14px; font-weight: 600; }
QToolButton#galleryButton:hover { background: #3d3f49; border-color: #68c6ec; }

#panel { background: #253649; border: 1px solid #40566c; border-radius: 16px; }
#panel QLabel#section { color: #a9bbce; font-size: 11px; font-weight: 600; padding-right: 6px; }
#panel QLabel#title { color: #f4f8fd; font-weight: 600; font-size: 14px; }
QLabel#sliderValue { color: #c3d2e1; }
QToolButton#swapColorsButton, QToolButton#resetColorsButton { background: #2b4055; border: 1px solid #3c5268; border-radius: 8px; font-weight: 600; padding: 0; }
QToolButton#swapColorsButton { font-size: 19px; }
QToolButton#resetColorsButton { font-size: 11px; }
QToolButton#swapColorsButton:hover, QToolButton#resetColorsButton:hover { background: #414b56; }

QListWidget, QListView { background: #1a2939; border: none; border-radius: 10px; outline: none; }
QListWidget::item, QListView::item { border-radius: 8px; padding: 4px; }
QListWidget::item:selected, QListView::item:selected { background: #315d7a; }
QListWidget#layerList { border: 1px solid #3c5268; border-radius: 12px; padding: 4px; }
QListWidget#layerList::item { color: #ecf4fc; border-radius: 9px; padding: 5px 7px; margin: 2px 1px; }
QListWidget#layerList::item:selected { background: #1c4964; border: 1px solid #68c6ec; }
#timeline { background: #1a2939; border-top: 1px solid #3c5268; }
#animationPlaybackOptionsRow {
    background: #292c32;
    border: 1px solid #3c5268;
    border-radius: 9px;
}
#animationPlaybackOptionsRow QLabel {
    color: #a9bbce;
    font-size: 11px;
    font-weight: 600;
}
#animationPlaybackOptionsRow QSpinBox,
#animationPlaybackOptionsRow QComboBox {
    min-height: 28px;
    border-radius: 7px;
}
QListWidget#frameList { border: 1px solid #3c5268; }
QListWidget#frameList::item { padding: 2px; color: #cfcce6; }
QListWidget#frameList::item:selected { background: #245c91; color: white; }

QSlider::groove:horizontal { height: 6px; background: #3c5268; border-radius: 3px; }
QSlider::sub-page:horizontal { background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #287fa8, stop:1 #64c6e9); border-radius: 3px; }
QSlider::handle:horizontal { background: #ffffff; width: 12px; height: 12px; margin: -5px 0; border: 2px solid #68c6ec; border-radius: 8px; }

QMenu { background: #253649; border: 1px solid #50545d; border-radius: 10px; padding: 6px; }
QMenu::item { padding: 8px 30px 8px 14px; border-radius: 7px; }
QMenu::item:selected { background: #315d7a; }
QMenu::separator { height: 1px; background: #3c5268; margin: 4px 8px; }

QTabWidget::pane { border: none; }
QTabBar::tab { background: transparent; padding: 8px 14px; border-bottom: 2px solid transparent; }
QTabBar::tab:selected { color: #ffffff; border-bottom: 2px solid #68c6ec; }
QTabWidget#brushSettingsSections QTabBar::tab { padding: 6px 8px; }
QScrollArea, QScrollArea > QWidget > QWidget { background: transparent; border: none; }

QLineEdit, QTextEdit, QPlainTextEdit { background: #1a2939; border: 1px solid #3c5268; border-radius: 10px; padding: 7px 10px; selection-background-color: #287fa8; }
QLineEdit:focus, QTextEdit:focus, QPlainTextEdit:focus { border: 1px solid #68c6ec; }
/* Sem borda própria nas caixas numéricas: com ela o Fusion deixa de desenhar as setas. */
QSpinBox { min-height: 28px; }
QComboBox { background: #2b4055; border: 1px solid #3c5268; border-radius: 10px; padding: 6px 10px; min-height: 22px; }
QComboBox:hover { border-color: #6b8499; }
QComboBox::drop-down { border: none; background: transparent; width: 22px; }
QComboBox::down-arrow { width: 8px; height: 8px; }
QComboBox QAbstractItemView { background: #253649; border: 1px solid #50545d; selection-background-color: #315d7a; padding: 5px; }

QScrollBar:vertical, QScrollBar:horizontal { background: transparent; border: none; }
QScrollBar:vertical { width: 10px; margin: 2px; }
QScrollBar:horizontal { height: 10px; margin: 2px; }
QScrollBar::handle:vertical, QScrollBar::handle:horizontal { background: #5b606b; border-radius: 4px; min-height: 24px; min-width: 24px; }
QScrollBar::handle:vertical:hover, QScrollBar::handle:horizontal:hover { background: #747a87; }
QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }

QGroupBox { border: 1px solid #3c5268; border-radius: 12px; margin-top: 12px; padding: 10px; }
QGroupBox::title { subcontrol-origin: margin; left: 10px; padding: 0 4px; color: #c3d2e1; }
QCheckBox { spacing: 7px; }
QCheckBox::indicator { width: 15px; height: 15px; border: 1px solid #6b8499; border-radius: 5px; background: #1a2939; }
QCheckBox::indicator:checked { background: #53b5df; border-color: #a8d4ff; }

/* Área de trabalho: trilho de ferramentas e painéis acopláveis. */
QMainWindow::separator { background: #3d4047; width: 4px; height: 4px; }
QMainWindow::separator:hover { background: #53b5df; }
QDockWidget { color: #ecf4fc; titlebar-close-icon: none; }
QDockWidget::title { background: #253649; color: #f1f0fa; padding: 9px 12px; border-bottom: 2px solid #315d7a; font-size: 12px; font-weight: 700; }
QDockWidget::close-button, QDockWidget::float-button { background: transparent; border: none; border-radius: 5px; padding: 3px; subcontrol-position: right; }
QDockWidget::close-button:hover, QDockWidget::float-button:hover { background: #40566c; }
QToolBar#primaryToolRail { background: #253649; border: 1px solid #3c5268; border-radius: 18px; margin: 6px 4px 6px 6px; spacing: 3px; padding: 6px 3px; }
QToolBar#primaryToolRail QToolButton { background: transparent; border: 1px solid transparent; border-radius: 11px; padding: 5px; margin: 1px; }
QToolBar#primaryToolRail QToolButton:hover { background: #30475e; border-color: #5f7f9a; }
QToolBar#primaryToolRail QToolButton:checked { background: qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 #287fa8, stop:1 #45b1dc); border: 1px solid #a8d4ff; }
QToolBar#primaryToolRail::separator { background: #3c5268; height: 1px; margin: 4px 8px; }
QToolButton#animatedToolButton { background: transparent; border: 1px solid transparent; border-radius: 10px; padding: 6px; }
QToolButton#animatedToolButton:hover, QToolButton#animatedToolButton:pressed, QToolButton#animatedToolButton:checked { background: transparent; border-color: transparent; }

QDialog#newCanvasDialog { background: #1c2836; }
QToolButton#newCanvasClose { border-radius: 14px; padding: 4px 9px; }
QDialog#newCanvasDialog QLabel#dialogHeading { color: #f4f8fd; font-size: 22px; font-weight: 700; }
QDialog#newCanvasDialog QLabel#dialogSubheading, QDialog#newCanvasDialog QLabel#dialogHint { color: #a9bbce; font-size: 11px; }
QDialog#newCanvasDialog QLabel#librarySectionLabel { color: #a9bbce; font-size: 10px; font-weight: 700; letter-spacing: 1px; }
QDialog#newCanvasDialog QSpinBox, QDialog#newCanvasDialog QComboBox { color: #ecf4fc; background: #253649; border: 1px solid #3c5268; border-radius: 9px; padding: 5px 9px; }
QDialog#newCanvasDialog QLabel#dimensionSeparator { color: #a9bbce; font-size: 16px; font-weight: 700; }


)");
    style += QStringLiteral(R"(/* Linguagem visual compartilhada: editor, biblioteca, painéis e diálogos. */
#editorTopBar {
    background: #1c2836;
    border-bottom: 1px solid #3d4047;
}
#editorTopBar QLabel#editorDocumentTitle {
    color: #f4f8fd;
    font-size: 13px;
    font-weight: 650;
}
#editorTopBar QLabel#editorZoomLabel {
    color: #c3d2e1;
    background: #253649;
    border: 1px solid #3c5268;
    border-radius: 8px;
    padding: 5px 9px;
    min-width: 42px;
}
#editorTopBar QComboBox#workspaceSelector {
    background: #253649;
    border-color: #3c5268;
    border-radius: 8px;
    min-height: 24px;
    padding: 4px 9px;
}
#editorTopBar QToolButton#viewOptionsButton {
    background: #253649;
    border: 1px solid #3c5268;
    border-radius: 8px;
    padding: 6px 10px;
}
#editorTopBar QToolButton#viewOptionsButton:hover {
    background: #3a3d44;
    border-color: #6b8499;
}

/* Abas de painéis acoplados e de seções mantêm o mesmo estado visual. */
QTabBar { background: transparent; qproperty-drawBase: false; }
QTabBar::tab {
    color: #a9bbce;
    background: #1a2939;
    border: 1px solid #3c5268;
    border-bottom: 2px solid transparent;
    border-top-left-radius: 8px;
    border-top-right-radius: 8px;
    padding: 7px 13px;
    margin: 0 2px 0 0;
    min-height: 22px;
}
QTabBar::tab:hover {
    color: #f4f8fd;
    background: #35383f;
}
QTabBar::tab:selected {
    color: #ffffff;
    background: #253649;
    border-color: #50545d;
    border-bottom: 2px solid #53b5df;
    font-weight: 600;
}
QTabWidget::pane {
    background: transparent;
    border: 1px solid #3c5268;
    border-radius: 9px;
    top: -1px;
}
QTabWidget#brushSettingsSections::pane,
QTabWidget#layerBlendTabs::pane { border: none; }
QTabWidget#brushSettingsSections QTabBar::tab,
QTabWidget#layerBlendTabs QTabBar::tab { padding: 6px 9px; }

/* Cabeçalhos e controles das docas: leitura clara sem linhas muito pesadas. */
QDockWidget::title {
    background: #2b2d32;
    color: #f1f2f5;
    padding: 9px 12px;
    border-bottom: 1px solid #3c5268;
    font-size: 12px;
    font-weight: 650;
}
QDockWidget::close-button, QDockWidget::float-button {
    background: transparent;
    border: 1px solid transparent;
    border-radius: 6px;
    padding: 3px;
}
QDockWidget::close-button:hover, QDockWidget::float-button:hover {
    background: #3c5268;
    border-color: #5f6570;
}
QMainWindow::separator:hover { background: #53b5df; }
QToolBar::separator {
    background: #3c5268;
    width: 1px;
    height: 1px;
    margin: 5px 7px;
}

/* Visualizador de arte e exportação: superfícies e realces da identidade comum. */
QDialog#artworkViewerDialog, QDialog#videoExportDialog {
    background: #1c2836;
}
#artworkViewerTitle {
    color: #f4f8fd;
    font-size: 20px;
    font-weight: 700;
}
#artworkViewerDetails, #videoExportDescription {
    color: #a9bbce;
    font-size: 11px;
}
#artworkViewerPreview, #videoExportPreviewImage {
    background: #162232;
    border: 1px solid #3c5268;
    border-radius: 10px;
}
QPushButton#artworkViewerEditButton {
    background: #287fa8;
    color: #ffffff;
    border-color: #68c6ec;
}
QPushButton#artworkViewerEditButton:hover {
    background: #45b1dc;
}
#videoExportPreviewTitle {
    color: #f4f8fd;
    font-weight: 650;
}
#videoExportPreviewPosition, #videoExportNote {
    color: #a9bbce;
    font-size: 10px;
}
#videoExportSummary {
    color: #d8e4f5;
    background: #253649;
    border: 1px solid #3c5268;
    border-radius: 8px;
    padding: 10px;
}
/* Painel de cores: seções reconhecíveis e controles com hierarquia clara. */
QWidget#colorPanelContent {
    background: transparent;
}
QLabel#colorSectionHeading {
    color: #f4f8fd;
    background: #2b2d32;
    border: 1px solid #3c5268;
    border-radius: 7px;
    padding: 5px 8px;
    font-size: 11px;
    font-weight: 700;
}
QLabel#colorFieldLabel {
    color: #a9bbce;
    font-size: 10px;
    font-weight: 600;
}
QWidget#colorPanelContent QComboBox {
    min-height: 24px;
    border-radius: 8px;
}
QWidget#colorPanelContent QPushButton {
    min-height: 27px;
    padding: 5px 8px;
    border-radius: 8px;
}
QToolButton#colorWheelToggle {
    color: #a9bbce;
    background: #253649;
    border: 1px solid #3c5268;
    border-radius: 8px;
    padding: 5px 9px;
    font-size: 10px;
    font-weight: 600;
}
QToolButton#colorWheelToggle:hover {
    color: #ffffff;
    background: #3a414b;
    border-color: #6b8499;
}
QToolButton#colorWheelToggle:checked {
    color: #ffffff;
    background: #1c4964;
    border-color: #68c6ec;
}
/* Navegação, listas e tabelas usadas nas bibliotecas e opções avançadas. */
QTreeView, QTableView, QTreeWidget, QTableWidget {
    color: #ecf4fc;
    background: #1a2939;
    alternate-background-color: #2a2c31;
    border: 1px solid #3c5268;
    border-radius: 9px;
    gridline-color: #3d4047;
    selection-background-color: #315d7a;
    selection-color: #ffffff;
    outline: none;
}
QHeaderView::section {
    color: #c3d2e1;
    background: #253649;
    border: none;
    border-right: 1px solid #3c5268;
    border-bottom: 1px solid #3c5268;
    padding: 7px 9px;
    font-weight: 600;
}
QTreeView::item, QTableView::item, QTreeWidget::item, QTableWidget::item {
    padding: 5px;
    border-radius: 4px;
}
QTreeView::item:hover, QTableView::item:hover,
QTreeWidget::item:hover, QTableWidget::item:hover {
    background: #343941;
}
QListWidget::item:hover, QListView::item:hover {
    background: #343941;
}
QRadioButton { spacing: 7px; }
QRadioButton::indicator {
    width: 15px;
    height: 15px;
    border: 1px solid #6b8499;
    border-radius: 8px;
    background: #1a2939;
}
QRadioButton::indicator:checked {
    background: #53b5df;
    border: 4px solid #253649;
}
QProgressBar {
    color: #f4f8fd;
    background: #1a2939;
    border: 1px solid #3c5268;
    border-radius: 7px;
    min-height: 12px;
    text-align: center;
}
QProgressBar::chunk {
    background: #53b5df;
    border-radius: 6px;
}
QMenu::item:disabled { color: #737984; }
QMenu::icon { padding-left: 5px; }
QStatusBar::item { border: none; }

/* Painéis de produção: ações agrupadas, contraste e hierarquia de seleção. */
QWidget#layerPanel QLineEdit#layerSearchEdit,
QWidget#layerPanel QComboBox#layerStateFilterCombo {
    min-height: 30px;
    background: #1a2939;
    border: 1px solid #3c5268;
    border-radius: 8px;
    padding: 5px 9px;
}
QWidget#layerPanel QLineEdit#layerSearchEdit:focus,
QWidget#layerPanel QComboBox#layerStateFilterCombo:focus {
    border: 1px solid #68c6ec;
}
QFrame#layerSelectionRow {
    background: #292c32;
    border: 1px solid #3c5268;
    border-radius: 11px;
}
QLabel#layerSelectionTitle {
    color: #f4f8fd;
    font-size: 12px;
    font-weight: 700;
}
QLabel#layerSelectionStatus {
    color: #a9bbce;
    font-size: 10px;
}
QToolButton#layerSelectionPreview {
    background: #162232;
    border: 1px solid #3c5268;
    border-radius: 8px;
    padding: 2px;
}
QWidget#layerPanel QToolButton {
    color: #ecf4fc;
    background: #253649;
    border: 1px solid #3c5268;
    border-radius: 8px;
    padding: 4px;
}
QWidget#layerPanel QToolButton:hover {
    background: #3a414b;
    border-color: #6b8499;
}
QWidget#layerPanel QToolButton:pressed {
    background: #1c4964;
    border-color: #68c6ec;
}
QWidget#layerPanel QToolButton#soloLayerButton:checked {
    color: #ffffff;
    background: #1c4964;
    border-color: #68c6ec;
}
QWidget#layerPanel QListWidget#layerList {
    background: #222429;
    border: 1px solid #3c5268;
    border-radius: 10px;
    padding: 4px;
}
QWidget#layerPanel QListWidget#layerList::item {
    border: 1px solid transparent;
    border-radius: 8px;
    padding: 5px 7px;
    margin: 2px 1px;
}
QWidget#layerPanel QListWidget#layerList::item:hover {
    background: #30343b;
    border-color: #454b55;
}
QWidget#layerPanel QListWidget#layerList::item:selected {
    background: #1c4964;
    border: 1px solid #68c6ec;
}
QLabel#layerBackgroundLabel {
    color: #a9bbce;
    font-size: 11px;
    font-weight: 650;
}
QWidget#colorSliders QToolButton#colorModePalette,
QWidget#colorSliders QToolButton#colorModeRgb,
QWidget#colorSliders QToolButton#colorModeHsb {
    color: #a9bbce;
    background: #1a2939;
    border: 1px solid #3c5268;
    border-radius: 7px;
    padding: 5px 8px;
    font-size: 11px;
    font-weight: 600;
}
QWidget#colorSliders QToolButton#colorModePalette:hover,
QWidget#colorSliders QToolButton#colorModeRgb:hover,
QWidget#colorSliders QToolButton#colorModeHsb:hover {
    color: #f4f8fd;
    background: #35383f;
}
QWidget#colorSliders QToolButton#colorModePalette:checked,
QWidget#colorSliders QToolButton#colorModeRgb:checked,
QWidget#colorSliders QToolButton#colorModeHsb:checked {
    color: #ffffff;
    background: #1c4964;
    border-color: #68c6ec;
}
QWidget#colorSliders QLabel {
    color: #a9bbce;
    font-size: 11px;
}
/* Biblioteca: mesma paleta e hierarquia do espaço de pintura. */
#libraryRoot, #libraryContent { background: #151d29; }
#libraryHeader {
    background: #1c2836;
    border-bottom: 1px solid #3d4047;
}
#brandName { color: #f4f8fd; font-size: 20px; font-weight: 700; }
#brandCaption {
    color: #a9bbce;
    font-size: 9px;
    font-weight: 700;
    letter-spacing: 1px;
}
#libraryActionBar {
    background: #1c2836;
    border-top: 1px solid #3d4047;
}
#librarySectionLabel {
    color: #a9bbce;
    font-size: 10px;
    font-weight: 700;
    letter-spacing: 1px;
    padding: 5px 3px;
}
#libraryTitle { color: #f4f8fd; font-size: 20px; font-weight: 700; }
#libraryHeader QToolButton, #libraryHeader QComboBox, #libraryHeader QLineEdit {
    min-height: 34px;
}
#libraryHeader QToolButton, #libraryActionBar QToolButton,
#libraryInspector QPushButton, #emptyCreateProjectButton, #emptyImportImageButton {
    color: #ecf4fc;
    background: #253649;
    border: 1px solid #3c5268;
    border-radius: 12px;
    padding: 8px 13px;
    font-weight: 600;
}
#libraryHeader QToolButton:hover, #libraryActionBar QToolButton:hover,
#libraryInspector QPushButton:hover, #emptyCreateProjectButton:hover,
#emptyImportImageButton:hover {
    background: #3a3d44;
    border-color: #6385a3;
}
#libraryHeader QToolButton:checked, #libraryActionBar QToolButton:checked {
    background: #1c4964;
    color: #ffffff;
    border-color: #68c6ec;
}
#libraryHeader QToolButton[primary="true"], #libraryActionBar QToolButton[primary="true"],
#emptyCreateProjectButton[primary="true"] {
    background: qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 #287fa8, stop:1 #45b1dc);
    color: #ffffff;
    border: 1px solid #68c6ec;
}
#libraryHeader QToolButton[primary="true"]:hover, #libraryActionBar QToolButton[primary="true"]:hover,
#emptyCreateProjectButton[primary="true"]:hover {
    background: qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 #63adff, stop:1 #64c6e9);
}
#libraryActionBar QToolButton { min-height: 36px; padding: 7px 11px; }
#libraryEmptyIllustration { margin-bottom: 4px; }
#librarySubtitle { color: #a9bbce; font-size: 12px; }
#libraryStoragePath { color: #94a9bd; font-size: 10px; }
#libraryItemCount { color: #94a9bd; font-size: 11px; font-weight: 600; }
#projectGrid { background: transparent; border: none; outline: none; padding: 0; }
#libraryInspector {
    background: #1a2939;
    border: 1px solid #3c5268;
    border-radius: 18px;
}
#libraryInspector QPushButton { padding: 4px 8px; min-height: 20px; }
#inspectorName { color: #f4f8fd; font-size: 15px; font-weight: 700; }
#inspectorInfo { color: #a9bbce; font-size: 11px; }
#libraryEmptyTitle { color: #f4f8fd; font-size: 20px; font-weight: 700; }
#libraryEmptyDescription { color: #a9bbce; font-size: 12px; }
#canvasPresetCard {
    color: #ecf4fc;
    background: #253649;
    border: 1px solid #3c5268;
    border-radius: 12px;
    text-align: left;
    padding: 12px 16px;
    font-size: 13px;
    font-weight: 600;
}
#canvasPresetCard:hover { background: #3a3d44; border-color: #747a87; }
#canvasPresetCard:checked {
    background: #1c4964;
    border: 2px solid #68c6ec;
    color: #ffffff;
}
#newCanvasFolder, #newCanvasImport, #newCanvasSwap {
    color: #ecf4fc;
    background: #253649;
    border: 1px solid #3c5268;
    border-radius: 11px;
    padding: 5px 10px;
}
#newProjectButton { padding-left: 18px; padding-right: 18px; min-width: 112px; }
#newProjectButton::menu-button { width: 32px; border: none; }

/* Criação de documento: cada categoria tem escolhas curtas e separadas. */
QDialog#newCanvasDialog QTabWidget#newCanvasCategories::pane {
    border: 1px solid #3c5268;
    border-radius: 10px;
    top: -1px;
}
QDialog#newCanvasDialog QTabWidget#newCanvasCategories > QTabBar::tab {
    min-height: 34px;
    padding: 8px 14px;
    margin-right: 3px;
    border: 1px solid transparent;
    border-radius: 8px 8px 0 0;
}
QDialog#newCanvasDialog QTabWidget#newCanvasCategories > QTabBar::tab:selected {
    color: #ffffff;
    background: #1c4964;
    border-color: #527da6;
}
#newCanvasCategoryDescription {
    color: #a9bbce;
    padding: 2px 4px 6px 4px;
}
#newCanvasPixelCount {
    color: #d3d8e2;
    background: #1a2939;
    border: 1px solid #3c5268;
    border-radius: 8px;
    padding: 7px 10px;
    font-size: 11px;
    font-weight: 600;
}
#speedpaintPlaybackOptions {
    background: #1a2939;
    border: 1px solid #3c5268;
    border-radius: 9px;
}
#speedpaintPlaybackOptions QLabel {
    color: #a9bbce;
    font-size: 11px;
    font-weight: 600;
}
#speedpaintPlaybackOptions QComboBox {
    min-width: 76px;
}

/* Galeria com navegação lateral persistente e área de projetos independente. */
#libraryNavigation {
    background: #222429;
    border-right: 1px solid #3c5268;
}
#libraryBrandName {
    color: #f4f8fd;
    font-size: 15px;
    font-weight: 750;
}
#libraryNavigationHeading {
    color: #858b96;
    font-size: 10px;
    font-weight: 700;
    letter-spacing: 1px;
    padding: 8px 5px 3px 5px;
}
#libraryNavigation QToolButton {
    text-align: left;
    padding: 8px 11px;
    border-radius: 9px;
    color: #c3d2e1;
}
#libraryNavigation QToolButton:checked {
    color: #ffffff;
    background: #1c4964;
    border: 1px solid #456b91;
    font-weight: 650;
}
#libraryNavigation QToolButton:hover:!checked {
    background: #30343b;
    color: #f4f8fd;
}
#libraryNavigation QToolButton#openLibraryFolderButton {
    padding: 7px 8px;
    font-size: 11px;
}
#libraryMainColumn {
    background: #1c2836;
}
#libraryHeader {
    border-bottom: 1px solid #3d4047;
}
#libraryContent {
    background: #1c2836;
}

/* Speedpaint e paleta de comandos herdam os controles do aplicativo inteiro. */
QDialog#speedpaintDialog { background: #1c2836; }
QDialog#speedpaintDialog QToolButton {
    color: #ecf4fc;
    background: #253649;
    border: 1px solid #3c5268;
    border-radius: 8px;
    padding: 7px 12px;
}
QDialog#speedpaintDialog QToolButton:hover {
    background: #3a3d44;
    border-color: #6385a3;
}
QDialog#speedpaintDialog QToolButton:checked {
    background: #1c4964;
    border-color: #68c6ec;
}
#speedpaintHeading { color: #f4f8fd; font-size: 20px; font-weight: 700; }
#speedpaintDescription { color: #a9bbce; font-size: 11px; }
#speedpaintPreview {
    background: #162232;
    border: 1px solid #3c5268;
    border-radius: 10px;
}
#speedpaintFramePosition { color: #c3d2e1; font-size: 11px; }
QFrame#speedpaintTimelinePreview {
    background: #253649;
    border: 1px solid #49647e;
    border-radius: 9px;
}
QLabel#speedpaintTimelineThumbnail {
    background: #162232;
    border-radius: 6px;
}
QLabel#speedpaintTimelinePreviewTime { color: #edf1f7; font-size: 11px; }
QDialog#commandPalette {
    background: #253649;
    border: 1px solid #49647e;
    border-radius: 12px;
}
QListWidget#commandPaletteList {
    background: #1a2939;
    border: none;
    border-radius: 8px;
}
QListWidget#commandPaletteList::item { padding: 6px 8px; border-radius: 6px; }
QListWidget#commandPaletteList::item:selected { background: #315d7a; }
QLabel#commandPaletteHint { color: #a9bbce; }
)");
    style += QStringLiteral(R"(
/* Biblioteca de pincéis: categorias à esquerda, amostras e estado ativo à direita. */
QDockWidget#panelDock_1 QWidget#brushLibraryPage {
    background: transparent;
}
QDockWidget#panelDock_1 QLineEdit#brushPresetSearch {
    min-height: 32px;
    background: #222429;
    border: 1px solid #3c5268;
    border-radius: 8px;
    padding: 6px 10px;
}
QDockWidget#panelDock_1 QLineEdit#brushPresetSearch:focus {
    border: 1px solid #68c6ec;
}
QDockWidget#panelDock_1 QLabel#brushPresetHeading {
    color: #ecf4fc;
    font-size: 11px;
    font-weight: 700;
}
QDockWidget#panelDock_1 QLabel#brushPresetCountLabel {
    color: #a9bbce;
    background: #1a2939;
    border: 1px solid #3c5268;
    border-radius: 7px;
    padding: 3px 7px;
    font-size: 10px;
    font-weight: 600;
}
QDockWidget#panelDock_1 QListWidget#brushCategoryList {
    background: #222429;
    border: 1px solid #3c5268;
    border-radius: 9px;
    padding: 4px;
    outline: none;
}
QDockWidget#panelDock_1 QListWidget#brushCategoryList::item {
    color: #a9bbce;
    background: transparent;
    border: 1px solid transparent;
    border-radius: 6px;
    padding: 7px 8px;
    margin: 1px;
}
QDockWidget#panelDock_1 QListWidget#brushCategoryList::item:hover {
    color: #f4f8fd;
    background: #30343b;
}
QDockWidget#panelDock_1 QListWidget#brushCategoryList::item:selected {
    color: #ffffff;
    background: #1c4964;
    border: 1px solid #456b91;
    font-weight: 650;
}
QDockWidget#panelDock_1 QListView#brushPresetList {
    color: #ecf4fc;
    background: #222429;
    border: 1px solid #3c5268;
    border-radius: 9px;
    padding: 4px;
    outline: none;
}
QDockWidget#panelDock_1 QListView#brushPresetList::item {
    color: #ecf4fc;
    background: transparent;
    border: 1px solid transparent;
    border-radius: 7px;
    padding: 5px 7px;
    margin: 2px;
}
QDockWidget#panelDock_1 QListView#brushPresetList::item:hover {
    background: #30343b;
    border-color: #454b55;
}
QDockWidget#panelDock_1 QListView#brushPresetList::item:selected {
    color: #ffffff;
    background: #1c4964;
    border: 1px solid #68c6ec;
}
QDockWidget#panelDock_1 QLabel#activeBrushPresetLabel {
    color: #c3d2e1;
    background: #292c32;
    border: 1px solid #3c5268;
    border-radius: 8px;
    padding: 7px 9px;
    font-size: 11px;
}
QDockWidget#panelDock_1 QPushButton#saveBrushPresetButton,
QDockWidget#panelDock_1 QPushButton#duplicateBrushPresetButton,
QDockWidget#panelDock_1 QPushButton#updateBrushPresetButton,
QDockWidget#panelDock_1 QPushButton#deleteBrushPresetButton,
QDockWidget#panelDock_1 QPushButton#moveBrushPresetCategoryButton,
QDockWidget#panelDock_1 QPushButton#addBrushPresetCategoryButton {
    min-height: 27px;
    padding: 4px 7px;
    border-radius: 7px;
    font-size: 11px;
}
QDockWidget#panelDock_1 QPushButton#saveBrushPresetButton {
    color: #ffffff;
    background: #294a69;
    border: 1px solid #527da6;
    font-weight: 650;
}
QDockWidget#panelDock_1 QPushButton#saveBrushPresetButton:hover {
    background: #315e87;
    border-color: #83bfff;
}
QDockWidget#panelDock_1 QPushButton#deleteBrushPresetButton:disabled,
QDockWidget#panelDock_1 QPushButton#updateBrushPresetButton:disabled,
QDockWidget#panelDock_1 QPushButton#duplicateBrushPresetButton:disabled,
QDockWidget#panelDock_1 QPushButton#moveBrushPresetCategoryButton:disabled {
    color: #90a5b8;
    background: #1a2939;
    border-color: #3d4047;
}
QDockWidget#panelDock_1 QComboBox#brushPresetAssignmentCategoryCombo {
    min-height: 27px;
    border-radius: 7px;
    padding: 4px 8px;
}
QDockWidget#panelDock_1 QTabWidget#brushPanelTabs::pane {
    border: 1px solid #3c5268;
    border-radius: 9px;
    top: -1px;
}
QDockWidget#panelDock_1 QTabWidget#brushPanelTabs > QTabBar::tab {
    padding: 7px 14px;
}
QDockWidget#panelDock_1 QTabWidget#brushSettingsSections > QTabBar::tab {
    padding: 6px 9px;
    font-size: 11px;
}
QDockWidget#panelDock_1 QScrollArea#brushPanelScroll {
    background: transparent;
    border: none;
}
QDockWidget#panelDock_1 QFormLayout QLabel {
    color: #c3d2e1;
}
QDockWidget#panelDock_1 QSpinBox,
QDockWidget#panelDock_1 QDoubleSpinBox,
QDockWidget#panelDock_1 QComboBox {
    min-height: 26px;
    border-radius: 7px;
    padding: 4px 8px;
}
QDockWidget#panelDock_1 QCheckBox {
    spacing: 8px;
    padding: 3px 1px;
}
QDockWidget#panelDock_1 QToolButton[sliderStep="true"] {
    min-width: 23px;
    min-height: 23px;
    max-width: 23px;
    max-height: 23px;
    border-radius: 7px;
    padding: 0;
    font-size: 13px;
}
QDockWidget#panelDock_1 QWidget#brushPreviewWidget {
    background: #222429;
    border: 1px solid #3c5268;
    border-radius: 10px;
}
)"); 
    style += QStringLiteral(R"(
/* v0.3.5 — base de interação: controles mais fáceis de identificar e acionar. */
QPushButton, QToolButton {
    min-height: 32px;
}
QLineEdit, QComboBox, QSpinBox, QDoubleSpinBox {
    min-height: 30px;
}
QPushButton:focus, QToolButton:focus, QComboBox:focus,
QLineEdit:focus, QSpinBox:focus, QDoubleSpinBox:focus,
QCheckBox:focus, QSlider:focus {
    outline: none;
    border-color: #8bc5ff;
}
QToolButton:disabled, QPushButton:disabled {
    color: #858b96;
}
#toolOptionsRow {
    min-height: 42px;
}
#timeline QToolButton {
    min-height: 34px;
}
#libraryHeader {
    min-height: 58px;
}
#librarySearchField {
    min-height: 34px;
}
#libraryEmptyTitle {
    margin-top: 6px;
}
QDialog#speedpaintDialog QToolButton,
QDialog#speedpaintDialog QPushButton {
    min-height: 34px;
}
)");
    // v0.3.5: identidade azul-ardósia compartilhada entre galeria, editor e diálogos.
    style += QStringLiteral(R"(
QWidget {
    color: #ecf4fc;
    selection-background-color: #315d7a;
    selection-color: #ffffff;
}
QMainWindow, QDialog, #libraryMainColumn {
    background: #1b2735;
}
#bar, QMenuBar, QStatusBar {
    background: #1c2836;
    color: #ecf4fc;
    border-color: #35495f;
}
QMenuBar { border-bottom: 1px solid #35495f; }
QMenu {
    background: #253649;
    color: #ecf4fc;
    border: 1px solid #49647e;
    padding: 5px;
}
QMenu::item { padding: 7px 22px 7px 10px; border-radius: 6px; }
QMenu::item:selected { background: #315d7a; color: #ffffff; }
QToolTip {
    background: #253649;
    color: #f4f8fd;
    border: 1px solid #6385a3;
    border-radius: 7px;
}
QToolButton:hover, QPushButton:hover {
    background: #30475e;
    border-color: #5a8eae;
}
QToolButton:pressed, QToolButton:checked,
QPushButton:checked {
    background: #1c4964;
    border-color: #68c6ec;
    color: #ffffff;
}
QPushButton {
    color: #edf5fc;
    background: #2b4055;
    border: 1px solid #45617c;
}
QPushButton[primary="true"] {
    color: #ffffff;
    background: qlineargradient(x1:0, y1:0, x2:1, y2:1,
        stop:0 #287fa8, stop:1 #45b1dc);
    border: 1px solid #78d4f5;
}
QPushButton[primary="true"]:hover {
    background: qlineargradient(x1:0, y1:0, x2:1, y2:1,
        stop:0 #3697c1, stop:1 #64c6e9);
}
QLineEdit, QComboBox, QSpinBox, QDoubleSpinBox {
    color: #ecf4fc;
    background: #1a2939;
    border: 1px solid #405a73;
    border-radius: 8px;
    selection-background-color: #315d7a;
}
QLineEdit:focus, QComboBox:focus, QSpinBox:focus, QDoubleSpinBox:focus {
    border: 1px solid #72c9ed;
}
QListWidget, QListView, QTreeView {
    color: #eaf3fb;
    background: #1a2939;
    border-color: #3b5269;
}
QListWidget::item:selected, QListView::item:selected,
QTreeView::item:selected {
    color: #ffffff;
    background: #315d7a;
    border-color: #68c6ec;
}
QDockWidget::title {
    color: #edf5fc;
    background: #253649;
    border-bottom: 1px solid #3c5268;
}
#panel, #studioDock, #libraryInspector {
    background: #253649;
    border-color: #3c5268;
}
#toolOptionsRow {
    background: #202f40;
    border-top: 1px solid #3c5268;
    border-bottom: 1px solid #3c5268;
}
#timeline {
    background: #1a2939;
    border-top: 1px solid #3c5268;
}
#animationPlaybackOptionsRow, #speedpaintPlaybackOptions {
    background: #22364a;
    border-color: #3c5268;
}
#libraryNavigation {
    background: #172536;
    border-right: 1px solid #3c5268;
}
#libraryNavigation QToolButton:checked {
    color: #ffffff;
    background: #1c4964;
    border-color: #68c6ec;
}
#libraryNavigation QToolButton:hover:!checked {
    background: #2b4055;
}
#canvasPresetCard {
    color: #edf5fc;
    background: #253649;
    border-color: #405a73;
}
#canvasPresetCard:checked {
    color: #ffffff;
    background: #1c4964;
    border-color: #68c6ec;
}
)");
    style += QStringLiteral(R"(
QSplitter::handle:vertical {
    background: #354f66;
    height: 8px;
}
QSplitter::handle:vertical:hover {
    background: #53b5df;
}
QSplitter::handle:horizontal {
    background: #354f66;
    width: 8px;
}
QSplitter::handle:horizontal:hover {
    background: #53b5df;
}
)");
    return style;
}
