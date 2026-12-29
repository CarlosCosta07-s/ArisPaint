#pragma once

#include "core/VectorLayer.h"
#include "core/Document.h"
#include "core/DrawingRuler.h"
#include "core/Brush.h"
#include "core/Smudge.h"

#include <QElapsedTimer>
#include <QFont>
#include <QPainterPath>
#include <QTransform>
#include <QVector>
#include <QWidget>
#include <memory>

class Document;

class Canvas : public QWidget {
    Q_OBJECT
public:
    enum class Tool { Brush, Pencil, Eraser, Fill, Picker, Line, Bezier, Gradient, Rectangle, RotatedRectangle, Ellipse,
                      Polygon, Star, SelectRect, SelectFree, SelectPolygon, SelectMagnetic, SelectColor, Text, Move, Hand, Smudge, Wand,
                      Transform, Reference, Balloon };
    enum class GradientType { Linear, Radial };
    enum class ColorPickerReference { Canvas, CurrentLayer };

    explicit Canvas(Document *doc, QWidget *parent = nullptr);

    Tool tool() const { return m_tool; }
    void setTool(Tool tool);
    // A borracha tem ajustes próprios, separados dos do pincel.
    BrushSettings &settings() { return m_tool == Tool::Eraser ? m_eraser : m_settings; }
    BrushSettings &brushSettings() { return m_settings; }
    void setSymmetry(bool horizontal, bool vertical, int radial);
    // Textura contínua: pincel e borracha repetem o traço do outro lado da tela.
    void setTiling(bool horizontal, bool vertical);
    void setSymmetryCenter(const QPointF &imagePoint);
    QPointF symmetryCenter() const;
    void setSymmetryAngle(qreal degrees);
    qreal symmetryAngle() const { return m_symmetryAngle; }
    void setStrokePredictionEnabled(bool enabled)
    {
        m_strokePredictionEnabled = enabled;
        if (!strokePredictionEnabledForCurrentBrush())
            m_predictionVisible = false;
        update();
    }
    bool strokePredictionEnabled() const { return m_strokePredictionEnabled; }
    bool strokePredictionEnabledForCurrentBrush() const
    {
        const BrushSettings &active = m_tool == Tool::Eraser ? m_eraser : m_settings;
        return m_strokePredictionEnabled && !active.disableStrokePrediction;
    }
    void setBrushStrokePredictionDisabled(bool disabled)
    {
        settings().disableStrokePrediction = disabled;
        if (!strokePredictionEnabledForCurrentBrush())
            m_predictionVisible = false;
        update();
    }
    void setFillShapes(bool fill) { m_fillShapes = fill; }
    void setShapeSides(int sides) { m_shapeSides = qBound(3, sides, 12); }
    int shapeSides() const { return m_shapeSides; }
    void setSmartShapesEnabled(bool enabled);
    bool smartShapesEnabled() const { return m_smartShapesEnabled; }
    int fillTolerance() const { return m_tolerance; }
    void setFillGapClosure(int radius) { m_fillGapClosure = qBound(0, radius, 3); }
    int fillGapClosure() const { return m_fillGapClosure; }
    void setColorSampleSize(int size);
    int colorSampleSize() const { return m_colorSampleSize; }
    void setColorPickerReference(ColorPickerReference reference)
    {
        m_colorPickerReference = reference;
    }
    ColorPickerReference colorPickerReference() const
    {
        return m_colorPickerReference;
    }
    void setEditingMask(bool editing);
    bool editingMask() const { return m_editingMask; }

    bool hasSelection() const { return m_hasSelection; }
    // Exporta a cobertura da seleção como máscara opaca em tons de cinza.
    // A opção invertida troca revelar e ocultar.
    QImage selectionMaskImage(bool inverted = false) const;
    // Animação: camadas do quadro atual e o "papel de seda" dos vizinhos.
    void setFrameView(const QVector<bool> &shown, const QImage &onion);
    void setPlaybackImage(const QImage &image); // nula = volta a editar
    QVector<Layer> shownLayers() const;
    QImage shownComposite() const;
    // Captura o resultado visual do desenho, incluindo o traço ainda em andamento.
    QImage speedpaintFrame() const;
    // Limites da seleção, ou a página inteira sem seleção.
    QRect selectionArea() const { return editable(); }
    // Apaga de uma imagem do tamanho da página o que está fora da seleção.
    void clipToSelection(QImage &page) const;
    void selectAll();
    void adjustSelection(int pixels);
    bool featherSelection(int radius);
    QImage copySelection() const;

    // Transformação interativa: cantos redimensionam, fora da caixa gira.
    bool transforming() const { return m_transforming; }
    bool undoTransform();
    bool redoTransform();
    bool beginTransform();
    bool enableMeshTransform();
    bool meshTransformEnabled() const { return m_meshTransformEnabled; }
    QVector<QPointF> meshControlPoints() const { return m_meshPoints; }
    void commitTransform();
    void cancelTransform();
    void flipTransform(bool horizontal);
    void turnTransform(qreal degrees);

    // Prévia de um filtro sobre a camada ativa; apply grava no histórico.
    void previewLayer(const QImage &filtered);
    void applyPreview(const QString &text);
    void discardPreview();

    void rotateView(qreal degrees);
    // Leva um ponto do desenho ao centro da tela.
    void centerOn(const QPointF &imagePos);
    void flipView();
    void resetView();
    qreal viewAngle() const { return m_viewAngle; }
    bool viewFlipped() const { return m_viewFlipped; }
    QColor color() const { return m_color; }
    QColor secondaryColor() const { return m_secondaryColor; }
    void setColor(const QColor &color);
    void setSecondaryColor(const QColor &color);
    void setGradientType(GradientType type) { m_gradientType = type; update(); }
    GradientType gradientType() const { return m_gradientType; }
    void setGridVisible(bool visible) { m_gridVisible = visible; update(); }
    // 0 = automático (pixelado a partir de 200%), 1 = sempre suave, 2 = sempre pixelado.
    void setZoomRenderMode(int mode) { m_zoomRenderMode = qBound(0, mode, 2); update(); }
    // Fundo de transparência: 0 xadrez claro, 1 xadrez escuro, 2 cinza liso.
    void setCheckerStyle(int style) { m_checkerStyle = qBound(0, style, 2); update(); }
    int checkerStyle() const { return m_checkerStyle; }
    int zoomRenderMode() const { return m_zoomRenderMode; }
    bool gridVisible() const { return m_gridVisible; }
    void setGridSpacing(int spacing) { m_gridSpacing = qBound(1, spacing, 256); update(); }
    int gridSpacing() const { return m_gridSpacing; }
    void setRulersVisible(bool visible)
    {
        m_rulersVisible = visible;
        if (m_autoFit)
            fitToWindow();
        update();
    }
    bool rulersVisible() const { return m_rulersVisible; }
    const DrawingRuler &drawingRuler() const { return m_ruler; }
    void setDrawingRuler(const DrawingRuler &ruler);
    void setGuidesVisible(bool visible) { m_guidesVisible = visible; update(); }
    bool guidesVisible() const { return m_guidesVisible; }
    void setGuideSnappingEnabled(bool enabled) { m_guideSnappingEnabled = enabled; update(); }
    bool guideSnappingEnabled() const { return m_guideSnappingEnabled; }
    QPointF snapToGuides(const QPointF &imagePos) const;
    bool addVerticalGuide(qreal x);
    bool addHorizontalGuide(qreal y);
    int verticalGuideCount() const { return m_verticalGuides.size(); }
    int horizontalGuideCount() const { return m_horizontalGuides.size(); }
    void clearGuides();
    void setPerspectiveGuidesVisible(bool visible) { m_perspectiveGuidesVisible = visible; update(); }
    bool perspectiveGuidesVisible() const { return m_perspectiveGuidesVisible; }
    void setVanishingPoint(const QPointF &point);
    QPointF vanishingPoint() const { return m_vanishingPoint; }
    bool setReferenceImage(const QImage &image);
    void clearReferenceImage();
    QImage referenceImage() const { return m_referenceImage; }
    void flipReferenceImage();
    void flipReferenceImageVertically();
    bool hasReferenceImage() const { return !m_referenceImage.isNull(); }
    void setReferenceVisible(bool visible) { m_referenceVisible = visible && hasReferenceImage(); update(); }
    bool referenceVisible() const { return m_referenceVisible; }
    void setReferenceOpacity(qreal opacity);
    qreal referenceOpacity() const { return m_referenceOpacity; }
    void setReferenceScale(qreal scale);
    qreal referenceScale() const { return m_referenceScale; }
    QPointF referencePosition() const { return m_referencePosition; }
    QRectF referenceBounds() const;
    void setReferencePosition(const QPointF &position);
    void centerReferenceImage();
    QImage artworkPreview() const { return m_doc ? m_doc->composite() : QImage(); }
    Document *document() const { return m_doc; }
    void setStabilizer(qreal amount) { settings().stabilizer = qBound(0.0, amount, 0.95); }
    void setFillTolerance(int t) { m_tolerance = t; }
    void setFillAllLayers(bool all) { m_fillAllLayers = all; }
    void scaleSelection(qreal factor);
    void rotateSelection(qreal degrees);
    void flipSelection(Qt::Orientation orientation);
    void clearSelection();
    enum class SelectionOp { Replace, Add, Subtract, Intersect };
    // Seleciona os pixels com conteúdo de uma camada (considera a máscara ativa).
    bool selectLayerPixels(int layer, SelectionOp op = SelectionOp::Replace);
    void invertSelection();
    QPainterPath currentSelectionPath() const { return m_hasSelection ? m_selectionPath : QPainterPath(); }
    void deleteSelection();
    bool cropToSelection();
    bool trimCanvas(const QRect &area, qreal angleDegrees = 0.0);
    bool insertTextAt(const QPoint &imagePosition, const QString &text, const QFont &font,
                      int boxWidth = 0,
                      Qt::Alignment alignment = Qt::AlignLeft | Qt::AlignTop);

    // Conclui o gesto em andamento (chame antes de mexer em camadas ou salvar).
    void finishInteraction();
    void cancelBezierCurve();
    void cancelRotatedRectangle();
    bool busy() const
    {
        return m_action != Action::None || m_transforming || m_bezierActive
            || m_rotatedRectangleStage > 0;
    }

    qreal zoom() const { return m_zoom; }
    void zoomBy(qreal factor, const QPointF &anchor);
    void setActualSize();
    void fitToWindow();
    QTransform viewTransform() const;
    QPointF toImage(const QPointF &widgetPos) const { return viewTransform().inverted().map(widgetPos); }
    QPointF toWidget(const QPointF &imagePos) const { return viewTransform().map(imagePos); }

signals:
    void colorPicked(const QColor &color);
    void brushSizeChanged(qreal size);
    void zoomChanged(qreal zoom);
    void cursorMoved(const QPoint &imagePos);
    void textRequested(const QPoint &imagePos);
    // Área arrastada com a ferramenta de balão, em coordenadas da imagem.
    void balloonRequested(const QRect &area);
    // Clique com a ferramenta de balão sobre um balão que já existe.
    void balloonEditRequested(int layer);
    void toolChanged(Canvas::Tool tool);
    void pressed();
    void colorUsed(const QColor &color);
    void message(const QString &text);
    void selectionChanged(bool hasSelection);
    void transformingChanged(bool active);
    void referenceTransformChanged();
    void referenceOpacityChanged();
    void referencePropertiesChanged();

protected:
    void paintEvent(QPaintEvent *) override;
    void resizeEvent(QResizeEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
    void mouseDoubleClickEvent(QMouseEvent *) override;
    void tabletEvent(QTabletEvent *) override;
    void wheelEvent(QWheelEvent *) override;
    void keyPressEvent(QKeyEvent *) override;
    void keyReleaseEvent(QKeyEvent *) override;
    void leaveEvent(QEvent *) override;
    void focusOutEvent(QFocusEvent *) override;

private:
    enum class Action { None, Painting, Shape, Gradient, Selecting, SelectingFree, MovingSelection,
                        Moving, Panning, Picking, Smudging, Dragging, MovingReference,
                        MovingRuler, MovingSymmetry, RotatingView, AdjustingBrushSize, DrawingBalloon };
    enum class Handle { Move, Scale, Rotate, Mesh };

    struct TransformState {
        QPointF center;
        qreal scaleX = 1.0;
        qreal scaleY = 1.0;
        qreal angle = 0.0;
        bool meshEnabled = false;
        QVector<QPointF> meshPoints;
    };

    TransformState captureTransformState() const;
    bool sameTransformState(const TransformState &a, const TransformState &b) const;
    void restoreTransformState(const TransformState &state);
    void recordTransformOperation(const TransformState &before);

    void press(const QPointF &pos, qreal pressure, Qt::MouseButton button, bool eraserTip,
               qreal stylusRotation = 0.0, qreal tiltAngle = 0.0,
               qreal tiltMagnitude = 0.0,
               Qt::KeyboardModifiers modifiers = Qt::NoModifier);
    void move(const QPointF &pos, qreal pressure,
              qreal stylusRotation = 0.0, qreal tiltAngle = 0.0,
              qreal tiltMagnitude = 0.0);
    void release();
    void pick(const QPointF &imagePos);
    void fill(const QPointF &imagePos);
    QImage activePreview(const QRect &area) const;
    QImage activeMaskPreview(const QRect &area) const;
    void drawShape(QPainter &p) const;
    VectorStroke vectorShapeStroke() const;
    void commitVectorShape();
    QPainterPath rotatedRectanglePath() const;
    QPainterPath bezierPath(bool includeCursor = false) const;
    void finishBezierCurve();
    QRect shapeBounds() const;
    QRect selectionBounds() const;
    QPainterPath selectionPath() const;
    void applySelectionTransform(qreal scale, qreal degrees, bool flipHorizontal,
                                 bool flipVertical, const QString &undoText);
    void updateImage(const QRect &area);
    void setSelectionPath(const QPainterPath &path);
    QRect selectionCoverageRect() const;
    int selectionCoverageAt(int x, int y) const;
    void applySelectionCoverage(QImage &pixels, const QImage &original, const QRect &area) const;
    void applySelectionAsAlpha(QImage &pixels, const QRect &area) const;
    void applySelectionCutout(QImage &pixels, const QRect &area) const;
    QPointF magneticSelectionPoint(const QPointF &imagePos) const;
    void finishPolygonSelection();
    void cancelPolygonSelection();
    void startDrag(const QPointF &pos);
    void drag(const QPointF &imagePos);
    void updateContextCursor(const QPointF &widgetPos);
    QTransform transformMatrix() const;
    QPointF mapMeshPoint(const QPointF &local) const;
    QPainterPath meshTransformedSelectionPath() const;
    void drawOverlays(QPainter &p) const;
    QRect editable() const; // limites da seleção, ou a imagem inteira

    Document *m_doc;
    Tool m_tool = Tool::Brush;
    BrushSettings m_settings;
    QColor m_color = Qt::black;
    QColor m_secondaryColor = Qt::white;
    GradientType m_gradientType = GradientType::Linear;
    int m_zoomRenderMode = 0;
    bool m_gridVisible = false;
    int m_gridSpacing = 16;
    bool m_rulersVisible = false;
    bool m_guidesVisible = true;
    bool m_guideSnappingEnabled = false;
    bool m_perspectiveGuidesVisible = false;
    QPointF m_symmetryCenterNormalized = QPointF(0.5, 0.5);
    qreal m_symmetryAngle = 0.0;
    DrawingRuler m_ruler;
    QVector<bool> m_frameShown;
    QImage m_onion;
    QImage m_playbackImage;
    int m_rulerAxis = -1; // eixo de perspectiva travado no traço atual
    int m_rulerHandle = 0; // ponto de fuga que está sendo arrastado
    QPointF m_rulerLast; // último ponto do traço já ajustado à régua
    QVector<qreal> m_verticalGuides;
    QVector<qreal> m_horizontalGuides;
    QPointF m_vanishingPoint;
    QImage m_referenceImage;
    QPointF m_referencePosition;
    QPointF m_referenceDragOffset;
    qreal m_referenceOpacity = 0.5;
    qreal m_referenceScale = 1.0;
    bool m_referenceVisible = false;
    qreal m_activeStabilizer = 0.2;
    qreal m_activeConstantStabilizer = 0.0;
    qreal m_activeFastStabilizer = 0.0;
    qreal m_smoothedPressure = 1.0;
    qreal m_smoothedStylusRotation = 0.0;
    qreal m_smoothedTiltAngle = 0.0;
    qreal m_smoothedTiltMagnitude = 0.0;
    QElapsedTimer m_stabilizerClock;
    QPointF m_lastStabilizerWidgetPosition;
    qint64 m_lastStabilizerTimeNs = 0;
    bool m_strokePredictionEnabled = true;
    bool m_predictionVisible = false;
    QPointF m_predictionStart;
    QPointF m_predictionEnd;
    int m_tolerance = 24;
    int m_fillGapClosure = 0;
    int m_colorSampleSize = 1;
    ColorPickerReference m_colorPickerReference = ColorPickerReference::Canvas;
    bool m_editingMask = false;
    bool m_smartShapesEnabled = false;
    bool m_fillAllLayers = false;

    Action m_action = Action::None;
    std::unique_ptr<Stroke> m_stroke;
    BrushSettings m_activeStrokeSettings;
    QColor m_activeStrokeColor;
    QImage m_activePickupSource;
    QVector<QPointF> m_smartShapePoints;
    QVector<qreal> m_smartShapePressures;
    bool m_erasing = false;
    bool m_bezierCommit = false;
    // Traço em camada vetorial: guarda o caminho em vez de só os pixels.
    bool m_vectorStroke = false;
    int m_checkerStyle = 0;
    bool m_vectorShape = false;
    QVector<QPointF> m_vectorPath;
    QVector<qreal> m_vectorPressures;
    QVector<VectorStroke> m_vectorStrokes;
    void commitVectorStroke();
    int m_layer = 0;          // camada do gesto em andamento
    QPointF m_start, m_end;   // coordenadas da imagem
    int m_rotatedRectangleStage = 0; // 0 = inativo, 1 = primeiro lado, 2 = altura
    QPointF m_rotatedRectangleBaseEnd;
    QPointF m_rotatedRectangleCursor;
    QRect m_selection;
    QPainterPath m_selectionPath;
    QImage m_selectionMask;
    QPoint m_selectionMaskOrigin;
    int m_selectionFeatherRadius = 0;
    QPoint m_selectionImageOrigin;
    QVector<QPointF> m_lassoPoints;
    QImage m_magneticSelectionSource;
    QVector<QPointF> m_polygonSelectionPoints;
    QPointF m_polygonSelectionCursor;
    bool m_polygonSelectionActive = false;
    bool m_bezierActive = false;
    bool m_bezierDraggingHandle = false;
    bool m_bezierEditingAnchor = false;
    int m_bezierEditIndex = -1;
    qreal m_bezierHandleDirection = 1.0;
    QPointF m_bezierDragOffset;
    QVector<QPointF> m_bezierAnchors;
    QVector<QPointF> m_bezierHandles;
    QVector<qreal> m_bezierPressures;
    QPointF m_bezierCursor;
    QImage m_selectionImage;
    bool m_hasSelection = false;
    QPointF m_smoothed;
    qreal m_endPressure = 1.0; // última pressão válida, usada ao concluir o traço estabilizado
    qreal m_endStylusRotation = 0.0;
    qreal m_endTiltAngle = 0.0;
    qreal m_endTiltMagnitude = 0.0;
    QPointF m_panLast;
    QPointF m_rotationCenter;
    qreal m_rotationLastAngle = 0.0;
    QPointF m_brushSizeDragStart;
    qreal m_brushSizeAtDragStart = 1.0;
    QPointF m_cursor;         // coordenadas do widget
    bool m_hover = false;
    bool m_shift = false;
    bool m_space = false;

    qreal m_zoom = 1;
    QPointF m_offset;
    bool m_autoFit = true;
    qreal m_viewAngle = 0;
    bool m_viewFlipped = false;

    BrushSettings m_eraser;
    bool m_fillShapes = false;
    int m_shapeSides = 5;
    qreal m_strokeOpacity = 1;
    std::unique_ptr<::Smudge> m_smudge;
    QImage m_preview;          // filtro em prévia

    // Estado da transformação
    bool m_transforming = false;
    bool m_transformsSelection = false;
    QImage m_floating, m_remaining;
    QRect m_source;
    QPointF m_center, m_dragCenter, m_corner;
    qreal m_scaleX = 1, m_scaleY = 1, m_angle = 0, m_dragAngle = 0;
    bool m_meshTransformEnabled = false;
    QVector<QPointF> m_meshPoints;
    QVector<QPointF> m_meshDragPoints;
    int m_meshDragIndex = -1;
    Handle m_handle = Handle::Move;
    QVector<TransformState> m_transformHistory;
    int m_transformHistoryIndex = -1;
    TransformState m_dragTransformState;
};
