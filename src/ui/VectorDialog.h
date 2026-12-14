#pragma once

#include "core/VectorLayer.h"

#include <QDialog>
#include <QWidget>

class Document;
class QMouseEvent;
class QCheckBox;
class QPushButton;
class QSlider;

// Edição dos traços: escolher, mover e inserir pontos, espessura e cor.
class VectorView : public QWidget {
    Q_OBJECT
public:
    VectorView(const Document &doc, int layer, const QVector<VectorStroke> &strokes,
               QWidget *parent = nullptr);

    const QVector<VectorStroke> &strokes() const { return m_strokes; }
    int selected() const { return m_selected; }
    void select(int stroke);
    void setWidth(qreal width);
    void setColor(const QColor &color);
    void setFilled(bool filled);
    void removeSelected();
    QPointF toWidget(const QPointF &image) const;

signals:
    void selectionChanged();

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;

private:
    QRectF pageRect() const;
    QPointF toImage(const QPointF &widget) const;
    void compose();

    const Document &m_doc;
    int m_layer;
    QVector<VectorStroke> m_strokes;
    QImage m_composed;
    int m_selected = -1;
    int m_point = -1;    // ponto arrastado
    bool m_body = false; // arrastando o traço inteiro
    QPointF m_last;
};

class VectorDialog : public QDialog {
    Q_OBJECT
public:
    VectorDialog(const Document &doc, int layer, const QVector<VectorStroke> &strokes,
                 QWidget *parent = nullptr);

    const QVector<VectorStroke> &strokes() const { return m_view->strokes(); }

private:
    void refresh();

    VectorView *m_view;
    QSlider *m_width;
    QPushButton *m_color;
    QCheckBox *m_fill;
    QPushButton *m_remove;
    bool m_refreshing = false;
};
