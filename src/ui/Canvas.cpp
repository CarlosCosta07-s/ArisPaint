#include <QRegion>
#include <QBitmap>
#include "ui/Canvas.h"

#include "core/LayerObject.h"
#include "core/Document.h"
#include "core/ColorSampling.h"
#include "core/FloodFill.h"
#include "core/Smudge.h"
#include "core/SmartShape.h"

#include <QFontMetricsF>
#include <QKeyEvent>
#include <QLineF>
#include <QLinearGradient>
#include <QMouseEvent>
#include <QRadialGradient>
#include <QPainter>
#include <QPainterPathStroker>
#include <QPixmap>
#include <QTabletEvent>
#include <QStringList>
#include <QtMath>
#include <cmath>

static bool triangleTransform(const QPolygonF &source, const QPolygonF &destination,
                              QTransform *transform)
{
    if (!transform || source.size() != 3 || destination.size() != 3)
        return false;

    const QPointF a = source.at(0);
    const QPointF b = source.at(1);
    const QPointF c = source.at(2);
    const QPointF A = destination.at(0);
    const QPointF B = destination.at(1);
    const QPointF C = destination.at(2);

    const qreal bx = b.x() - a.x();
    const qreal by = b.y() - a.y();
    const qreal cx = c.x() - a.x();
    const qreal cy = c.y() - a.y();
    const qreal determinant = bx * cy - cx * by;
    if (qAbs(determinant) < 1e-8)
        return false;

    const qreal Bx = B.x() - A.x();
    const qreal By = B.y() - A.y();
    const qreal Cx = C.x() - A.x();
    const qreal Cy = C.y() - A.y();

    const qreal m11 = (Bx * cy - Cx * by) / determinant;
    const qreal m21 = (Cx * bx - Bx * cx) / determinant;
    const qreal m12 = (By * cy - Cy * by) / determinant;
    const qreal m22 = (Cy * bx - By * cx) / determinant;
    const qreal dx = A.x() - m11 * a.x() - m21 * a.y();
    const qreal dy = A.y() - m12 * a.x() - m22 * a.y();

    *transform = QTransform(m11, m12, 0.0, m21, m22, 0.0, dx, dy, 1.0);
    return true;
}

Canvas::Canvas(Document *doc, QWidget *parent) : QWidget(parent), m_doc(doc)
{
    // paintEvent preenche toda a região invalidada com o fundo opaco do canvas.
    // Isso evita a limpeza automática anterior ao desenho durante traços rápidos.
    setAttribute(Qt::WA_OpaquePaintEvent);
    setMouseTracking(true);
    setTabletTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    setMinimumSize(320, 240);
    setCursor(Qt::CrossCursor);

    m_eraser.size = 30;
    m_eraser.hardness = 0.9;
    m_vanishingPoint = QPointF(doc->size().width() / 2.0, doc->size().height() / 2.0);
    connect(doc, &Document::pixelsChanged, this, &Canvas::updateImage);
    connect(doc, &Document::rulerColorsChanged, this, [this] {
        update();
    });
    connect(doc, &Document::replaced, this, [this] {
        m_verticalGuides.clear();
        m_horizontalGuides.clear();
        m_ruler.center = QPointF(m_doc->size().width() / 2.0, m_doc->size().height() / 2.0);
        if (m_ruler.isPerspective())
            m_ruler.placeVanishingPoints(m_doc->size());
        m_vanishingPoint = QPointF(m_doc->size().width() / 2.0,
                                   m_doc->size().height() / 2.0);
        update();
    });
}

static QCursor toolCursor(Canvas::Tool tool)
{
    if (tool == Canvas::Tool::Hand)
        return Qt::OpenHandCursor;
    if (tool == Canvas::Tool::Move || tool == Canvas::Tool::Transform
        || tool == Canvas::Tool::Reference)
        return Qt::SizeAllCursor;
    return Qt::CrossCursor;
}

static QCursor rotationCursor()
{
    static const QCursor cursor = [] {
        QPixmap pixmap(24, 24);
        pixmap.fill(Qt::transparent);

        QPainter painter(&pixmap);
        painter.setRenderHint(QPainter::Antialiasing, true);

        QPainterPath arc;
        arc.moveTo(6.4, 7.2);
        arc.cubicTo(10.4, 2.8, 17.2, 3.2, 20.1, 8.6);
        arc.cubicTo(23.0, 14.0, 19.1, 20.1, 13.0, 20.1);

        QPainterPath arrow;
        arrow.moveTo(13.0, 20.1);
        arrow.lineTo(18.1, 20.8);
        arrow.lineTo(15.8, 16.3);

        const QPen outline(QColor(18, 22, 29), 3.4, Qt::SolidLine,
                           Qt::RoundCap, Qt::RoundJoin);
        const QPen highlight(QColor(248, 250, 253), 1.5, Qt::SolidLine,
                             Qt::RoundCap, Qt::RoundJoin);
        painter.setBrush(Qt::NoBrush);
        painter.setPen(outline);
        painter.drawPath(arc);
        painter.drawPath(arrow);
        painter.setPen(highlight);
        painter.drawPath(arc);
        painter.drawPath(arrow);
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(80, 145, 225));
        painter.drawEllipse(QPointF(12.0, 12.0), 2.0, 2.0);
        return QCursor(pixmap, 12, 12);
    }();
    return cursor;
}

static Qt::CursorShape resizeCursorForHandle(const QPointF &center,
                                             const QPointF &handle)
{
    const QPointF direction = handle - center;
    if (QLineF(center, handle).length() < 0.001)
        return Qt::SizeFDiagCursor;

    qreal angle = std::fmod(qRadiansToDegrees(
                                std::atan2(direction.y(), direction.x())), 180.0);
    if (angle < 0.0)
        angle += 180.0;

    switch (qRound(angle / 45.0) % 4) {
    case 0: return Qt::SizeHorCursor;
    case 1: return Qt::SizeFDiagCursor;
    case 2: return Qt::SizeVerCursor;
    default: return Qt::SizeBDiagCursor;
    }
}

void Canvas::updateContextCursor(const QPointF &widgetPos)
{
    if (m_action != Action::None)
        return;

    if (m_tool != Tool::Transform || !m_transforming) {
        setCursor(toolCursor(m_tool));
        return;
    }

    const QPointF imagePos = toImage(widgetPos);
    if (m_meshTransformEnabled && m_meshPoints.size() == 9) {
        int nearestPoint = -1;
        qreal nearestDistance = 13.0;
        for (int i = 0; i < m_meshPoints.size(); ++i) {
            const qreal distance = QLineF(toWidget(m_meshPoints.at(i)), widgetPos).length();
            if (distance < nearestDistance) {
                nearestDistance = distance;
                nearestPoint = i;
            }
        }

        if (nearestPoint >= 0) {
            setCursor(Qt::SizeAllCursor);
            return;
        }

        QPolygonF boundary;
        boundary << m_meshPoints.at(0) << m_meshPoints.at(2)
                 << m_meshPoints.at(8) << m_meshPoints.at(6);
        setCursor(boundary.containsPoint(imagePos, Qt::OddEvenFill)
                      ? Qt::SizeAllCursor : Qt::CrossCursor);
        return;
    }

    const QTransform transform = transformMatrix();
    const QTransform view = viewTransform();
    const QRectF local(m_floating.rect());
    const QPolygonF box = transform.map(QPolygonF(local));
    const QPointF widgetCenter = view.map(transform.map(local.center()));
    const QPointF corners[] = {
        local.topLeft(), local.topRight(), local.bottomRight(), local.bottomLeft()
    };
    for (const QPointF &corner : corners) {
        const QPointF handle = view.map(transform.map(corner));
        if (QLineF(handle, widgetPos).length() > 12.0)
            continue;
        setCursor(resizeCursorForHandle(widgetCenter, handle));
        return;
    }

    setCursor(box.containsPoint(imagePos, Qt::OddEvenFill)
                  ? Qt::SizeAllCursor : rotationCursor());
}

void Canvas::setSmartShapesEnabled(bool enabled)
{
    if (m_smartShapesEnabled == enabled)
        return;
    finishInteraction();
    m_smartShapesEnabled = enabled;
}

void Canvas::setTool(Tool tool)
{
    finishInteraction();
    m_tool = tool;
    setCursor(toolCursor(tool));
    emit toolChanged(tool);
    if (tool == Tool::Transform)
        beginTransform();
    update();
}

void Canvas::setSymmetry(bool horizontal, bool vertical, int radial)
{
    for (BrushSettings *s : {&m_settings, &m_eraser}) {
        s->mirror = horizontal;
        s->mirrorVertical = vertical;
        s->radial = qBound(1, radial, 32);
    }
    update();
}

void Canvas::setTiling(bool horizontal, bool vertical)
{
    for (BrushSettings *s : {&m_settings, &m_eraser}) {
        s->tileX = horizontal;
        s->tileY = vertical;
    }
    update();
}

QPointF Canvas::symmetryCenter() const
{
    return QPointF(m_doc->size().width() * m_symmetryCenterNormalized.x(),
                   m_doc->size().height() * m_symmetryCenterNormalized.y());
}

void Canvas::setSymmetryCenter(const QPointF &imagePoint)
{
    const qreal width = qMax(1, m_doc->size().width());
    const qreal height = qMax(1, m_doc->size().height());
    m_symmetryCenterNormalized = QPointF(
        qBound(qreal(0.0), imagePoint.x() / width, qreal(1.0)),
        qBound(qreal(0.0), imagePoint.y() / height, qreal(1.0)));
    update();
}

void Canvas::setSymmetryAngle(qreal degrees)
{
    m_symmetryAngle = std::isfinite(degrees)
        ? qBound(qreal(0.0), degrees, qreal(180.0)) : qreal(0.0);
    update();
}

void Canvas::setColor(const QColor &color)
{
    if (!color.isValid())
        return;
    m_color = color;
    update();
}

void Canvas::setColorSampleSize(int size)
{
    int bounded = qBound(1, size, 31);
    if ((bounded % 2) == 0)
        --bounded;
    m_colorSampleSize = bounded;
}

void Canvas::setEditingMask(bool editing)
{
    if (editing && m_doc->activeLayer().mask.isNull())
        editing = false;
    if (m_editingMask == editing)
        return;
    finishInteraction();
    m_editingMask = editing;
    update();
}

void Canvas::setSecondaryColor(const QColor &color)
{
    if (!color.isValid())
        return;
    m_secondaryColor = color;
    update();
}

QPointF Canvas::snapToGuides(const QPointF &imagePos) const
{
    if (!m_guideSnappingEnabled || !m_guidesVisible
        || !std::isfinite(imagePos.x()) || !std::isfinite(imagePos.y())) {
        return imagePos;
    }

    constexpr qreal SnapRadius = 10.0; // distância na tela, independente do zoom
    const QPointF widgetPosition = toWidget(imagePos);
    QPointF snapped = imagePos;
    qreal nearestVertical = SnapRadius;
    for (qreal guide : m_verticalGuides) {
        QPointF candidate = imagePos;
        candidate.setX(guide);
        const qreal distance = QLineF(widgetPosition, toWidget(candidate)).length();
        if (distance <= nearestVertical) {
            nearestVertical = distance;
            snapped.setX(guide);
        }
    }

    qreal nearestHorizontal = SnapRadius;
    for (qreal guide : m_horizontalGuides) {
        QPointF candidate = imagePos;
        candidate.setY(guide);
        const qreal distance = QLineF(widgetPosition, toWidget(candidate)).length();
        if (distance <= nearestHorizontal) {
            nearestHorizontal = distance;
            snapped.setY(guide);
        }
    }
    return snapped;
}

bool Canvas::addVerticalGuide(qreal x)
{
    if (!std::isfinite(x) || x < 0.0 || x > m_doc->size().width())
        return false;
    for (qreal existing : m_verticalGuides) {
        if (qAbs(existing - x) < 0.01)
            return false;
    }
    m_verticalGuides.append(x);
    update();
    return true;
}

bool Canvas::addHorizontalGuide(qreal y)
{
    if (!std::isfinite(y) || y < 0.0 || y > m_doc->size().height())
        return false;
    for (qreal existing : m_horizontalGuides) {
        if (qAbs(existing - y) < 0.01)
            return false;
    }
    m_horizontalGuides.append(y);
    update();
    return true;
}

void Canvas::clearGuides()
{
    m_verticalGuides.clear();
    m_horizontalGuides.clear();
    update();
}

void Canvas::setVanishingPoint(const QPointF &point)
{
    if (!std::isfinite(point.x()) || !std::isfinite(point.y())
        || point.x() < 0.0 || point.y() < 0.0
        || point.x() > m_doc->size().width() || point.y() > m_doc->size().height())
        return;
    m_vanishingPoint = point;
    update();
}

bool Canvas::setReferenceImage(const QImage &image)
{
    if (image.isNull() || image.width() > 4096 || image.height() > 4096
        || static_cast<quint64>(image.width()) * static_cast<quint64>(image.height()) > 16777216ULL)
        return false;

    QImage prepared = image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    if (prepared.isNull())
        return false;

    m_referenceImage = prepared;
    m_referenceScale = 1.0;
    m_referenceOpacity = 0.5;
    centerReferenceImage();
    m_referenceVisible = true;
    update();
    return true;
}

void Canvas::flipReferenceImage()
{
    if (m_referenceImage.isNull())
        return;
    m_referenceImage = m_referenceImage.mirrored(true, false);
    update();
}

void Canvas::flipReferenceImageVertically()
{
    if (m_referenceImage.isNull())
        return;
    m_referenceImage = m_referenceImage.mirrored(false, true);
    update();
}

void Canvas::clearReferenceImage()
{
    m_referenceImage = QImage();
    m_referenceVisible = false;
    m_referencePosition = QPointF();
    m_referenceDragOffset = QPointF();
    if (m_action == Action::MovingReference)
        m_action = Action::None;
    update();
    emit referenceTransformChanged();
}

void Canvas::setReferenceOpacity(qreal opacity)
{
    if (!std::isfinite(opacity))
        return;
    m_referenceOpacity = qBound(qreal(0.0), opacity, qreal(1.0));
    update();
    emit referenceOpacityChanged();
}

void Canvas::setReferenceScale(qreal scale)
{
    if (!std::isfinite(scale))
        return;
    m_referenceScale = qBound(qreal(0.05), scale, qreal(8.0));
    update();
    emit referenceTransformChanged();
    emit referencePropertiesChanged();
}

QRectF Canvas::referenceBounds() const
{
    if (m_referenceImage.isNull())
        return QRectF();
    return QRectF(m_referencePosition,
                  QSizeF(m_referenceImage.width() * m_referenceScale,
                         m_referenceImage.height() * m_referenceScale));
}

void Canvas::setReferencePosition(const QPointF &position)
{
    if (!std::isfinite(position.x()) || !std::isfinite(position.y()))
        return;
    m_referencePosition = position;
    update();
    emit referenceTransformChanged();
    emit referencePropertiesChanged();
}

void Canvas::centerReferenceImage()
{
    if (m_referenceImage.isNull())
        return;
    const QSizeF scaledSize(m_referenceImage.width() * m_referenceScale,
                            m_referenceImage.height() * m_referenceScale);
    m_referencePosition = QPointF((m_doc->size().width() - scaledSize.width()) / 2.0,
                                  (m_doc->size().height() - scaledSize.height()) / 2.0);
    update();
    emit referenceTransformChanged();
}

bool Canvas::insertTextAt(const QPoint &imagePosition, const QString &text, const QFont &font,
                          int boxWidth, Qt::Alignment alignment)
{
    if (m_editingMask || text.isEmpty() || text.size() > 4096 || !m_doc->rect().contains(imagePosition)
        || !m_doc->isLayerShown(m_doc->activeIndex())) {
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
    const QImage original = m_doc->activeLayer().image.copy(area);
    QImage pixels = original.copy();
    if (pixels.isNull())
        return false;

    QPainter painter(&pixels);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setFont(safeFont);
    painter.setPen(m_color);
    painter.setOpacity(m_settings.opacity);
    if (m_hasSelection && m_selectionMask.isNull())
        painter.setClipPath(m_selectionPath.translated(-area.x(), -area.y()));
    if (m_doc->activeLayer().alphaLock)
        painter.setCompositionMode(QPainter::CompositionMode_SourceAtop);
    painter.drawText(QRectF(0, 0, width, height), textFlags, text);
    painter.end();
    applySelectionCoverage(pixels, original, area);

    m_doc->replacePixels(m_doc->activeIndex(), area, pixels, tr("Inserir texto"));
    return true;
}

void Canvas::setDrawingRuler(const DrawingRuler &ruler)
{
    finishInteraction();
    m_ruler = ruler;
    update();
}

QTransform Canvas::viewTransform() const
{
    QTransform t;
    t.translate(m_offset.x(), m_offset.y());
    t.rotate(m_viewAngle);
    t.scale(m_viewFlipped ? -m_zoom : m_zoom, m_zoom);
    return t;
}

void Canvas::setFrameView(const QVector<bool> &shown, const QImage &onion)
{
    m_frameShown = shown;
    m_onion = onion;
    update();
}

void Canvas::setPlaybackImage(const QImage &image)
{
    m_playbackImage = image;
    update();
}

QVector<Layer> Canvas::shownLayers() const
{
    QVector<Layer> layers = m_doc->layers();
    if (m_frameShown.size() == layers.size())
        for (int i = 0; i < layers.size(); ++i)
            layers[i].visible = layers.at(i).visible && m_frameShown.at(i);
    return layers;
}

QImage Canvas::shownComposite() const
{
    if (m_frameShown.size() != m_doc->layerCount())
        return m_doc->composite();
    QImage image = Document::blankImage(m_doc->size());
    QPainter p(&image);
    composeLayers(p, shownLayers(), m_doc->groups(), m_doc->rect(), -1, nullptr,
                  m_doc->soloMode() ? m_doc->activeIndex() : -1);
    return image;
}

QImage Canvas::speedpaintFrame() const
{
    const QRect area = m_doc->rect();
    QImage image = Document::blankImage(m_doc->size());
    QPainter painter(&image);

    const bool previewing = !m_preview.isNull() || m_transforming
        || m_action == Action::Painting || m_action == Action::Shape
        || m_action == Action::Gradient || m_action == Action::Smudging
        || m_action == Action::Moving || m_action == Action::MovingSelection;
    const bool pixelPreview = !m_editingMask || m_action != Action::Painting;
    QImage preview;
    if (previewing && pixelPreview)
        preview = activePreview(area);

    composeLayers(painter, shownLayers(), m_doc->groups(), area,
                  previewing && pixelPreview ? m_layer : -1,
                  previewing && pixelPreview ? &preview : nullptr,
                  m_doc->soloMode() ? m_doc->activeIndex() : -1);
    return image;
}

void Canvas::updateImage(const QRect &area)
{
    update(viewTransform().mapRect(QRectF(area)).toAlignedRect().adjusted(-2, -2, 2, 2));
}

void Canvas::zoomBy(qreal factor, const QPointF &anchor)
{
    const QPointF fixed = toImage(anchor);
    m_zoom = qBound(0.05, m_zoom * factor, 32.0);
    m_offset += anchor - toWidget(fixed);
    m_autoFit = false;
    emit zoomChanged(m_zoom);
    update();
}

void Canvas::centerOn(const QPointF &imagePos)
{
    m_offset += QRectF(rect()).center() - toWidget(imagePos);
    m_autoFit = false;
    update();
}

void Canvas::setActualSize()
{
    zoomBy(1.0 / m_zoom, rect().center());
}

void Canvas::fitToWindow()
{
    m_zoom = 1;
    m_offset = QPointF();
    const QRectF turned = viewTransform().mapRect(QRectF(m_doc->rect()));
    // As réguas ficam fora da página e precisam de uma folga maior.
    const int margin = m_rulersVisible ? 60 : 40;
    m_zoom = qBound(0.05, qMin((width() - margin) / turned.width(), (height() - margin) / turned.height()), 32.0);
    m_offset = QRectF(rect()).center() - viewTransform().mapRect(QRectF(m_doc->rect())).center();
    m_autoFit = true;
    emit zoomChanged(m_zoom);
    update();
}

void Canvas::rotateView(qreal degrees)
{
    const QPointF middle = QRectF(rect()).center();
    const QPointF fixed = toImage(middle);
    m_viewAngle = std::fmod(m_viewAngle + degrees + 360.0, 360.0);
    m_offset += middle - toWidget(fixed);
    m_autoFit = false;
    update();
}

void Canvas::flipView()
{
    const QPointF middle = QRectF(rect()).center();
    const QPointF fixed = toImage(middle);
    m_viewFlipped = !m_viewFlipped;
    m_viewAngle = std::fmod(360.0 - m_viewAngle, 360.0);
    m_offset += middle - toWidget(fixed);
    update();
}

void Canvas::resetView()
{
    m_viewAngle = 0;
    m_viewFlipped = false;
    fitToWindow();
}

void Canvas::resizeEvent(QResizeEvent *)
{
    if (m_autoFit)
        fitToWindow();
}

QRect Canvas::editable() const
{
    return m_hasSelection ? selectionCoverageRect() : m_doc->rect();
}

QRect Canvas::selectionCoverageRect() const
{
    if (m_selectionMask.isNull())
        return m_selection & m_doc->rect();
    return QRect(m_selectionMaskOrigin, m_selectionMask.size()) & m_doc->rect();
}

int Canvas::selectionCoverageAt(int x, int y) const
{
    if (m_selectionMask.isNull())
        return m_selectionPath.contains(QPointF(x + 0.5, y + 0.5)) ? 255 : 0;
    const int localX = x - m_selectionMaskOrigin.x();
    const int localY = y - m_selectionMaskOrigin.y();
    if (!m_selectionMask.rect().contains(localX, localY))
        return 0;
    return m_selectionMask.constScanLine(localY)[localX];
}

QImage Canvas::selectionMaskImage(bool inverted) const
{
    if (!m_hasSelection || !m_doc)
        return {};

    QImage result(m_doc->size(), QImage::Format_ARGB32_Premultiplied);
    if (result.isNull())
        return {};
    // Fora da seleção, revelar deve manter tudo oculto e ocultar deve revelar.
    // A inversão também precisa cobrir a área externa à caixa da cobertura suavizada.
    result.fill(inverted ? Qt::white : Qt::black);

    if (!m_selectionMask.isNull()) {
        const QRect area = selectionCoverageRect().intersected(m_doc->rect());
        for (int y = area.top(); y <= area.bottom(); ++y) {
            QRgb *destination = reinterpret_cast<QRgb *>(result.scanLine(y));
            const uchar *coverage = m_selectionMask.constScanLine(
                y - m_selectionMaskOrigin.y());
            for (int x = area.left(); x <= area.right(); ++x) {
                int value = coverage[x - m_selectionMaskOrigin.x()];
                if (inverted)
                    value = 255 - value;
                destination[x] = qRgba(value, value, value, 255);
            }
        }
    } else {
        QPainter painter(&result);
        painter.setRenderHint(QPainter::Antialiasing, true);
        painter.setPen(Qt::NoPen);
        painter.setBrush(Qt::white);
        painter.drawPath(m_selectionPath);
        painter.end();

        if (inverted) {
            for (int y = 0; y < result.height(); ++y) {
                QRgb *line = reinterpret_cast<QRgb *>(result.scanLine(y));
                for (int x = 0; x < result.width(); ++x) {
                    const int value = 255 - qRed(line[x]);
                    line[x] = qRgba(value, value, value, 255);
                }
            }
        }
    }
    return result;
}

void Canvas::applySelectionCoverage(QImage &pixels, const QImage &original,
                                    const QRect &area) const
{
    if (m_selectionMask.isNull() || pixels.isNull() || original.isNull()
        || pixels.size() != original.size()
        || pixels.format() != QImage::Format_ARGB32_Premultiplied
        || original.format() != QImage::Format_ARGB32_Premultiplied)
        return;

    const QRect clipped = area.intersected(m_doc->rect());
    const QRect maskRect = selectionCoverageRect();
    for (int y = clipped.top(); y <= clipped.bottom(); ++y) {
        QRgb *destination = reinterpret_cast<QRgb *>(pixels.scanLine(y - area.y()));
        const QRgb *before = reinterpret_cast<const QRgb *>(original.constScanLine(y - area.y()));
        const bool rowInMask = y >= maskRect.top() && y <= maskRect.bottom();
        const uchar *coverage = rowInMask
            ? m_selectionMask.constScanLine(y - m_selectionMaskOrigin.y()) : nullptr;
        for (int x = clipped.left(); x <= clipped.right(); ++x) {
            const int alpha = rowInMask && x >= maskRect.left() && x <= maskRect.right()
                ? coverage[x - m_selectionMaskOrigin.x()] : 0;
            const int index = x - area.x();
            if (alpha == 255)
                continue;
            const QRgb oldPixel = before[index];
            if (alpha == 0) {
                destination[index] = oldPixel;
                continue;
            }
            const QRgb newPixel = destination[index];
            const int inverse = 255 - alpha;
            destination[index] = qRgba(
                (qRed(oldPixel) * inverse + qRed(newPixel) * alpha + 127) / 255,
                (qGreen(oldPixel) * inverse + qGreen(newPixel) * alpha + 127) / 255,
                (qBlue(oldPixel) * inverse + qBlue(newPixel) * alpha + 127) / 255,
                (qAlpha(oldPixel) * inverse + qAlpha(newPixel) * alpha + 127) / 255);
        }
    }
}

void Canvas::applySelectionAsAlpha(QImage &pixels, const QRect &area) const
{
    if (m_selectionMask.isNull() || pixels.isNull()
        || pixels.format() != QImage::Format_ARGB32_Premultiplied)
        return;
    const QRect overlap = area.intersected(selectionCoverageRect()).intersected(m_doc->rect());
    for (int y = overlap.top(); y <= overlap.bottom(); ++y) {
        QRgb *line = reinterpret_cast<QRgb *>(pixels.scanLine(y - area.y()));
        const uchar *coverage = m_selectionMask.constScanLine(y - m_selectionMaskOrigin.y());
        for (int x = overlap.left(); x <= overlap.right(); ++x) {
            const int alpha = coverage[x - m_selectionMaskOrigin.x()];
            const int index = x - area.x();
            const QRgb pixel = line[index];
            line[index] = qRgba(
                (qRed(pixel) * alpha + 127) / 255,
                (qGreen(pixel) * alpha + 127) / 255,
                (qBlue(pixel) * alpha + 127) / 255,
                (qAlpha(pixel) * alpha + 127) / 255);
        }
    }
}

void Canvas::clipToSelection(QImage &page) const
{
    if (!m_hasSelection || page.isNull())
        return;
    const QRect area = selectionCoverageRect();
    QImage part = page.copy(area);
    applySelectionAsAlpha(part, area);
    page.fill(Qt::transparent);
    QPainter p(&page);
    p.setCompositionMode(QPainter::CompositionMode_Source);
    p.drawImage(area.topLeft(), part);
}

void Canvas::applySelectionCutout(QImage &pixels, const QRect &area) const
{
    if (m_selectionMask.isNull() || pixels.isNull()
        || pixels.format() != QImage::Format_ARGB32_Premultiplied)
        return;
    const QRect overlap = area.intersected(selectionCoverageRect()).intersected(m_doc->rect());
    for (int y = overlap.top(); y <= overlap.bottom(); ++y) {
        QRgb *line = reinterpret_cast<QRgb *>(pixels.scanLine(y - area.y()));
        const uchar *coverage = m_selectionMask.constScanLine(y - m_selectionMaskOrigin.y());
        for (int x = overlap.left(); x <= overlap.right(); ++x) {
            const int inverse = 255 - coverage[x - m_selectionMaskOrigin.x()];
            const int index = x - area.x();
            const QRgb pixel = line[index];
            line[index] = qRgba(
                (qRed(pixel) * inverse + 127) / 255,
                (qGreen(pixel) * inverse + 127) / 255,
                (qBlue(pixel) * inverse + 127) / 255,
                (qAlpha(pixel) * inverse + 127) / 255);
        }
    }
}

// Camada ativa como ficará quando o gesto terminar, recortada em "area".
QImage Canvas::activeMaskPreview(const QRect &area) const
{
    const int index = m_action == Action::Painting ? m_layer : m_doc->activeIndex();
    if (index < 0 || index >= m_doc->layerCount() || m_doc->layer(index).mask.isNull())
        return QImage();
    QImage result = m_doc->layer(index).mask.copy(area);
    if (result.isNull() || m_action != Action::Painting || !m_editingMask || !m_stroke)
        return result;

    const QImage &stroke = m_stroke->buffer();
    const QRect affected = area.intersected(m_stroke->bounds());
    const int paintValue = m_erasing ? 0 : qGray(m_color.rgb());
    for (int y = affected.top(); y <= affected.bottom(); ++y) {
        QRgb *maskLine = reinterpret_cast<QRgb *>(result.scanLine(y - area.y()));
        const QRgb *strokeLine = reinterpret_cast<const QRgb *>(stroke.constScanLine(y));
        for (int x = affected.left(); x <= affected.right(); ++x) {
            if (m_hasSelection && m_selectionMask.isNull()
                && !m_selectionPath.contains(QPointF(x + 0.5, y + 0.5)))
                continue;
            const int coverage = qRound(qAlpha(strokeLine[x]) * m_strokeOpacity);
            if (coverage <= 0)
                continue;
            const int previous = qRed(maskLine[x - area.x()]);
            const int value = (paintValue * coverage + previous * (255 - coverage) + 127) / 255;
            maskLine[x - area.x()] = qRgba(value, value, value, 255);
        }
    }
    return result;
}

QImage Canvas::activePreview(const QRect &area) const
{
    const Layer &layer = m_doc->layer(m_layer);
    const QImage &source = layer.image;
    if (!m_preview.isNull())
        return m_preview.copy(area);
    if (m_transforming) {
        // Mantém a imagem-base compartilhada e recorta somente a região pedida
        // pela prévia. Não duplica a camada inteira ao iniciar uma transformação.
        QImage result = m_remaining.copy(area);
        if (result.isNull())
            return {};
        if (m_transformsSelection) {
            if (!m_selectionMask.isNull()) {
                applySelectionCutout(result, area);
            } else {
                QPainter cutout(&result);
                cutout.setCompositionMode(QPainter::CompositionMode_Clear);
                cutout.fillPath(m_selectionPath.translated(-area.x(), -area.y()),
                                Qt::transparent);
            }
        } else {
            const QRect cutoutArea = m_source.intersected(area).translated(-area.topLeft());
            if (!cutoutArea.isEmpty()) {
                QPainter cutout(&result);
                cutout.setCompositionMode(QPainter::CompositionMode_Clear);
                cutout.fillRect(cutoutArea, Qt::transparent);
            }
        }

        QPainter p(&result);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.translate(-area.topLeft());

        if (m_meshTransformEnabled && m_meshPoints.size() == 9) {
            const qreal width = m_floating.width();
            const qreal height = m_floating.height();
            const int triangleIndices[2][3] = {{0, 1, 2}, {0, 2, 3}};
            for (int row = 0; row < 2; ++row) {
                for (int column = 0; column < 2; ++column) {
                    const qreal left = width * column / 2.0;
                    const qreal right = width * (column + 1) / 2.0;
                    const qreal top = height * row / 2.0;
                    const qreal bottom = height * (row + 1) / 2.0;
                    const QPointF sourcePoints[4] = {
                        QPointF(left, top), QPointF(right, top),
                        QPointF(right, bottom), QPointF(left, bottom)
                    };
                    const int base = row * 3 + column;
                    const int pointIndices[4] = {
                        base, base + 1, base + 4, base + 3
                    };
                    const QPointF destinationPoints[4] = {
                        m_meshPoints.at(pointIndices[0]), m_meshPoints.at(pointIndices[1]),
                        m_meshPoints.at(pointIndices[2]), m_meshPoints.at(pointIndices[3])
                    };

                    for (const auto &indices : triangleIndices) {
                        QPolygonF sourceTriangle;
                        QPolygonF destinationTriangle;
                        for (int vertex = 0; vertex < 3; ++vertex) {
                            sourceTriangle << sourcePoints[indices[vertex]];
                            destinationTriangle << destinationPoints[indices[vertex]];
                        }

                        QTransform mapping;
                        if (!triangleTransform(sourceTriangle, destinationTriangle, &mapping))
                            continue;

                        QPainterPath clip;
                        clip.addPolygon(destinationTriangle);
                        clip.closeSubpath();
                        p.save();
                        p.setClipPath(clip, Qt::IntersectClip);
                        p.setTransform(mapping, true);
                        p.drawImage(QPointF(0, 0), m_floating);
                        p.restore();
                    }
                }
            }
        } else {
            p.setTransform(transformMatrix(), true);
            p.drawImage(0, 0, m_floating);
        }
        return result;
    }
    if (m_action == Action::Smudging) {
        QImage result = source.copy(area);
        QPainter p(&result);
        if (m_hasSelection && m_selectionMask.isNull())
            p.setClipPath(m_selectionPath.translated(-area.x(), -area.y()));
        p.setCompositionMode(layer.alphaLock ? QPainter::CompositionMode_SourceAtop
                                             : QPainter::CompositionMode_Source);
        p.drawImage(QPoint(0, 0), m_smudge->image(), area);
        return result;
    }
    if (m_action == Action::MovingSelection) {
        QImage result = source.copy(area);
        if (result.isNull() || m_selectionImage.isNull())
            return result;
        const QPoint delta = (m_end - m_start).toPoint();
        if (!m_selectionMask.isNull()) {
            applySelectionCutout(result, area);
            QPainter p(&result);
            p.setCompositionMode(QPainter::CompositionMode_SourceOver);
            p.drawImage(m_selectionImageOrigin + delta - area.topLeft(), m_selectionImage);
        } else {
            QPainter p(&result);
            const QPainterPath originalPath =
                m_selectionPath.translated(-area.x(), -area.y());
            p.setClipPath(originalPath);
            p.setCompositionMode(QPainter::CompositionMode_Clear);
            p.fillPath(originalPath, Qt::transparent);
            p.setCompositionMode(QPainter::CompositionMode_SourceOver);
            const QPainterPath movedPath =
                m_selectionPath.translated(delta.x() - area.x(), delta.y() - area.y());
            p.setClipPath(movedPath);
            p.drawImage(m_selection.topLeft() + delta - area.topLeft(), m_selectionImage);
        }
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
        if (m_hasSelection && m_selectionMask.isNull())
            p.setClipPath(m_selectionPath.translated(-area.x(), -area.y()));
        p.setOpacity(m_strokeOpacity);
        if (layer.alphaLock)
            p.setCompositionMode(QPainter::CompositionMode_SourceAtop);
        if (m_erasing)
            p.setCompositionMode(QPainter::CompositionMode_DestinationOut);
        p.drawImage(QPoint(0, 0), m_stroke->buffer(), area);
    } else if (m_action == Action::Shape) {
        p.translate(-area.topLeft());
        if (m_hasSelection && m_selectionMask.isNull())
            p.setClipPath(m_selectionPath);
        if (layer.alphaLock)
            p.setCompositionMode(QPainter::CompositionMode_SourceAtop);
        drawShape(p);
    } else if (m_action == Action::Gradient) {
        p.translate(-area.topLeft());
        if (m_hasSelection && m_selectionMask.isNull())
            p.setClipPath(m_selectionPath);
        if (layer.alphaLock)
            p.setCompositionMode(QPainter::CompositionMode_SourceAtop);

        QColor first = m_color;
        QColor second = m_secondaryColor;
        first.setAlphaF(first.alphaF() * m_settings.opacity);
        second.setAlphaF(second.alphaF() * m_settings.opacity);
        const qreal radius = qMax(qreal(1.0), QLineF(m_start, m_end).length());
        if (m_gradientType == GradientType::Radial) {
            QRadialGradient gradient(m_start, radius);
            gradient.setColorAt(0.0, first);
            gradient.setColorAt(1.0, second);
            p.fillRect(QRectF(m_doc->rect()), gradient);
        } else {
            QLinearGradient gradient(m_start, m_end);
            gradient.setColorAt(0.0, first);
            gradient.setColorAt(1.0, second);
            p.fillRect(QRectF(m_doc->rect()), gradient);
        }
    }
    return result;
}

VectorStroke Canvas::vectorShapeStroke() const
{
    VectorStroke stroke;
    stroke.width = qBound(qreal(0.5), m_activeStrokeSettings.size, qreal(500.0));
    stroke.color = m_activeStrokeColor;
    stroke.color.setAlphaF(qBound(qreal(0.0), m_activeStrokeSettings.opacity, qreal(1.0))
                           * stroke.color.alphaF());

    if (m_tool == Tool::Line) {
        stroke.points = {m_start, m_end};
        return stroke;
    }

    if (m_tool == Tool::RotatedRectangle) {
        const QPolygonF polygon = rotatedRectanglePath().toSubpathPolygons().value(0);
        stroke.points.reserve(polygon.size());
        for (const QPointF &point : polygon)
            stroke.points.append(point);
    } else if (m_tool == Tool::Rectangle) {
        const QRectF bounds = QRectF(m_start, m_end).normalized();
        stroke.points = {bounds.topLeft(), bounds.topRight(),
                         bounds.bottomRight(), bounds.bottomLeft()};
    } else if (m_tool == Tool::Ellipse) {
        const QRectF bounds = QRectF(m_start, m_end).normalized();
        constexpr qreal Pi = 3.14159265358979323846;
        constexpr int Samples = 96;
        const QPointF center = bounds.center();
        const qreal radiusX = bounds.width() / 2.0;
        const qreal radiusY = bounds.height() / 2.0;
        stroke.points.reserve(Samples);
        for (int i = 0; i < Samples; ++i) {
            const qreal angle = -Pi / 2.0 + 2.0 * Pi * i / Samples;
            stroke.points.append(center + QPointF(std::cos(angle) * radiusX,
                                                   std::sin(angle) * radiusY));
        }
    } else {
        const QRectF bounds = QRectF(m_start, m_end).normalized();
        const int sides = qBound(3, m_shapeSides, 12);
        const bool star = m_tool == Tool::Star;
        const int vertices = star ? sides * 2 : sides;
        const QPointF center = bounds.center();
        const qreal radiusX = bounds.width() / 2.0;
        const qreal radiusY = bounds.height() / 2.0;
        stroke.points.reserve(vertices);
        constexpr qreal Pi = 3.14159265358979323846;
        for (int i = 0; i < vertices; ++i) {
            const qreal angle = -Pi / 2.0 + 2.0 * Pi * i / vertices;
            const qreal factor = star && (i % 2 != 0) ? qreal(0.43) : qreal(1.0);
            stroke.points.append(center + QPointF(std::cos(angle) * radiusX * factor,
                                                   std::sin(angle) * radiusY * factor));
        }
    }

    if (stroke.points.size() > 2
        && QLineF(stroke.points.first(), stroke.points.last()).length() <= 0.001) {
        stroke.points.removeLast();
    }
    stroke.closed = stroke.points.size() >= 3;
    stroke.filled = stroke.closed && m_fillShapes;
    return stroke;
}

void Canvas::commitVectorShape()
{
    VectorStroke shape = vectorShapeStroke();
    if (shape.points.size() < 2)
        return;

    const BrushSettings &symmetry = m_activeStrokeSettings;
    const QVector<VectorStroke> copies = VectorLayer::symmetryCopies(
        shape, m_doc->size(), symmetry.mirror, symmetry.mirrorVertical, symmetry.radial,
        symmetry.symmetryCenter, symmetry.symmetryAngle);

    QVector<VectorStroke> strokes = m_vectorStrokes;
    QRect area;
    for (const VectorStroke &copy : copies) {
        strokes.append(copy);
        area |= VectorLayer::bounds(copy);
    }
    area &= m_doc->rect();
    if (area.isEmpty())
        return;

    const QImage full = VectorLayer::render(m_doc->size(), strokes);
    m_doc->updateVectorLayer(m_layer, area, full.copy(area),
                             LayerObject::pack(strokes, full), tr("Forma vetorial"));
}

void Canvas::drawShape(QPainter &p) const
{
    QColor color = m_color;
    color.setAlphaF(m_settings.opacity);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(color, m_settings.size, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(m_fillShapes ? QBrush(color) : QBrush(Qt::NoBrush));

    if (m_tool == Tool::RotatedRectangle) {
        if (m_rotatedRectangleStage == 1) {
            p.setBrush(Qt::NoBrush);
            p.drawLine(m_start, m_end);
        } else {
            const QPainterPath path = rotatedRectanglePath();
            if (m_fillShapes)
                p.fillPath(path, color);
            p.drawPath(path);
        }
        return;
    }

    const QRectF bounds = QRectF(m_start, m_end).normalized();
    if (m_tool == Tool::Line) {
        p.drawLine(m_start, m_end);
    } else if (m_tool == Tool::Rectangle) {
        p.drawRect(bounds);
    } else if (m_tool == Tool::Ellipse) {
        p.drawEllipse(bounds);
    } else {
        const int sides = qBound(3, m_shapeSides, 12);
        const bool star = m_tool == Tool::Star;
        const int vertices = star ? sides * 2 : sides;
        const QPointF center = bounds.center();
        const qreal radiusX = bounds.width() / 2.0;
        const qreal radiusY = bounds.height() / 2.0;
        QPainterPath path;
        path.setFillRule(Qt::WindingFill);
        for (int i = 0; i < vertices; ++i) {
            const qreal angle = -M_PI / 2.0 + (2.0 * M_PI * i / vertices);
            const qreal factor = star && (i % 2 != 0) ? qreal(0.43) : qreal(1.0);
            const QPointF point(center.x() + std::cos(angle) * radiusX * factor,
                                center.y() + std::sin(angle) * radiusY * factor);
            if (i == 0)
                path.moveTo(point);
            else
                path.lineTo(point);
        }
        path.closeSubpath();
        p.drawPath(path);
    }
}

QPainterPath Canvas::rotatedRectanglePath() const
{
    QPainterPath path;
    if (m_rotatedRectangleStage != 2)
        return path;

    const QPointF base = m_rotatedRectangleBaseEnd - m_start;
    const qreal baseLength = QLineF(QPointF(), base).length();
    if (!std::isfinite(baseLength) || baseLength < 2.0)
        return path;

    const QPointF normal(-base.y() / baseLength, base.x() / baseLength);
    const qreal height = QPointF::dotProduct(m_rotatedRectangleCursor - m_start, normal);
    if (!std::isfinite(height) || qAbs(height) < 1.0)
        return path;

    const QPointF offset = normal * height;
    path.moveTo(m_start);
    path.lineTo(m_rotatedRectangleBaseEnd);
    path.lineTo(m_rotatedRectangleBaseEnd + offset);
    path.lineTo(m_start + offset);
    path.closeSubpath();
    return path;
}

QRect Canvas::shapeBounds() const
{
    const qreal margin = m_settings.size / 2 + 2;
    QRectF shape;
    if (m_tool == Tool::RotatedRectangle && m_rotatedRectangleStage == 2) {
        const QPainterPath path = rotatedRectanglePath();
        if (path.isEmpty())
            return {};
        shape = path.boundingRect();
    } else {
        // Preserva linhas horizontais e verticais, cuja caixa original tem
        // uma dimensão zero mas ainda precisa da margem do traço.
        shape = QRectF(m_start, m_end).normalized();
    }
    return shape.adjusted(-margin, -margin, margin, margin).toAlignedRect()
        & m_doc->rect();
}

void Canvas::cancelRotatedRectangle()
{
    const bool pendingShape = m_action == Action::Shape
        && m_tool == Tool::RotatedRectangle;
    if (m_rotatedRectangleStage == 0 && !pendingShape)
        return;
    // Também limpa um gesto incompleto caso a etapa já tenha sido reiniciada.
    if (pendingShape)
        m_action = Action::None;
    m_rotatedRectangleStage = 0;
    m_vectorShape = false;
    m_rotatedRectangleBaseEnd = QPointF();
    m_rotatedRectangleCursor = QPointF();
    update();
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
    m_selectionMask = QImage();
    m_selectionMaskOrigin = QPoint();
    m_selectionFeatherRadius = 0;
    m_selectionImageOrigin = QPoint();
    m_lassoPoints.clear();
    m_selectionImage = QImage();
    m_hasSelection = false;
    emit selectionChanged(false);
    update();
}

void Canvas::deleteSelection()
{
    finishInteraction();
    if (!m_hasSelection || !m_doc->isLayerShown(m_doc->activeIndex()))
        return;

    const QRect area = editable() & m_doc->rect();
    if (area.isEmpty())
        return;

    if (m_editingMask && !m_doc->activeLayer().mask.isNull()) {
        const QImage originalMask = m_doc->activeLayer().mask.copy(area);
        QImage mask = originalMask.copy();
        if (m_selectionMask.isNull()) {
            QPainter painter(&mask);
            painter.setClipPath(m_selectionPath.translated(-area.x(), -area.y()));
            painter.setCompositionMode(QPainter::CompositionMode_Source);
            painter.fillRect(mask.rect(), Qt::black);
        } else {
            mask.fill(Qt::black);
            applySelectionCoverage(mask, originalMask, area);
        }
        m_doc->replaceMaskPixels(m_doc->activeIndex(), area, mask,
                                 tr("Ocultar seleção na máscara"));
        return;
    }
    if (m_doc->activeLayer().alphaLock)
        return;

    const QImage original = m_doc->activeLayer().image.copy(area);
    QImage pixels = original.copy();
    if (pixels.isNull())
        return;
    if (m_selectionMask.isNull()) {
        const QPainterPath localPath = m_selectionPath.translated(-area.x(), -area.y());
        QPainter painter(&pixels);
        painter.setClipPath(localPath);
        painter.setCompositionMode(QPainter::CompositionMode_Clear);
        painter.fillPath(localPath, Qt::transparent);
    } else {
        pixels.fill(Qt::transparent);
        applySelectionCoverage(pixels, original, area);
    }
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

bool Canvas::trimCanvas(const QRect &area, qreal angleDegrees)
{
    finishInteraction();
    if (!m_doc->trimCanvas(area, angleDegrees))
        return false;

    clearSelection();
    fitToWindow();
    return true;
}

void Canvas::applySelectionTransform(qreal scale, qreal degrees, bool flipHorizontal,
                                     bool flipVertical, const QString &undoText)
{
    if (m_editingMask)
        return;
    finishInteraction();
    if (!m_hasSelection || m_selection.isEmpty() || m_selectionPath.isEmpty()
        || !m_doc->isLayerShown(m_doc->activeIndex()) || !std::isfinite(scale) || scale <= 0.0
        || !std::isfinite(degrees)) {
        return;
    }

    const int featherRadius = m_selectionFeatherRadius;
    const bool feathered = !m_selectionMask.isNull();
    scale = qBound(0.05, scale, 16.0);
    const QRect sourceRect = editable();
    QImage selected = m_doc->activeLayer().image.copy(sourceRect);
    if (selected.isNull())
        return;

    const QPainterPath localPath =
        m_selectionPath.translated(-sourceRect.x(), -sourceRect.y());
    if (feathered) {
        applySelectionAsAlpha(selected, sourceRect);
    } else {
        QPainterPath imageBounds;
        imageBounds.addRect(QRectF(0, 0, selected.width(), selected.height()));
        QPainter maskPainter(&selected);
        maskPainter.setCompositionMode(QPainter::CompositionMode_Clear);
        maskPainter.fillPath(imageBounds.subtracted(localPath), Qt::transparent);
    }

    const QPointF center(selected.width() / 2.0, selected.height() / 2.0);
    QTransform localTransform;
    localTransform.translate(center.x(), center.y());
    localTransform.rotate(degrees);
    localTransform.scale(scale * (flipHorizontal ? -1.0 : 1.0),
                         scale * (flipVertical ? -1.0 : 1.0));
    localTransform.translate(-center.x(), -center.y());

    QPainterPath transformedPath = localTransform.map(localPath);
    transformedPath.translate(sourceRect.x(), sourceRect.y());
    const QRect targetBounds =
        localTransform.mapRect(QRectF(selected.rect())).toAlignedRect().translated(sourceRect.topLeft());
    const QRect area = (sourceRect.united(targetBounds) & m_doc->rect());
    if (area.isEmpty())
        return;

    QImage pixels = m_doc->activeLayer().image.copy(area);
    if (pixels.isNull())
        return;

    if (feathered)
        applySelectionCutout(pixels, area);

    QPainter painter(&pixels);
    if (!feathered) {
        const QPainterPath originalLocal = m_selectionPath.translated(-area.x(), -area.y());
        painter.setClipPath(originalLocal);
        painter.setCompositionMode(QPainter::CompositionMode_Clear);
        painter.fillPath(originalLocal, Qt::transparent);
        painter.setCompositionMode(QPainter::CompositionMode_SourceOver);
    }

    const QPainterPath transformedLocal = transformedPath.translated(-area.x(), -area.y());
    if (!feathered)
        painter.setClipPath(transformedLocal);
    painter.setRenderHint(QPainter::SmoothPixmapTransform,
                          !qFuzzyCompare(scale, 1.0) || !qFuzzyIsNull(degrees));
    painter.translate(-area.x(), -area.y());
    painter.translate(sourceRect.x(), sourceRect.y());
    painter.translate(center.x(), center.y());
    painter.rotate(degrees);
    painter.scale(scale * (flipHorizontal ? -1.0 : 1.0),
                  scale * (flipVertical ? -1.0 : 1.0));
    painter.translate(-center.x(), -center.y());
    painter.drawImage(QPoint(0, 0), selected);
    painter.end();

    m_doc->replacePixels(m_doc->activeIndex(), area, pixels, undoText);
    setSelectionPath(transformedPath);
    if (featherRadius > 0)
        featherSelection(featherRadius);
    update();
}

void Canvas::paintEvent(QPaintEvent *event)
{
    QPainter p(this);
    p.fillRect(event->rect(), QColor(20, 19, 28));

    const QTransform view = viewTransform();
    QPainterPath page;
    page.addPolygon(view.map(QPolygonF(QRectF(m_doc->rect()))));
    page.closeSubpath();

    // Só compõe a parte da imagem que precisa ser redesenhada.
    const QRect area = view.inverted().mapRect(QRectF(event->rect())).toAlignedRect()
                           .adjusted(-1, -1, 1, 1) & m_doc->rect();
    if (!area.isEmpty()) {
        QImage composed;
        const bool playbackFrame = !m_playbackImage.isNull();
        if (!playbackFrame) {
            composed = Document::blankImage(area.size());
            QPainter composer(&composed);
            const bool previewing = !m_preview.isNull() || m_transforming
                || m_action == Action::Painting || m_action == Action::Shape
                || m_action == Action::Gradient || m_action == Action::Smudging
                || m_action == Action::Moving || m_action == Action::MovingSelection;
            const bool pixelPreview = !m_editingMask || m_action != Action::Painting;
            QImage preview;
            if (previewing && pixelPreview)
                preview = activePreview(area);
            composeLayers(composer, shownLayers(), m_doc->groups(), area,
                          previewing && pixelPreview ? m_layer : -1,
                          previewing && pixelPreview ? &preview : nullptr,
                          m_doc->soloMode() ? m_doc->activeIndex() : -1);
            if (m_editingMask && !m_doc->activeLayer().mask.isNull()) {
                const QImage mask = activeMaskPreview(area);
                QImage overlay(area.size(), QImage::Format_ARGB32_Premultiplied);
                for (int y = 0; y < mask.height(); ++y) {
                    const QRgb *maskLine = reinterpret_cast<const QRgb *>(mask.constScanLine(y));
                    QRgb *line = reinterpret_cast<QRgb *>(overlay.scanLine(y));
                    for (int x = 0; x < mask.width(); ++x) {
                        const int alpha = (255 - qRed(maskLine[x])) * 115 / 255;
                        line[x] = qPremultiply(qRgba(235, 35, 45, alpha));
                    }
                }
                composer.drawImage(QPoint(0, 0), overlay);
            }
            if (m_onion.size() == m_doc->size())
                composer.drawImage(QPoint(0, 0), m_onion);
            composer.end();
        }

        p.save();
        p.setClipPath(page);
        // Quadriculado que indica transparência.
        if (m_checkerStyle == 2) {
            p.fillRect(page.boundingRect(), QColor(120, 124, 132));
        } else {
            const bool dark = m_checkerStyle == 1;
            QPixmap checker(16, 16);
            checker.fill(dark ? QColor(58, 60, 66) : QColor(205, 205, 205));
            QPainter c(&checker);
            c.fillRect(0, 0, 8, 8, dark ? QColor(86, 88, 96) : QColor(Qt::white));
            c.fillRect(8, 8, 8, 8, dark ? QColor(86, 88, 96) : QColor(Qt::white));
            c.end();
            p.drawTiledPixmap(page.boundingRect(), checker);
        }
        p.setRenderHint(QPainter::SmoothPixmapTransform,
                        m_zoomRenderMode == 1
                        || (m_zoomRenderMode == 0 && m_zoom < 2)
                        || (m_zoomRenderMode != 2 && std::fmod(m_viewAngle, 90.0) != 0.0)
                        || (m_zoomRenderMode == 2 && m_zoom < 1));
        p.setTransform(view);
        if (playbackFrame) {
            // Desenha o frame diretamente no widget. Evita criar e preencher
            // uma QImage temporária do tamanho da região danificada a cada tick.
            p.drawImage(QPoint(0, 0), m_playbackImage);
        } else {
            p.drawImage(area.topLeft(), composed);
        }
        p.restore();
    }

    if (m_referenceVisible && !m_referenceImage.isNull()) {
        p.save();
        p.setClipPath(page);
        p.setTransform(view);
        p.setOpacity(m_referenceOpacity);
        p.setRenderHint(QPainter::SmoothPixmapTransform, true);
        p.drawImage(referenceBounds(), m_referenceImage);
        p.restore();
    }

    drawOverlays(p);
}

void Canvas::drawOverlays(QPainter &p) const
{
    const QTransform view = viewTransform();
    // Linha tracejada preta e branca, visível sobre qualquer cor.
    auto dashed = [&p](const QPainterPath &path) {
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(Qt::white, 1));
        p.drawPath(path);
        QPen pen(Qt::black, 1, Qt::CustomDashLine);
        pen.setDashPattern({4, 4});
        p.setPen(pen);
        p.drawPath(path);
    };

    // Grade de referência: overlay da área de trabalho, nunca incorporado à arte.
    // O limiar em pixels na tela evita excesso de linhas quando o zoom está afastado.
    if (m_gridVisible && m_zoom * m_gridSpacing >= 8.0) {
        const QRectF visibleImage = view.inverted()
            .mapRect(p.hasClipping() ? p.clipBoundingRect() : QRectF(rect()))
            .intersected(QRectF(m_doc->rect()));
        if (!visibleImage.isEmpty()) {
            const int spacing = m_gridSpacing;
            const int firstX = qMax(0, qCeil(visibleImage.left() / spacing)) * spacing;
            const int firstY = qMax(0, qCeil(visibleImage.top() / spacing)) * spacing;
            QPainterPath grid;
            for (int x = firstX; x <= qMin(m_doc->size().width(), qFloor(visibleImage.right())); x += spacing) {
                grid.moveTo(QPointF(x, 0));
                grid.lineTo(QPointF(x, m_doc->size().height()));
            }
            for (int y = firstY; y <= qMin(m_doc->size().height(), qFloor(visibleImage.bottom())); y += spacing) {
                grid.moveTo(QPointF(0, y));
                grid.lineTo(QPointF(m_doc->size().width(), y));
            }
            QPainterPath documentBounds;
            documentBounds.addRect(QRectF(m_doc->rect()));
            p.save();
            p.setClipPath(view.map(documentBounds), Qt::IntersectClip);
            p.setRenderHint(QPainter::Antialiasing, false);
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(QColor(70, 155, 230, 105), 1, Qt::SolidLine));
            p.drawPath(view.map(grid));
            p.restore();
        }
    }

    // Réguas graduadas em pixels, desenhadas fora das bordas da página.
    if (m_rulersVisible) {
        const qreal documentWidth = m_doc->size().width();
        const qreal documentHeight = m_doc->size().height();
        const QPointF origin = view.map(QPointF(0, 0));
        const QPointF xVector = view.map(QPointF(1, 0)) - origin;
        const QPointF yVector = view.map(QPointF(0, 1)) - origin;
        const qreal xLength = std::hypot(xVector.x(), xVector.y());
        const qreal yLength = std::hypot(yVector.x(), yVector.y());
        if (xLength > 0.0 && yLength > 0.0) {
            const QPointF xUnit = xVector / xLength;
            const QPointF yUnit = yVector / yLength;
            QPointF topNormal(-xUnit.y(), xUnit.x());
            if (QPointF::dotProduct(topNormal, yUnit) > 0.0)
                topNormal *= -1.0;
            QPointF leftNormal(-yUnit.y(), yUnit.x());
            if (QPointF::dotProduct(leftNormal, xUnit) > 0.0)
                leftNormal *= -1.0;
            const QPointF rightEdge = origin + xUnit * (documentWidth * xLength);
            const QPointF bottomEdge = origin + yUnit * (documentHeight * yLength);
            const qreal bandSize = 20.0;

            p.save();
            p.setRenderHint(QPainter::Antialiasing, false);
            p.setPen(QPen(QColor(12, 14, 18, 230), 1));
            p.setBrush(QColor(43, 46, 52, 238));
            QPolygonF topBand;
            topBand << origin << rightEdge << rightEdge + topNormal * bandSize
                    << origin + topNormal * bandSize;
            p.drawPolygon(topBand);
            QPolygonF leftBand;
            leftBand << origin << bottomEdge << bottomEdge + leftNormal * bandSize
                     << origin + leftNormal * bandSize;
            p.drawPolygon(leftBand);

            QFont rulerFont = p.font();
            rulerFont.setPixelSize(9);
            p.setFont(rulerFont);
            p.setPen(QPen(QColor(220, 224, 232), 1));

            auto niceStep = [this]() {
                const qreal target = 68.0 / qMax(qreal(0.05), m_zoom);
                const qreal power = std::pow(10.0, std::floor(std::log10(qMax(qreal(1.0), target))));
                const qreal scaled = target / power;
                const qreal factor = scaled <= 1.0 ? 1.0 : (scaled <= 2.0 ? 2.0 : (scaled <= 5.0 ? 5.0 : 10.0));
                return qMax(qreal(1.0), factor * power);
            };
            // Os números acompanham o eixo, para caberem na faixa estreita da régua.
            auto drawAxis = [&](const QPointF &unit, const QPointF &normal,
                                qreal length, qreal pixels) {
                qreal angle = qRadiansToDegrees(std::atan2(unit.y(), unit.x()));
                if (angle > 90.5)
                    angle -= 180.0;
                else if (angle < -89.5)
                    angle += 180.0;
                const qreal step = niceStep();
                const int ticks = qMin(10000, qFloor(length / step) + 1);
                for (int i = 0; i < ticks; ++i) {
                    const qreal value = i * step;
                    const QPointF base = origin + unit * (value * pixels);
                    p.drawLine(base, base + normal * ((i % 5) == 0 ? 10.0 : 5.0));
                    p.save();
                    p.translate(base + normal * 13.0 + unit * 17.0);
                    p.rotate(angle);
                    p.drawText(QRectF(-17, -6, 34, 12), Qt::AlignCenter,
                               QString::number(qRound(value)));
                    p.restore();
                }
            };
            drawAxis(xUnit, topNormal, documentWidth, xLength);
            drawAxis(yUnit, leftNormal, documentHeight, yLength);
            p.restore();
        }
    }

    if (m_guidesVisible && (!m_verticalGuides.isEmpty() || !m_horizontalGuides.isEmpty())) {
        QPainterPath guides;
        for (qreal x : m_verticalGuides) {
            guides.moveTo(x, 0);
            guides.lineTo(x, m_doc->size().height());
        }
        for (qreal y : m_horizontalGuides) {
            guides.moveTo(0, y);
            guides.lineTo(m_doc->size().width(), y);
        }
        const QPainterPath mappedGuides = view.map(guides);
        p.save();
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor(15, 22, 28, 190), 3));
        p.drawPath(mappedGuides);
        QPen guidePen(QColor(80, 220, 240, 235), 1, Qt::DashLine);
        guidePen.setCosmetic(true);
        p.setPen(guidePen);
        p.drawPath(mappedGuides);
        p.restore();
    }

    if (m_action == Action::DrawingBalloon) {
        p.save();
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setBrush(QColor(255, 255, 255, 120));
        p.setPen(QPen(QColor(60, 110, 210), 2, Qt::DashLine));
        QPainterPath outline;
        outline.addEllipse(QRectF(m_start, m_end).normalized());
        p.drawPath(view.map(outline));
        p.restore();
    }

    if (m_ruler.active()) {
        const QSizeF page = m_doc->size();
        const qreal reach = std::hypot(page.width(), page.height())
            + QLineF(QPointF(page.width() / 2, page.height() / 2), m_ruler.center).length();
        const qreal spacing = qMax(24.0, 64.0 / m_zoom); // constante na tela
        QPainterPath lines;
        if (m_ruler.type == DrawingRuler::Type::Parallel) {
            const qreal a = qDegreesToRadians(m_ruler.angle);
            const QPointF along(std::cos(a), std::sin(a)), across(-along.y(), along.x());
            const int count = qMin(400, qCeil(reach / spacing));
            for (int i = -count; i <= count; ++i) {
                const QPointF base = m_ruler.center + across * (i * spacing);
                lines.moveTo(base - along * reach);
                lines.lineTo(base + along * reach);
            }
        } else if (m_ruler.type == DrawingRuler::Type::Radial) {
            for (int i = 0; i < 36; ++i) {
                const qreal a = i * M_PI / 18.0;
                lines.moveTo(m_ruler.center);
                lines.lineTo(m_ruler.center + QPointF(std::cos(a), std::sin(a)) * reach);
            }
        } else if (m_ruler.type == DrawingRuler::Type::Curved) {
            lines.moveTo(m_ruler.curveStart);
            lines.cubicTo(m_ruler.curveControl1, m_ruler.curveControl2, m_ruler.curveEnd);
        } else if (m_ruler.isPerspective()) {
            for (int v = 0; v < m_ruler.vanishingCount(); ++v) {
                const QPointF from = m_ruler.vanishing[v];
                const qreal length = std::hypot(page.width(), page.height())
                    + QLineF(QPointF(page.width() / 2, page.height() / 2), from).length();
                for (int i = 0; i < 24; ++i) {
                    const qreal a = i * M_PI / 12.0;
                    lines.moveTo(from);
                    lines.lineTo(from + QPointF(std::cos(a), std::sin(a)) * length);
                }
            }
            if (m_ruler.type == DrawingRuler::Type::Perspective2) { // linha do horizonte
                const QPointF along = m_ruler.vanishing[1] - m_ruler.vanishing[0];
                lines.moveTo(m_ruler.vanishing[0] - along * 20);
                lines.lineTo(m_ruler.vanishing[1] + along * 20);
            }
        } else {
            QTransform turn;
            turn.translate(m_ruler.center.x(), m_ruler.center.y());
            turn.rotate(m_ruler.angle);
            const int count = qMin(200, qCeil(reach / spacing));
            for (int i = 1; i <= count; ++i) {
                QPainterPath ring;
                ring.addEllipse(QPointF(), i * spacing, i * spacing * m_ruler.ratio);
                lines.addPath(turn.map(ring));
            }
        }
        p.save();
        p.setTransform(view, true);
        p.setClipRect(QRectF(QPointF(), page), Qt::IntersectClip);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setBrush(Qt::NoBrush);
        QColor rulerColor = m_doc->rulerColor();
        rulerColor.setAlpha(130);
        QPen pen(rulerColor, 1);
        pen.setCosmetic(true);
        p.setPen(pen);
        p.drawPath(lines);
        p.restore();
        if (m_ruler.type == DrawingRuler::Type::Curved) {
            QPainterPath handles;
            handles.moveTo(m_ruler.curveStart);
            handles.lineTo(m_ruler.curveControl1);
            handles.moveTo(m_ruler.curveControl2);
            handles.lineTo(m_ruler.curveEnd);
            p.save();
            p.setRenderHint(QPainter::Antialiasing, true);
            QPen handlePen(QColor(80, 180, 235, 190), 1, Qt::DashLine);
            handlePen.setCosmetic(true);
            p.setPen(handlePen);
            p.setBrush(Qt::NoBrush);
            p.drawPath(view.map(handles));
            p.setPen(QPen(Qt::white, 2));
            const QPointF points[] = {
                m_ruler.curveStart, m_ruler.curveControl1,
                m_ruler.curveControl2, m_ruler.curveEnd
            };
            for (int i = 0; i < 4; ++i) {
                p.setBrush(i == 0 || i == 3 ? QColor(150, 90, 230) : QColor(50, 150, 210));
                p.drawEllipse(view.map(points[i]), 6, 6);
            }
            p.restore();
        } else if (m_ruler.type != DrawingRuler::Type::Parallel) {
            p.save();
            p.setRenderHint(QPainter::Antialiasing, true);
            p.setPen(QPen(Qt::white, 2));
            p.setBrush(QColor(150, 90, 230));
            if (m_ruler.isPerspective()) {
                for (int v = 0; v < m_ruler.vanishingCount(); ++v)
                    p.drawEllipse(view.map(m_ruler.vanishing[v]), 7, 7);
            } else {
                p.drawEllipse(view.map(m_ruler.center), 7, 7);
            }
            p.restore();
        }
    }

    if (m_perspectiveGuidesVisible) {
        const qreal width = m_doc->size().width();
        const qreal height = m_doc->size().height();
        const QPointF vanishing = view.map(m_vanishingPoint);
        const QPointF edgePoints[] = {
            QPointF(0, 0), QPointF(width / 2.0, 0), QPointF(width, 0),
            QPointF(width, height / 2.0), QPointF(width, height),
            QPointF(width / 2.0, height), QPointF(0, height),
            QPointF(0, height / 2.0)
        };
        QPainterPath perspective;
        for (const QPointF &edge : edgePoints) {
            perspective.moveTo(vanishing);
            perspective.lineTo(view.map(edge));
        }
        p.save();
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor(10, 35, 45, 185), 3));
        p.drawPath(perspective);
        QPen perspectivePen(QColor(70, 190, 255, 225), 1, Qt::DotLine);
        perspectivePen.setCosmetic(true);
        p.setPen(perspectivePen);
        p.drawPath(perspective);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setPen(QPen(QColor(15, 35, 45), 2));
        p.setBrush(QColor(255, 210, 90));
        p.drawEllipse(vanishing, 5, 5);
        p.restore();
    }

    if (m_transforming) {
        if (m_meshTransformEnabled && m_meshPoints.size() == 9) {
            QPainterPath grid;
            for (int row = 0; row < 3; ++row) {
                grid.moveTo(m_meshPoints.at(row * 3));
                grid.lineTo(m_meshPoints.at(row * 3 + 1));
                grid.lineTo(m_meshPoints.at(row * 3 + 2));
            }
            for (int column = 0; column < 3; ++column) {
                grid.moveTo(m_meshPoints.at(column));
                grid.lineTo(m_meshPoints.at(column + 3));
                grid.lineTo(m_meshPoints.at(column + 6));
            }
            dashed(view.map(grid));
            p.setRenderHint(QPainter::Antialiasing);
            p.setPen(QPen(QColor(25, 45, 60), 1.5));
            p.setBrush(Qt::white);
            for (const QPointF &point : m_meshPoints)
                p.drawEllipse(view.map(point), 6, 6);
        } else {
            const QPolygonF box = view.map(transformMatrix().map(
                QPolygonF(QRectF(m_floating.rect()))));
            QPainterPath outline;
            outline.addPolygon(box);
            outline.closeSubpath();
            dashed(outline);
            p.setRenderHint(QPainter::Antialiasing);
            p.setPen(QPen(QColor(30, 30, 33), 1.5));
            p.setBrush(Qt::white);
            for (int i = 0; i < 4 && i < box.size(); ++i)
                p.drawEllipse(box[i], 6, 6);
        }
        return;
    }

    if (m_tool == Tool::Reference && m_referenceVisible && !m_referenceImage.isNull()) {
        QPainterPath outline;
        outline.addRect(referenceBounds());
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor(90, 175, 245, 220), 1.5, Qt::DashLine));
        p.drawPath(view.map(outline));
    }

    if (m_tool == Tool::Bezier && m_bezierActive) {
        p.save();
        p.setTransform(view, true);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setBrush(Qt::NoBrush);
        QPen curvePen(QColor(255, 190, 80, 190),
                      qMax(qreal(1.0), m_activeStrokeSettings.size),
                      Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
        p.setPen(curvePen);
        p.drawPath(bezierPath(true));

        QPen handlePen(QColor(90, 190, 245, 220), 1.0, Qt::DashLine);
        handlePen.setCosmetic(true);
        p.setPen(handlePen);
        for (int i = 0; i < m_bezierAnchors.size(); ++i) {
            const QPointF anchor = m_bezierAnchors.at(i);
            const QPointF handle = i < m_bezierHandles.size()
                ? m_bezierHandles.at(i) : QPointF();
            if (QLineF(QPointF(), handle).length() > 0.5) {
                p.drawLine(anchor - handle, anchor + handle);
                p.setBrush(QColor(90, 190, 245));
                p.drawEllipse(anchor - handle, 3.5 / m_zoom, 3.5 / m_zoom);
                p.drawEllipse(anchor + handle, 3.5 / m_zoom, 3.5 / m_zoom);
                p.setBrush(Qt::NoBrush);
            }
        }
        p.setPen(QPen(QColor(35, 42, 52), 1.0 / m_zoom));
        p.setBrush(QColor(255, 220, 145));
        for (const QPointF &anchor : m_bezierAnchors)
            p.drawEllipse(anchor, 5.0 / m_zoom, 5.0 / m_zoom);
        p.restore();
    }

    if (m_tool == Tool::RotatedRectangle && m_rotatedRectangleStage == 2) {
        QPainterPath preview = rotatedRectanglePath();
        if (preview.isEmpty()) {
            preview.moveTo(m_start);
            preview.lineTo(m_rotatedRectangleBaseEnd);
        }
        dashed(view.map(preview));
        p.save();
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setPen(QPen(QColor(35, 42, 52), 1.5));
        p.setBrush(QColor(255, 220, 145));
        p.drawEllipse(view.map(m_start), 4.0, 4.0);
        p.drawEllipse(view.map(m_rotatedRectangleBaseEnd), 4.0, 4.0);
        p.drawEllipse(view.map(m_rotatedRectangleCursor), 4.0, 4.0);
        p.restore();
    }

    if (m_polygonSelectionActive && !m_polygonSelectionPoints.isEmpty()) {
        QPainterPath preview;
        preview.moveTo(m_polygonSelectionPoints.first());
        for (int i = 1; i < m_polygonSelectionPoints.size(); ++i)
            preview.lineTo(m_polygonSelectionPoints.at(i));
        preview.lineTo(m_polygonSelectionCursor);
        if (m_polygonSelectionPoints.size() >= 3)
            preview.lineTo(m_polygonSelectionPoints.first());
        dashed(view.map(preview));
        p.save();
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setPen(QPen(QColor(25, 25, 28), 1.5));
        p.setBrush(Qt::white);
        for (const QPointF &point : m_polygonSelectionPoints)
            p.drawEllipse(view.map(point), 3.5, 3.5);
        p.restore();
    } else {
        const QPainterPath selection = selectionPath();
        if (!selection.isEmpty())
            dashed(view.map(selection));
    }

    if (m_action == Action::Gradient) {
        const QPointF first = view.map(m_start);
        const QPointF second = view.map(m_end);
        QPainterPath guide;
        guide.moveTo(first);
        guide.lineTo(second);
        dashed(guide);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(QPen(QColor(25, 25, 28), 1.5));
        p.setBrush(m_color);
        p.drawEllipse(first, 4.5, 4.5);
        p.setBrush(m_secondaryColor);
        p.drawEllipse(second, 4.5, 4.5);
    }

    const BrushSettings &s = m_tool == Tool::Eraser ? m_eraser : m_settings;
    const bool sized = m_tool == Tool::Brush || m_tool == Tool::Pencil || m_tool == Tool::Eraser
                       || m_tool == Tool::Smudge;
    if (sized && m_hover) {
        const qreal diameter = qMax(1.0, s.size * m_zoom);
        p.setRenderHint(QPainter::Antialiasing);

        auto drawTipCursor = [&](const QPointF &center) {
            if (m_tool != Tool::Smudge && !s.customTip.isNull()) {
                const QImage tinted = tintBrushTipImage(s.customTip, m_color);
                if (tinted.isNull())
                    return;
                const qreal factor = diameter / qMax(tinted.width(), tinted.height());
                const qreal width = tinted.width() * factor;
                const qreal height = tinted.height() * factor;
                p.save();
                p.translate(center);
                p.rotate(s.tipRotation + m_viewAngle);
                p.setOpacity(0.65);
                p.setRenderHint(QPainter::SmoothPixmapTransform, s.antialias);
                p.drawImage(QRectF(-width / 2.0, -height / 2.0, width, height), tinted);
                p.restore();
                return;
            }

            const BrushTipShape shape = m_tool == Tool::Smudge ? BrushTipShape::Round : s.tipShape;
            auto transformedTip = [&](qreal tipDiameter) {
                QTransform transform;
                transform.translate(center.x(), center.y());
                transform.rotate(s.tipRotation + m_viewAngle);
                return transform.map(brushTipPath(shape, tipDiameter));
            };
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(Qt::black, 1));
            p.drawPath(transformedTip(diameter));
            p.setPen(QPen(Qt::white, 1));
            p.drawPath(transformedTip(qMax(qreal(1.0), diameter - 2.0)));
        };

        if (m_tool == Tool::Smudge) {
            drawTipCursor(m_cursor);
        } else {
            BrushSettings previewSymmetry = s;
            previewSymmetry.symmetryCenter = m_symmetryCenterNormalized;
            previewSymmetry.symmetryAngle = m_symmetryAngle;
            for (const QPointF &point : symmetryPoints(
                     view.inverted().map(m_cursor), m_doc->size(), previewSymmetry))
                drawTipCursor(view.map(point));
        }
    }

    // Guias de simetria: origem móvel e eixos de espelho rotacionáveis.
    const BrushSettings &symmetry = m_tool == Tool::Eraser ? m_eraser : m_settings;
    const qreal w = m_doc->size().width(), h = m_doc->size().height();
    const QPointF center = symmetryCenter();
    const qreal angle = qDegreesToRadians(m_symmetryAngle);
    const qreal reach = std::hypot(w, h) + 16.0;
    const bool symmetryActive = symmetry.mirror || symmetry.mirrorVertical || symmetry.radial > 1;
    if (symmetryActive) {
        p.save();
        p.setRenderHint(QPainter::Antialiasing, true);
        QColor symmetryColor = m_doc->symmetryRulerColor();
        symmetryColor.setAlpha(210);
        QPen guidePen(symmetryColor, 1, Qt::DashLine);
        guidePen.setCosmetic(true);
        p.setPen(guidePen);
        p.setBrush(Qt::NoBrush);
        auto drawAxis = [&](qreal radians) {
            const QPointF direction(std::cos(radians), std::sin(radians));
            p.drawLine(view.map(QLineF(center - direction * reach,
                                       center + direction * reach)));
        };
        if (symmetry.mirror)
            drawAxis(angle + M_PI / 2.0);
        if (symmetry.mirrorVertical)
            drawAxis(angle);
        if (symmetry.radial > 1) {
            for (int i = 0; i < symmetry.radial; ++i) {
                const qreal radians = angle + 2.0 * M_PI * i / symmetry.radial - M_PI / 2.0;
                const QPointF direction(std::cos(radians), std::sin(radians));
                p.drawLine(view.map(QLineF(center, center + direction * reach)));
            }
        }
        p.setPen(QPen(Qt::white, 2));
        p.setBrush(m_doc->symmetryRulerColor());
        p.drawEllipse(view.map(center), 6, 6);
        p.restore();
    }
    // A previsão mostra um curto prolongamento do vetor de movimento. Ela é
    // apenas uma indicação de baixa latência: nunca entra no buffer nem no histórico.
    if (m_action == Action::Painting && strokePredictionEnabledForCurrentBrush()
        && m_predictionVisible) {
        p.save();
        p.setRenderHint(QPainter::Antialiasing, true);
        QPen predictionPen(QColor(95, 195, 245, 205), 1.5, Qt::DashLine);
        predictionPen.setCosmetic(true);
        p.setPen(predictionPen);
        p.setBrush(Qt::NoBrush);
        p.drawLine(view.map(m_predictionStart), view.map(m_predictionEnd));
        p.setPen(QPen(QColor(225, 245, 255, 210), 1));
        p.setBrush(QColor(95, 195, 245, 45));
        p.drawEllipse(view.map(m_predictionEnd), 4.0, 4.0);
        p.restore();
    }

}

void Canvas::press(const QPointF &pos, qreal pressure, Qt::MouseButton button, bool eraserTip,
                   qreal stylusRotation, qreal tiltAngle, qreal tiltMagnitude,
                   Qt::KeyboardModifiers modifiers)
{
    if (m_action != Action::None)
        return;
    if (!m_playbackImage.isNull()) { // um toque só para a reprodução
        emit pressed();
        return;
    }
    setFocus();
    emit pressed();

    const bool brushTool = m_tool == Tool::Brush || m_tool == Tool::Pencil
        || m_tool == Tool::Eraser;
    if (button == Qt::LeftButton && brushTool
        && modifiers.testFlag(Qt::ControlModifier)
        && modifiers.testFlag(Qt::AltModifier)) {
        // Ctrl + Alt + arraste altera o tamanho sem desenhar na tela.
        m_brushSizeDragStart = pos;
        m_brushSizeAtDragStart = settings().size;
        m_action = Action::AdjustingBrushSize;
        setCursor(Qt::SizeHorCursor);
        return;
    }

    if (button == Qt::LeftButton && m_space && m_shift) {
        // Shift + Espaço + arraste gira a visualização sem alterar os pixels.
        m_rotationCenter = QRectF(rect()).center();
        const QPointF initialDirection = pos - m_rotationCenter;
        m_rotationLastAngle = std::atan2(initialDirection.y(), initialDirection.x());
        m_action = Action::RotatingView;
        setCursor(rotationCursor());
        return;
    }
    if (button == Qt::MiddleButton || (button == Qt::LeftButton && (m_space || m_tool == Tool::Hand))) {
        m_action = Action::Panning;
        m_panLast = pos;
        setCursor(Qt::ClosedHandCursor);
        return;
    }
    const QPointF rawAt = toImage(pos);
    const bool guideSnapTool = m_tool == Tool::Brush || m_tool == Tool::Pencil
        || m_tool == Tool::Eraser || m_tool == Tool::Smudge || m_tool == Tool::Line
        || m_tool == Tool::Rectangle || m_tool == Tool::Ellipse || m_tool == Tool::Polygon
        || m_tool == Tool::Star || m_tool == Tool::Gradient || m_tool == Tool::SelectRect
        || m_tool == Tool::SelectFree || m_tool == Tool::SelectPolygon
        || m_tool == Tool::SelectMagnetic || m_tool == Tool::Balloon || m_tool == Tool::Text
        || m_tool == Tool::Bezier || m_tool == Tool::RotatedRectangle;
    const QPointF at = button == Qt::LeftButton && guideSnapTool && !m_ruler.active()
        ? snapToGuides(rawAt) : rawAt;
    if (m_tool == Tool::Bezier && button == Qt::RightButton && m_bezierActive) {
        finishBezierCurve();
        return;
    }
    if (m_tool == Tool::RotatedRectangle && button == Qt::RightButton
        && m_rotatedRectangleStage > 0) {
        cancelRotatedRectangle();
        return;
    }
    const bool rulerTool = m_tool == Tool::Brush || m_tool == Tool::Pencil || m_tool == Tool::Eraser;
    const BrushSettings &activeSymmetry = settings();
    const bool symmetryActive = activeSymmetry.mirror || activeSymmetry.mirrorVertical
        || activeSymmetry.radial > 1;
    if (button == Qt::LeftButton && rulerTool && symmetryActive
        && QLineF(viewTransform().map(symmetryCenter()), pos).length() <= 12.0) {
        m_action = Action::MovingSymmetry;
        return;
    }
    // A alça central reposiciona a régua sem pintar.
    if (button == Qt::LeftButton && rulerTool && m_ruler.active()
        && m_ruler.type != DrawingRuler::Type::Parallel) {
        if (m_ruler.type == DrawingRuler::Type::Curved) {
            const QPointF handles[] = {
                m_ruler.curveStart, m_ruler.curveControl1,
                m_ruler.curveControl2, m_ruler.curveEnd
            };
            for (int i = 0; i < 4; ++i) {
                if (QLineF(viewTransform().map(handles[i]), pos).length() <= 12.0) {
                    m_rulerHandle = i;
                    m_action = Action::MovingRuler;
                    return;
                }
            }
        } else {
            const int handles = m_ruler.isPerspective() ? m_ruler.vanishingCount() : 1;
            for (int i = 0; i < handles; ++i) {
                const QPointF handle = m_ruler.isPerspective() ? m_ruler.vanishing[i] : m_ruler.center;
                if (QLineF(viewTransform().map(handle), pos).length() <= 12.0) {
                    m_rulerHandle = i;
                    m_action = Action::MovingRuler;
                    return;
                }
            }
        }
    }
    if (button == Qt::RightButton) {
        if (m_polygonSelectionActive) {
            finishPolygonSelection();
            return;
        }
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
    if (m_editingMask && m_tool != Tool::Brush && m_tool != Tool::Pencil
        && m_tool != Tool::Eraser) {
        emit message(tr("Use pincel, lápis ou borracha para editar a máscara."));
        return;
    }
    if (m_tool == Tool::Reference) {
        if (m_referenceVisible && !m_referenceImage.isNull()
            && referenceBounds().contains(at)) {
            m_referenceDragOffset = at - m_referencePosition;
            m_action = Action::MovingReference;
        } else {
            emit message(tr("Carregue uma imagem de referência e arraste-a pelo interior para reposicionar."));
        }
        update();
        return;
    }
    if (m_tool == Tool::Balloon) {
        if (m_doc->rect().contains(QPoint(qFloor(at.x()), qFloor(at.y())))) {
            m_action = Action::DrawingBalloon;
            m_start = m_end = at;
        }
        return;
    }
    if (m_tool == Tool::Text) {
        const QPoint textPosition(qFloor(at.x()), qFloor(at.y()));
        if (m_doc->rect().contains(textPosition) && m_doc->isLayerShown(m_doc->activeIndex()))
            emit textRequested(textPosition);
        return;
    }
    if (m_tool == Tool::SelectMagnetic) {
        if (!m_doc->rect().contains(QPoint(qFloor(at.x()), qFloor(at.y()))))
            return;
        m_magneticSelectionSource = shownComposite();
        if (m_magneticSelectionSource.isNull()) {
            emit message(tr("Não foi possível preparar a imagem para o laço magnético."));
            return;
        }
        m_selectionPath = QPainterPath();
        m_selection = QRect();
        m_hasSelection = false;
        m_selectionImage = QImage();
        m_lassoPoints.clear();
        emit selectionChanged(false);
        const QPointF snapped = magneticSelectionPoint(at);
        m_start = m_end = snapped;
        m_lassoPoints.append(snapped);
        m_action = Action::SelectingFree;
        update();
        return;
    }
    if (m_tool == Tool::SelectPolygon) {
        if (!m_doc->rect().contains(QPoint(qFloor(at.x()), qFloor(at.y()))))
            return;
        if (!m_polygonSelectionActive) {
            m_polygonSelectionActive = true;
            m_polygonSelectionPoints.clear();
        } else if (m_polygonSelectionPoints.size() >= 3
                   && QLineF(at, m_polygonSelectionPoints.first()).length()
                       <= 6.0 / qMax(qreal(0.05), m_zoom)) {
            finishPolygonSelection();
            return;
        }
        if (m_polygonSelectionPoints.isEmpty()
            || QLineF(m_polygonSelectionPoints.constLast(), at).length() >= 1.0)
            m_polygonSelectionPoints.append(at);
        m_polygonSelectionCursor = at;
        update();
        return;
    }
    if (m_tool == Tool::SelectRect || m_tool == Tool::SelectFree) {
        m_start = m_end = at;
        m_hasSelection = false;
        m_selectionPath = QPainterPath();
        m_selection = QRect();
        m_lassoPoints.clear();
        emit selectionChanged(false);
        if (m_tool == Tool::SelectFree) {
            m_lassoPoints.append(at);
            m_action = Action::SelectingFree;
        } else {
            m_action = Action::Selecting;
        }
        update();
        return;
    }
    if (m_tool == Tool::SelectColor) {
        const QPoint point(qFloor(at.x()), qFloor(at.y()));
        if (m_doc->rect().contains(point)) {
            const QImage reference = m_fillAllLayers ? shownComposite() : m_doc->activeLayer().image;
            const QPainterPath path = colorRangeOutline(reference, point, m_tolerance);
            if (path.isEmpty())
                emit message(tr("A seleção por cor ficou complexa demais para ser representada com segurança."));
            setSelectionPath(path);
        }
        return;
    }
    if (m_tool == Tool::Wand) {
        const QPoint point(qFloor(at.x()), qFloor(at.y()));
        if (m_doc->rect().contains(point)) {
            const QImage reference = m_fillAllLayers ? shownComposite() : m_doc->activeLayer().image;
            setSelectionPath(regionOutline(reference, point, m_tolerance, m_fillGapClosure));
        }
        return;
    }
    // Não altera conteúdo oculto ou bloqueado; seleções e amostragem continuam disponíveis.
    if (m_doc->isLayerLocked(m_doc->activeIndex())) {
        emit message(tr("A camada ou a pasta está bloqueada para edição."));
        return;
    }
    if (!m_doc->isLayerShown(m_doc->activeIndex())) {
        emit message(tr("A camada está oculta."));
        return;
    }
    if (m_tool == Tool::RotatedRectangle) {
        if (!m_doc->rect().contains(QPoint(qFloor(at.x()), qFloor(at.y()))))
            return;
        if (m_rotatedRectangleStage == 0) {
            m_layer = m_doc->activeIndex();
            m_vectorShape = false;
            if (!m_editingMask && !m_hasSelection) {
                const LayerObject::Object object = LayerObject::unpack(
                    m_doc->activeLayer().object, m_doc->activeLayer().image);
                if (object.kind == LayerObject::Kind::Vector) {
                    m_vectorShape = true;
                    m_vectorStrokes = object.strokes;
                    m_activeStrokeSettings = m_settings;
                    m_activeStrokeSettings.symmetryCenter = m_symmetryCenterNormalized;
                    m_activeStrokeSettings.symmetryAngle = m_symmetryAngle;
                    m_activeStrokeColor = m_color;
                    m_strokeOpacity = m_settings.opacity;
                }
            }
            m_start = m_end = at;
            m_rotatedRectangleBaseEnd = at;
            m_rotatedRectangleCursor = at;
            m_rotatedRectangleStage = 1;
            m_action = Action::Shape;
            emit colorUsed(m_color);
            emit message(tr("Retângulo rotacionado: arraste o primeiro lado; depois posicione a altura e clique para concluir. Esc cancela."));
        } else if (m_rotatedRectangleStage == 2) {
            if (m_layer != m_doc->activeIndex()) {
                cancelRotatedRectangle();
                return;
            }
            m_rotatedRectangleCursor = at;
            m_action = Action::Shape;
        }
        update();
        return;
    }
    if (m_tool == Tool::Bezier) {
        if (!m_doc->rect().contains(QPoint(qFloor(at.x()), qFloor(at.y()))))
            return;
        if (m_bezierActive && m_layer != m_doc->activeIndex())
            finishBezierCurve();
        if (!m_bezierActive) {
            m_layer = m_doc->activeIndex();
            m_activeStrokeSettings = m_settings;
            m_activeStrokeColor = m_color;
            m_strokeOpacity = m_settings.opacity;
            m_activePickupSource = m_settings.colorPickup > 0.0
                ? (m_settings.colorPickupVisibleLayers ? shownComposite()
                                                       : m_doc->activeLayer().image)
                : QImage();
            m_bezierActive = true;
            m_bezierAnchors.clear();
            m_bezierHandles.clear();
            m_bezierPressures.clear();
            emit colorUsed(m_color);
            emit message(tr("Curva Bézier: clique para criar nós; arraste nós ou alças para editar. Enter ou clique direito conclui; Esc cancela."));
        }
        // Reposiciona nós e alças existentes sem reiniciar a curva.
        // A tolerância em pixels de tela se mantém estável em qualquer zoom.
        constexpr qreal EditRadius = 12.0;
        qreal nearestDistance = EditRadius;
        int nearestIndex = -1;
        bool editHandle = false;
        qreal handleDirection = 1.0;
        const QPointF widgetAt = viewTransform().map(at);
        for (int i = 0; i < m_bezierAnchors.size(); ++i) {
            const QPointF anchor = m_bezierAnchors.at(i);
            const qreal anchorDistance = QLineF(widgetAt, viewTransform().map(anchor)).length();
            if (anchorDistance <= nearestDistance) {
                nearestDistance = anchorDistance;
                nearestIndex = i;
                editHandle = false;
                handleDirection = 1.0;
            }

            const QPointF handle = m_bezierHandles.value(i);
            if (QLineF(QPointF(), handle).length() > 0.5) {
                const qreal positiveDistance = QLineF(
                    widgetAt, viewTransform().map(anchor + handle)).length();
                if (positiveDistance <= nearestDistance) {
                    nearestDistance = positiveDistance;
                    nearestIndex = i;
                    editHandle = true;
                    handleDirection = 1.0;
                }
                const qreal negativeDistance = QLineF(
                    widgetAt, viewTransform().map(anchor - handle)).length();
                if (negativeDistance <= nearestDistance) {
                    nearestDistance = negativeDistance;
                    nearestIndex = i;
                    editHandle = true;
                    handleDirection = -1.0;
                }
            }
        }

        m_bezierCursor = at;
        if (nearestIndex >= 0) {
            m_bezierEditIndex = nearestIndex;
            m_bezierEditingAnchor = !editHandle;
            m_bezierHandleDirection = handleDirection;
            m_bezierDragOffset = m_bezierEditingAnchor
                ? at - m_bezierAnchors.at(nearestIndex) : QPointF();
            m_bezierDraggingHandle = true;
            update();
            return;
        }

        m_bezierAnchors.append(at);
        m_bezierHandles.append(QPointF());
        m_bezierPressures.append(qBound(qreal(0.0), pressure, qreal(1.0)));
        m_bezierEditIndex = m_bezierAnchors.size() - 1;
        m_bezierEditingAnchor = false;
        m_bezierHandleDirection = 1.0;
        m_bezierDragOffset = QPointF();
        m_bezierDraggingHandle = true;
        update();
        return;
    }
    if (m_tool == Tool::Transform) {
        if (m_transforming || beginTransform())
            startDrag(pos);
        return;
    }
    m_layer = m_doc->activeIndex();
    m_start = m_end = m_smoothed = at;
    m_vectorShape = false;
    const qreal initialPressure = std::isfinite(pressure)
        ? qBound(qreal(0.0), pressure, qreal(1.0)) : qreal(1.0);
    m_endPressure = initialPressure;
    m_smoothedPressure = initialPressure;
    m_smoothedStylusRotation = std::isfinite(stylusRotation) ? stylusRotation : 0.0;
    m_smoothedTiltAngle = std::isfinite(tiltAngle) ? tiltAngle : 0.0;
    m_smoothedTiltMagnitude = std::isfinite(tiltMagnitude)
        ? qBound(qreal(0.0), tiltMagnitude, qreal(1.0)) : qreal(0.0);
    m_endStylusRotation = m_smoothedStylusRotation;
    m_endTiltAngle = m_smoothedTiltAngle;
    m_endTiltMagnitude = m_smoothedTiltMagnitude;

    switch (m_tool) {
    case Tool::Brush:
    case Tool::Pencil:
    case Tool::Eraser: {
        m_erasing = eraserTip || m_tool == Tool::Eraser;
        if (m_erasing && m_doc->activeLayer().alphaLock && !m_editingMask) {
            emit message(tr("A transparência desta camada está bloqueada."));
            return;
        }
        BrushSettings brush = m_erasing ? m_eraser : m_settings;
        brush.symmetryCenter = m_symmetryCenterNormalized;
        brush.symmetryAngle = m_symmetryAngle;
        if (m_tool == Tool::Pencil)
            brush.antialias = false;
        m_vectorStroke = false;
        m_vectorPath.clear();
        m_vectorPressures.clear();
        if (!m_editingMask && !m_doc->activeLayer().object.isEmpty()) {
            const LayerObject::Object object = LayerObject::unpack(
                m_doc->activeLayer().object, m_doc->activeLayer().image);
            if (object.kind == LayerObject::Kind::Vector) {
                m_vectorStroke = true;
                m_vectorStrokes = object.strokes;
                // Ponta redonda simples: a prévia fica igual ao traço que será guardado.
                BrushSettings plain;
                plain.size = brush.size;
                plain.opacity = brush.opacity;
                plain.hardness = 1.0;
                plain.spacing = 4.0;
                plain.pressureSize = brush.pressureSize;
                plain.pressureSizeMinimum = brush.pressureSizeMinimum;
                plain.pressureCurve = brush.pressureCurve;
                plain.pressureOpacity = false;
                plain.mirror = brush.mirror;
                plain.mirrorVertical = brush.mirrorVertical;
                plain.radial = brush.radial;
                plain.symmetryCenter = brush.symmetryCenter;
                plain.symmetryAngle = brush.symmetryAngle;
                plain.tileX = brush.tileX;
                plain.tileY = brush.tileY;
                plain.antialias = brush.antialias;
                plain.stabilizer = brush.stabilizer;
                plain.constantStabilizer = brush.constantStabilizer;
                plain.fastStabilizer = brush.fastStabilizer;
                brush = plain;
                m_vectorPath = {at};
                m_vectorPressures = {qBound(qreal(0.0), pressure, qreal(1.0))};
            }
        }
        m_activeStabilizer = qBound(qreal(0.0), brush.stabilizer, qreal(0.95));
        m_activeConstantStabilizer = brush.constantStabilizer;
        m_activeFastStabilizer = brush.fastStabilizer;
        m_stabilizerClock.start();
        m_lastStabilizerWidgetPosition = pos;
        // O primeiro evento de movimento representa a primeira amostra completa
        // do filtro (60 Hz). Sem essa janela inicial, um evento imediato após o
        // pressionamento mal desloca o traço e a prévia ao vivo fica incompleta.
        constexpr qint64 ReferenceFrameNs = 1000000000LL / 60LL;
        m_lastStabilizerTimeNs = m_stabilizerClock.nsecsElapsed() - ReferenceFrameNs;
        m_activeStrokeSettings = brush;
        m_activeStrokeColor = m_color;
        m_strokeOpacity = brush.opacity;
        m_activePickupSource = !m_erasing && !m_editingMask && brush.colorPickup > 0.0
            ? (brush.colorPickupVisibleLayers ? shownComposite()
                                              : m_doc->activeLayer().image)
            : QImage();
        m_smartShapePoints.clear();
        m_smartShapePressures.clear();
        m_rulerLast = at;
        m_rulerAxis = -1;
        if (m_smartShapesEnabled && m_tool == Tool::Brush && !m_ruler.active()
            && !m_erasing && !m_editingMask && !m_vectorStroke) {
            m_smartShapePoints.append(at);
            m_smartShapePressures.append(initialPressure);
        }
        m_stroke = std::make_unique<Stroke>(
            m_doc->size(), brush, m_color, m_activePickupSource);
        m_predictionVisible = false;
        m_predictionStart = m_predictionEnd = at;
        m_action = Action::Painting;
        if (!m_erasing)
            emit colorUsed(m_color);
        updateImage(m_stroke->addPoint(
            at, pressure, stylusRotation, tiltAngle, tiltMagnitude));
        break;
    }
    case Tool::Smudge:
        m_smudge = std::make_unique<::Smudge>(m_doc->activeLayer().image, m_settings.size,
                                              0.85 * m_settings.opacity, at);
        m_action = Action::Smudging;
        break;
    case Tool::Fill:
        fill(at);
        break;
    case Tool::Line:
    case Tool::Rectangle:
    case Tool::Ellipse:
    case Tool::Polygon:
    case Tool::Star: {
        if (!m_editingMask && !m_hasSelection) {
            const LayerObject::Object object = LayerObject::unpack(
                m_doc->activeLayer().object, m_doc->activeLayer().image);
            if (object.kind == LayerObject::Kind::Vector) {
                m_vectorShape = true;
                m_vectorStrokes = object.strokes;
                m_activeStrokeSettings = m_settings;
                m_activeStrokeSettings.symmetryCenter = m_symmetryCenterNormalized;
                m_activeStrokeSettings.symmetryAngle = m_symmetryAngle;
                m_activeStrokeColor = m_color;
                m_strokeOpacity = m_settings.opacity;
            }
        }
        m_action = Action::Shape;
        emit colorUsed(m_color);
        break;
    }
    case Tool::Gradient:
        m_action = Action::Gradient;
        emit colorUsed(m_color);
        emit colorUsed(m_secondaryColor);
        break;
    case Tool::Move:
        if (m_hasSelection) {
            if (selectionCoverageAt(qFloor(at.x()), qFloor(at.y())) == 0)
                return;
            m_selectionImageOrigin = editable().topLeft();
            m_selectionImage = m_doc->activeLayer().image.copy(editable());
            if (m_selectionImage.isNull())
                return;
            applySelectionAsAlpha(m_selectionImage, editable());
            m_action = Action::MovingSelection;
        } else {
            m_action = Action::Moving;
        }
        break;
    default:
        break;
    }
}

void Canvas::move(const QPointF &pos, qreal pressure,
                  qreal stylusRotation, qreal tiltAngle, qreal tiltMagnitude)
{
    m_endStylusRotation = stylusRotation;
    m_endTiltAngle = tiltAngle;
    m_endTiltMagnitude = tiltMagnitude;
    const QRect oldCursor = QRectF(m_cursor, QSizeF()).adjusted(-1, -1, 1, 1).toAlignedRect();
    const QRect oldPredictionBounds = m_predictionVisible
        ? viewTransform().mapRect(
              QRectF(m_predictionStart, m_predictionEnd).normalized()
                  .adjusted(-5.0, -5.0, 5.0, 5.0)).toAlignedRect()
        : QRect();
    const int radius = qCeil(settings().size * m_zoom / 2) + 3;
    update(oldCursor.adjusted(-radius, -radius, radius, radius));
    m_cursor = pos;
    m_hover = true;
    if (m_action == Action::None)
        updateContextCursor(pos);
    update(QRect(pos.toPoint(), QSize()).adjusted(-radius, -radius, radius, radius));
    const BrushSettings &symmetry = m_settings;
    if (symmetry.mirror || symmetry.mirrorVertical || symmetry.radial > 1)
        update(); // há cursores espelhados em outros pontos da tela

    const QPointF rawAt = toImage(pos);
    const bool snapGesture = m_action == Action::Painting || m_action == Action::Shape
        || m_action == Action::Gradient || m_action == Action::Selecting
        || m_action == Action::SelectingFree || m_action == Action::Smudging
        || m_action == Action::DrawingBalloon
        || (m_action == Action::None && m_tool == Tool::SelectPolygon
            && m_polygonSelectionActive)
        || (m_action == Action::None && m_tool == Tool::Bezier && m_bezierActive)
        || (m_action == Action::None && m_tool == Tool::RotatedRectangle
            && m_rotatedRectangleStage == 2);
    const QPointF at = snapGesture && !m_ruler.active()
        ? snapToGuides(rawAt) : rawAt;
    emit cursorMoved(QPoint(qFloor(rawAt.x()), qFloor(rawAt.y())));
    if (m_polygonSelectionActive) {
        m_polygonSelectionCursor = at;
        update();
    }
    if (m_tool == Tool::RotatedRectangle && m_rotatedRectangleStage == 2
        && m_action == Action::None) {
        m_rotatedRectangleCursor = at;
        update();
    }
    if (m_tool == Tool::Bezier && m_bezierActive && m_action == Action::None) {
        m_bezierCursor = at;
        if (m_bezierDraggingHandle && m_bezierEditIndex >= 0
            && m_bezierEditIndex < m_bezierAnchors.size()) {
            if (m_bezierEditingAnchor) {
                const QPointF moved = at - m_bezierDragOffset;
                m_bezierAnchors[m_bezierEditIndex] = QPointF(
                    qBound(qreal(0.0), moved.x(), qreal(m_doc->size().width() - 1)),
                    qBound(qreal(0.0), moved.y(), qreal(m_doc->size().height() - 1)));
            } else {
                QPointF handle = (at - m_bezierAnchors.at(m_bezierEditIndex))
                    * m_bezierHandleDirection;
                const qreal maximumHandle = std::hypot(
                    qreal(m_doc->size().width()), qreal(m_doc->size().height()));
                const qreal handleLength = QLineF(QPointF(), handle).length();
                if (handleLength > maximumHandle && handleLength > 0.0)
                    handle *= maximumHandle / handleLength;
                m_bezierHandles[m_bezierEditIndex] = handle;
            }
        }
        update();
    }

    switch (m_action) {
    case Action::Panning:
        m_offset += pos - m_panLast;
        m_panLast = pos;
        m_autoFit = false;
        update();
        break;
    case Action::RotatingView: {
        const QPointF direction = pos - m_rotationCenter;
        if (QLineF(QPointF(), direction).length() < 8.0)
            break;
        const qreal currentAngle = std::atan2(direction.y(), direction.x());
        qreal delta = qRadiansToDegrees(currentAngle - m_rotationLastAngle);
        if (delta > 180.0)
            delta -= 360.0;
        else if (delta < -180.0)
            delta += 360.0;
        if (qAbs(delta) > 0.001)
            rotateView(delta);
        m_rotationLastAngle = currentAngle;
        break;
    }
    case Action::AdjustingBrushSize: {
        const qreal delta = (pos.x() - m_brushSizeDragStart.x()) * 0.5;
        const qreal size = qBound(qreal(1.0), m_brushSizeAtDragStart + delta, qreal(500.0));
        if (!qFuzzyCompare(settings().size + 1.0, size + 1.0)) {
            settings().size = size;
            emit brushSizeChanged(size);
            update();
        }
        break;
    }
    case Action::MovingSymmetry:
        setSymmetryCenter(at);
        break;
    case Action::MovingRuler:
        if (m_ruler.isPerspective()) {
            m_ruler.vanishing[m_rulerHandle] = at;
        } else if (m_ruler.type == DrawingRuler::Type::Curved) {
            switch (m_rulerHandle) {
            case 0: m_ruler.curveStart = at; break;
            case 1: m_ruler.curveControl1 = at; break;
            case 2: m_ruler.curveControl2 = at; break;
            case 3: m_ruler.curveEnd = at; break;
            default: break;
            }
        } else {
            m_ruler.center = at;
        }
        update();
        break;
    case Action::Picking:
        pick(at);
        break;
    case Action::DrawingBalloon:
        m_end = at;
        update();
        break;
    case Action::Selecting:
        m_end = at;
        update();
        break;
    case Action::SelectingFree: {
        const QPointF sample = m_tool == Tool::SelectMagnetic
            ? magneticSelectionPoint(at) : at;
        if (m_lassoPoints.isEmpty()
            || QLineF(m_lassoPoints.constLast(), sample).length() >= 2.0)
            m_lassoPoints.append(sample);
        m_end = sample;
        update();
        break;
    }
    case Action::Painting: {
        // A correção rápida usa velocidade medida na superfície da tela, não no documento.
        const qint64 nowNs = m_stabilizerClock.isValid()
            ? m_stabilizerClock.nsecsElapsed() : 0;
        const qint64 elapsedNs = qMax(qint64(1), nowNs - m_lastStabilizerTimeNs);
        const qreal elapsedMs = qMax(qreal(0.01), elapsedNs / 1000000.0);
        const qreal screenDistance =
            QLineF(m_lastStabilizerWidgetPosition, pos).length();
        const qreal speedPixelsPerMs = screenDistance / elapsedMs;
        m_lastStabilizerWidgetPosition = pos;
        m_lastStabilizerTimeNs = nowNs;
        const QPointF previousSmoothed = m_smoothed;
        const qreal baseSmoothing = strokeStabilizerAlpha(
            m_activeStabilizer, m_activeConstantStabilizer,
            m_activeFastStabilizer, speedPixelsPerMs);
        const qreal smoothing = timeAdjustedStrokeStabilizerAlpha(
            baseSmoothing, elapsedMs);
        m_smoothed += (at - m_smoothed) * smoothing;
        // Sensores de pressão também são estabilizados, evitando oscilações
        // de espessura quando a leitura da caneta varia entre eventos.
        m_smoothedPressure = smoothStrokePressure(
            m_smoothedPressure, pressure, baseSmoothing, elapsedMs);
        const qreal strokePressure = m_smoothedPressure;
        m_smoothedStylusRotation = smoothStrokeAngle(
            m_smoothedStylusRotation, stylusRotation, baseSmoothing, elapsedMs);
        m_smoothedTiltAngle = smoothStrokeAngle(
            m_smoothedTiltAngle, tiltAngle, baseSmoothing, elapsedMs);
        m_smoothedTiltMagnitude = smoothStrokePressure(
            m_smoothedTiltMagnitude, tiltMagnitude, baseSmoothing, elapsedMs);
        const qreal strokeStylusRotation = m_smoothedStylusRotation;
        const qreal strokeTiltAngle = m_smoothedTiltAngle;
        const qreal strokeTiltMagnitude = m_smoothedTiltMagnitude;
        m_endStylusRotation = strokeStylusRotation;
        m_endTiltAngle = strokeTiltAngle;
        m_endTiltMagnitude = strokeTiltMagnitude;
        m_predictionStart = m_smoothed;
        m_predictionEnd = predictStrokePoint(
            previousSmoothed, m_smoothed, elapsedMs, 32.0,
            24.0 / qMax(qreal(0.25), m_zoom));
        m_predictionVisible = strokePredictionEnabledForCurrentBrush() && !m_ruler.active()
            && QLineF(m_predictionStart, m_predictionEnd).length() > 0.75;
        const QRect newPredictionBounds = m_predictionVisible
            ? viewTransform().mapRect(
                  QRectF(m_predictionStart, m_predictionEnd).normalized()
                      .adjusted(-5.0, -5.0, 5.0, 5.0)).toAlignedRect()
            : QRect();
        if (!oldPredictionBounds.isEmpty() || !newPredictionBounds.isEmpty())
            update(oldPredictionBounds | newPredictionBounds);
        m_end = at;
        m_endPressure = strokePressure;
        if (m_smartShapesEnabled && m_tool == Tool::Brush && !m_ruler.active()
            && !m_erasing && !m_editingMask
            && (m_smartShapePoints.isEmpty()
                || QLineF(m_smartShapePoints.constLast(), m_smoothed).length() >= 1.25)) {
            m_smartShapePoints.append(m_smoothed);
            m_smartShapePressures.append(strokePressure);
        }
        if (m_ruler.active()) {
            // Em perspectiva, espera o traço andar um pouco para saber a direção.
            if (m_ruler.isPerspective() && m_rulerAxis < 0) {
                if (QLineF(m_start, m_smoothed).length() * m_zoom < 8.0)
                    break;
                m_rulerAxis = m_ruler.axisFor(m_start, m_smoothed);
            }
            const QPointF target = m_ruler.constrain(m_start, m_smoothed, m_rulerAxis);
            QRect changed;
            for (const QPointF &point : m_ruler.path(m_start, m_rulerLast, target)) {
                changed |= m_stroke->addPoint(
                    point, strokePressure, strokeStylusRotation, strokeTiltAngle, strokeTiltMagnitude);
                if (m_vectorStroke) {
                    m_vectorPath.append(point);
                    m_vectorPressures.append(strokePressure);
                }
            }
            m_rulerLast = target;
            updateImage(changed);
        } else {
            if (m_vectorStroke) {
                m_vectorPath.append(m_smoothed);
                m_vectorPressures.append(strokePressure);
            }
            updateImage(m_stroke->addPoint(
                m_smoothed, strokePressure, strokeStylusRotation, strokeTiltAngle, strokeTiltMagnitude));
        }
        break;
    }
    case Action::Shape: {
        const QRect before = shapeBounds();
        if (m_tool == Tool::RotatedRectangle && m_rotatedRectangleStage == 2) {
            m_rotatedRectangleCursor = at;
        } else {
            m_end = at;
        }
        if (m_shift && m_tool != Tool::RotatedRectangle) { // Shift: linha em 45°, quadrado ou círculo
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
    case Action::Gradient:
        m_end = at;
        if (m_shift) {
            const QPointF delta = at - m_start;
            const qreal step = M_PI / 4.0;
            const qreal angle = qRound(std::atan2(delta.y(), delta.x()) / step) * step;
            const qreal length = std::hypot(delta.x(), delta.y());
            m_end = m_start + QPointF(std::cos(angle), std::sin(angle)) * length;
        }
        update();
        break;
    case Action::Smudging:
        updateImage(m_smudge->moveTo(at));
        break;
    case Action::Dragging:
        drag(at);
        break;
    case Action::MovingSelection:
        m_end = at;
        update();
        break;
    case Action::Moving:
        m_end = at;
        update();
        break;
    case Action::MovingReference:
        m_referencePosition = at - m_referenceDragOffset;
        update();
        emit referenceTransformChanged();
        break;
    case Action::None:
        break;
    }
}

void Canvas::commitVectorStroke()
{
    const BrushSettings &used = m_erasing ? m_eraser : m_activeStrokeSettings;
    const Layer &layer = m_doc->layer(m_layer);
    QVector<VectorStroke> strokes = m_vectorStrokes;
    QRect area;
    QImage pixels;
    QImage full;

    VectorStroke gesture;
    gesture.points = m_vectorPath;
    gesture.width = used.size;
    // O gesto armazena o centro e o ângulo atuais também para a ponta apagadora;
    // esses valores vêm do Canvas e não dos ajustes persistidos do pincel.
    const BrushSettings &symmetry = m_activeStrokeSettings;
    const QVector<VectorStroke> copies = VectorLayer::symmetryCopies(
        gesture, m_doc->size(), symmetry.mirror, symmetry.mirrorVertical, symmetry.radial,
        symmetry.symmetryCenter, symmetry.symmetryAngle);

    if (m_erasing) {
        // A borracha vetorial segue os mesmos reflexos e repetições do traço.
        for (const VectorStroke &copy : copies)
            strokes = VectorLayer::erase(strokes, copy.points, used.size / 2);
        if (strokes.size() == m_vectorStrokes.size())
            return;
        for (const VectorStroke &old : std::as_const(m_vectorStrokes))
            if (!strokes.contains(old))
                area |= VectorLayer::bounds(old);
        area &= m_doc->rect();
        full = VectorLayer::render(m_doc->size(), strokes);
        pixels = full.copy(area);
    } else {
        for (VectorStroke stroke : copies) {
            stroke.width = used.size;
            stroke.color = m_activeStrokeColor;
            stroke.color.setAlphaF(float(m_strokeOpacity * stroke.color.alphaF()));

            if (m_activeStrokeSettings.pressureSize) {
                const qreal minimumScale = qBound(
                    qreal(0.0), m_activeStrokeSettings.pressureSizeMinimum, qreal(100.0)) / 100.0;
                stroke.widths.reserve(stroke.points.size());
                for (int i = 0; i < stroke.points.size(); ++i) {
                    const qreal pressure = qBound(
                        qreal(0.0), m_vectorPressures.value(i, qreal(1.0)), qreal(1.0));
                    qreal response = pressure;
                    switch (m_activeStrokeSettings.pressureCurve) {
                    case PressureCurve::Sensitive: response = qSqrt(pressure); break;
                    case PressureCurve::Firm: response = pressure * pressure; break;
                    case PressureCurve::S:
                        response = pressure * pressure * (3.0 - 2.0 * pressure);
                        break;
                    case PressureCurve::Linear:
                    default: break;
                    }
                    stroke.widths.append(qBound(qreal(0.5),
                        used.size * qMax(minimumScale, response), qreal(500.0)));
                }
            }
            stroke = VectorLayer::simplify(stroke);
            area |= VectorLayer::bounds(stroke) & m_doc->rect();
            strokes.append(stroke);
        }
        if (area.isEmpty())
            return;
        full = layer.image.copy();
        QPainter p(&full);
        for (int i = m_vectorStrokes.size(); i < strokes.size(); ++i)
            VectorLayer::paint(p, strokes.at(i));
        p.end();
        pixels = full.copy(area);
    }

    m_doc->updateVectorLayer(m_layer, area, pixels, LayerObject::pack(strokes, full),
                             m_erasing ? tr("Apagar traços") : tr("Traço"));
}

void Canvas::release()
{
    if (m_tool == Tool::Bezier && m_bezierActive
        && m_bezierDraggingHandle && m_action == Action::None) {
        m_bezierDraggingHandle = false;
        m_bezierEditIndex = -1;
        m_bezierEditingAnchor = false;
        update();
        return;
    }
    const Action action = m_action;
    if (action == Action::None)
        return;

    if (action == Action::Painting) {
        m_predictionVisible = false;
        update();
        const bool stabilizerEnabled = m_activeStabilizer > 0.0
            || m_activeConstantStabilizer > 0.0
            || m_activeFastStabilizer > 0.0;
        if (stabilizerEnabled && m_smoothed != m_end) { // completa o traço até o cursor
            if (m_ruler.active()) {
                const QPointF finalTarget = m_ruler.constrain(m_start, m_end, m_rulerAxis);
                for (const QPointF &point : m_ruler.path(m_start, m_rulerLast, finalTarget)) {
                    m_stroke->addPoint(point, m_endPressure, m_endStylusRotation,
                                       m_endTiltAngle, m_endTiltMagnitude);
                    if (m_vectorStroke) {
                        m_vectorPath.append(point);
                        m_vectorPressures.append(qBound(
                            qreal(0.0), m_endPressure, qreal(1.0)));
                    }
                }
                m_rulerLast = finalTarget;
            } else {
                m_stroke->addPoint(m_end, m_endPressure, m_endStylusRotation,
                                   m_endTiltAngle, m_endTiltMagnitude);
            }
            if (m_smartShapesEnabled && m_tool == Tool::Brush && !m_ruler.active()
                && !m_erasing && !m_editingMask) {
                m_smartShapePoints.append(m_end);
                m_smartShapePressures.append(m_endPressure);
            }
        }
        if (m_vectorStroke && !m_bezierCommit) {
            const QPointF finalPoint = m_ruler.active() ? m_rulerLast : m_end;
            if (m_vectorPath.isEmpty()
                || QLineF(m_vectorPath.constLast(), finalPoint).length() > 0.001) {
                m_vectorPath.append(finalPoint);
                m_vectorPressures.append(qBound(
                    qreal(0.0), m_endPressure, qreal(1.0)));
            } else if (!m_vectorPressures.isEmpty()) {
                m_vectorPressures.last() = qBound(qreal(0.0), m_endPressure, qreal(1.0));
            }
            const QRect preview = m_stroke->bounds();
            m_action = Action::None;
            m_stroke.reset();
            m_vectorStroke = false;
            m_activePickupSource = QImage();
            updateImage(preview);
            commitVectorStroke();
            return;
        }
        m_vectorStroke = false;
        m_stroke->finish();
        QRect area = m_stroke->bounds();
        if (m_smartShapesEnabled && m_tool == Tool::Brush
            && !m_erasing && !m_editingMask && m_smartShapePoints.size() >= 3) {
            const SmartShapeResult detected = detectSmartShape(m_smartShapePoints);
            if (detected.type != SmartShapeType::None && !detected.path.isEmpty()) {
                qreal pressure = 0.0;
                for (qreal value : m_smartShapePressures)
                    pressure += value;
                if (!m_smartShapePressures.isEmpty())
                    pressure /= m_smartShapePressures.size();
                pressure = qBound(qreal(0.0), pressure, qreal(1.0));

                auto corrected = std::make_unique<Stroke>(
                    m_doc->size(), m_activeStrokeSettings,
                    m_activeStrokeColor, m_activePickupSource);
                const qreal pathLength = detected.path.length();
                const qreal stampSpacing = m_activeStrokeSettings.size
                    * m_activeStrokeSettings.spacing / 100.0;
                const qreal sampleSpacing = qMax(qreal(1.0), stampSpacing * 0.5);
                const int sampleCount = qBound(2, qCeil(pathLength / sampleSpacing), 4096);
                for (int i = 0; i <= sampleCount; ++i) {
                    const qreal progress = i / qreal(sampleCount);
                    corrected->addPoint(detected.path.pointAtPercent(progress), pressure);
                }
                corrected->finish();
                const QRect originalArea = area;
                m_stroke = std::move(corrected);
                area = m_stroke->bounds();
                updateImage(originalArea | area);

                switch (detected.type) {
                case SmartShapeType::Line:
                    emit message(tr("Forma inteligente: linha reta."));
                    break;
                case SmartShapeType::Rectangle:
                    emit message(tr("Forma inteligente: retângulo."));
                    break;
                case SmartShapeType::Ellipse:
                    emit message(tr("Forma inteligente: elipse."));
                    break;
                case SmartShapeType::Polygon:
                    emit message(tr("Forma inteligente: polígono."));
                    break;
                case SmartShapeType::Star:
                    emit message(tr("Forma inteligente: estrela."));
                    break;
                case SmartShapeType::None:
                    break;
                }
            }
        }
        m_smartShapePoints.clear();
        m_smartShapePressures.clear();
        m_activePickupSource = QImage();
        const bool editingMask = m_editingMask && !m_doc->layer(m_layer).mask.isNull();
        const QImage original = area.isEmpty() ? QImage()
            : (editingMask ? m_doc->layer(m_layer).mask.copy(area)
                           : m_doc->layer(m_layer).image.copy(area));
        QImage pixels = area.isEmpty() ? QImage()
            : (editingMask ? activeMaskPreview(area) : activePreview(area));
        applySelectionCoverage(pixels, original, area);
        m_action = Action::None;
        m_stroke.reset();
        if (editingMask)
            m_doc->replaceMaskPixels(m_layer, area, pixels,
                                     m_erasing ? tr("Apagar na máscara") : tr("Pintar máscara"));
        else {
            const QString undoLabel = m_bezierCommit ? tr("Curva Bézier")
                : (m_erasing ? tr("Apagar") : tr("Traço"));
            m_bezierCommit = false;
            m_doc->replacePixels(m_layer, area, pixels, undoLabel);
        }
    } else if (action == Action::Smudging) {
        const QRect area = m_smudge->bounds();
        QImage pixels = area.isEmpty() ? QImage() : activePreview(area);
        if (!area.isEmpty())
            applySelectionCoverage(pixels, m_doc->layer(m_layer).image.copy(area), area);
        m_action = Action::None;
        m_smudge.reset();
        if (!area.isEmpty())
            m_doc->replacePixels(m_layer, area, pixels, tr("Borrar"));
    } else if (action == Action::Shape) {
        if (m_tool == Tool::RotatedRectangle && m_rotatedRectangleStage == 1) {
            m_rotatedRectangleBaseEnd = m_end;
            m_rotatedRectangleCursor = m_end;
            m_action = Action::None;
            if (QLineF(m_start, m_rotatedRectangleBaseEnd).length() < 2.0) {
                cancelRotatedRectangle();
                emit message(tr("O primeiro lado do retângulo precisa ter pelo menos 2 px."));
            } else {
                m_rotatedRectangleStage = 2;
                emit message(tr("Agora indique a altura do retângulo e clique para aplicar."));
            }
            update();
            return;
        }
        const QRect area = shapeBounds();
        const bool drawn = m_tool == Tool::RotatedRectangle
            ? !rotatedRectanglePath().isEmpty() && !area.isEmpty()
            : m_start != m_end && !area.isEmpty();
        if (drawn && m_vectorShape) {
            m_action = Action::None;
            commitVectorShape();
            m_vectorShape = false;
            if (m_tool == Tool::RotatedRectangle) {
                m_rotatedRectangleStage = 0;
                m_rotatedRectangleBaseEnd = QPointF();
                m_rotatedRectangleCursor = QPointF();
            }
            update();
            return;
        }
        QImage pixels = drawn ? activePreview(area) : QImage();
        if (drawn)
            applySelectionCoverage(pixels, m_doc->layer(m_layer).image.copy(area), area);
        m_action = Action::None;
        m_vectorShape = false;
        if (m_tool == Tool::RotatedRectangle) {
            m_rotatedRectangleStage = 0;
            m_rotatedRectangleBaseEnd = QPointF();
            m_rotatedRectangleCursor = QPointF();
        }
        if (drawn)
            m_doc->replacePixels(m_layer, area, pixels,
                                 m_tool == Tool::RotatedRectangle
                                     ? tr("Retângulo rotacionado") : tr("Forma"));
    } else if (action == Action::Gradient) {
        const QRect area = editable() & m_doc->rect();
        const bool drawn = m_start != m_end && !area.isEmpty();
        QImage pixels = drawn ? activePreview(area) : QImage();
        if (drawn)
            applySelectionCoverage(pixels, m_doc->layer(m_layer).image.copy(area), area);
        m_action = Action::None;
        if (drawn)
            m_doc->replacePixels(m_layer, area, pixels, tr("Degradê"));
    } else if (action == Action::DrawingBalloon) {
        m_action = Action::None;
        QRect area = QRectF(m_start, m_end).normalized().toAlignedRect();
        if (area.width() < 20 || area.height() < 20) { // só um clique: tamanho padrão
            const int existing = LayerObject::layerAt(*m_doc, m_start.toPoint(),
                                                      LayerObject::Kind::Balloon);
            if (existing >= 0) {
                update();
                emit balloonEditRequested(existing);
                return;
            }
            const int side = qMin(m_doc->size().width(), m_doc->size().height());
            area = QRect(0, 0, qMax(40, side / 3), qMax(30, side / 5));
            area.moveCenter(m_start.toPoint());
        }
        update();
        emit balloonRequested(area);
        return;
    } else if (action == Action::Selecting || action == Action::SelectingFree) {
        QPainterPath selectedPath = selectionPath();
        QPainterPath documentPath;
        documentPath.addRect(QRectF(m_doc->rect()));
        m_selectionPath = selectedPath.intersected(documentPath);
        m_selectionMask = QImage();
        m_selectionMaskOrigin = QPoint();
        m_selectionFeatherRadius = 0;
        m_selection = m_selectionPath.isEmpty()
            ? QRect() : m_selectionPath.boundingRect().toAlignedRect() & m_doc->rect();
        m_hasSelection = !m_selection.isEmpty() && !m_selectionPath.isEmpty();
        m_lassoPoints.clear();
        m_magneticSelectionSource = QImage();
        m_selectionImage = QImage();
        m_action = Action::None;
        emit selectionChanged(m_hasSelection);
    } else if (action == Action::MovingSelection) {
        const QPoint delta = (m_end - m_start).toPoint();
        if (delta != QPoint()) {
            const QRect sourceBounds = editable();
            const QRect target = sourceBounds.translated(delta);
            const QRect area = sourceBounds.united(target) & m_doc->rect();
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
                if (!m_selectionMask.isNull())
                    m_selectionMaskOrigin += delta;
                m_selectionImageOrigin += delta;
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
    } else if (action == Action::Dragging) {
        m_action = Action::None;
        recordTransformOperation(m_dragTransformState);
        m_meshDragPoints.clear();
        m_meshDragIndex = -1;
    } else {
        m_action = Action::None;
        if (action == Action::Panning)
            setCursor(m_space ? QCursor(Qt::OpenHandCursor) : toolCursor(m_tool));
    }
    updateContextCursor(m_cursor);
    update();
}

QPainterPath Canvas::bezierPath(bool includeCursor) const
{
    QPainterPath path;
    if (m_bezierAnchors.isEmpty())
        return path;

    path.moveTo(m_bezierAnchors.first());
    for (int i = 1; i < m_bezierAnchors.size(); ++i) {
        const QPointF start = m_bezierAnchors.at(i - 1);
        const QPointF end = m_bezierAnchors.at(i);
        const QPointF outgoing = i - 1 < m_bezierHandles.size()
            ? m_bezierHandles.at(i - 1) : QPointF();
        const QPointF incoming = i < m_bezierHandles.size()
            ? m_bezierHandles.at(i) : QPointF();
        path.cubicTo(start + outgoing, end - incoming, end);
    }

    if (includeCursor && !m_bezierDraggingHandle && !m_bezierAnchors.isEmpty()) {
        const QPointF start = m_bezierAnchors.constLast();
        const QPointF delta = m_bezierCursor - start;
        if (QLineF(start, m_bezierCursor).length() >= 0.5) {
            const QPointF outgoing = m_bezierHandles.isEmpty()
                ? QPointF() : m_bezierHandles.constLast();
            path.cubicTo(start + outgoing, m_bezierCursor - delta / 3.0,
                         m_bezierCursor);
        }
    }
    return path;
}

void Canvas::finishBezierCurve()
{
    if (!m_bezierActive)
        return;

    m_bezierDraggingHandle = false;
    const QVector<QPointF> anchors = m_bezierAnchors;
    const QVector<QPointF> handles = m_bezierHandles;
    const QVector<qreal> pressures = m_bezierPressures;
    m_bezierActive = false;
    m_bezierDraggingHandle = false;
    m_bezierEditIndex = -1;
    m_bezierEditingAnchor = false;
    m_bezierAnchors.clear();
    m_bezierHandles.clear();
    m_bezierPressures.clear();
    update();

    if (anchors.size() < 2 || m_layer < 0 || m_layer >= m_doc->layers().size()
        || !m_doc->isLayerShown(m_layer)) {
        m_activePickupSource = QImage();
        return;
    }

    m_stroke = std::make_unique<Stroke>(
        m_doc->size(), m_activeStrokeSettings, m_activeStrokeColor,
        m_activePickupSource);
    const qreal spacing = qMax(qreal(1.0),
        m_activeStrokeSettings.size * m_activeStrokeSettings.spacing / 100.0 * 0.5);
    int remainingSamples = 16384;
    for (int i = 1; i < anchors.size() && remainingSamples > 1; ++i) {
        const QPointF start = anchors.at(i - 1);
        const QPointF end = anchors.at(i);
        const QPointF outgoing = i - 1 < handles.size() ? handles.at(i - 1) : QPointF();
        const QPointF incoming = i < handles.size() ? handles.at(i) : QPointF();
        QPainterPath segment;
        segment.moveTo(start);
        segment.cubicTo(start + outgoing, end - incoming, end);
        const qreal length = segment.length();
        if (!std::isfinite(length) || length < 0.01)
            continue;

        const int samples = qBound(2, qCeil(length / spacing),
                                   qMin(4096, remainingSamples));
        const qreal startPressure = qBound(qreal(0.0),
            pressures.value(i - 1, qreal(1.0)), qreal(1.0));
        const qreal endPressure = qBound(qreal(0.0),
            pressures.value(i, qreal(1.0)), qreal(1.0));
        for (int sample = 0; sample <= samples; ++sample) {
            const qreal distance = length * sample / qreal(samples);
            const qreal percent = segment.percentAtLength(distance);
            const qreal pressure = startPressure
                + (endPressure - startPressure) * (sample / qreal(samples));
            m_stroke->addPoint(segment.pointAtPercent(percent), pressure);
        }
        remainingSamples -= samples + 1;
    }

    if (m_stroke->bounds().isEmpty()) {
        m_stroke.reset();
        m_activePickupSource = QImage();
        return;
    }

    m_erasing = false;
    m_activeStabilizer = 0.0;
    m_smoothed = m_end = anchors.constLast();
    m_endPressure = pressures.value(pressures.size() - 1, qreal(1.0));
    m_action = Action::Painting;
    m_bezierCommit = true;
    release();
}

void Canvas::cancelBezierCurve()
{
    if (!m_bezierActive)
        return;
    m_bezierActive = false;
    m_bezierDraggingHandle = false;
    m_bezierEditingAnchor = false;
    m_bezierEditIndex = -1;
    m_bezierDragOffset = QPointF();
    m_bezierAnchors.clear();
    m_bezierHandles.clear();
    m_bezierPressures.clear();
    m_activePickupSource = QImage();
    update();
}

void Canvas::finishInteraction()
{
    release();
    finishBezierCurve();
    cancelRotatedRectangle();
    commitTransform();
    finishPolygonSelection();
}

QPointF Canvas::magneticSelectionPoint(const QPointF &imagePos) const
{
    const QImage &source = m_magneticSelectionSource;
    if (source.isNull() || source.width() < 3 || source.height() < 3)
        return imagePos;

    const int centerX = qBound(1, qRound(imagePos.x()), source.width() - 2);
    const int centerY = qBound(1, qRound(imagePos.y()), source.height() - 2);
    const int radius = qBound(4, qRound(12.0 / qMax(qreal(0.25), m_zoom)), 24);
    const int left = qMax(1, centerX - radius);
    const int right = qMin(source.width() - 2, centerX + radius);
    const int topY = qMax(1, centerY - radius);
    const int bottomY = qMin(source.height() - 2, centerY + radius);

    QPoint best(centerX, centerY);
    qreal bestScore = -1.0;
    qreal bestMagnitude = 0.0;
    for (int y = topY; y <= bottomY; ++y) {
        const QRgb *top = reinterpret_cast<const QRgb *>(source.constScanLine(y - 1));
        const QRgb *middle = reinterpret_cast<const QRgb *>(source.constScanLine(y));
        const QRgb *bottom = reinterpret_cast<const QRgb *>(source.constScanLine(y + 1));
        for (int x = left; x <= right; ++x) {
            const auto channelMagnitude = [&](const auto &channel) {
                const int gx = -channel(top[x - 1]) + channel(top[x + 1])
                    - 2 * channel(middle[x - 1]) + 2 * channel(middle[x + 1])
                    - channel(bottom[x - 1]) + channel(bottom[x + 1]);
                const int gy = -channel(top[x - 1]) - 2 * channel(top[x]) - channel(top[x + 1])
                    + channel(bottom[x - 1]) + 2 * channel(bottom[x]) + channel(bottom[x + 1]);
                return std::hypot(qreal(gx), qreal(gy));
            };
            const auto red = [](QRgb pixel) { return qRed(pixel); };
            const auto green = [](QRgb pixel) { return qGreen(pixel); };
            const auto blue = [](QRgb pixel) { return qBlue(pixel); };
            const auto alpha = [](QRgb pixel) { return qAlpha(pixel); };
            const qreal magnitude = qMax(qMax(channelMagnitude(red), channelMagnitude(green)),
                                         qMax(channelMagnitude(blue), channelMagnitude(alpha)));
            const qreal distance = QLineF(imagePos, QPointF(x, y)).length();
            const qreal score = magnitude - distance * 18.0;
            if (score > bestScore) {
                bestScore = score;
                bestMagnitude = magnitude;
                best = QPoint(x, y);
            }
        }
    }

    // Em áreas sem contorno claro, mantém o ponteiro livre em vez de saltar
    // para ruído de textura ou pequenas variações de cor.
    if (bestMagnitude < 60.0)
        return imagePos;
    return QPointF(best);
}

void Canvas::finishPolygonSelection()
{
    if (!m_polygonSelectionActive)
        return;

    QPainterPath path;
    if (m_polygonSelectionPoints.size() >= 3) {
        path.moveTo(m_polygonSelectionPoints.first());
        for (int i = 1; i < m_polygonSelectionPoints.size(); ++i)
            path.lineTo(m_polygonSelectionPoints.at(i));
        path.closeSubpath();
    }

    m_polygonSelectionActive = false;
    m_polygonSelectionPoints.clear();
    setSelectionPath(path);
}

void Canvas::cancelPolygonSelection()
{
    if (!m_polygonSelectionActive)
        return;
    m_polygonSelectionActive = false;
    m_polygonSelectionPoints.clear();
    update();
}

void Canvas::setSelectionPath(const QPainterPath &path)
{
    QPainterPath document;
    document.addRect(QRectF(m_doc->rect()));
    m_selectionPath = path.isEmpty() ? path : path.intersected(document);
    m_selectionMask = QImage();
    m_selectionMaskOrigin = QPoint();
    m_selectionFeatherRadius = 0;
    m_selection = m_selectionPath.isEmpty()
        ? QRect() : m_selectionPath.boundingRect().toAlignedRect() & m_doc->rect();
    m_hasSelection = !m_selection.isEmpty() && !m_selectionPath.isEmpty();
    emit selectionChanged(m_hasSelection);
    update();
}

bool Canvas::featherSelection(int radius)
{
    finishInteraction();
    if (!m_hasSelection)
        return false;

    const int feather = qBound(0, radius, 32);
    if (feather == 0) {
        m_selectionMask = QImage();
        m_selectionMaskOrigin = QPoint();
        m_selectionFeatherRadius = 0;
        update();
        return true;
    }

    const int margin = feather * 3;
    const QRect maskRect = m_selection.adjusted(-margin, -margin, margin, margin)
                               .intersected(m_doc->rect());
    const qsizetype pixelCount = qsizetype(maskRect.width()) * maskRect.height();
    if (maskRect.isEmpty() || pixelCount > 16777216) {
        emit message(tr("A seleção é grande demais para gerar essa suavização com segurança."));
        return false;
    }

    QImage raster(maskRect.size(), QImage::Format_ARGB32_Premultiplied);
    if (raster.isNull()) {
        emit message(tr("Não foi possível reservar memória para suavizar a seleção."));
        return false;
    }
    raster.fill(Qt::transparent);
    {
        QPainter painter(&raster);
        painter.setRenderHint(QPainter::Antialiasing, true);
        painter.translate(-maskRect.topLeft());
        painter.fillPath(m_selectionPath, Qt::white);
    }

    QImage mask(maskRect.size(), QImage::Format_Alpha8);
    QImage work(maskRect.size(), QImage::Format_Alpha8);
    if (mask.isNull() || work.isNull()) {
        emit message(tr("Não foi possível criar a máscara de suavização."));
        return false;
    }
    for (int y = 0; y < mask.height(); ++y) {
        const QRgb *source = reinterpret_cast<const QRgb *>(raster.constScanLine(y));
        uchar *destination = mask.scanLine(y);
        for (int x = 0; x < mask.width(); ++x)
            destination[x] = qAlpha(source[x]);
    }
    raster = QImage();

    auto horizontalBlur = [feather](const QImage &source, QImage &destination) {
        const int width = source.width();
        const int window = feather * 2 + 1;
        for (int y = 0; y < source.height(); ++y) {
            const uchar *input = source.constScanLine(y);
            uchar *output = destination.scanLine(y);
            int sum = 0;
            for (int x = 0; x <= feather && x < width; ++x)
                sum += input[x];
            for (int x = 0; x < width; ++x) {
                output[x] = uchar((sum + window / 2) / window);
                const int remove = x - feather;
                const int add = x + feather + 1;
                if (remove >= 0)
                    sum -= input[remove];
                if (add < width)
                    sum += input[add];
            }
        }
    };
    auto verticalBlur = [feather](const QImage &source, QImage &destination) {
        const int height = source.height();
        const int window = feather * 2 + 1;
        for (int x = 0; x < source.width(); ++x) {
            int sum = 0;
            for (int y = 0; y <= feather && y < height; ++y)
                sum += source.constScanLine(y)[x];
            for (int y = 0; y < height; ++y) {
                destination.scanLine(y)[x] = uchar((sum + window / 2) / window);
                const int remove = y - feather;
                const int add = y + feather + 1;
                if (remove >= 0)
                    sum -= source.constScanLine(remove)[x];
                if (add < height)
                    sum += source.constScanLine(add)[x];
            }
        }
    };
    for (int pass = 0; pass < 3; ++pass) {
        horizontalBlur(mask, work);
        verticalBlur(work, mask);
    }

    m_selectionMask = mask;
    m_selectionMaskOrigin = maskRect.topLeft();
    m_selectionFeatherRadius = feather;
    update();
    return true;
}

bool Canvas::selectLayerPixels(int layer, SelectionOp op)
{
    finishInteraction();
    if (layer < 0 || layer >= m_doc->layerCount())
        return false;
    const Layer &source = m_doc->layer(layer);
    const QImage &image = source.image;
    if (image.isNull())
        return false;
    const bool useMask = !source.mask.isNull() && source.maskEnabled
        && source.mask.size() == image.size();

    QImage bits(image.size(), QImage::Format_Mono);
    bits.setColorTable({qRgb(255, 255, 255), qRgb(0, 0, 0)});
    bits.fill(0);
    bool any = false;
    for (int y = 0; y < image.height(); ++y) {
        const QRgb *line = reinterpret_cast<const QRgb *>(image.constScanLine(y));
        const QRgb *maskLine = useMask
            ? reinterpret_cast<const QRgb *>(source.mask.constScanLine(y)) : nullptr;
        uchar *out = bits.scanLine(y);
        for (int x = 0; x < image.width(); ++x) {
            if (qAlpha(line[x]) == 0)
                continue;
            if (maskLine && qRed(maskLine[x]) == 0)
                continue;
            out[x >> 3] |= uchar(0x80 >> (x & 7));
            any = true;
        }
    }
    QPainterPath found;
    if (any) {
        const QRegion region(QBitmap::fromImage(bits));
        if (region.rectCount() > 60000) {
            emit message(tr("O conteúdo desta camada é complexo demais para virar seleção com segurança."));
            return false;
        }
        QPainterPath raw;
        raw.addRegion(region);
        found = raw.simplified();
    }
    if (found.isEmpty() && op != SelectionOp::Subtract && op != SelectionOp::Add) {
        if (op == SelectionOp::Replace)
            clearSelection();
        emit message(tr("A camada não tem pixels para selecionar."));
        return false;
    }
    const QPainterPath current = currentSelectionPath();
    switch (op) {
    case SelectionOp::Replace: setSelectionPath(found); break;
    case SelectionOp::Add: setSelectionPath(current.isEmpty() ? found : current.united(found)); break;
    case SelectionOp::Subtract: setSelectionPath(current.subtracted(found)); break;
    case SelectionOp::Intersect: setSelectionPath(current.intersected(found)); break;
    }
    return true;
}

void Canvas::invertSelection()
{
    finishInteraction();
    QPainterPath all;
    all.addRect(QRectF(m_doc->rect()));
    if (!m_hasSelection) {
        setSelectionPath(all);
        return;
    }
    setSelectionPath(all.subtracted(m_selectionPath));
}

void Canvas::selectAll()
{
    finishInteraction();
    QPainterPath all;
    all.addRect(QRectF(m_doc->rect()));
    setSelectionPath(all);
}

void Canvas::adjustSelection(int pixels)
{
    finishInteraction();
    if (!m_hasSelection || pixels == 0)
        return;

    const int amount = qBound(-256, pixels, 256);
    QPainterPathStroker stroker;
    stroker.setWidth(qAbs(amount) * 2.0);
    stroker.setJoinStyle(Qt::RoundJoin);
    stroker.setCapStyle(Qt::RoundCap);
    const QPainterPath border = stroker.createStroke(m_selectionPath);
    const QPainterPath adjusted = amount > 0
        ? m_selectionPath.united(border)
        : m_selectionPath.subtracted(border);
    setSelectionPath(adjusted);
}

static QRect contentBounds(const QImage &image, const QRect &area);

QImage Canvas::copySelection() const
{
    QRect area = editable();
    const QImage &source = m_editingMask ? m_doc->activeLayer().mask
                                          : m_doc->activeLayer().image;
    if (!m_hasSelection) {
        area = contentBounds(source, area);
        if (area.isEmpty())
            return {};
    }

    QImage result = source.copy(area);
    if (m_hasSelection) {
        if (!m_selectionMask.isNull()) {
            applySelectionAsAlpha(result, area);
        } else {
            QPainterPath outside;
            outside.addRect(QRectF(result.rect()));
            QPainter p(&result);
            p.setCompositionMode(QPainter::CompositionMode_Clear);
            p.fillPath(outside.subtracted(m_selectionPath.translated(-area.x(), -area.y())),
                       Qt::transparent);
        }
    }
    return result;
}

// Menor retângulo com os pixels não transparentes dentro de "area".
static QRect contentBounds(const QImage &image, const QRect &area)
{
    int left = area.right() + 1, right = area.left() - 1, top = area.bottom() + 1, bottom = area.top() - 1;
    for (int y = area.top(); y <= area.bottom(); ++y) {
        const QRgb *line = reinterpret_cast<const QRgb *>(image.constScanLine(y));
        for (int x = area.left(); x <= area.right(); ++x) {
            if (qAlpha(line[x]) == 0)
                continue;
            left = qMin(left, x);
            right = qMax(right, x);
            top = qMin(top, y);
            bottom = qMax(bottom, y);
        }
    }
    return right < left ? QRect() : QRect(QPoint(left, top), QPoint(right, bottom));
}

bool Canvas::beginTransform()
{
    if (m_editingMask)
        return false;
    if (m_doc->isLayerLocked(m_doc->activeIndex())) {
        emit message(tr("A camada ou a pasta está bloqueada para edição."));
        return false;
    }
    if (m_doc->activeLayer().adjustmentLayer) {
        emit message(tr("Uma camada de ajuste não contém pixels para transformar. Selecione uma camada raster."));
        return false;
    }
    if (m_transforming)
        return true;
    release();
    const Layer &layer = m_doc->activeLayer();
    QRect source;
    if (m_doc->isLayerShown(m_doc->activeIndex()))
        source = m_hasSelection ? editable() : contentBounds(layer.image, m_doc->rect());
    if (source.isEmpty()) {
        emit message(tr("Não há nada para transformar nesta camada."));
        return false;
    }
    m_layer = m_doc->activeIndex();
    m_source = source;
    m_transformsSelection = m_hasSelection;
    m_floating = m_hasSelection ? copySelection() : layer.image.copy(source);
    // QImage é implicitamente compartilhada: a cópia profunda será limitada à
    // região da prévia em activePreview(), quando ela for realmente necessária.
    m_remaining = layer.image;
    m_center = QRectF(source).center();
    m_scaleX = m_scaleY = 1;
    m_angle = 0;
    m_meshTransformEnabled = false;
    m_meshPoints.clear();
    m_meshDragPoints.clear();
    m_meshDragIndex = -1;
    m_transforming = true;
    m_transformHistory.clear();
    m_transformHistory.append(captureTransformState());
    m_transformHistoryIndex = 0;
    emit transformingChanged(true);
    update();
    return true;
}

QTransform Canvas::transformMatrix() const
{
    QTransform t;
    t.translate(m_center.x(), m_center.y());
    t.rotate(m_angle);
    t.scale(m_scaleX, m_scaleY);
    t.translate(-m_floating.width() / 2.0, -m_floating.height() / 2.0);
    return t;
}

Canvas::TransformState Canvas::captureTransformState() const
{
    TransformState state;
    state.center = m_center;
    state.scaleX = m_scaleX;
    state.scaleY = m_scaleY;
    state.angle = m_angle;
    state.meshEnabled = m_meshTransformEnabled;
    state.meshPoints = m_meshPoints;
    return state;
}

bool Canvas::sameTransformState(const TransformState &a, const TransformState &b) const
{
    if (QLineF(a.center, b.center).length() > 0.001
        || qAbs(a.scaleX - b.scaleX) > 0.001
        || qAbs(a.scaleY - b.scaleY) > 0.001
        || qAbs(a.angle - b.angle) > 0.001
        || a.meshEnabled != b.meshEnabled
        || a.meshPoints.size() != b.meshPoints.size()) {
        return false;
    }

    for (int i = 0; i < a.meshPoints.size(); ++i) {
        if (QLineF(a.meshPoints.at(i), b.meshPoints.at(i)).length() > 0.001)
            return false;
    }
    return true;
}

void Canvas::restoreTransformState(const TransformState &state)
{
    m_center = state.center;
    m_scaleX = state.scaleX;
    m_scaleY = state.scaleY;
    m_angle = state.angle;
    m_meshTransformEnabled = state.meshEnabled;
    m_meshPoints = state.meshPoints;
    m_meshDragPoints.clear();
    m_meshDragIndex = -1;
    m_action = Action::None;
    update();
}

void Canvas::recordTransformOperation(const TransformState &before)
{
    const TransformState after = captureTransformState();
    if (sameTransformState(before, after))
        return;

    if (m_transformHistory.isEmpty() || m_transformHistoryIndex < 0) {
        m_transformHistory.clear();
        m_transformHistory.append(before);
        m_transformHistoryIndex = 0;
    } else if (m_transformHistoryIndex < m_transformHistory.size() - 1) {
        m_transformHistory.resize(m_transformHistoryIndex + 1);
    }

    if (!sameTransformState(m_transformHistory.at(m_transformHistoryIndex), before)) {
        m_transformHistory.append(before);
        m_transformHistoryIndex = m_transformHistory.size() - 1;
    }

    m_transformHistory.append(after);
    m_transformHistoryIndex = m_transformHistory.size() - 1;

    constexpr int MaximumTransformUndoSteps = 100;
    while (m_transformHistory.size() > MaximumTransformUndoSteps + 1) {
        m_transformHistory.remove(0);
        --m_transformHistoryIndex;
    }
}

bool Canvas::undoTransform()
{
    if (!m_transforming || m_transformHistoryIndex <= 0)
        return false;

    --m_transformHistoryIndex;
    restoreTransformState(m_transformHistory.at(m_transformHistoryIndex));
    return true;
}

bool Canvas::redoTransform()
{
    if (!m_transforming || m_transformHistoryIndex < 0
        || m_transformHistoryIndex >= m_transformHistory.size() - 1) {
        return false;
    }

    ++m_transformHistoryIndex;
    restoreTransformState(m_transformHistory.at(m_transformHistoryIndex));
    return true;
}

bool Canvas::enableMeshTransform()
{
    if (!m_transforming || m_floating.isNull())
        return false;
    if (m_meshTransformEnabled)
        return true;

    const TransformState before = captureTransformState();
    m_meshPoints.clear();
    const qreal width = m_floating.width();
    const qreal height = m_floating.height();
    const QTransform current = transformMatrix();
    for (int row = 0; row < 3; ++row) {
        for (int column = 0; column < 3; ++column) {
            const QPointF local(width * column / 2.0, height * row / 2.0);
            m_meshPoints.append(current.map(local));
        }
    }
    m_meshTransformEnabled = true;
    m_meshDragPoints.clear();
    m_meshDragIndex = -1;
    recordTransformOperation(before);
    emit message(tr("Arraste os nove pontos da malha para deformar a imagem."));
    update();
    return true;
}

QPointF Canvas::mapMeshPoint(const QPointF &local) const
{
    if (m_meshPoints.size() != 9 || m_floating.isNull())
        return local + m_source.topLeft();

    const qreal halfWidth = qMax(qreal(0.001), m_floating.width() / 2.0);
    const qreal halfHeight = qMax(qreal(0.001), m_floating.height() / 2.0);
    const qreal x = qBound(qreal(0.0), local.x(), halfWidth * 2.0);
    const qreal y = qBound(qreal(0.0), local.y(), halfHeight * 2.0);
    const int column = x >= halfWidth ? 1 : 0;
    const int row = y >= halfHeight ? 1 : 0;
    const qreal s = qBound(qreal(0.0), (x - column * halfWidth) / halfWidth, qreal(1.0));
    const qreal t = qBound(qreal(0.0), (y - row * halfHeight) / halfHeight, qreal(1.0));

    const int topLeft = row * 3 + column;
    const QPointF &a = m_meshPoints.at(topLeft);
    const QPointF &b = m_meshPoints.at(topLeft + 1);
    const QPointF &c = m_meshPoints.at(topLeft + 4);
    const QPointF &d = m_meshPoints.at(topLeft + 3);

    if (t <= s)
        return a * (1.0 - s) + b * (s - t) + c * t;
    return a * (1.0 - t) + c * s + d * (t - s);
}

QPainterPath Canvas::meshTransformedSelectionPath() const
{
    QPainterPath transformed;
    transformed.setFillRule(m_selectionPath.fillRule());
    const QList<QPolygonF> polygons = m_selectionPath.toSubpathPolygons();
    for (const QPolygonF &polygon : polygons) {
        if (polygon.size() < 3)
            continue;
        QPolygonF mapped;
        mapped.reserve(polygon.size());
        for (const QPointF &point : polygon)
            mapped << mapMeshPoint(point - m_source.topLeft());
        transformed.addPolygon(mapped);
        transformed.closeSubpath();
    }
    return transformed;
}

void Canvas::commitTransform()
{
    if (!m_transforming)
        return;
    if (m_action == Action::Dragging) {
        m_action = Action::None;
        recordTransformOperation(m_dragTransformState);
    }
    bool changed = m_center != QRectF(m_source).center() || m_angle != 0
                   || m_scaleX != 1 || m_scaleY != 1;
    QRect target;
    QPainterPath moved;
    if (m_meshTransformEnabled && m_meshPoints.size() == 9) {
        const qreal width = m_floating.width();
        const qreal height = m_floating.height();
        const QTransform current = transformMatrix();
        int index = 0;
        for (int row = 0; row < 3; ++row) {
            for (int column = 0; column < 3; ++column, ++index) {
                const QPointF local(width * column / 2.0, height * row / 2.0);
                if (QLineF(current.map(local), m_meshPoints.at(index)).length() > 0.01)
                    changed = true;
            }
        }
        target = QPolygonF(m_meshPoints).boundingRect().toAlignedRect();
        if (changed && m_transformsSelection)
            moved = meshTransformedSelectionPath();
    } else {
        target = transformMatrix().mapRect(QRectF(m_floating.rect())).toAlignedRect();
        if (changed && m_transformsSelection) {
            QTransform toSource; // coordenadas da imagem -> coordenadas do recorte
            toSource.translate(-m_source.x(), -m_source.y());
            moved = transformMatrix().map(toSource.map(m_selectionPath));
        }
    }
    const QRect area = (m_source | target) & m_doc->rect();
    const QImage pixels = changed ? activePreview(area) : QImage();
    const int featherRadius = m_selectionFeatherRadius;
    m_transforming = false;
    if (changed) {
        m_doc->replacePixels(m_layer, area, pixels, tr("Transformar"));
        if (m_transformsSelection) {
            setSelectionPath(moved);
            if (featherRadius > 0)
                featherSelection(featherRadius);
        }
    }
    m_floating = m_remaining = QImage();
    m_meshTransformEnabled = false;
    m_meshPoints.clear();
    m_meshDragPoints.clear();
    m_meshDragIndex = -1;
    m_transformHistory.clear();
    m_transformHistoryIndex = -1;
    emit transformingChanged(false);
    update();
}

void Canvas::cancelTransform()
{
    if (!m_transforming)
        return;
    if (m_action == Action::Dragging)
        m_action = Action::None;
    m_transforming = false;
    m_floating = m_remaining = QImage();
    m_meshTransformEnabled = false;
    m_meshPoints.clear();
    m_meshDragPoints.clear();
    m_meshDragIndex = -1;
    m_transformHistory.clear();
    m_transformHistoryIndex = -1;
    emit transformingChanged(false);
    update();
}

void Canvas::flipTransform(bool horizontal)
{
    if (!m_transforming)
        return;
    const TransformState before = captureTransformState();
    if (m_meshTransformEnabled) {
        for (QPointF &point : m_meshPoints) {
            if (horizontal)
                point.setX(2.0 * m_center.x() - point.x());
            else
                point.setY(2.0 * m_center.y() - point.y());
        }
    } else {
        (horizontal ? m_scaleX : m_scaleY) *= -1;
    }
    recordTransformOperation(before);
    update();
}

void Canvas::turnTransform(qreal degrees)
{
    if (!m_transforming)
        return;
    const TransformState before = captureTransformState();
    if (m_meshTransformEnabled) {
        QTransform rotation;
        rotation.translate(m_center.x(), m_center.y());
        rotation.rotate(degrees);
        rotation.translate(-m_center.x(), -m_center.y());
        for (QPointF &point : m_meshPoints)
            point = rotation.map(point);
    } else {
        m_angle += degrees;
    }
    recordTransformOperation(before);
    update();
}

void Canvas::startDrag(const QPointF &pos)
{
    if (m_meshTransformEnabled && m_meshPoints.size() == 9) {
        const QPointF at = toImage(pos);
        m_meshDragIndex = -1;
        qreal nearest = 13.0;
        for (int i = 0; i < m_meshPoints.size(); ++i) {
            const qreal distance = QLineF(toWidget(m_meshPoints.at(i)), pos).length();
            if (distance < nearest) {
                nearest = distance;
                m_meshDragIndex = i;
            }
        }
        QPolygonF boundary;
        boundary << m_meshPoints.at(0) << m_meshPoints.at(2)
                 << m_meshPoints.at(8) << m_meshPoints.at(6);
        if (m_meshDragIndex >= 0) {
            m_handle = Handle::Mesh;
        } else if (boundary.containsPoint(at, Qt::OddEvenFill)) {
            m_handle = Handle::Move;
        } else {
            m_meshDragIndex = -1;
            return;
        }
        m_meshDragPoints = m_meshPoints;
        m_start = at;
        m_dragTransformState = captureTransformState();
        m_action = Action::Dragging;
        return;
    }

    const QTransform t = transformMatrix();
    const QRectF local(m_floating.rect());
    const QPointF at = toImage(pos);
    m_handle = t.map(QPolygonF(local)).containsPoint(at, Qt::OddEvenFill) ? Handle::Move : Handle::Rotate;
    for (const QPointF &corner : {local.topLeft(), local.topRight(), local.bottomRight(), local.bottomLeft()}) {
        if (QLineF(toWidget(t.map(corner)), pos).length() <= 12) {
            m_handle = Handle::Scale;
            m_corner = corner - local.center();
        }
    }
    m_start = at;
    m_dragCenter = m_center;
    m_dragAngle = m_angle;
    m_dragTransformState = captureTransformState();
    m_action = Action::Dragging;
}

void Canvas::drag(const QPointF &at)
{
    if (m_meshTransformEnabled && m_meshPoints.size() == 9) {
        if (m_handle == Handle::Mesh && m_meshDragIndex >= 0
            && m_meshDragIndex < m_meshPoints.size()) {
            const qreal maxX = m_doc->size().width();
            const qreal maxY = m_doc->size().height();
            m_meshPoints[m_meshDragIndex] = QPointF(
                qBound(-maxX, at.x(), maxX * 2.0),
                qBound(-maxY, at.y(), maxY * 2.0));
        } else if (m_handle == Handle::Move && m_meshDragPoints.size() == 9) {
            const QPointF delta = at - m_start;
            for (int i = 0; i < m_meshPoints.size(); ++i)
                m_meshPoints[i] = m_meshDragPoints.at(i) + delta;
        }
        update();
        return;
    }

    if (m_handle == Handle::Move) {
        const QPointF d = at - m_start;
        m_center = m_dragCenter + QPointF(qRound(d.x()), qRound(d.y())); // inteiro: sem borrar
    } else if (m_handle == Handle::Rotate) {
        auto angle = [this](const QPointF &p) {
            return qRadiansToDegrees(std::atan2(p.y() - m_center.y(), p.x() - m_center.x()));
        };
        m_angle = m_dragAngle + angle(at) - angle(m_start);
        if (m_shift)
            m_angle = qRound(m_angle / 15) * 15.0;
    } else {
        QTransform unrotate;
        unrotate.rotate(-m_angle);
        const QPointF d = unrotate.map(at - m_center);
        auto limit = [](qreal v) { return qAbs(v) < 0.01 ? 0.01 : qBound(-16.0, v, 16.0); };
        qreal sx = d.x() / m_corner.x();
        qreal sy = d.y() / m_corner.y();
        if (!m_shift) { // mantém a proporção; Shift libera
            const qreal k = qMax(qAbs(sx), qAbs(sy));
            sx = std::copysign(k, sx);
            sy = std::copysign(k, sy);
        }
        m_scaleX = limit(sx);
        m_scaleY = limit(sy);
    }
    update();
}

void Canvas::previewLayer(const QImage &filtered)
{
    if (m_editingMask)
        return;
    if (m_doc->activeLayer().adjustmentLayer) {
        emit message(tr("Use os controles de ajustes desta camada em vez de aplicar um filtro raster."));
        return;
    }
    finishInteraction();
    const Layer &layer = m_doc->activeLayer();
    if (filtered.size() != layer.image.size())
        return;
    m_layer = m_doc->activeIndex();
    m_preview = layer.image.copy();
    QPainter p(&m_preview);
    if (m_hasSelection && m_selectionMask.isNull())
        p.setClipPath(m_selectionPath);
    p.setCompositionMode(layer.alphaLock ? QPainter::CompositionMode_SourceAtop
                                         : QPainter::CompositionMode_Source);
    p.drawImage(0, 0, filtered);
    p.end();
    applySelectionCoverage(m_preview, layer.image, m_doc->rect());
    update();
}

void Canvas::applyPreview(const QString &text)
{
    if (m_preview.isNull())
        return;
    const QRect area = editable();
    const QImage pixels = m_preview.copy(area);
    m_preview = QImage();
    m_doc->replacePixels(m_layer, area, pixels, text);
}

void Canvas::discardPreview()
{
    m_preview = QImage();
    update();
}

void Canvas::pick(const QPointF &imagePos)
{
    const QPoint point(qFloor(imagePos.x()), qFloor(imagePos.y()));
    if (!m_doc->rect().contains(point))
        return;
    const QImage source = m_colorPickerReference == ColorPickerReference::CurrentLayer
        ? m_doc->activeLayer().image : shownComposite();
    const QColor c = sampleAverageColor(source, point, m_colorSampleSize);
    if (!c.isValid())
        return;
    // O conta-gotas escolhe uma cor de pintura opaca, como no modo de pixel único.
    m_color = QColor(c.red(), c.green(), c.blue());
    emit colorPicked(m_color);
}

void Canvas::fill(const QPointF &imagePos)
{
    const QPoint point(qFloor(imagePos.x()), qFloor(imagePos.y()));
    const QImage &target = m_doc->activeLayer().image;
    const QImage reference = m_fillAllLayers ? shownComposite() : target;
    QColor color = m_color;
    color.setAlphaF(m_settings.opacity);
    if (m_hasSelection && selectionCoverageAt(point.x(), point.y()) == 0)
        return;
    const FillResult result = floodFill(target, reference, point, color, m_tolerance,
                                        m_fillGapClosure);
    if (result.area.isEmpty())
        return;
    QImage pixels = target.copy(result.area);
    QPainter painter(&pixels);
    if (m_hasSelection && m_selectionMask.isNull())
        painter.setClipPath(m_selectionPath.translated(-result.area.x(), -result.area.y()));
    painter.setCompositionMode(m_doc->activeLayer().alphaLock ? QPainter::CompositionMode_SourceAtop
                                                              : QPainter::CompositionMode_Source);
    painter.drawImage(QPoint(0, 0), result.pixels);
    painter.end();
    applySelectionCoverage(pixels, target.copy(result.area), result.area);
    emit colorUsed(m_color);
    m_doc->replacePixels(m_layer, result.area, pixels, tr("Preencher"));
}

void Canvas::mousePressEvent(QMouseEvent *e)
{
    m_shift = e->modifiers() & Qt::ShiftModifier;
    press(e->position(), 1.0, e->button(), false,
          0.0, 0.0, 0.0, e->modifiers());
}

void Canvas::mouseMoveEvent(QMouseEvent *e)
{
    m_shift = e->modifiers() & Qt::ShiftModifier;
    move(e->position(), 1.0);
}

void Canvas::mouseReleaseEvent(QMouseEvent *e)
{
    // Usa a posição final do evento de soltura; alguns dispositivos não enviam
    // um último MouseMove antes do release.
    if (e && e->button() == Qt::LeftButton && m_action != Action::None)
        move(e->position(), 1.0);
    release();
}

void Canvas::mouseDoubleClickEvent(QMouseEvent *e)
{
    if (m_tool == Tool::Bezier && m_bezierActive
        && e->button() == Qt::LeftButton) {
        finishBezierCurve();
        e->accept();
        return;
    }
    if (m_tool == Tool::SelectPolygon && m_polygonSelectionActive
        && e->button() == Qt::LeftButton) {
        const QPointF at = toImage(e->position());
        if (m_doc->rect().contains(QPoint(qFloor(at.x()), qFloor(at.y())))
            && (m_polygonSelectionPoints.isEmpty()
                || QLineF(m_polygonSelectionPoints.constLast(), at).length() >= 1.0))
            m_polygonSelectionPoints.append(at);
        finishPolygonSelection();
        e->accept();
        return;
    }
    QWidget::mouseDoubleClickEvent(e);
}

// Mesa digitalizadora. Aceitar o evento impede o Qt de gerar um clique falso.
void Canvas::tabletEvent(QTabletEvent *e)
{
    m_shift = e->modifiers() & Qt::ShiftModifier;
    const bool eraser = e->pointerType() == QPointingDevice::PointerType::Eraser;
    const qreal xTilt = e->xTilt();
    const qreal yTilt = e->yTilt();
    const qreal tiltAngle = qFuzzyIsNull(xTilt) && qFuzzyIsNull(yTilt)
        ? qreal(0.0) : qRadiansToDegrees(std::atan2(yTilt, xTilt));
    const qreal stylusRotation = e->rotation();
    constexpr qreal MaximumTiltMagnitude = 60.0; // limite angular por eixo da caneta
    const qreal tiltMagnitude = qBound(
        qreal(0.0), std::hypot(xTilt, yTilt) / MaximumTiltMagnitude, qreal(1.0));
    switch (e->type()) {
    case QEvent::TabletPress:
        press(e->position(), e->pressure(), e->button(), eraser,
              stylusRotation, tiltAngle, tiltMagnitude, e->modifiers());
        break;
    case QEvent::TabletMove:
        move(e->position(), e->pressure(), stylusRotation, tiltAngle, tiltMagnitude);
        break;
    case QEvent::TabletRelease:
        // TabletRelease frequentemente informa pressão zero. A última pressão
        // efetiva é preservada ao consumir sua posição final, evitando um afinamento
        // artificial e garantindo que o traço alcance o último ponto informado.
        if (m_action != Action::None)
            move(e->position(), m_endPressure, stylusRotation, tiltAngle, tiltMagnitude);
        release();
        break;
    default:
        break;
    }
    e->accept();
}

void Canvas::wheelEvent(QWheelEvent *e)
{
    if (e->modifiers() & Qt::ShiftModifier) // Shift + roda gira a tela
        rotateView((e->angleDelta().y() + e->angleDelta().x()) > 0 ? 15 : -15);
    else if (m_action == Action::None)
        zoomBy(std::pow(1.0015, e->angleDelta().y()), e->position());
}

void Canvas::keyPressEvent(QKeyEvent *e)
{
    if (m_bezierActive && (e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter)) {
        finishBezierCurve();
        e->accept();
    } else if (m_bezierActive && e->key() == Qt::Key_Escape) {
        cancelBezierCurve();
        e->accept();
    } else if (m_tool == Tool::RotatedRectangle
               && (m_rotatedRectangleStage > 0 || m_action == Action::Shape)
               && e->key() == Qt::Key_Escape) {
        // O gesto pendente também pode sobreviver ao reinício da etapa.
        cancelRotatedRectangle();
        e->accept();
    } else if (m_polygonSelectionActive && (e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter)) {
        finishPolygonSelection();
        e->accept();
    } else if (m_polygonSelectionActive && e->key() == Qt::Key_Escape) {
        cancelPolygonSelection();
        e->accept();
    } else if (m_action == Action::SelectingFree
               && (m_tool == Tool::SelectFree || m_tool == Tool::SelectMagnetic)
               && e->key() == Qt::Key_Escape) {
        m_action = Action::None;
        m_lassoPoints.clear();
        m_magneticSelectionSource = QImage();
        update();
        e->accept();
    } else if (e->key() == Qt::Key_Space && !e->isAutoRepeat()) {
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
        setCursor(toolCursor(m_tool));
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
