#include "ui/Icons.h"

#include <QBrush>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>

namespace {

void draw(QPainter &p, Icons::Id id)
{
    using Id = Icons::Id;
    auto line = [&p](qreal x1, qreal y1, qreal x2, qreal y2) { p.drawLine(QPointF(x1, y1), QPointF(x2, y2)); };
    auto poly = [&p](std::initializer_list<QPointF> points) { p.drawPolyline(QPolygonF(points)); };
    auto shape = [&p](std::initializer_list<QPointF> points) { p.drawPolygon(QPolygonF(points)); };

    switch (id) {
    case Id::Menu:
        line(4, 7, 20, 7); line(4, 12, 20, 12); line(4, 17, 20, 17);
        break;
    case Id::Undo:
    case Id::Redo: {
        if (id == Id::Redo) { p.translate(24, 0); p.scale(-1, 1); }
        QPainterPath path(QPointF(6, 9));
        path.lineTo(14, 9);
        path.cubicTo(21, 9, 21, 18, 14, 18);
        path.lineTo(10, 18);
        p.drawPath(path);
        poly({{10, 5}, {6, 9}, {10, 13}});
        break;
    }
    case Id::Save:
        shape({{5, 4}, {16, 4}, {20, 8}, {20, 20}, {5, 20}});
        p.drawRect(QRectF(8, 13, 9, 7));
        line(9, 7, 14, 7);
        break;
    case Id::Export:
        poly({{5, 14}, {5, 20}, {19, 20}, {19, 14}});
        line(12, 15, 12, 4); poly({{7, 9}, {12, 4}, {17, 9}});
        break;
    case Id::Mirror:
        line(12, 3, 12, 21);
        shape({{9, 7}, {3, 17}, {9, 17}}); shape({{15, 7}, {21, 17}, {15, 17}});
        break;
    case Id::Fit:
        poly({{4, 9}, {4, 4}, {9, 4}}); poly({{15, 4}, {20, 4}, {20, 9}});
        poly({{20, 15}, {20, 20}, {15, 20}}); poly({{9, 20}, {4, 20}, {4, 15}});
        break;
    case Id::Brush: {
        shape({{19, 3}, {21, 5}, {12, 15}, {9, 12}});
        QPainterPath tip(QPointF(9, 14));
        tip.cubicTo(5, 14, 7, 19, 3, 20);
        tip.cubicTo(8, 22, 12, 20, 11, 16);
        tip.closeSubpath();
        p.drawPath(tip);
        break;
    }
    case Id::Eraser:
        shape({{4, 15}, {14, 5}, {20, 11}, {12, 19}, {8, 19}});
        line(9, 10, 15, 16); line(12, 19, 21, 19);
        break;
    case Id::Fill: {
        shape({{4, 12}, {11, 5}, {18, 12}, {11, 19}});
        line(11, 5, 8, 2); line(4, 12, 18, 12);
        QPainterPath drop(QPointF(20, 15));
        drop.cubicTo(24, 20, 16, 20, 20, 15);
        p.drawPath(drop);
        break;
    }
    case Id::Picker:
        shape({{4, 20}, {5, 16}, {14, 7}, {17, 10}, {8, 19}});
        line(12, 5, 19, 12); line(16, 8, 20, 4);
        break;
    case Id::Line:
        line(5, 19, 19, 5);
        break;
    case Id::Bezier: {
        QPainterPath curve(QPointF(3, 18));
        curve.cubicTo(5, 2, 19, 2, 21, 18);
        p.drawPath(curve);
        QPen controls = p.pen();
        controls.setStyle(Qt::DashLine);
        controls.setWidthF(1.0);
        p.setPen(controls);
        line(3, 18, 5, 7);
        line(21, 18, 19, 7);
        const QColor iconColor = p.pen().color();
        p.setPen(QPen(iconColor, 1.5));
        p.setBrush(iconColor);
        p.drawEllipse(QPointF(3, 18), 2.2, 2.2);
        p.drawEllipse(QPointF(21, 18), 2.2, 2.2);
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(QPointF(5, 7), 1.8, 1.8);
        p.drawEllipse(QPointF(19, 7), 1.8, 1.8);
        break;
    }
    case Id::Gradient:
        line(4, 18, 20, 6);
        p.drawEllipse(QRectF(2, 16, 4, 4));
        p.drawEllipse(QRectF(18, 4, 4, 4));
        line(5, 6, 19, 6);
        line(5, 18, 19, 18);
        break;
    case Id::Rectangle:
        p.drawRect(QRectF(4, 6, 16, 12));
        break;
    case Id::RotatedRectangle: {
        QPolygonF rectangle;
        rectangle << QPointF(7, 3) << QPointF(21, 7)
                  << QPointF(17, 21) << QPointF(3, 17);
        p.drawPolygon(rectangle);
        break;
    }
    case Id::Ellipse:
        p.drawEllipse(QRectF(4, 5, 16, 14));
        break;
    case Id::Polygon:
        shape({{12, 3}, {21, 9}, {18, 20}, {6, 20}, {3, 9}});
        break;
    case Id::Star:
        shape({{12, 2}, {14.4, 8.2}, {21, 8.5}, {16, 12.8}, {17.8, 20},
               {12, 16.2}, {6.2, 20}, {8, 12.8}, {3, 8.5}, {9.6, 8.2}});
        break;
    case Id::Select: {
        QPen pen = p.pen();
        pen.setDashPattern({1.5, 2});
        p.setPen(pen);
        p.drawRect(QRectF(4, 5, 16, 14));
        break;
    }
    case Id::Transform:
        p.drawRect(QRectF(7, 7, 10, 10));
        for (const QPointF &c : {QPointF(7, 7), QPointF(17, 7), QPointF(7, 17), QPointF(17, 17)})
            p.drawEllipse(c, 2, 2);
        break;
    case Id::Hand: {
        QPainterPath hand(QPointF(8, 14));
        hand.lineTo(8, 6); hand.lineTo(11, 6); hand.lineTo(11, 4); hand.lineTo(14, 4);
        hand.lineTo(14, 6); hand.lineTo(17, 6); hand.lineTo(17, 16);
        hand.cubicTo(17, 22, 9, 22, 7, 18);
        hand.lineTo(4, 12); hand.lineTo(6, 11); hand.closeSubpath();
        p.drawPath(hand);
        line(11, 6, 11, 11); line(14, 6, 14, 11);
        break;
    }
    case Id::Tools:
        for (const QPointF &c : {QPointF(4, 4), QPointF(14, 4), QPointF(4, 14), QPointF(14, 14)})
            p.drawRoundedRect(QRectF(c, QSizeF(6, 6)), 1.5, 1.5);
        break;
    case Id::Layers:
        shape({{12, 4}, {21, 9}, {12, 14}, {3, 9}});
        poly({{3, 13}, {12, 18}, {21, 13}});
        break;
    case Id::Pencil:
        shape({{4, 20}, {5, 16}, {16, 5}, {19, 8}, {8, 19}});
        line(14, 7, 17, 10); line(5, 16, 8, 19);
        break;
    case Id::Lasso: {
        p.drawEllipse(QRectF(4, 4, 16, 11));
        QPainterPath rope(QPointF(8, 14));
        rope.cubicTo(4, 17, 11, 18, 8, 21);
        p.drawPath(rope);
        break;
    }
    case Id::Wand:
        line(4, 20, 14, 10);
        line(16, 3, 16, 7); line(14, 5, 18, 5); line(20, 9, 20, 13); line(18, 11, 22, 11); line(9, 4, 11, 6);
        break;
    case Id::Smudge: {
        QPainterPath finger(QPointF(9, 14));
        finger.lineTo(9, 5);
        finger.cubicTo(9, 2.5, 13, 2.5, 13, 5);
        finger.lineTo(13, 11);
        finger.cubicTo(18, 11, 19, 13, 18, 17);
        finger.lineTo(17, 21); finger.lineTo(10, 21); finger.lineTo(6, 14);
        finger.closeSubpath();
        p.drawPath(finger);
        break;
    }
    case Id::Text:
        line(5, 6, 19, 6); line(12, 6, 12, 19); line(9, 19, 15, 19); line(5, 6, 5, 9); line(19, 6, 19, 9);
        break;
    case Id::Move:
        line(12, 3, 12, 21); line(3, 12, 21, 12);
        poly({{9, 6}, {12, 3}, {15, 6}}); poly({{9, 18}, {12, 21}, {15, 18}});
        poly({{6, 9}, {3, 12}, {6, 15}}); poly({{18, 9}, {21, 12}, {18, 15}});
        break;
    case Id::Rotate:
        p.drawArc(QRectF(5, 5, 14, 14), 30 * 16, 290 * 16);
        poly({{19, 4}, {19, 9}, {14, 9}});
        break;
    case Id::Reference:
        p.drawRoundedRect(QRectF(3, 4, 18, 16), 2, 2);
        p.drawEllipse(QRectF(7, 7, 3, 3));
        poly({{4, 17}, {9, 11}, {13, 15}, {17, 9}, {21, 17}});
        break;
    case Id::Folder: {
        QPainterPath folder(QPointF(3, 7));
        folder.lineTo(3, 5);
        folder.quadTo(3, 4, 4, 4);
        folder.lineTo(10, 4);
        folder.lineTo(12, 7);
        folder.lineTo(20, 7);
        folder.quadTo(21, 7, 21, 8);
        folder.lineTo(20, 18);
        folder.quadTo(20, 20, 18, 20);
        folder.lineTo(5, 20);
        folder.quadTo(3, 20, 3, 18);
        folder.closeSubpath();
        p.drawPath(folder);
        line(3, 9, 20, 9);
        break;
    }
    case Id::Add:
        line(12, 5, 12, 19); line(5, 12, 19, 12);
        break;
    case Id::Duplicate:
        p.drawRect(QRectF(9, 9, 11, 11));
        poly({{6, 15}, {4, 15}, {4, 4}, {15, 4}, {15, 6}});
        break;
    case Id::Delete:
        line(4, 7, 20, 7); poly({{9, 7}, {9, 4}, {15, 4}, {15, 7}});
        poly({{6, 7}, {7, 20}, {17, 20}, {18, 7}});
        break;
    case Id::Up:
        line(12, 20, 12, 5); poly({{6, 11}, {12, 5}, {18, 11}});
        break;
    case Id::Down:
        line(12, 4, 12, 19); poly({{6, 13}, {12, 19}, {18, 13}});
        break;
    case Id::Merge:
        line(12, 3, 12, 13); poly({{8, 9}, {12, 13}, {16, 9}});
        poly({{4, 15}, {4, 20}, {20, 20}, {20, 15}});
        break;
    case Id::FlipV:
        p.translate(12, 12); p.rotate(90); p.translate(-12, -12);
        [[fallthrough]];
    case Id::FlipH:
        line(12, 3, 12, 21);
        shape({{9, 6}, {3, 12}, {9, 18}}); shape({{15, 6}, {21, 12}, {15, 18}});
        break;
    case Id::Grid:
        p.drawRect(QRectF(4, 4, 16, 16));
        line(9.3, 4, 9.3, 20); line(14.6, 4, 14.6, 20); line(4, 9.3, 20, 9.3); line(4, 14.6, 20, 14.6);
        break;
    case Id::Ungroup:
        p.drawRect(QRectF(4, 4, 9, 9)); p.drawRect(QRectF(11, 11, 9, 9));
        line(17, 3, 21, 7); line(21, 3, 17, 7);
        break;
    case Id::DuplicateAll:
        p.drawRect(QRectF(11, 11, 10, 10));
        poly({{8, 17}, {7, 17}, {7, 7}, {17, 7}, {17, 8}});
        poly({{4, 13}, {3, 13}, {3, 3}, {13, 3}, {13, 4}});
        break;
    case Id::DeleteAll:
        line(3, 8, 15, 8); poly({{7, 8}, {7, 5}, {11, 5}, {11, 8}});
        poly({{5, 8}, {6, 20}, {12, 20}, {13, 8}});
        line(17, 11, 21, 11); line(17, 15, 21, 15); line(17, 19, 21, 19);
        break;
    case Id::Eye:
    case Id::EyeOff: {
        QPainterPath eye(QPointF(3, 12));
        eye.quadTo(12, 3, 21, 12);
        eye.quadTo(12, 21, 3, 12);
        p.drawPath(eye);
        p.drawEllipse(QRectF(9.5, 9.5, 5, 5));
        if (id == Id::EyeOff)
            line(4, 20, 20, 4);
        break;
    }
    case Id::Opacity:
        p.drawEllipse(QRectF(4, 4, 16, 16));
        line(12, 4, 12, 20); line(12, 8, 18.5, 8); line(12, 12, 20, 12); line(12, 16, 18.5, 16);
        break;
    case Id::Record:
        p.drawEllipse(QRectF(4, 4, 16, 16));
        p.drawEllipse(QRectF(9, 9, 6, 6));
        break;
    case Id::Ruler:
        poly({{3, 17}, {17, 3}, {21, 7}, {7, 21}, {3, 17}});
        line(8, 12, 10, 14); line(11, 9, 14, 12); line(14, 6, 16, 8);
        break;
    case Id::Frames:
        p.drawRect(QRectF(4, 3, 16, 18));
        line(4, 11, 20, 11); line(12, 11, 12, 21);
        break;
    case Id::Balloon: {
        QPainterPath bubble;
        bubble.addEllipse(QRectF(3, 3, 18, 14));
        p.drawPath(bubble);
        poly({{8, 16}, {6, 21}, {12, 17}});
        break;
    }
    case Id::Check:
        poly({{5, 13}, {10, 18}, {20, 7}});
        break;
    case Id::Close:
        line(6, 6, 18, 18); line(18, 6, 6, 18);
        break;
    }
}

void drawApplicationMark(QPainter &p)
{
    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);
    const qreal extent = qMax(1, qMin(p.device()->width(), p.device()->height()));
    p.scale(extent / 24.0, extent / 24.0);

    QPainterPath background;
    background.addRoundedRect(QRectF(0.5, 0.5, 23, 23), 5.3, 5.3);
    QLinearGradient base(1, 1, 23, 23);
    base.setColorAt(0.0, QColor("#25346e"));
    base.setColorAt(0.52, QColor("#5142a8"));
    base.setColorAt(1.0, QColor("#18254f"));
    p.fillPath(background, base);

    // Painel de desenho inclinado, com sombra curta para separar os planos.
    p.save();
    p.translate(0.0, 0.35);
    QPainterPath page;
    page.moveTo(6.0, 4.1);
    page.cubicTo(5.45, 4.1, 5.1, 4.48, 5.1, 5.0);
    page.lineTo(5.1, 18.8);
    page.cubicTo(5.1, 19.35, 5.5, 19.75, 6.05, 19.75);
    page.lineTo(17.85, 19.75);
    page.cubicTo(18.42, 19.75, 18.85, 19.35, 18.85, 18.8);
    page.lineTo(18.85, 7.0);
    page.lineTo(15.9, 4.1);
    page.closeSubpath();
    p.fillPath(page.translated(0.0, 0.55), QColor(10, 13, 35, 90));

    QLinearGradient paper(5, 4, 19, 20);
    paper.setColorAt(0.0, QColor("#ffffff"));
    paper.setColorAt(1.0, QColor("#dfe7ff"));
    p.fillPath(page, paper);

    QPainterPath foldedCorner;
    foldedCorner.moveTo(15.85, 4.1);
    foldedCorner.lineTo(15.85, 6.4);
    foldedCorner.quadTo(15.85, 7.0, 16.5, 7.0);
    foldedCorner.lineTo(18.85, 7.0);
    foldedCorner.closeSubpath();
    p.fillPath(foldedCorner, QColor("#c5d1f2"));
    p.setPen(QPen(QColor("#b1bee5"), 0.45));
    p.drawLine(QPointF(15.85, 4.2), QPointF(18.65, 6.95));
    p.restore();

    // Pincelada em forma de A: uma curva fluida com ponta de tinta luminosa.
    QPainterPath stroke;
    stroke.moveTo(7.0, 16.5);
    stroke.cubicTo(8.8, 12.9, 10.1, 8.3, 12.25, 7.2);
    stroke.cubicTo(13.1, 6.8, 13.65, 8.0, 13.95, 9.0);
    stroke.cubicTo(15.0, 12.15, 15.75, 14.3, 17.35, 16.2);
    p.setPen(QPen(QColor("#25346e"), 3.1, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.drawPath(stroke);
    QLinearGradient ink(7, 7, 18, 17);
    ink.setColorAt(0.0, QColor("#50e0cb"));
    ink.setColorAt(0.48, QColor("#58b9ff"));
    ink.setColorAt(1.0, QColor("#ff9b78"));
    p.setPen(QPen(QBrush(ink), 2.05, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.drawPath(stroke);

    // Pequeno acento que continua legível em tamanhos de ícone reduzidos.
    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#ffbd75"));
    p.drawEllipse(QPointF(17.3, 16.15), 1.05, 1.05);
    p.setBrush(QColor("#ffffff"));
    p.drawEllipse(QPointF(7.0, 16.5), 0.55, 0.55);

    p.restore();
}

QImage renderApplicationIconImage(int size)
{
    if (size <= 0)
        return {};
    QImage image(size, size, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing, true);
    drawApplicationMark(painter);
    return image;
}

QPixmap renderApplicationIcon(int size)
{
    return QPixmap::fromImage(renderApplicationIconImage(size));
}

QPixmap render(Icons::Id id, const QColor &color)
{
    QPixmap pixmap(96, 96);
    pixmap.fill(Qt::transparent);
    QPainter p(&pixmap);
    p.setRenderHint(QPainter::Antialiasing);
    p.scale(4, 4);
    p.setPen(QPen(color, 1.7, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    draw(p, id);
    return pixmap;
}

}

namespace Icons {

QImage applicationIconImage(int size)
{
    return renderApplicationIconImage(size);
}

QIcon icon(Id id)
{
    QIcon result;
    result.addPixmap(render(id, QColor(225, 225, 230)));
    result.addPixmap(render(id, QColor(105, 105, 112)), QIcon::Disabled);
    result.addPixmap(render(id, Qt::white), QIcon::Normal, QIcon::On);
    return result;
}

QIcon applicationIcon()
{
    QIcon result;
    for (int size : {16, 24, 32, 48, 64, 128, 256})
        result.addPixmap(renderApplicationIcon(size));
    return result;
}

}
