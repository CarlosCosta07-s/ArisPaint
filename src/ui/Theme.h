#pragma once

#include <QString>

// Identidade visual do ArisPaint: tinta escura, cartões arredondados e um
// realce violeta que vira degradê nas ações principais. Editor, biblioteca,
// diálogos e roda rápida usam estas mesmas cores.
namespace ArisColors {
inline constexpr const char *Base = "#14131c";     // fundo em volta do desenho
inline constexpr const char *Chrome = "#1b1a26";   // barras
inline constexpr const char *Card = "#252436";     // cartões e painéis
inline constexpr const char *Line = "#36344b";
inline constexpr const char *Text = "#ecebf5";
inline constexpr const char *Muted = "#a19db9";
inline constexpr const char *Accent = "#7c6cf2";
}

inline QString arisStyleSheet()
{
    return QStringLiteral(R"(
QWidget { color: #ecebf5; font-size: 13px; font-family: "Segoe UI", "Noto Sans", sans-serif; }
QMainWindow, QDialog { background: #1b1a26; }
#bar { background: #1b1a26; border: none; }
QToolTip { background: #2e2d42; color: #ffffff; border: 1px solid #55527a; padding: 5px 8px; border-radius: 6px; }
QStatusBar { background: #1b1a26; color: #a19db9; border-top: 1px solid #2d2b40; }

QToolButton { background: transparent; border: 1px solid transparent; border-radius: 10px; padding: 7px; }
QToolButton:hover { background: #2c2b40; border-color: #3f3d59; }
QToolButton:pressed, QToolButton:checked { background: #3a3368; border-color: #8c7cff; }
QToolButton:disabled { color: #6f6c85; }
QToolButton#recordButton:checked { background: #a83950; border-color: #e0667d; }
QToolButton:focus, QPushButton:focus, QComboBox:focus, QLineEdit:focus { border: 1px solid #9d90ff; }

QPushButton { background: #2c2b40; border: 1px solid #403e5a; border-radius: 10px; padding: 7px 14px; min-height: 20px; }
QPushButton:hover { background: #36344e; border-color: #5a5780; }
QPushButton:pressed { background: #453c80; }
QPushButton:checked { background: #3a3368; border-color: #8c7cff; }
QPushButton:disabled { color: #6f6c85; background: #222132; border-color: #2f2d43; }
QPushButton[primary="true"] { background: qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 #6f61f0, stop:1 #a45ae0); border: 1px solid #9d90ff; color: #ffffff; font-weight: 600; }
QPushButton[primary="true"]:hover { background: qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 #8173ff, stop:1 #b56cf0); }
QPushButton[primary="true"]:pressed { background: #5a4cc4; }
QDialogButtonBox QPushButton { min-width: 72px; }

/* Barra superior e doca de estúdio */
QMenuBar { background: #1b1a26; border-bottom: 1px solid #2d2b40; padding: 2px 6px; }
QMenuBar::item { background: transparent; padding: 5px 8px; border-radius: 7px; }
QMenuBar::item:selected, QMenuBar::item:pressed { background: #3a3368; }
#toolOptionsRow { background: #1f1e2c; border-top: 1px solid #2d2b40; border-bottom: 1px solid #2d2b40; }
#toolOptionsRow QLabel { color: #a19db9; font-size: 12px; }
#toolOptionsRow QLabel#toolOptionsName { color: #f6f5ff; font-weight: 700; }
#toolOptionsRow QToolButton { padding: 3px 10px; border-radius: 8px; }
#studioDock { background: #252436; border: 1px solid #36344b; border-radius: 20px; }
#studioDock QLabel { color: #a19db9; font-size: 12px; }
#studioDock QToolButton { border-radius: 14px; }
#dockDivider { background: #3b3953; border: none; }
QToolButton#galleryButton { background: #252436; border: 1px solid #36344b; border-radius: 12px; padding: 7px 14px; font-weight: 600; }
QToolButton#galleryButton:hover { background: #343250; border-color: #8c7cff; }

#panel { background: #252436; border: 1px solid #3f3d59; border-radius: 16px; }
#panel QLabel#section { color: #a19db9; font-size: 11px; font-weight: 600; padding-right: 6px; }
#panel QLabel#title { color: #f6f5ff; font-weight: 600; font-size: 14px; }
QLabel#sliderValue { color: #c4c0e0; }
QToolButton#swapColorsButton, QToolButton#resetColorsButton { background: #2c2b40; border: 1px solid #403e5a; border-radius: 8px; font-weight: 600; padding: 0; }
QToolButton#swapColorsButton { font-size: 19px; }
QToolButton#resetColorsButton { font-size: 11px; }
QToolButton#swapColorsButton:hover, QToolButton#resetColorsButton:hover { background: #3a3855; }

QListWidget, QListView { background: #1f1e2c; border: none; border-radius: 10px; outline: none; }
QListWidget::item, QListView::item { border-radius: 8px; padding: 4px; }
QListWidget::item:selected, QListView::item:selected { background: #453c80; }
QListWidget#layerList { border: 1px solid #36344b; border-radius: 12px; padding: 4px; }
QListWidget#layerList::item { color: #ecebf5; border-radius: 9px; padding: 5px 7px; margin: 2px 1px; }
QListWidget#layerList::item:selected { background: #3a3368; border: 1px solid #8c7cff; }
#timeline { background: #1f1e2c; border-top: 1px solid #36344b; }
QListWidget#frameList { border: 1px solid #36344b; }
QListWidget#frameList::item { padding: 2px; color: #cfcce6; }
QListWidget#frameList::item:selected { background: #5a4cc4; color: white; }

QSlider::groove:horizontal { height: 6px; background: #3b3953; border-radius: 3px; }
QSlider::sub-page:horizontal { background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #6f61f0, stop:1 #b46ae8); border-radius: 3px; }
QSlider::handle:horizontal { background: #ffffff; width: 12px; height: 12px; margin: -5px 0; border: 2px solid #8c7cff; border-radius: 8px; }

QMenu { background: #252436; border: 1px solid #47445f; border-radius: 10px; padding: 6px; }
QMenu::item { padding: 8px 30px 8px 14px; border-radius: 7px; }
QMenu::item:selected { background: #453c80; }
QMenu::separator { height: 1px; background: #3b3953; margin: 4px 8px; }

QTabWidget::pane { border: none; }
QTabBar::tab { background: transparent; padding: 8px 14px; border-bottom: 2px solid transparent; }
QTabBar::tab:selected { color: #ffffff; border-bottom: 2px solid #8c7cff; }
QTabWidget#brushSettingsSections QTabBar::tab { padding: 6px 8px; }
QScrollArea, QScrollArea > QWidget > QWidget { background: transparent; border: none; }

QLineEdit, QTextEdit, QPlainTextEdit { background: #222132; border: 1px solid #403e5a; border-radius: 10px; padding: 7px 10px; selection-background-color: #6f61f0; }
QLineEdit:focus, QTextEdit:focus, QPlainTextEdit:focus { border: 1px solid #9d90ff; }
/* Sem borda própria nas caixas numéricas: com ela o Fusion deixa de desenhar as setas. */
QSpinBox { min-height: 28px; }
QComboBox { background: #2c2b40; border: 1px solid #403e5a; border-radius: 10px; padding: 6px 10px; min-height: 22px; }
QComboBox:hover { border-color: #66628c; }
QComboBox QAbstractItemView { background: #252436; border: 1px solid #47445f; selection-background-color: #453c80; padding: 5px; }

QScrollBar:vertical, QScrollBar:horizontal { background: transparent; border: none; }
QScrollBar:vertical { width: 10px; margin: 2px; }
QScrollBar:horizontal { height: 10px; margin: 2px; }
QScrollBar::handle:vertical, QScrollBar::handle:horizontal { background: #4a4768; border-radius: 4px; min-height: 24px; min-width: 24px; }
QScrollBar::handle:vertical:hover, QScrollBar::handle:horizontal:hover { background: #6a6692; }
QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }

QGroupBox { border: 1px solid #3b3953; border-radius: 12px; margin-top: 12px; padding: 10px; }
QGroupBox::title { subcontrol-origin: margin; left: 10px; padding: 0 4px; color: #c4c0e0; }
QCheckBox { spacing: 7px; }
QCheckBox::indicator { width: 15px; height: 15px; border: 1px solid #66628c; border-radius: 5px; background: #222132; }
QCheckBox::indicator:checked { background: #7c6cf2; border-color: #b0a6ff; }

/* Área de trabalho: trilho de ferramentas e painéis acopláveis. */
QMainWindow::separator { background: #2d2b40; width: 4px; height: 4px; }
QMainWindow::separator:hover { background: #7c6cf2; }
QDockWidget { color: #ecebf5; titlebar-close-icon: none; }
QDockWidget::title { background: #252436; color: #f1f0fa; padding: 9px 12px; border-bottom: 2px solid #453c80; font-size: 12px; font-weight: 700; }
QDockWidget::close-button, QDockWidget::float-button { background: transparent; border: none; border-radius: 5px; padding: 3px; subcontrol-position: right; }
QDockWidget::close-button:hover, QDockWidget::float-button:hover { background: #3f3d59; }
QToolBar#primaryToolRail { background: #252436; border: 1px solid #36344b; border-radius: 18px; margin: 6px 4px 6px 6px; spacing: 3px; padding: 6px 3px; }
QToolBar#primaryToolRail QToolButton { background: transparent; border: 1px solid transparent; border-radius: 11px; padding: 5px; margin: 1px; }
QToolBar#primaryToolRail QToolButton:hover { background: #343250; border-color: #4f4c70; }
QToolBar#primaryToolRail QToolButton:checked { background: qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 #6f61f0, stop:1 #a45ae0); border: 1px solid #b0a6ff; }
QToolBar#primaryToolRail::separator { background: #3b3953; height: 1px; margin: 4px 8px; }
QToolButton#animatedToolButton { background: transparent; border: 1px solid transparent; border-radius: 10px; padding: 6px; }
QToolButton#animatedToolButton:hover, QToolButton#animatedToolButton:pressed, QToolButton#animatedToolButton:checked { background: transparent; border-color: transparent; }

QDialog#newCanvasDialog { background: #1b1a26; }
QToolButton#newCanvasClose { border-radius: 14px; padding: 4px 9px; }
QDialog#newCanvasDialog QLabel#dialogHeading { color: #f6f5ff; font-size: 22px; font-weight: 700; }
QDialog#newCanvasDialog QLabel#dialogSubheading, QDialog#newCanvasDialog QLabel#dialogHint { color: #a19db9; font-size: 11px; }
QDialog#newCanvasDialog QLabel#librarySectionLabel { color: #a19db9; font-size: 10px; font-weight: 700; letter-spacing: 1px; }
QDialog#newCanvasDialog QSpinBox, QDialog#newCanvasDialog QComboBox { color: #ecebf5; background: #252436; border: 1px solid #403e5a; border-radius: 9px; padding: 5px 9px; }
QDialog#newCanvasDialog QLabel#dimensionSeparator { color: #a19db9; font-size: 16px; font-weight: 700; }
)");
}
