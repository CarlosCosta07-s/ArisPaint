#pragma once

#include <QWidget>

// Seletor HSV com controles separados de matiz e transparência.
class ColorPicker : public QWidget {
    Q_OBJECT
public:
    explicit ColorPicker(QWidget *parent = nullptr);
    void setColor(const QColor &color);
    QColor color() const { return QColor::fromHsvF(m_h, m_s, m_v, m_alpha); }
    QSize sizeHint() const override { return {260, 244}; }

signals:
    void colorChanged(const QColor &color);

protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;

private:
    QRect square() const { return rect().adjusted(0, 0, 0, -42); }
    QRect hueBar() const { return QRect(0, height() - 38, width(), 16); }
    QRect alphaBar() const { return QRect(0, height() - 18, width(), 16); }
    void pickAt(const QPointF &pos);

    float m_h = 0, m_s = 0, m_v = 0, m_alpha = 1;
    bool m_onHue = false;
    bool m_onAlpha = false;
};
