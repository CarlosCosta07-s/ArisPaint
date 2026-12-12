#include "ui/ColorPicker.h"

#include <QMouseEvent>
#include <QPainter>

ColorPicker::ColorPicker(QWidget *parent) : QWidget(parent)
{
    setMinimumSize(180, 170);
}

void ColorPicker::setColor(const QColor &color)
{
    if (color.hsvHueF() >= 0) // cinzas não têm matiz: mantém o anterior
        m_h = color.hsvHueF();
    m_s = color.hsvSaturationF();
    m_v = color.valueF();
    update();
}

void ColorPicker::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    const QRect sq = square();

    QLinearGradient saturation(sq.topLeft(), sq.topRight());
    saturation.setColorAt(0, Qt::white);
    saturation.setColorAt(1, QColor::fromHsvF(m_h, 1, 1));
    p.fillRect(sq, saturation);
    QLinearGradient value(sq.topLeft(), sq.bottomLeft());
    value.setColorAt(0, QColor(0, 0, 0, 0));
    value.setColorAt(1, Qt::black);
    p.fillRect(sq, value);

    const QRect bar = hueBar();
    QLinearGradient hue(bar.topLeft(), bar.topRight());
    for (int i = 0; i <= 6; ++i)
        hue.setColorAt(i / 6.0, QColor::fromHsvF((i % 6) / 6.0f, 1, 1));
    p.fillRect(bar, hue);

    p.setRenderHint(QPainter::Antialiasing);
    const QPointF mark(sq.left() + m_s * (sq.width() - 1), sq.top() + (1 - m_v) * (sq.height() - 1));
    p.setPen(QPen(m_v > 0.6 && m_s < 0.5 ? Qt::black : Qt::white, 2));
    p.drawEllipse(mark, 5, 5);
    p.setPen(QPen(Qt::white, 2));
    p.drawRect(QRectF(bar.left() + m_h * (bar.width() - 4), bar.top(), 4, bar.height()));
}

void ColorPicker::pickAt(const QPointF &pos)
{
    if (m_onHue) {
        m_h = qBound(0.0, pos.x() / qMax(1, width() - 1), 0.999);
    } else {
        const QRect sq = square();
        m_s = qBound(0.0, pos.x() / qMax(1, sq.width() - 1), 1.0);
        m_v = qBound(0.0, 1 - pos.y() / qMax(1, sq.height() - 1), 1.0);
    }
    update();
    emit colorChanged(color());
}

void ColorPicker::mousePressEvent(QMouseEvent *e)
{
    m_onHue = e->position().y() >= square().bottom() + 1;
    pickAt(e->position());
}

void ColorPicker::mouseMoveEvent(QMouseEvent *e)
{
    if (e->buttons() & Qt::LeftButton)
        pickAt(e->position());
}
