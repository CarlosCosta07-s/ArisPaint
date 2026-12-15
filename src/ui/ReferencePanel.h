#pragma once

#include <QDialog>

class Canvas;
class QCheckBox;
class QLabel;
class QSlider;

// Janela flutuante da imagem de referência: miniatura, visibilidade, opacidade,
// tamanho, espelhamento e conta-gotas direto na referência.
class ReferencePanel final : public QDialog
{
    Q_OBJECT
public:
    ReferencePanel(Canvas *canvas, QWidget *parent = nullptr);
    void refresh(); // lê o estado atual da tela

signals:
    void openRequested();
    void pasteRequested();
    void removeRequested();
    void colorPicked(const QColor &color);

protected:
    void showEvent(QShowEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    QColor colorAt(const QPoint &labelPoint) const;

    Canvas *m_canvas;
    QLabel *m_thumb;
    QLabel *m_hint;
    QCheckBox *m_visible;
    QSlider *m_opacity;
    QSlider *m_scale;
    QLabel *m_opacityValue;
    QLabel *m_scaleValue;
    QWidget *m_controls;
};
