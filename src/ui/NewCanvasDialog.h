#pragma once

#include <QColor>
#include <QDialog>
#include <QSize>

class QComboBox;
class QShowEvent;
class QSpinBox;

class NewCanvasDialog final : public QDialog
{
public:
    // Atalhos extras oferecidos quando o painel é aberto pela galeria.
    enum class LibraryAction { None, NewFolder, ImportPhoto };

    explicit NewCanvasDialog(QWidget *parent = nullptr);
    void addLibraryActions();
    LibraryAction libraryAction() const { return m_libraryAction; }
    QSize canvasSize() const;
    QColor backgroundColor() const;

protected:
    void showEvent(QShowEvent *event) override;

private:
    QSpinBox *m_width = nullptr;
    QSpinBox *m_height = nullptr;
    QComboBox *m_background = nullptr;
    LibraryAction m_libraryAction = LibraryAction::None;
};
