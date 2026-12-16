#pragma once

#include <QColor>
#include <QWidget>

class QButtonGroup;
class QLabel;
class QSlider;
class QToolButton;

// Controles numéricos da cor: RGB ou HSB, cada canal com barra e botões − / +.
class ColorSliders final : public QWidget
{
    Q_OBJECT
public:
    enum class Mode { Palette, Rgb, Hsb };

    explicit ColorSliders(QWidget *parent = nullptr);
    void setColor(const QColor &color); // não emite colorChanged
    QColor color() const;
    Mode mode() const { return m_mode; }
    void setMode(Mode mode);

signals:
    void colorChanged(const QColor &color);

private:
    void refresh();
    void edited();

    QColor m_color{Qt::black};
    Mode m_mode = Mode::Rgb;
    QSlider *m_sliders[4];
    QLabel *m_values[4];
    QLabel *m_names[4];
    QToolButton *m_rgbButton;
    QToolButton *m_hsbButton;
    QToolButton *m_paletteButton;
    QWidget *m_sliderPage;
    QWidget *m_palettePage;
    bool m_updating = false;
    int m_hueMemory = 0; // o matiz não se perde quando a cor fica cinza
};
