#pragma once

#include "core/Brush.h"

#include <QFont>
#include <QPainterPath>
#include <QVector>
#include <QWidget>
#include <memory>

class Document;

class Canvas : public QWidget {
    Q_OBJECT
public:
    enum class Tool { Brush, Pencil, Eraser, Fill, Picker, Line, Rectangle, Ellipse, SelectRect, SelectFree, Text, Move, Hand };

    explicit Canvas(Document *doc, QWidget *parent = nullptr);

    Tool tool() const { return m_tool; }
    void setTool(Tool tool);
    BrushSettings &settings() { return m_settings; }
    QColor color() const { return m_color; }
    void setColor(const QColor &color);
    void setStabilizer(qreal amount) { m_stabilizer = qBound(0.0, amount, 0.95); }
    void setFillTolerance(int t) { m_tolerance = t; }
    void setFillAllLayers(bool all) { m_fillAllLayers = all; }
    void scaleSelection(qreal factor);
    void rotateSelection(qreal degrees);
    void flipSelection(Qt::Orientation orientation);
    void clearSelection();
    void deleteSelection();
    bool cropToSelection();
    bool insertTextAt(const QPoint &imagePosition, const QString &text, const QFont &font,
                      int boxWidth = 0,
                      Qt::Alignment alignment = Qt::AlignLeft | Qt::AlignTop);

    // Conclui o gesto em andamento (chame antes de mexer em camadas ou salvar).
    void finishInteraction();
    bool busy() const { return m_action != Action::None; }

    qreal zoom() const { return m_zoom; }
    void zoomBy(qreal factor, const QPointF &anchor);
    void setActualSize();
    void fitToWindow();
    QPointF toImage(const QPointF &widgetPos) const { return (widgetPos - m_offset) / m_zoom; }
    QPointF toWidget(const QPointF &imagePos) const { return imagePos * m_zoom + m_offset; }

signals:
    void colorPicked(const QColor &color);
    void zoomChanged(qreal zoom);
    void cursorMoved(const QPoint &imagePos);
    void textRequested(const QPoint &imagePos);

protected:
    void paintEvent(QPaintEvent *) override;
    void resizeEvent(QResizeEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
    void tabletEvent(QTabletEvent *) override;
    void wheelEvent(QWheelEvent *) override;
    void keyPressEvent(QKeyEvent *) override;
    void keyReleaseEvent(QKeyEvent *) override;
    void leaveEvent(QEvent *) override;
    void focusOutEvent(QFocusEvent *) override;

private:
    enum class Action { None, Painting, Shape, Selecting, SelectingFree, MovingSelection, Moving, Panning, Picking };

    void press(const QPointF &pos, qreal pressure, Qt::MouseButton button, bool eraserTip);
    void move(const QPointF &pos, qreal pressure);
    void release();
    void pick(const QPointF &imagePos);
    void fill(const QPointF &imagePos);
    QImage activePreview(const QRect &area) const;
    void drawShape(QPainter &p) const;
    QRect shapeBounds() const;
    QRect selectionBounds() const;
    QPainterPath selectionPath() const;
    void applySelectionTransform(qreal scale, qreal degrees, bool flipHorizontal,
                                 bool flipVertical, const QString &undoText);
    void updateImage(const QRect &area);

    Document *m_doc;
    Tool m_tool = Tool::Brush;
    BrushSettings m_settings;
    QColor m_color = Qt::black;
    qreal m_stabilizer = 0.2;
    int m_tolerance = 24;
    bool m_fillAllLayers = false;

    Action m_action = Action::None;
    std::unique_ptr<Stroke> m_stroke;
    bool m_erasing = false;
    int m_layer = 0;          // camada do gesto em andamento
    QPointF m_start, m_end;   // coordenadas da imagem
    QRect m_selection;
    QPainterPath m_selectionPath;
    QVector<QPointF> m_lassoPoints;
    QImage m_selectionImage;
    bool m_hasSelection = false;
    QPointF m_smoothed;
    qreal m_endPressure = 1.0; // última pressão válida, usada ao concluir o traço estabilizado
    QPointF m_panLast;
    QPointF m_cursor;         // coordenadas do widget
    bool m_hover = false;
    bool m_shift = false;
    bool m_space = false;

    qreal m_zoom = 1;
    QPointF m_offset;
    bool m_autoFit = true;
};
