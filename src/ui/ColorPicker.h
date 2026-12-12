#pragma once

#include <QWidget>

// Seletor HSV: quadrado de saturação/brilho e barra de matiz.
class ColorPicker : public QWidget {
    Q_OBJECT
public:
    explicit ColorPicker(QWidget *parent = nullptr);
    void setColor(const QColor &color);
    QColor color() const { return QColor::fromHsvF(m_h, m_s, m_v); }
    QSize sizeHint() const override { return {220, 200}; }

signals:
    void colorChanged(const QColor &color);

protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;

private:
    QRect square() const { return rect().adjusted(0, 0, 0, -24); }
    QRect hueBar() const { return QRect(0, height() - 18, width(), 18); }
    void pickAt(const QPointF &pos);

    float m_h = 0, m_s = 0, m_v = 0;
    bool m_onHue = false;
};
