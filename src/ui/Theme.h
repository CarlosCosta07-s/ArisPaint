#pragma once

#include <QString>

// Tema escuro e discreto, para a atenção ficar no desenho.
inline QString arisStyleSheet()
{
    return QStringLiteral(R"(
QWidget { color: #e6e7ed; font-size: 13px; }
QMainWindow, QDialog, #bar { background: #202126; }
QToolTip { background: #30323a; color: #fff; border: 1px solid #50535e; padding: 5px 8px; }
#panel QLabel#section { color: #8d93a3; font-size: 11px; font-weight: 600; padding-right: 6px; }
QToolButton { background: transparent; border: 1px solid transparent; border-radius: 9px; padding: 6px; }
QToolButton:hover { background: #30333c; border-color: #414550; }
QToolButton:pressed, QToolButton:checked { background: #315eaa; border-color: #477ccc; }
QToolButton:disabled { color: #777b86; }
QToolButton#recordButton:checked { background: #b23a3a; border-color: #d65b5b; }
#panel { background: #282a31; border: 1px solid #41444e; border-radius: 14px; }
#panel QLabel#title { color: #f3f4f8; font-weight: 600; font-size: 14px; }
QPushButton { background: #353842; border: 1px solid #454955; border-radius: 8px; padding: 7px 14px; }
QPushButton:hover { background: #414653; border-color: #596274; }
QPushButton:pressed { background: #2c548f; }
QPushButton:checked { background: #315eaa; border-color: #477ccc; }
QPushButton[primary="true"] { background: #315eaa; border-color: #477ccc; font-weight: 600; }
QPushButton[primary="true"]:hover { background: #3a6dc2; }
QPushButton[primary="true"]:pressed { background: #2c548f; }
QDialogButtonBox QPushButton { min-width: 72px; }
QLabel#sliderValue { color: #b8c2d5; }
QToolButton#swapColorsButton, QToolButton#resetColorsButton { background: #353842; border: 1px solid #454955; border-radius: 8px; font-weight: 600; padding: 0; }
QToolButton#swapColorsButton { font-size: 19px; }
QToolButton#resetColorsButton { font-size: 11px; }
QToolButton#swapColorsButton:hover, QToolButton#resetColorsButton:hover { background: #414653; }
QListWidget#layerList { background: #20232a; border: 1px solid #383e49; border-radius: 10px; padding: 4px; }
QListWidget#layerList::item { color: #e8ebf2; border-radius: 7px; padding: 5px 7px; margin: 2px 1px; }
QListWidget#layerList::item:selected { background: #344a68; border: 1px solid #587ba8; }
#timeline { background: #232329; border-top: 1px solid #383e49; }
QListWidget#frameList { background: #1c1c20; border: 1px solid #383e49; border-radius: 8px; }
QListWidget#frameList::item { border-radius: 6px; padding: 2px; color: #c9ced9; }
QListWidget#frameList::item:selected { background: #315eaa; color: white; }
QPushButton:disabled { color: #777b86; background: #2a2c33; border-color: #353842; }
QListWidget { background: #252529; border: none; border-radius: 8px; outline: none; }
QListWidget::item { border-radius: 6px; padding: 4px; }
QListWidget::item:selected { background: #3d6fd1; }
QSlider::groove:horizontal { height: 4px; background: #48484f; border-radius: 2px; }
QSlider::sub-page:horizontal { background: #5b8ce6; border-radius: 2px; }
QSlider::handle:horizontal { background: #fff; width: 14px; height: 14px; margin: -5px 0; border-radius: 7px; }
QMenu { background: #2d2d32; border: 1px solid #45454d; padding: 4px; }
QMenu::item { padding: 6px 28px 6px 16px; border-radius: 4px; }
QMenu::item:selected { background: #3d6fd1; }
QMenu::separator { height: 1px; background: #45454d; margin: 4px 8px; }
QTabWidget::pane { border: none; }
QTabBar::tab { background: transparent; padding: 6px 18px; border-bottom: 2px solid transparent; }
QTabBar::tab:selected { border-bottom: 2px solid #5b8ce6; }
QTabWidget#brushSettingsSections QTabBar::tab { padding: 6px 8px; }
QScrollArea, QScrollArea > QWidget > QWidget { background: transparent; border: none; }
QListView { background: #252529; border: none; border-radius: 8px; outline: none; }
QListView::item { border-radius: 6px; padding: 3px; }
QListView::item:selected { background: #3d6fd1; }
QLineEdit, QTextEdit, QPlainTextEdit { background: #25272e; border: 1px solid #414550; border-radius: 7px; padding: 6px 8px; selection-background-color: #315eaa; }
QLineEdit:focus, QTextEdit:focus, QPlainTextEdit:focus { border: 1px solid #6497e8; }
/* Sem borda própria nas caixas numéricas: com ela o Fusion deixa de desenhar as setas. */
QSpinBox { min-height: 28px; }
QComboBox { background: #333640; border: 1px solid #454955; border-radius: 7px; padding: 5px 9px; min-height: 20px; }
QComboBox:hover { border-color: #626b7c; }
QComboBox QAbstractItemView { background: #292c34; border: 1px solid #4a4f5c; selection-background-color: #315eaa; padding: 4px; }
QScrollBar:vertical { background: #24262d; width: 10px; margin: 2px; }
QScrollBar::handle:vertical { background: #505563; min-height: 24px; border-radius: 5px; }
QScrollBar::handle:vertical:hover { background: #687286; }
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
QGroupBox { border: 1px solid #414550; border-radius: 8px; margin-top: 10px; padding-top: 8px; }
QGroupBox::title { subcontrol-origin: margin; left: 10px; padding: 0 4px; color: #b8c2d5; }
QCheckBox { spacing: 7px; }
QCheckBox::indicator { width: 15px; height: 15px; border: 1px solid #616775; border-radius: 4px; background: #262932; }
QCheckBox::indicator:checked { background: #477ccc; border-color: #72a0ed; }
/* Acabamento da interface: hierarquia tipográfica, foco e superfícies consistentes. */
QWidget { font-family: "Segoe UI", "Noto Sans", sans-serif; }
QMainWindow { background: #20232b; }
#bar { background: #252832; border-bottom: 1px solid #3a3f4a; }
QToolButton { border-radius: 8px; padding: 7px; }
QToolButton:focus, QPushButton:focus, QComboBox:focus, QLineEdit:focus {
    border: 1px solid #76a2e8;
}
QPushButton { min-height: 20px; }
QPushButton[primary="true"] { background: #376cc0; border-color: #4c7fd0; }
QPushButton[primary="true"]:hover { background: #447bcf; border-color: #6d9be0; }
QLineEdit, QTextEdit, QPlainTextEdit {
    background: #252a33; border: 1px solid #414957; border-radius: 8px;
    padding: 7px 9px; selection-background-color: #376cc0;
}
QComboBox {
    background: #2b303a; border: 1px solid #434b59; border-radius: 8px;
    padding: 6px 10px; min-height: 22px;
}
QComboBox:hover { border-color: #66758b; }
QComboBox QAbstractItemView {
    background: #292e38; border: 1px solid #495363; selection-background-color: #345b91;
    padding: 5px;
}
QMenu { background: #292e38; border: 1px solid #48515f; border-radius: 8px; padding: 5px; }
QMenu::item { padding: 8px 30px 8px 14px; border-radius: 5px; }
QMenu::item:selected { background: #354b6b; }
QGroupBox { border: 1px solid #414957; border-radius: 10px; margin-top: 12px; padding: 10px; }
QGroupBox::title { color: #b8c2d5; }
QTabBar::tab { padding: 8px 14px; }
QTabBar::tab:selected { color: #ffffff; border-bottom: 2px solid #78a3e5; }
QScrollBar:vertical, QScrollBar:horizontal { background: #242830; border: none; }
QScrollBar::handle:vertical, QScrollBar::handle:horizontal {
    background: #505b6b; border-radius: 5px; min-height: 24px; min-width: 24px;
}
QScrollBar::handle:vertical:hover, QScrollBar::handle:horizontal:hover { background: #68788f; }
QStatusBar { background: #242830; color: #aeb8c8; border-top: 1px solid #3a404b; }
QToolTip { border-radius: 5px; }
/* Desktop workspace: tool rail and movable dock panels. */
QMainWindow::separator {
    background: #343a46;
    width: 4px;
    height: 4px;
}
QMainWindow::separator:hover { background: #5b82bd; }
QDockWidget { color: #e6eaf2; titlebar-close-icon: none; }
QDockWidget::title {
    background: #292e38; color: #dfe5ef;
    padding: 8px 10px; border-bottom: 1px solid #414957;
    font-size: 12px; font-weight: 700;
}
QDockWidget::close-button, QDockWidget::float-button {
    background: transparent; border: none; border-radius: 4px;
    padding: 3px; subcontrol-position: right;
}
QDockWidget::close-button:hover, QDockWidget::float-button:hover {
    background: #3d4656;
}
QToolBar#primaryToolRail {
    background: #222731; border: none; border-right: 1px solid #3b4350;
    spacing: 3px; padding: 5px 3px;
}
QToolBar#primaryToolRail QToolButton {
    background: transparent; border: 1px solid transparent;
    border-radius: 7px; padding: 5px; margin: 1px;
}
QToolBar#primaryToolRail QToolButton:hover {
    background: #303a49; border-color: #46566e;
}
QToolBar#primaryToolRail QToolButton:checked {
    background: #2f4d77; border: 1px solid #648ac0;
}
QToolButton#animatedToolButton {
    background: transparent; border: 1px solid transparent;
    border-radius: 8px; padding: 6px;
}
QToolButton#animatedToolButton:hover,
QToolButton#animatedToolButton:pressed,
QToolButton#animatedToolButton:checked {
    background: transparent; border-color: transparent;
}

QToolBar#primaryToolRail::separator {
    background: #424a58; height: 1px; margin: 4px 8px;
}

QDialog#newCanvasDialog { background: #20242c; }
QDialog#newCanvasDialog QLabel#dialogHeading { color: #f2f4f8; font-size: 22px; font-weight: 700; }
QDialog#newCanvasDialog QLabel#dialogSubheading,
QDialog#newCanvasDialog QLabel#dialogHint { color: #aeb8c8; font-size: 11px; }
QDialog#newCanvasDialog QLabel#librarySectionLabel {
    color: #9da8bb; font-size: 10px; font-weight: 700; letter-spacing: 1px;
}
QDialog#newCanvasDialog QPushButton#canvasPresetCard {
    background: #292f39; color: #e8edf5; border: 1px solid #414b5a;
    border-radius: 10px; padding: 12px 16px; text-align: left; font-weight: 600;
}
QDialog#newCanvasDialog QPushButton#canvasPresetCard:hover {
    background: #343d4c; border-color: #7189ad;
}
QDialog#newCanvasDialog QPushButton#canvasPresetCard:checked {
    background: #2d4568; border: 2px solid #75a0df; color: #ffffff;
}
QDialog#newCanvasDialog QSpinBox, QDialog#newCanvasDialog QComboBox {
    color: #e7eaf0; background: #292f39; border: 1px solid #414b5a;
    border-radius: 7px; padding: 5px 9px;
}
QDialog#newCanvasDialog QLabel#dimensionSeparator {
    color: #98a3b5; font-size: 16px; font-weight: 700;
}


)");
}
