#pragma once

#include <QFrame>
#include <QHash>
#include <QImage>
#include <QTimer>

class Canvas;
class Document;
class QCheckBox;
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
    void setPlaying(bool on);
    void exportAnimation();

private:
    void sync();    // mostra na tela o quadro da camada ativa
    void rebuild(); // miniaturas e papel de seda

    Document *m_doc;
    Canvas *m_canvas;
    QListWidget *m_list;
    QToolButton *m_playButton;
    QSpinBox *m_fps;
    QCheckBox *m_onion;
    QCheckBox *m_background;
    QTimer m_play;
    QTimer m_refresh;
    QVector<QImage> m_playback;
    QHash<QByteArray, QImage> m_thumbnails;
    int m_position = 0;
    bool m_updating = false;
};
