#pragma once

#include <QFrame>

class QCheckBox;
class QComboBox;
class QPushButton;

// Painel rápido de exibição, aberto pelo botão da barra superior: referência, grade,
// guias do manuscrito e o modo de desenho ao ampliar.
class ViewOptionsPopup final : public QFrame
{
    Q_OBJECT
public:
    enum class Zoom { Auto = 0, Smooth = 1, Pixelated = 2 };

    explicit ViewOptionsPopup(QWidget *parent = nullptr);
    // Atualiza os controles sem disparar sinais.
    void setState(bool referenceShown, bool referenceAvailable, bool gridShown, int gridSpacing,
                  bool guidesShown, bool guidesAvailable, Zoom zoom);

signals:
    void referenceToggled(bool shown);
    void referenceSettingsRequested();
    void gridToggled(bool shown);
    void gridSpacingChanged(int spacing);
    void guidesToggled(bool shown);
    void zoomModeChanged(int mode);

private:
    QCheckBox *m_reference;
    QCheckBox *m_grid;
    QComboBox *m_spacing;
    QCheckBox *m_guides;
    QPushButton *m_zoom[3];
};
