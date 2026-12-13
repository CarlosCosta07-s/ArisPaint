#include "core/Materials.h"

#include <QPainter>
#include <QPainterPath>
#include <QtMath>

#include <cmath>
#include <random>

namespace Materials {

namespace {

constexpr int Tile = 64;

// Ladrilho desenhado em alta resolução e reduzido pelo pincel, para bordas suaves.
QImage tileFor(Kind kind, const QColor &color)
{
    QImage tile(Tile, Tile, QImage::Format_ARGB32_Premultiplied);
    tile.fill(Qt::transparent);
    QPainter p(&tile);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(color);
    auto dot = [&](qreal coverage) {
        const qreal radius = std::sqrt(coverage / M_PI) * Tile;
        p.drawEllipse(QPointF(Tile / 2.0, Tile / 2.0), radius, radius);
    };
    switch (kind) {
    case Kind::DotsLight: dot(0.10); break;
    case Kind::DotsMedium: dot(0.30); break;
    case Kind::DotsDark: dot(0.55); break;
    case Kind::Lines:
    case Kind::Diagonal: p.drawRect(0, 0, Tile, Tile / 4); break;
    case Kind::CrossHatch:
    case Kind::Grid: {
        const int thickness = kind == Kind::Grid ? Tile / 12 : Tile / 8;
        QPainterPath bars;
        bars.setFillRule(Qt::WindingFill);
        bars.addRect(0, 0, Tile, thickness);
        bars.addRect(0, 0, thickness, Tile);
        p.drawPath(bars);
        break;
    }
    case Kind::Checker:
        p.drawRect(0, 0, Tile / 2, Tile / 2);
        p.drawRect(Tile / 2, Tile / 2, Tile / 2, Tile / 2);
        break;
    default: break;
    }
    return tile;
}

// Lado do ladrilho na página, em pixels, com escala de 100%.
qreal baseCell(Kind kind)
{
    switch (kind) {
    case Kind::Grid: return 40;
    case Kind::Checker: return 32;
    default: return 12;
    }
}

qreal naturalAngle(Kind kind)
{
    switch (kind) {
    case Kind::DotsLight:
    case Kind::DotsMedium:
    case Kind::DotsDark:
    case Kind::CrossHatch: return 45;
    case Kind::Diagonal: return -45;
    default: return 0;
    }
}

void speedLines(QPainter &p, const QRectF &area, const Spec &spec)
{
    std::mt19937 random(1234); // mesma entrada, mesmo desenho
    auto between = [&](qreal low, qreal high) {
        return low + (high - low) * (random() / qreal(random.max()));
    };
    const qreal scale = spec.scale / 100.0;
    const qreal reach = std::hypot(area.width(), area.height()) / 2;
    const int count = qBound(10, qRound(2 * reach / (9 * scale)), 1500);
    p.translate(area.center());
    p.rotate(spec.angle);
    for (int i = 0; i < count; ++i) {
        const qreal y = between(-reach, reach);
        const qreal x = between(-reach, reach);
        const qreal length = between(0.25, 1.1) * reach;
        const qreal half = between(0.4, 1.8) * scale;
        const QPointF shape[] = {{x - length / 2, y}, {x, y - half},
                                 {x + length / 2, y}, {x, y + half}};
        p.drawPolygon(shape, 4);
    }
}

void focusLines(QPainter &p, const QRectF &area, const Spec &spec)
{
    std::mt19937 random(4321);
    auto between = [&](qreal low, qreal high) {
        return low + (high - low) * (random() / qreal(random.max()));
    };
    // A escala controla o vazio central; o ângulo apenas gira o conjunto.
    const qreal clear = qBound(0.15, 0.6 * spec.scale / 100.0, 0.95);
    const qreal reach = std::hypot(area.width(), area.height());
    constexpr int Count = 180;
    const QPointF center = area.center();
    for (int i = 0; i < Count; ++i) {
        const qreal a = qDegreesToRadians(spec.angle + i * 360.0 / Count + between(-0.8, 0.8));
        const QPointF direction(std::cos(a), std::sin(a));
        const QPointF side(-direction.y(), direction.x());
        const qreal start = clear * between(0.85, 1.3);
        const QPointF tip = center + QPointF(direction.x() * area.width() / 2 * start,
                                             direction.y() * area.height() / 2 * start);
        const qreal half = between(0.004, 0.014) * reach;
        const QPointF outer = center + direction * reach * 0.6;
        const QPointF shape[] = {tip, outer + side * half, outer - side * half};
        p.drawPolygon(shape, 3);
    }
}

}

QImage render(const QSize &page, const QRect &area, const Spec &spec)
{
    const QRect region = area & QRect(QPoint(), page);
    if (region.isEmpty() || (spec.kind == Kind::Image && spec.image.isNull()))
        return QImage();
    QImage image(page, QImage::Format_ARGB32_Premultiplied);
    if (image.isNull())
        return image;
    image.fill(Qt::transparent);

    QPainter p(&image);
    p.setClipRect(region);
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    const qreal scale = qBound(10, spec.scale, 1000) / 100.0;

    if (spec.kind == Kind::SpeedLines || spec.kind == Kind::FocusLines) {
        p.setPen(Qt::NoPen);
        p.setBrush(spec.color);
        Spec bounded = spec;
        bounded.scale = qRound(scale * 100);
        if (spec.kind == Kind::SpeedLines)
            speedLines(p, region, bounded);
        else
            focusLines(p, region, bounded);
        return image;
    }

    const bool custom = spec.kind == Kind::Image;
    QBrush brush(custom ? spec.image : tileFor(spec.kind, spec.color));
    QTransform transform;
    transform.translate(region.left(), region.top());
    transform.rotate(naturalAngle(spec.kind) + spec.angle);
    const qreal factor = custom ? scale : baseCell(spec.kind) * scale / Tile;
    transform.scale(factor, factor);
    brush.setTransform(transform);
    p.fillRect(region, brush);
    return image;
}

}
