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
    // O que a tela nova será: ilustração, animação quadro a quadro ou manuscrito.
    enum class Kind { Illustration, Animation, Manuscript };

    explicit NewCanvasDialog(QWidget *parent = nullptr);
    void addLibraryActions();
    LibraryAction libraryAction() const { return m_libraryAction; }
    QSize canvasSize() const;
    Kind kind() const { return m_kind; }
    int framesPerSecond() const;
    QColor backgroundColor() const;

protected:
    void showEvent(QShowEvent *event) override;

private:
    void setKind(Kind kind);
    QSpinBox *m_width = nullptr;
    QSpinBox *m_height = nullptr;
    QComboBox *m_background = nullptr;
    LibraryAction m_libraryAction = LibraryAction::None;
    Kind m_kind = Kind::Illustration;
    QSpinBox *m_fps = nullptr;
    QWidget *m_fpsRow = nullptr;
};
