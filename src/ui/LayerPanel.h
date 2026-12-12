#pragma once

#include <QWidget>

class Canvas;
class Document;
class QComboBox;
class QListWidget;
class QSlider;

class LayerPanel : public QWidget {
    Q_OBJECT
public:
    LayerPanel(Document *doc, Canvas *canvas, QWidget *parent = nullptr);

private:
    void refresh();
    int toIndex(int row) const; // a lista mostra o topo primeiro

    Document *m_doc;
    Canvas *m_canvas;
    QListWidget *m_list;
    QComboBox *m_blend;
    QSlider *m_opacity;
    bool m_refreshing = false;
};
