#pragma once

#include <QString>

// Tema escuro e discreto, para a atenção ficar no desenho.
inline QString arisStyleSheet()
{
    return QStringLiteral(R"(
QWidget { color: #e1e1e6; font-size: 13px; }
QMainWindow, QDialog, #bar { background: #252529; }
QToolTip { background: #38383e; color: #fff; border: 1px solid #4a4a52; padding: 4px 6px; }
QToolButton { background: transparent; border: none; border-radius: 8px; padding: 6px; }
QToolButton:hover { background: #38383e; }
QToolButton:pressed, QToolButton:checked { background: #3d6fd1; }
#panel { background: #2d2d32; border: 1px solid #45454d; border-radius: 12px; }
#panel QLabel#title { font-weight: bold; font-size: 14px; }
QPushButton { background: #3a3a41; border: none; border-radius: 8px; padding: 7px 14px; }
QPushButton:hover { background: #46464e; }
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
QScrollArea, QScrollArea > QWidget > QWidget { background: transparent; border: none; }
QListView { background: #252529; border: none; border-radius: 8px; outline: none; }
QListView::item { border-radius: 6px; padding: 3px; }
QListView::item:selected { background: #3d6fd1; }
QLineEdit { background: #3a3a41; border: none; border-radius: 6px; padding: 5px 8px; }
QComboBox, QSpinBox { background: #3a3a41; border: none; border-radius: 6px; padding: 4px 8px; }
)");
}
