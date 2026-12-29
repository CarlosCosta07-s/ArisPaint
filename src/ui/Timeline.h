#pragma once

#include <QFrame>
#include <QElapsedTimer>
#include <QHash>
#include <QImage>
#include <QTimer>

class Canvas;
class Document;
class QCheckBox;
class QComboBox;
class QLabel;
class QListWidget;
class QSpinBox;
class QToolButton;

// Linha do tempo da animação. O quadro em edição é o da camada ativa.
class Timeline : public QFrame {
    Q_OBJECT
public:
    Timeline(Document *doc, Canvas *canvas, QWidget *parent = nullptr);

    bool playing() const { return m_play.isActive(); }
    int frameCount() const;
    int currentFrame() const; // -1 quando a camada ativa é o fundo
    void selectFrame(int frame);
    void addFrame();
    void duplicateFrame();
    void removeFrame();
    void moveFrame(int delta);
    void moveSelectedFrames(int delta);
    void setPlaying(bool on);
    void exportAnimation();
    void previewAnimation();
    void editAudio();
    void editOnionAppearance();
    int frameHold() const; // duração do quadro atual, em tempos

private:
    void sync();    // mostra na tela o quadro da camada ativa
    void syncFrameNumber(); // mantém o campo de navegação alinhado ao quadro ativo
    void refreshInfo(); // duração total e quantidade de quadros selecionados
    void rebuild(); // miniaturas e papel de seda

    Document *m_doc;
    Canvas *m_canvas;
    QListWidget *m_list;
    QToolButton *m_playButton;
    QSpinBox *m_fps;
    QSpinBox *m_frameNumber;
    QCheckBox *m_onion;
    QCheckBox *m_background;
    QComboBox *m_playbackMode;
    QSpinBox *m_hold;
    QSpinBox *m_onionBefore;
    QSpinBox *m_onionAfter;
    QToolButton *m_onionAppearanceButton;
    QToolButton *m_audioButton;
    QLabel *m_info;
    QTimer m_play;
    QTimer m_refresh;
    QElapsedTimer m_playClock;
    QVector<QImage> m_playback;
    QVector<int> m_playMap; // tempo da reprodução -> quadro mostrado
    QHash<QByteArray, QImage> m_thumbnails;
    int m_position = 0;
    int m_playStartPosition = 0;
    bool m_updating = false;
};
