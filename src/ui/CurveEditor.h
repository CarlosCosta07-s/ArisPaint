#pragma once

#include <QPointF>
#include <QRectF>
#include <QVector>
#include <QWidget>

class QMouseEvent;
class QPaintEvent;

class CurveEditor : public QWidget {
    Q_OBJECT
public:
    explicit CurveEditor(QWidget *parent = nullptr);
    QVector<QPointF> points() const { return m_points; }
    void setPoints(const QVector<QPointF> &points);

signals:
    void curveChanged(const QVector<QPointF> &points);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

private:
    QRectF graphRect() const;
    QPointF toScreen(const QPointF &point) const;
    QPointF fromScreen(const QPointF &position) const;
    int nearestPoint(const QPointF &position, qreal *distance = nullptr) const;
    void notifyChanged();

    QVector<QPointF> m_points;
    int m_dragIndex = -1;
};
