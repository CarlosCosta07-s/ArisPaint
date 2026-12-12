#include "ui/Canvas.h"

#include "core/Document.h"
#include "core/FloodFill.h"

#include <QFontMetricsF>
#include <QKeyEvent>
#include <QLineF>
#include <QMouseEvent>
#include <QPainter>
#include <QTabletEvent>
#include <QStringList>
#include <QtMath>
#include <cmath>

Canvas::Canvas(Document *doc, QWidget *parent) : QWidget(parent), m_doc(doc)
{
    setMouseTracking(true);
    setTabletTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    setMinimumSize(320, 240);
    setCursor(Qt::CrossCursor);
    connect(doc, &Document::pixelsChanged, this, &Canvas::updateImage);
}

void Canvas::setTool(Tool tool)
{
    finishInteraction();
    m_tool = tool;
    setCursor(tool == Tool::Hand ? Qt::OpenHandCursor
              : tool == Tool::Move ? Qt::SizeAllCursor : Qt::CrossCursor);
    update();
}

void Canvas::setColor(const QColor &color)
{
    m_color = color;
    update();
}

bool Canvas::insertTextAt(const QPoint &imagePosition, const QString &text, const QFont &font,
                          int boxWidth, Qt::Alignment alignment)
{
    if (text.isEmpty() || text.size() > 4096 || !m_doc->rect().contains(imagePosition)
        || !m_doc->activeLayer().visible) {
        return false;
    }

    QFont safeFont = font;
    if (safeFont.pointSizeF() > 512.0 || safeFont.pixelSize() > 2048)
        return false;

    const int availableWidth = m_doc->size().width() - imagePosition.x();
    const int availableHeight = m_doc->size().height() - imagePosition.y();
    const int width = qBound(1, boxWidth > 0 ? boxWidth : qMin(400, availableWidth),
                             availableWidth);
    const QFontMetricsF metrics(safeFont);
    const int textFlags = int(Qt::TextWordWrap) | int(alignment) | int(Qt::AlignTop);
    const QRectF measured = metrics.boundingRect(
        QRectF(0, 0, width, availableHeight), textFlags, text);
    const qreal measuredHeight = measured.height();

    if (!std::isfinite(measuredHeight) || measuredHeight <= 0.0)
        return false;

    const int height = qBound(1, qCeil(measuredHeight) + 4, availableHeight);
    const QRect area(imagePosition, QSize(width, height));
    QImage pixels = m_doc->activeLayer().image.copy(area);
    if (pixels.isNull())
        return false;

    QPainter painter(&pixels);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setFont(safeFont);
    painter.setPen(m_color);
    painter.setOpacity(m_settings.opacity);
    if (m_hasSelection)
        painter.setClipPath(m_selectionPath.translated(-area.x(), -area.y()));
    painter.drawText(QRectF(0, 0, width, height), textFlags, text);
    painter.end();

    m_doc->replacePixels(m_doc->activeIndex(), area, pixels, tr("Inserir texto"));
    return true;
}

void Canvas::updateImage(const QRect &area)
{
    const QRectF r(toWidget(area.topLeft()), QSizeF(area.size()) * m_zoom);
    update(r.toAlignedRect().adjusted(-2, -2, 2, 2));
}

void Canvas::zoomBy(qreal factor, const QPointF &anchor)
{
    const qreal next = qBound(0.05, m_zoom * factor, 32.0);
    const QPointF fixed = toImage(anchor);
    m_zoom = next;
    m_offset = anchor - fixed * m_zoom;
    m_autoFit = false;
    emit zoomChanged(m_zoom);
    update();
}

void Canvas::setActualSize()
{
    zoomBy(1.0 / m_zoom, rect().center());
}

void Canvas::fitToWindow()
{
    const QSizeF image = m_doc->size();
    m_zoom = qBound(0.05, qMin((width() - 40) / image.width(), (height() - 40) / image.height()), 32.0);
    m_offset = QPointF(width() - image.width() * m_zoom, height() - image.height() * m_zoom) / 2;
    m_autoFit = true;
    emit zoomChanged(m_zoom);
    update();
}

void Canvas::resizeEvent(QResizeEvent *)
{
    if (m_autoFit)
        fitToWindow();
}

// Camada ativa como ficará quando o gesto terminar, recortada em "area".
QImage Canvas::activePreview(const QRect &area) const
{
    const QImage &source = m_doc->layer(m_layer).image;
    if (m_action == Action::MovingSelection) {
        QImage result = source.copy(area);
        if (result.isNull() || m_selectionImage.isNull())
            return result;
        QPainter p(&result);
        const QPainterPath originalPath =
            m_selectionPath.translated(-area.x(), -area.y());
        p.setClipPath(originalPath);
        p.setCompositionMode(QPainter::CompositionMode_Clear);
        p.fillPath(originalPath, Qt::transparent);
        p.setCompositionMode(QPainter::CompositionMode_SourceOver);
        const QPoint delta = (m_end - m_start).toPoint();
        const QPainterPath movedPath =
            m_selectionPath.translated(delta.x() - area.x(), delta.y() - area.y());
        p.setClipPath(movedPath);
        p.drawImage(m_selection.topLeft() + delta - area.topLeft(), m_selectionImage);
        return result;
    }
    if (m_action == Action::Moving) {
        QImage moved = Document::blankImage(area.size());
        const QPoint delta = (m_end - m_start).toPoint();
        QPainter(&moved).drawImage(delta - area.topLeft(), source);
        return moved;
    }
    QImage result = source.copy(area);
    QPainter p(&result);
    if (m_action == Action::Painting) {
        if (m_hasSelection)
            p.setClipPath(m_selectionPath.translated(-area.x(), -area.y()));
        p.setOpacity(m_settings.opacity);
        if (m_erasing)
            p.setCompositionMode(QPainter::CompositionMode_DestinationOut);
        p.drawImage(QPoint(0, 0), m_stroke->buffer(), area);
    } else if (m_action == Action::Shape) {
        p.translate(-area.topLeft());
        if (m_hasSelection)
            p.setClipPath(m_selectionPath);
        drawShape(p);
    }
    return result;
}

void Canvas::drawShape(QPainter &p) const
{
    QColor color = m_color;
    color.setAlphaF(m_settings.opacity);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(color, m_settings.size, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);

    if (m_tool == Tool::Line)
        p.drawLine(m_start, m_end);
    else if (m_tool == Tool::Rectangle)
        p.drawRect(QRectF(m_start, m_end).normalized());
    else
        p.drawEllipse(QRectF(m_start, m_end).normalized());
}

QRect Canvas::shapeBounds() const
{
    const qreal margin = m_settings.size / 2 + 2;
    return QRectF(m_start, m_end).normalized()
               .adjusted(-margin, -margin, margin, margin).toAlignedRect() & m_doc->rect();
}

QPainterPath Canvas::selectionPath() const
{
    if (m_action == Action::Selecting) {
        QPainterPath path;
        path.addRect(QRectF(m_start, m_end).normalized());
        return path;
    }
    if (m_action == Action::SelectingFree) {
        QPainterPath path;
        if (m_lassoPoints.size() < 3)
            return path;
        path.moveTo(m_lassoPoints.first());
        for (int i = 1; i < m_lassoPoints.size(); ++i)
            path.lineTo(m_lassoPoints.at(i));
        path.closeSubpath();
        return path;
    }
    if (m_action == Action::MovingSelection) {
        const QPoint delta = (m_end - m_start).toPoint();
        return m_selectionPath.translated(delta.x(), delta.y());
    }
    return m_hasSelection ? m_selectionPath : QPainterPath();
}

QRect Canvas::selectionBounds() const
{
    const QPainterPath path = selectionPath();
    return path.isEmpty() ? QRect()
                          : path.boundingRect().toAlignedRect() & m_doc->rect();
}

void Canvas::scaleSelection(qreal factor)
{
    applySelectionTransform(factor, 0.0, false, false, tr("Redimensionar seleção"));
}

void Canvas::rotateSelection(qreal degrees)
{
    applySelectionTransform(1.0, degrees, false, false, tr("Girar seleção"));
}

void Canvas::flipSelection(Qt::Orientation orientation)
{
    applySelectionTransform(1.0, 0.0,
                            orientation == Qt::Horizontal,
                            orientation == Qt::Vertical,
                            orientation == Qt::Horizontal
                                ? tr("Espelhar seleção horizontalmente")
                                : tr("Espelhar seleção verticalmente"));
}

void Canvas::clearSelection()
{
    finishInteraction();
    m_selection = QRect();
    m_selectionPath = QPainterPath();
    m_lassoPoints.clear();
    m_selectionImage = QImage();
    m_hasSelection = false;
    update();
}

void Canvas::deleteSelection()
{
    finishInteraction();
    if (!m_hasSelection || !m_doc->activeLayer().visible)
        return;

    const QRect area = m_selection & m_doc->rect();
    if (area.isEmpty())
        return;

    QImage pixels = m_doc->activeLayer().image.copy(area);
    if (pixels.isNull())
        return;
    const QPainterPath localPath = m_selectionPath.translated(-area.x(), -area.y());
    QPainter painter(&pixels);
    painter.setClipPath(localPath);
    painter.setCompositionMode(QPainter::CompositionMode_Clear);
    painter.fillPath(localPath, Qt::transparent);
    painter.end();
    m_doc->replacePixels(m_doc->activeIndex(), area, pixels, tr("Apagar seleção"));
    update();
}

bool Canvas::cropToSelection()
{
    finishInteraction();
    if (!m_hasSelection || m_selection.isEmpty())
        return false;

    if (!m_doc->cropToRect(m_selection))
        return false;

    clearSelection();
    fitToWindow();
    return true;
}

void Canvas::applySelectionTransform(qreal scale, qreal degrees, bool flipHorizontal,
                                     bool flipVertical, const QString &undoText)
{
    finishInteraction();
    if (!m_hasSelection || m_selection.isEmpty() || m_selectionPath.isEmpty()
        || !m_doc->activeLayer().visible || !std::isfinite(scale) || scale <= 0.0
        || !std::isfinite(degrees)) {
        return;
    }

    scale = qBound(0.05, scale, 16.0);
    QImage selected = m_doc->activeLayer().image.copy(m_selection);
    if (selected.isNull())
        return;

    const QPainterPath localPath = m_selectionPath.translated(-m_selection.x(), -m_selection.y());
    QPainter maskPainter(&selected);
    QPainterPath imageBounds;
    imageBounds.addRect(QRectF(0, 0, selected.width(), selected.height()));
    maskPainter.setCompositionMode(QPainter::CompositionMode_Clear);
    maskPainter.fillPath(imageBounds.subtracted(localPath), Qt::transparent);
    maskPainter.end();

    const QPointF center(selected.width() / 2.0, selected.height() / 2.0);
    QTransform localTransform;
    localTransform.translate(center.x(), center.y());
    localTransform.rotate(degrees);
    localTransform.scale(scale * (flipHorizontal ? -1.0 : 1.0),
                         scale * (flipVertical ? -1.0 : 1.0));
    localTransform.translate(-center.x(), -center.y());

    QPainterPath transformedPath = localTransform.map(localPath);
    transformedPath.translate(m_selection.x(), m_selection.y());
    const QRect targetBounds = transformedPath.boundingRect().toAlignedRect();
    const QRect area = (m_selection.united(targetBounds) & m_doc->rect());
    if (area.isEmpty())
        return;

    QImage pixels = m_doc->activeLayer().image.copy(area);
    if (pixels.isNull())
        return;

    QPainter painter(&pixels);
    const QPainterPath originalLocal = m_selectionPath.translated(-area.x(), -area.y());
    painter.setClipPath(originalLocal);
    painter.setCompositionMode(QPainter::CompositionMode_Clear);
    painter.fillPath(originalLocal, Qt::transparent);
    painter.setCompositionMode(QPainter::CompositionMode_SourceOver);

    const QPainterPath transformedLocal = transformedPath.translated(-area.x(), -area.y());
    painter.setClipPath(transformedLocal);
    painter.setRenderHint(QPainter::SmoothPixmapTransform,
                          !qFuzzyCompare(scale, 1.0) || !qFuzzyIsNull(degrees));
    painter.translate(-area.x(), -area.y());
    painter.translate(m_selection.x(), m_selection.y());
    painter.translate(center.x(), center.y());
    painter.rotate(degrees);
    painter.scale(scale * (flipHorizontal ? -1.0 : 1.0),
                  scale * (flipVertical ? -1.0 : 1.0));
    painter.translate(-center.x(), -center.y());
    painter.drawImage(QPoint(0, 0), selected);
    painter.end();

    m_doc->replacePixels(m_doc->activeIndex(), area, pixels, undoText);

    QPainterPath documentPath;
    documentPath.addRect(QRectF(m_doc->rect()));
    m_selectionPath = transformedPath.intersected(documentPath);
    m_selection = m_selectionPath.isEmpty()
        ? QRect() : m_selectionPath.boundingRect().toAlignedRect() & m_doc->rect();
    m_hasSelection = !m_selection.isEmpty() && !m_selectionPath.isEmpty();
    update();
}

void Canvas::paintEvent(QPaintEvent *event)
{
    QPainter p(this);
    p.fillRect(event->rect(), QColor(48, 48, 52));

    const QRectF page(m_offset, QSizeF(m_doc->size()) * m_zoom);

    // Só compõe a parte da imagem que precisa ser redesenhada.
    const QRectF exposed(toImage(event->rect().topLeft()), QSizeF(event->rect().size()) / m_zoom);
    const QRect area = exposed.toAlignedRect().adjusted(-1, -1, 1, 1) & m_doc->rect();
    if (!area.isEmpty()) {
        QImage view = Document::blankImage(area.size());
        QPainter composer(&view);
        for (int i = 0; i < m_doc->layerCount(); ++i) {
            const Layer &l = m_doc->layer(i);
            if (!l.visible)
                continue;
            composer.setOpacity(l.opacity);
            composer.setCompositionMode(l.blend);
            if (m_action != Action::None && m_action != Action::Panning
                && m_action != Action::Picking && m_action != Action::Selecting
                && m_action != Action::SelectingFree && i == m_layer)
                composer.drawImage(QPoint(0, 0), activePreview(area));
            else
                composer.drawImage(QPoint(0, 0), l.image, area);
        }
        composer.end();

        const QRectF target(toWidget(area.topLeft()), QSizeF(area.size()) * m_zoom);
        p.save();
        p.setClipRect(page);
        // Quadriculado que indica transparência.
        QPixmap checker(16, 16);
        checker.fill(QColor(205, 205, 205));
        QPainter c(&checker);
        c.fillRect(0, 0, 8, 8, Qt::white);
        c.fillRect(8, 8, 8, 8, Qt::white);
        c.end();
        p.drawTiledPixmap(page, checker);
        p.setRenderHint(QPainter::SmoothPixmapTransform, m_zoom < 2);
        p.drawImage(target, view);
        p.restore();
    }

    const QRect selected = selectionBounds();
    if (!selected.isEmpty()) {
        p.save();
        p.setClipRect(page);
        QPen dark(Qt::black, 1, Qt::DashLine);
        dark.setDashPattern({4, 4});
        p.setPen(dark);
        p.setBrush(Qt::NoBrush);
        p.save();
        p.translate(m_offset);
        p.scale(m_zoom, m_zoom);
        p.drawPath(selectionPath());
        p.restore();
        QPen light(Qt::white, 1, Qt::DashLine);
        light.setDashPattern({4, 4});
        light.setDashOffset(4);
        p.setPen(light);
        p.save();
        p.translate(m_offset);
        p.scale(m_zoom, m_zoom);
        p.drawPath(selectionPath());
        p.restore();
        p.restore();
    }

    const bool sized = m_tool == Tool::Brush || m_tool == Tool::Pencil || m_tool == Tool::Eraser;
    if (sized && m_hover) {
        const qreal diameter = qMax(1.0, m_settings.size * m_zoom);
        p.setRenderHint(QPainter::Antialiasing);

        auto drawTipCursor = [&](const QPointF &center) {
            if (!m_settings.customTip.isNull()) {
                const QImage tinted = tintBrushTipImage(m_settings.customTip, m_color);
                if (tinted.isNull())
                    return;
                const qreal factor = diameter
                    / qMax(tinted.width(), tinted.height());
                const qreal width = tinted.width() * factor;
                const qreal height = tinted.height() * factor;
                p.save();
                p.translate(center);
                p.rotate(m_settings.tipRotation);
                p.setOpacity(0.65);
                p.setRenderHint(QPainter::SmoothPixmapTransform, m_settings.antialias);
                p.drawImage(QRectF(-width / 2.0, -height / 2.0, width, height), tinted);
                p.restore();
                return;
            }

            auto transformedTip = [&](qreal tipDiameter) {
                QTransform transform;
                transform.translate(center.x(), center.y());
                transform.rotate(m_settings.tipRotation);
                return transform.map(brushTipPath(m_settings.tipShape, tipDiameter));
            };

            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(Qt::black, 1));
            p.drawPath(transformedTip(diameter));
            p.setPen(QPen(Qt::white, 1));
            p.drawPath(transformedTip(qMax(qreal(1.0), diameter - 2.0)));
        };

        drawTipCursor(m_cursor);
        if (m_settings.mirror) {
            const qreal mirroredX = 2.0 * page.center().x() - m_cursor.x();
            if (qAbs(mirroredX - m_cursor.x()) > 0.001)
                drawTipCursor(QPointF(mirroredX, m_cursor.y()));
        }
    }
    if (m_settings.mirror) {
        p.setPen(QPen(QColor(0, 150, 255), 1, Qt::DashLine));
        const qreal x = page.center().x();
        p.drawLine(QPointF(x, page.top()), QPointF(x, page.bottom()));
    }
}

void Canvas::press(const QPointF &pos, qreal pressure, Qt::MouseButton button, bool eraserTip)
{
    if (m_action != Action::None)
        return;
    setFocus();

    if (button == Qt::MiddleButton || (button == Qt::LeftButton && (m_space || m_tool == Tool::Hand))) {
        m_action = Action::Panning;
        m_panLast = pos;
        setCursor(Qt::ClosedHandCursor);
        return;
    }
    const QPointF at = toImage(pos);
    if (button == Qt::RightButton) {
        m_action = Action::Picking;
        pick(at);
        return;
    }
    if (button != Qt::LeftButton)
        return;

    if (m_tool == Tool::Picker) {
        m_action = Action::Picking;
        pick(at);
        return;
    }
    if (m_tool == Tool::Text) {
        const QPoint textPosition(qFloor(at.x()), qFloor(at.y()));
        if (m_doc->rect().contains(textPosition) && m_doc->activeLayer().visible)
            emit textRequested(textPosition);
        return;
    }
    if (m_tool == Tool::SelectRect || m_tool == Tool::SelectFree) {
        m_start = m_end = at;
        m_hasSelection = false;
        m_selectionPath = QPainterPath();
        m_selection = QRect();
        m_lassoPoints.clear();
        if (m_tool == Tool::SelectFree) {
            m_lassoPoints.append(at);
            m_action = Action::SelectingFree;
        } else {
            m_action = Action::Selecting;
        }
        update();
        return;
    }
    // Não pinta em camada oculta: o usuário não veria o resultado.
    if (!m_doc->activeLayer().visible)
        return;
    m_layer = m_doc->activeIndex();
    m_start = m_end = m_smoothed = at;
    m_endPressure = pressure;

    switch (m_tool) {
    case Tool::Brush:
    case Tool::Pencil:
    case Tool::Eraser: {
        BrushSettings s = m_settings;
        s.antialias = m_tool != Tool::Pencil;
        m_erasing = eraserTip || m_tool == Tool::Eraser;
        m_stroke = std::make_unique<Stroke>(m_doc->size(), s, m_color);
        m_action = Action::Painting;
        updateImage(m_stroke->addPoint(at, pressure));
        break;
    }
    case Tool::Fill:
        fill(at);
        break;
    case Tool::Line:
    case Tool::Rectangle:
    case Tool::Ellipse:
        m_action = Action::Shape;
        break;
    case Tool::Move:
        if (m_hasSelection) {
            if (!m_selectionPath.contains(at))
                return;
            m_selectionImage = m_doc->activeLayer().image.copy(m_selection);
            if (m_selectionImage.isNull())
                return;
            m_action = Action::MovingSelection;
        } else {
            m_action = Action::Moving;
        }
        break;
    default:
        break;
    }
}

void Canvas::move(const QPointF &pos, qreal pressure)
{
    const QRect oldCursor = QRectF(m_cursor, QSizeF()).adjusted(-1, -1, 1, 1).toAlignedRect();
    const int radius = qCeil(m_settings.size * m_zoom / 2) + 3;
    update(oldCursor.adjusted(-radius, -radius, radius, radius));
    m_cursor = pos;
    m_hover = true;
    update(QRect(pos.toPoint(), QSize()).adjusted(-radius, -radius, radius, radius));

    const QPointF at = toImage(pos);
    emit cursorMoved(QPoint(qFloor(at.x()), qFloor(at.y())));

    switch (m_action) {
    case Action::Panning:
        m_offset += pos - m_panLast;
        m_panLast = pos;
        m_autoFit = false;
        update();
        break;
    case Action::Picking:
        pick(at);
        break;
    case Action::Selecting:
        m_end = at;
        update();
        break;
    case Action::SelectingFree:
        if (m_lassoPoints.isEmpty() || QLineF(m_lassoPoints.last(), at).length() >= 2.0)
            m_lassoPoints.append(at);
        update();
        break;
    case Action::Painting:
        // Estabilizador: o traço persegue o cursor com um leve atraso.
        m_smoothed += (at - m_smoothed) * (1.0 - m_stabilizer);
        m_end = at;
        m_endPressure = pressure;
        updateImage(m_stroke->addPoint(m_smoothed, pressure));
        break;
    case Action::Shape: {
        const QRect before = shapeBounds();
        m_end = at;
        if (m_shift) { // Shift: linha em 45°, quadrado ou círculo
            const QPointF d = at - m_start;
            if (m_tool == Tool::Line) {
                const qreal step = M_PI / 4;
                const qreal angle = qRound(std::atan2(d.y(), d.x()) / step) * step;
                m_end = m_start + QPointF(std::cos(angle), std::sin(angle)) * std::hypot(d.x(), d.y());
            } else {
                const qreal side = qMax(qAbs(d.x()), qAbs(d.y()));
                m_end = m_start + QPointF(d.x() < 0 ? -side : side, d.y() < 0 ? -side : side);
            }
        }
        updateImage(before | shapeBounds());
        break;
    }
    case Action::MovingSelection:
        m_end = at;
        update();
        break;
    case Action::Moving:
        m_end = at;
        update();
        break;
    case Action::None:
        break;
    }
}

void Canvas::release()
{
    const Action action = m_action;
    if (action == Action::None)
        return;

    if (action == Action::Painting) {
        if (m_stabilizer > 0 && m_smoothed != m_end) // completa o traço até o cursor
            m_stroke->addPoint(m_end, m_endPressure);
        const QRect area = m_stroke->bounds();
        const QImage pixels = area.isEmpty() ? QImage() : activePreview(area);
        m_action = Action::None;
        m_stroke.reset();
        m_doc->replacePixels(m_layer, area, pixels, m_erasing ? tr("Apagar") : tr("Traço"));
    } else if (action == Action::Shape) {
        const QRect area = shapeBounds();
        const bool drawn = m_start != m_end && !area.isEmpty();
        const QImage pixels = drawn ? activePreview(area) : QImage();
        m_action = Action::None;
        if (drawn)
            m_doc->replacePixels(m_layer, area, pixels, tr("Forma"));
    } else if (action == Action::Selecting || action == Action::SelectingFree) {
        QPainterPath selectedPath = selectionPath();
        QPainterPath documentPath;
        documentPath.addRect(QRectF(m_doc->rect()));
        m_selectionPath = selectedPath.intersected(documentPath);
        m_selection = m_selectionPath.isEmpty()
            ? QRect() : m_selectionPath.boundingRect().toAlignedRect() & m_doc->rect();
        m_hasSelection = !m_selection.isEmpty() && !m_selectionPath.isEmpty();
        m_lassoPoints.clear();
        m_selectionImage = QImage();
        m_action = Action::None;
    } else if (action == Action::MovingSelection) {
        const QPoint delta = (m_end - m_start).toPoint();
        if (delta != QPoint()) {
            const QRect target = m_selection.translated(delta);
            const QRect area = m_selection.united(target) & m_doc->rect();
            const QImage pixels = area.isEmpty() ? QImage() : activePreview(area);
            m_action = Action::None;
            if (!pixels.isNull()) {
                m_doc->replacePixels(m_layer, area, pixels, tr("Mover seleção"));
                m_selectionPath.translate(delta.x(), delta.y());
                QPainterPath documentPath;
                documentPath.addRect(QRectF(m_doc->rect()));
                m_selectionPath = m_selectionPath.intersected(documentPath);
                m_selection = m_selectionPath.isEmpty()
                    ? QRect() : m_selectionPath.boundingRect().toAlignedRect() & m_doc->rect();
                m_hasSelection = !m_selection.isEmpty() && !m_selectionPath.isEmpty();
            }
        } else {
            m_action = Action::None;
        }
        m_selectionImage = QImage();
    } else if (action == Action::Moving) {
        const bool moved = (m_end - m_start).toPoint() != QPoint();
        const QImage pixels = moved ? activePreview(m_doc->rect()) : QImage();
        m_action = Action::None;
        if (moved)
            m_doc->replacePixels(m_layer, m_doc->rect(), pixels, tr("Mover camada"));
    } else {
        m_action = Action::None;
        if (action == Action::Panning)
            setCursor(m_tool == Tool::Hand || m_space ? Qt::OpenHandCursor : Qt::CrossCursor);
    }
    update();
}

void Canvas::finishInteraction()
{
    release();
}

void Canvas::pick(const QPointF &imagePos)
{
    const QPoint point(qFloor(imagePos.x()), qFloor(imagePos.y()));
    if (!m_doc->rect().contains(point))
        return;
    const QColor c = m_doc->composite().pixelColor(point);
    if (c.alpha() == 0)
        return;
    m_color = QColor(c.red(), c.green(), c.blue());
    emit colorPicked(m_color);
}

void Canvas::fill(const QPointF &imagePos)
{
    const QPoint point(qFloor(imagePos.x()), qFloor(imagePos.y()));
    const QImage &target = m_doc->activeLayer().image;
    const QImage reference = m_fillAllLayers ? m_doc->composite() : target;
    QColor color = m_color;
    color.setAlphaF(m_settings.opacity);
    if (m_hasSelection && !m_selectionPath.contains(imagePos))
        return;
    const FillResult result = floodFill(target, reference, point, color, m_tolerance);
    if (m_hasSelection && !result.area.isEmpty()) {
        QImage clipped = target.copy(result.area);
        QPainter painter(&clipped);
        painter.setClipPath(m_selectionPath.translated(-result.area.x(), -result.area.y()));
        painter.setCompositionMode(QPainter::CompositionMode_Source);
        painter.drawImage(QPoint(0, 0), result.pixels);
        painter.end();
        m_doc->replacePixels(m_layer, result.area, clipped, tr("Preencher"));
    } else {
        m_doc->replacePixels(m_layer, result.area, result.pixels, tr("Preencher"));
    }
}

void Canvas::mousePressEvent(QMouseEvent *e)
{
    m_shift = e->modifiers() & Qt::ShiftModifier;
    press(e->position(), 1.0, e->button(), false);
}

void Canvas::mouseMoveEvent(QMouseEvent *e)
{
    m_shift = e->modifiers() & Qt::ShiftModifier;
    move(e->position(), 1.0);
}

void Canvas::mouseReleaseEvent(QMouseEvent *)
{
    release();
}

// Mesa digitalizadora. Aceitar o evento impede o Qt de gerar um clique falso.
void Canvas::tabletEvent(QTabletEvent *e)
{
    m_shift = e->modifiers() & Qt::ShiftModifier;
    const bool eraser = e->pointerType() == QPointingDevice::PointerType::Eraser;
    switch (e->type()) {
    case QEvent::TabletPress:
        press(e->position(), e->pressure(), e->button(), eraser);
        break;
    case QEvent::TabletMove:
        move(e->position(), e->pressure());
        break;
    case QEvent::TabletRelease:
        release();
        break;
    default:
        break;
    }
    e->accept();
}

void Canvas::wheelEvent(QWheelEvent *e)
{
    if (m_action == Action::None)
        zoomBy(std::pow(1.0015, e->angleDelta().y()), e->position());
}

void Canvas::keyPressEvent(QKeyEvent *e)
{
    if (e->key() == Qt::Key_Space && !e->isAutoRepeat()) {
        m_space = true;
        setCursor(Qt::OpenHandCursor);
    } else {
        QWidget::keyPressEvent(e);
    }
}

void Canvas::keyReleaseEvent(QKeyEvent *e)
{
    if (e->key() == Qt::Key_Space && !e->isAutoRepeat()) {
        m_space = false;
        setTool(m_tool);
    } else {
        QWidget::keyReleaseEvent(e);
    }
}

void Canvas::leaveEvent(QEvent *)
{
    m_hover = false;
    update();
}

void Canvas::focusOutEvent(QFocusEvent *)
{
    m_space = false;
}
