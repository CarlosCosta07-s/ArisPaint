#pragma once

#include <QColor>
#include <QDialog>
#include <QSize>

class QComboBox;
class QSpinBox;

class NewCanvasDialog final : public QDialog
{
public:
    explicit NewCanvasDialog(QWidget *parent = nullptr);
    QSize canvasSize() const;
    QColor backgroundColor() const;

private:
    QSpinBox *m_width = nullptr;
    QSpinBox *m_height = nullptr;
    QComboBox *m_background = nullptr;
};
