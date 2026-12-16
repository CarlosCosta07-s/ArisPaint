#include "ui/ColorPicker.h"

#include <QMouseEvent>
#include <QConicalGradient>
#include <QPainter>
#include <QPainterPath>
#include <QtMath>
#include <cmath>

ColorPicker::ColorPicker(QWidget *parent) : QWidget(parent)
{
    setMinimumSize(180, 190);
}

void ColorPicker::setColor(const QColor &color)
{
    if (color.hsvHueF() >= 0) // cinzas não têm matiz: mantém o anterior
        m_h = color.hsvHueF();
    m_s = color.hsvSaturationF();
    m_v = color.valueF();
    m_alpha = color.alphaF();
    update();
}

void ColorPicker::setWheel(bool wheel)
{
    m_wheel = wheel;
    update();
}

qreal ColorPicker::wheelRadius() const
{
    return qMax<qreal>(20, qMin(wheelArea().width(), wheelArea().height()) / 2.0 - 2);
}

QRect ColorPicker::square() const
{
    if (!m_wheel)
        return rect().adjusted(0, 0, 0, -42);
    const qreal inner = wheelRadius() - RingWidth - 6;
    const qreal side = inner * M_SQRT2;
    const QPointF c = wheelCenter();
    return QRectF(c.x() - side / 2, c.y() - side / 2, side, side).toAlignedRect();
}

void ColorPicker::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    const QRect sq = square();
    if (m_wheel)
        p.setRenderHint(QPainter::Antialiasing);

    QLinearGradient saturation(sq.topLeft(), sq.topRight());
    saturation.setColorAt(0, Qt::white);
    saturation.setColorAt(1, QColor::fromHsvF(m_h, 1, 1));
    p.fillRect(sq, saturation);
    QLinearGradient value(sq.topLeft(), sq.bottomLeft());
    value.setColorAt(0, QColor(0, 0, 0, 0));
    value.setColorAt(1, Qt::black);
    p.fillRect(sq, value);

    const QRect hue = hueBar();
    if (m_wheel) {
        const QPointF c = wheelCenter();
        const qreal outer = wheelRadius();
        QConicalGradient ring(c, 0);
        for (int i = 0; i <= 12; ++i)
            ring.setColorAt(i / 12.0, QColor::fromHsvF((i % 12) / 12.0f, 1, 1));
        QPainterPath path;
        path.addEllipse(c, outer, outer);
        path.addEllipse(c, outer - RingWidth, outer - RingWidth);
        p.fillPath(path, ring);
    }
    QLinearGradient hueGradient(hue.topLeft(), hue.topRight());
    for (int i = 0; i <= 6; ++i)
        hueGradient.setColorAt(i / 6.0, QColor::fromHsvF((i % 6) / 6.0f, 1, 1));
    if (!m_wheel) {
        p.fillRect(hue, hueGradient);
        p.setPen(QPen(QColor(20, 20, 24, 190), 1));
        p.drawRect(hue.adjusted(0, 0, -1, -1));
    }

    const QRect alpha = alphaBar();
    constexpr int checker = 8;
    for (int y = alpha.top(); y <= alpha.bottom(); y += checker) {
        for (int x = alpha.left(); x <= alpha.right(); x += checker) {
            const bool light = ((x - alpha.left()) / checker
                                + (y - alpha.top()) / checker) % 2 == 0;
            p.fillRect(QRect(x, y, checker, checker).intersected(alpha),
                       light ? QColor(225, 225, 229) : QColor(120, 122, 130));
        }
    }
    QLinearGradient alphaGradient(alpha.topLeft(), alpha.topRight());
    const QColor opaque = QColor::fromHsvF(m_h, m_s, m_v, 1.0);
    QColor transparent = opaque;
    transparent.setAlpha(0);
    alphaGradient.setColorAt(0.0, transparent);
    alphaGradient.setColorAt(1.0, opaque);
    p.fillRect(alpha, alphaGradient);
    p.setPen(QPen(QColor(20, 20, 24, 190), 1));
    p.drawRect(alpha.adjusted(0, 0, -1, -1));

    p.setRenderHint(QPainter::Antialiasing);
    const QPointF mark(sq.left() + m_s * (sq.width() - 1),
                       sq.top() + (1 - m_v) * (sq.height() - 1));
    p.setPen(QPen(m_v > 0.6 && m_s < 0.5 ? Qt::black : Qt::white, 2));
    p.drawEllipse(mark, 5, 5);
    p.setPen(QPen(Qt::white, 2));
    if (m_wheel) {
        const qreal a = m_h * 2 * M_PI;
        const qreal r = wheelRadius() - RingWidth / 2;
        const QPointF c = wheelCenter();
        const QPointF hm(c.x() + std::cos(a) * r, c.y() - std::sin(a) * r);
        p.setBrush(QColor::fromHsvF(m_h, 1, 1));
        p.drawEllipse(hm, 7, 7);
        p.setBrush(Qt::NoBrush);
    } else {
        p.drawRect(QRectF(hue.left() + m_h * (hue.width() - 4),
                          hue.top(), 4, hue.height()));
    }
    p.setPen(QPen(Qt::white, 2));
    p.drawRect(QRectF(alpha.left() + m_alpha * (alpha.width() - 4),
                      alpha.top(), 4, alpha.height()));
}

void ColorPicker::pickAt(const QPointF &pos)
{
    if (m_onAlpha) {
        const QRect bar = alphaBar();
        m_alpha = qBound(0.0, (pos.x() - bar.left()) / qMax(1, bar.width() - 1), 1.0);
    } else if (m_onRing) {
        const QPointF d = pos - wheelCenter();
        qreal a = std::atan2(-d.y(), d.x()) / (2 * M_PI);
        if (a < 0)
            a += 1;
        m_h = qBound<qreal>(0.0, a, 0.999);
    } else if (m_onHue) {
        const QRect bar = hueBar();
        m_h = qBound(0.0, (pos.x() - bar.left()) / qMax(1, bar.width() - 1), 0.999);
    } else {
        const QRect sq = square();
        m_s = qBound(0.0, (pos.x() - sq.left()) / qMax(1, sq.width() - 1), 1.0);
        m_v = qBound(0.0, 1 - (pos.y() - sq.top()) / qMax(1, sq.height() - 1), 1.0);
    }
    update();
    emit colorChanged(color());
}

void ColorPicker::mousePressEvent(QMouseEvent *e)
{
    const QPointF position = e->position();
    m_onAlpha = alphaBar().contains(position.toPoint());
    m_onHue = !m_wheel && !m_onAlpha && hueBar().contains(position.toPoint());
    m_onRing = false;
    if (m_wheel && !m_onAlpha) {
        const QPointF d = position - wheelCenter();
        const qreal dist = std::hypot(d.x(), d.y());
        m_onRing = dist >= wheelRadius() - RingWidth - 3 && !square().contains(position.toPoint());
    }
    pickAt(position);
}

void ColorPicker::mouseMoveEvent(QMouseEvent *e)
{
    if (e->buttons() & Qt::LeftButton)
        pickAt(e->position());
}
