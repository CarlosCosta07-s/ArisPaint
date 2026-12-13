#include "core/Balloon.h"

#include <QFontMetrics>
#include <QPainter>
#include <QPainterPath>
#include <QtMath>

#include <cmath>

namespace Comic {

namespace {

QPointF onEllipse(const QRectF &r, qreal radians, qreal scale = 1.0)
{
    return r.center() + QPointF(std::cos(radians) * r.width() / 2 * scale,
                                std::sin(radians) * r.height() / 2 * scale);
}

QPainterPath bodyPath(const Balloon &b)
{
    const QRectF r = b.body;
    QPainterPath path;
    path.setFillRule(Qt::WindingFill);
    switch (b.shape) {
    case Balloon::Shape::Oval:
        path.addEllipse(r);
        break;
    case Balloon::Shape::Rounded: {
        const qreal radius = qMin(r.width(), r.height()) * 0.28;
        path.addRoundedRect(r, radius, radius);
        break;
    }
    case Balloon::Shape::Caption:
        path.addRect(r);
        break;
    case Balloon::Shape::Shout: {
        constexpr int Spikes = 16;
        for (int i = 0; i < Spikes * 2; ++i) {
            // Pontas alternadas; duas alturas dão um ar menos mecânico.
            const qreal scale = i % 2 ? 0.76 : (i % 4 ? 0.93 : 1.0);
            const QPointF point = onEllipse(r, i * M_PI / Spikes, scale);
            i == 0 ? path.moveTo(point) : path.lineTo(point);
        }
        path.closeSubpath();
        break;
    }
    case Balloon::Shape::Thought: {
        constexpr int Puffs = 12;
        QPainterPath cloud;
        cloud.addEllipse(r.center(), r.width() * 0.40, r.height() * 0.40);
        for (int i = 0; i < Puffs; ++i) {
            QPainterPath puff;
            puff.addEllipse(onEllipse(r, i * 2 * M_PI / Puffs, 0.78),
                            r.width() * 0.13, r.height() * 0.13);
            cloud = cloud.united(puff);
        }
        return cloud;
    }
    }
    return path;
}

qreal tailAngle(Balloon::Tail tail)
{
    switch (tail) { // graus, com o eixo y para baixo
    case Balloon::Tail::DownLeft: return 118;
    case Balloon::Tail::Down: return 90;
    case Balloon::Tail::DownRight: return 62;
    case Balloon::Tail::Left: return 180;
    case Balloon::Tail::Right: return 0;
    case Balloon::Tail::UpLeft: return 242;
    case Balloon::Tail::Up: return 270;
    case Balloon::Tail::UpRight: return 298;
    case Balloon::Tail::None: break;
    }
    return 90;
}

bool fits(const Balloon &b, int size, const QRect &area)
{
    QFont font = b.font;
    font.setPixelSize(size);
    const QRect used = QFontMetrics(font).boundingRect(
        QRect(0, 0, area.width(), 100000), Qt::AlignHCenter | Qt::TextWordWrap, b.text);
    return used.width() <= area.width() && used.height() <= area.height();
}

}

QRectF textArea(const Balloon &b)
{
    qreal scale = 0.70;
    switch (b.shape) {
    case Balloon::Shape::Oval: scale = 0.70; break;
    case Balloon::Shape::Rounded: scale = 0.84; break;
    case Balloon::Shape::Thought: scale = 0.66; break;
    case Balloon::Shape::Shout: scale = 0.58; break;
    case Balloon::Shape::Caption: scale = 0.90; break;
    }
    const QSizeF size = b.body.size() * scale;
    return QRectF(b.body.center() - QPointF(size.width() / 2, size.height() / 2), size);
}

int fittedFontSize(const Balloon &b)
{
    const QRect area = textArea(b).toRect();
    int low = 6;
    int high = qBound(6, area.height(), 600);
    while (low < high) {
        const int middle = (low + high + 1) / 2;
        if (fits(b, middle, area))
            low = middle;
        else
            high = middle - 1;
    }
    return low;
}

QImage balloonLayer(const QSize &page, const Balloon &b)
{
    if (page.isEmpty() || b.body.width() < 4 || b.body.height() < 4)
        return QImage();
    QImage image(page, QImage::Format_ARGB32_Premultiplied);
    if (image.isNull())
        return image;
    image.fill(Qt::transparent);

    QPainter p(&image);
    p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    const qreal border = qMax(0.0, b.border);
    const QPen outline = border > 0
        ? QPen(Qt::black, border, Qt::SolidLine, Qt::RoundCap, Qt::MiterJoin)
        : QPen(Qt::NoPen);

    QPainterPath shape = bodyPath(b);
    const bool tail = b.tail != Balloon::Tail::None && b.shape != Balloon::Shape::Caption;
    const qreal angle = qDegreesToRadians(tailAngle(b.tail));
    const QPointF direction(std::cos(angle), std::sin(angle));
    const QPointF edge = onEllipse(b.body, angle);
    const qreal small = qMin(b.body.width(), b.body.height());

    if (tail && b.shape != Balloon::Shape::Thought) {
        const QPointF base = onEllipse(b.body, angle, 0.6);
        const QPointF side(-direction.y() * small * 0.13, direction.x() * small * 0.13);
        QPainterPath spike;
        spike.moveTo(base + side);
        spike.lineTo(edge + direction * b.tailLength);
        spike.lineTo(base - side);
        spike.closeSubpath();
        shape = shape.united(spike);
    }
    p.setPen(outline);
    p.setBrush(Qt::white);
    p.drawPath(shape.simplified());

    if (tail && b.shape == Balloon::Shape::Thought) {
        // Pensamento: bolhas cada vez menores no lugar do rabicho.
        for (int i = 0; i < 3; ++i) {
            const qreal radius = small * (0.075 - i * 0.02);
            p.drawEllipse(edge + direction * (b.tailLength * (0.25 + 0.375 * i)), radius, radius);
        }
    }

    if (!b.text.trimmed().isEmpty()) {
        QFont font = b.font;
        font.setPixelSize(b.fontSize > 0 ? b.fontSize : fittedFontSize(b));
        p.setFont(font);
        p.setPen(Qt::black);
        p.drawText(textArea(b), Qt::AlignCenter | Qt::TextWordWrap, b.text);
    }
    return image;
}

}
