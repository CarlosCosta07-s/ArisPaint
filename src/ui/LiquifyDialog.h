#pragma once

#include "core/Liquify.h"

#include <QDialog>
#include <QTimer>
#include <QWidget>

class Document;

// Área de desenho da deformação: mostra a camada ativa junto das demais.
class LiquifyView : public QWidget {
    Q_OBJECT
public:
    // "coverage" (opcional) limita a deformação à seleção.
    LiquifyView(const Document &doc, const QImage &coverage, QWidget *parent = nullptr);

    Liquify &liquify() { return m_liquify; }
    void setMode(Liquify::Mode mode) { m_mode = mode; }
    void setRadius(int radius) { m_radius = radius; update(); }
    void setStrength(qreal strength) { m_strength = strength; }
    void reset();
    QPointF toWidget(const QPointF &image) const;

signals:
    void changed();

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    QRectF pageRect() const;
    QPointF toImage(const QPointF &widget) const;
    void stroke(const QPointF &from, const QPointF &to);
    void compose(const QRect &area);

    const Document &m_doc;
    QImage m_coverage;
    Liquify m_liquify;
    QImage m_layer;    // resultado já limitado à seleção
    QImage m_composed; // o que aparece na tela
    Liquify::Mode m_mode = Liquify::Mode::Push;
    int m_radius = 60;
    qreal m_strength = 0.6;
    QTimer m_hold; // inflar e girar continuam agindo com o botão parado
    QPointF m_last;
    QPointF m_cursor;
    bool m_down = false;
    bool m_hovering = false;
};

class LiquifyDialog : public QDialog {
    Q_OBJECT
public:
    LiquifyDialog(const Document &doc, const QImage &coverage, QWidget *parent = nullptr);

    bool isChanged() const { return m_view->liquify().isChanged(); }
    const QImage &result() const { return m_view->liquify().result(); }

private:
    LiquifyView *m_view = nullptr;
};
