#include "core/Manga.h"

#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QtMath>

#include <random>

namespace Manga {

QVector<Paper> papers()
{
    return {
        {QStringLiteral("B4 (257 × 364 mm)"), 257, 364},
        {QStringLiteral("A4 (210 × 297 mm)"), 210, 297},
        {QStringLiteral("B5 (182 × 257 mm)"), 182, 257},
        {QStringLiteral("A5 (148 × 210 mm)"), 148, 210},
        {QStringLiteral("B6 / tankobon (128 × 182 mm)"), 128, 182},
        {QStringLiteral("Postal (100 × 148 mm)"), 100, 148},
    };
}

int mmToPx(double mm, int dpi)
{
    return qRound(mm / 25.4 * dpi);
}

QSize canvasSize(const Manuscript &m)
{
    const int bleed = mmToPx(m.bleedMm, m.dpi);
    return {mmToPx(m.trimWidthMm, m.dpi) + 2 * bleed, mmToPx(m.trimHeightMm, m.dpi) + 2 * bleed};
}

QRect trimRect(const Manuscript &m)
{
    const int bleed = mmToPx(m.bleedMm, m.dpi);
    return {bleed, bleed, mmToPx(m.trimWidthMm, m.dpi), mmToPx(m.trimHeightMm, m.dpi)};
}

QRect safeRect(const Manuscript &m)
{
    const int margin = mmToPx(m.safeMarginMm, m.dpi);
    return trimRect(m).adjusted(margin, margin, -margin, -margin);
}

QImage guides(const Manuscript &m)
{
    const QSize size = canvasSize(m);
    QImage image(size, QImage::Format_ARGB32_Premultiplied);
    if (image.isNull())
        return image;
    image.fill(Qt::transparent);
    QPainter p(&image);
    const QRect trim = trimRect(m);
    // Sangria: tudo o que fica fora do corte.
    QPainterPath bleed;
    bleed.addRect(QRectF(QPointF(0, 0), QSizeF(size)));
    QPainterPath inside;
    inside.addRect(trim);
    p.fillPath(bleed.subtracted(inside), QColor(255, 110, 110, 70));
    const int line = qMax(2, m.dpi / 150);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor(0, 150, 255), line));
    p.drawRect(trim);
    QPen dashed(QColor(0, 190, 140), line, Qt::DashLine);
    p.setPen(dashed);
    p.drawRect(safeRect(m));
    return image;
}

QImage tone(const QSize &size, const Tone &spec)
{
    QImage image(size, QImage::Format_ARGB32_Premultiplied);
    if (image.isNull())
        return image;
    image.fill(Qt::transparent);
    const qreal density = qBound(1, spec.density, 99) / 100.0;
    const qreal pitch = qMax(3.0, spec.dpi / qreal(qMax(5, spec.lpi)));
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(spec.color);
    p.translate(size.width() / 2.0, size.height() / 2.0);
    p.rotate(spec.angle);
    const qreal reach = qSqrt(qreal(size.width()) * size.width()
                              + qreal(size.height()) * size.height()) / 2 + pitch;
    if (spec.shape == ToneShape::Dots) {
        // Área do ponto = densidade × área da célula.
        const qreal radius = qSqrt(density * pitch * pitch / M_PI);
        for (qreal y = -reach; y <= reach; y += pitch)
            for (qreal x = -reach; x <= reach; x += pitch)
                p.drawEllipse(QPointF(x, y), radius, radius);
    } else if (spec.shape == ToneShape::Lines) {
        const qreal width = density * pitch;
        for (qreal y = -reach; y <= reach; y += pitch)
            p.drawRect(QRectF(-reach, y - width / 2, 2 * reach, width));
    } else {
        const qreal width = (1 - qSqrt(1 - density)) * pitch;
        for (qreal y = -reach; y <= reach; y += pitch) {
            p.drawRect(QRectF(-reach, y - width / 2, 2 * reach, width));
            p.drawRect(QRectF(y - width / 2, -reach, width, 2 * reach));
        }
    }
    return image;
}

QImage speedLines(const QSize &size, const SpeedLines &spec)
{
    QImage image(size, QImage::Format_ARGB32_Premultiplied);
    if (image.isNull())
        return image;
    image.fill(Qt::transparent);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(spec.color);
    std::mt19937 rng(spec.seed);
    auto rnd = [&](double lo, double hi) {
        return std::uniform_real_distribution<double>(lo, hi)(rng);
    };
    const int count = qBound(3, spec.count, 600);
    const qreal shorter = qMin(size.width(), size.height());
    const qreal thick = shorter / 120.0 * qBound(10, spec.thickness, 400) / 100.0;
    const QPointF center(size.width() * spec.center.x(), size.height() * spec.center.y());
    const qreal diagonal = qSqrt(qreal(size.width()) * size.width()
                                 + qreal(size.height()) * size.height());

    if (spec.kind == SpeedLineKind::Motion) {
        // Linhas paralelas de comprimentos variados, na direção do movimento.
        p.translate(size.width() / 2.0, size.height() / 2.0);
        p.rotate(spec.angle);
        for (int i = 0; i < count; ++i) {
            const qreal y = rnd(-diagonal / 2, diagonal / 2);
            const qreal length = rnd(0.15, 0.7) * diagonal;
            const qreal start = rnd(-diagonal / 2, diagonal / 2 - length);
            const qreal w = thick * rnd(0.4, 1.4);
            QPolygonF tri;
            tri << QPointF(start, y) << QPointF(start + length, y - w / 2)
                << QPointF(start + length, y + w / 2);
            p.drawPolygon(tri);
        }
        return image;
    }

    // Concentração e impacto: raios saindo do centro; o miolo fica livre.
    const qreal clear = shorter * qBound(0, spec.clearRadius, 80) / 100.0 / 2.0;
    for (int i = 0; i < count; ++i) {
        const qreal a = 2 * M_PI * (i + rnd(-0.4, 0.4)) / count;
        const QPointF dir(qCos(a), qSin(a));
        const qreal inner = clear * rnd(1.0, 1.35);
        const qreal outer = diagonal;
        const QPointF normal(-dir.y(), dir.x());
        const qreal half = spec.kind == SpeedLineKind::Focus
            ? thick * rnd(0.3, 1.2) / 2.0
            : thick * rnd(1.0, 3.0) / 2.0;
        QPolygonF poly;
        if (spec.kind == SpeedLineKind::Focus) {
            // Fino perto do centro e grosso na ponta: efeito de concentração.
            poly << center + dir * inner << center + dir * outer + normal * half * 6
                 << center + dir * outer - normal * half * 6;
        } else {
            // Impacto: picos largos na base e finos na ponta.
            poly << center + dir * inner + normal * half * 3
                 << center + dir * inner - normal * half * 3
                 << center + dir * (inner + rnd(0.25, 0.6) * (outer - inner));
        }
        p.drawPolygon(poly);
    }
    return image;
}

QImage dividePanels(const QImage &frames, const Divide &spec)
{
    if (frames.isNull())
        return QImage();
    QImage source = frames.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    const QSize size = source.size();

    // Região onde o corte pode agir: um quadro só, ou todos os vazios.
    QVector<bool> allowed(size.width() * size.height(), false);
    auto idx = [&](int x, int y) { return y * size.width() + x; };
    if (spec.onlyPanelAtPoint) {
        const QPoint start(qBound(0, qRound(size.width() * spec.point.x()), size.width() - 1),
                           qBound(0, qRound(size.height() * spec.point.y()), size.height() - 1));
        if (qAlpha(source.pixel(start)) != 0)
            return QImage();
        QVector<QPoint> stack{start};
        allowed[idx(start.x(), start.y())] = true;
        while (!stack.isEmpty()) {
            const QPoint c = stack.takeLast();
            const QPoint next[4] = {{c.x() + 1, c.y()}, {c.x() - 1, c.y()},
                                    {c.x(), c.y() + 1}, {c.x(), c.y() - 1}};
            for (const QPoint &n : next) {
                if (n.x() < 0 || n.y() < 0 || n.x() >= size.width() || n.y() >= size.height()
                    || allowed.at(idx(n.x(), n.y())) || qAlpha(source.pixel(n)) != 0) {
                    continue;
                }
                allowed[idx(n.x(), n.y())] = true;
                stack.append(n);
            }
        }
    } else {
        for (int y = 0; y < size.height(); ++y) {
            const QRgb *line = reinterpret_cast<const QRgb *>(source.constScanLine(y));
            for (int x = 0; x < size.width(); ++x)
                allowed[idx(x, y)] = qAlpha(line[x]) == 0;
        }
    }

    // O corte: borda preta mais larga por baixo e calha branca por cima.
    QImage cut(size, QImage::Format_ARGB32_Premultiplied);
    cut.fill(Qt::transparent);
    {
        QPainter p(&cut);
        p.setRenderHint(QPainter::Antialiasing);
        p.translate(size.width() * spec.point.x(), size.height() * spec.point.y());
        p.rotate(spec.angle);
        const qreal reach = size.width() + size.height();
        const int gutter = qMax(1, spec.gutter);
        const int border = qMax(0, spec.border);
        p.fillRect(QRectF(-reach, -(gutter / 2.0 + border), 2 * reach, gutter + 2.0 * border),
                   Qt::black);
        p.fillRect(QRectF(-reach, -gutter / 2.0, 2 * reach, gutter), Qt::white);
    }

    bool changed = false;
    for (int y = 0; y < size.height(); ++y) {
        QRgb *dst = reinterpret_cast<QRgb *>(source.scanLine(y));
        const QRgb *src = reinterpret_cast<const QRgb *>(cut.constScanLine(y));
        for (int x = 0; x < size.width(); ++x) {
            if (allowed.at(idx(x, y)) && qAlpha(src[x]) != 0) {
                dst[x] = src[x];
                changed = true;
            }
        }
    }
    return changed ? source : QImage();
}

}
