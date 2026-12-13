#include "core/Comic.h"

#include <QPainter>

namespace Comic {

QImage frames(const QSize &page, const FrameLayout &layout)
{
    const int rows = qBound(1, layout.rows, 12);
    const int columns = qBound(1, layout.columns, 12);
    const int margin = qMax(0, layout.margin);
    const int gutter = qMax(0, layout.gutter);
    const int border = qMax(0, layout.border);
    const qreal width = (page.width() - 2.0 * margin - gutter * (columns - 1)) / columns;
    const qreal height = (page.height() - 2.0 * margin - gutter * (rows - 1)) / rows;
    if (page.isEmpty() || width < 2 * border + 1 || height < 2 * border + 1)
        return QImage();

    QImage image(page, QImage::Format_ARGB32_Premultiplied);
    if (image.isNull())
        return image;
    image.fill(Qt::white);
    QPainter p(&image);
    for (int row = 0; row < rows; ++row) {
        for (int column = 0; column < columns; ++column) {
            // Bordas arredondadas para pixels inteiros, para o contorno ficar nítido.
            const int left = qRound(margin + column * (width + gutter));
            const int top = qRound(margin + row * (height + gutter));
            const QRect outer(left, top, qRound(margin + column * (width + gutter) + width) - left,
                              qRound(margin + row * (height + gutter) + height) - top);
            p.fillRect(outer, Qt::black);
            p.setCompositionMode(QPainter::CompositionMode_Clear);
            p.fillRect(outer.adjusted(border, border, -border, -border), Qt::transparent);
            p.setCompositionMode(QPainter::CompositionMode_SourceOver);
        }
    }
    return image;
}

}
