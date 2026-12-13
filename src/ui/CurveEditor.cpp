#include "ui/CurveEditor.h"

#include <QLineF>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPolygonF>
#include <QSizePolicy>
#include <algorithm>
#include <cmath>

CurveEditor::CurveEditor(QWidget *parent) : QWidget(parent),
    m_points{{0.0, 0.0}, {128.0, 128.0}, {255.0, 255.0}}
{
    setMinimumSize(280, 280);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
}

QRectF CurveEditor::graphRect() const
{
    return QRectF(22.0, 12.0, qMax(1, width() - 36), qMax(1, height() - 34));
}

QPointF CurveEditor::toScreen(const QPointF &point) const
{
    const QRectF graph = graphRect();
    return QPointF(graph.left() + point.x() / 255.0 * graph.width(),
                   graph.bottom() - point.y() / 255.0 * graph.height());
}

QPointF CurveEditor::fromScreen(const QPointF &position) const
{
    const QRectF graph = graphRect();
    return QPointF(qBound(0.0, (position.x() - graph.left()) / graph.width() * 255.0, 255.0),
                   qBound(0.0, (graph.bottom() - position.y()) / graph.height() * 255.0, 255.0));
}

int CurveEditor::nearestPoint(const QPointF &position, qreal *distance) const
{
    int nearest = -1;
    qreal best = 1e9;
    for (int i = 0; i < m_points.size(); ++i) {
        const qreal current = QLineF(position, toScreen(m_points.at(i))).length();
        if (current < best) {
            best = current;
            nearest = i;
        }
    }
    if (distance)
        *distance = best;
    return nearest;
}

void CurveEditor::setPoints(const QVector<QPointF> &points)
{
    QVector<QPointF> normalized;
    for (const QPointF &point : points) {
        if (!std::isfinite(point.x()) || !std::isfinite(point.y()))
            continue;
        normalized.append(QPointF(qBound(0.0, point.x(), 255.0),
                                  qBound(0.0, point.y(), 255.0)));
    }
    std::sort(normalized.begin(), normalized.end(), [](const QPointF &a, const QPointF &b) {
        return a.x() < b.x();
    });
    QVector<QPointF> unique;
    for (const QPointF &point : normalized) {
        if (!unique.isEmpty() && point.x() - unique.last().x() < 5.0)
            unique.last().setY(point.y());
        else
            unique.append(point);
    }
    if (unique.isEmpty() || unique.first().x() > 0.0)
        unique.prepend(QPointF(0.0, 0.0));
    else
        unique.first().setX(0.0);
    if (unique.last().x() < 255.0)
        unique.append(QPointF(255.0, 255.0));
    else
        unique.last().setX(255.0);
    while (unique.size() > 16)
        unique.remove(unique.size() - 2);
    m_points = unique;
    m_dragIndex = -1;
    notifyChanged();
}

void CurveEditor::notifyChanged()
{
    update();
    emit curveChanged(m_points);
}

void CurveEditor::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.fillRect(rect(), palette().base());
    const QRectF graph = graphRect();
    painter.setPen(QPen(palette().mid().color(), 1));
    painter.drawRect(graph);
    for (int i = 1; i < 4; ++i) {
        const qreal x = graph.left() + graph.width() * i / 4.0;
        const qreal y = graph.top() + graph.height() * i / 4.0;
        painter.setPen(QPen(palette().mid().color(), 1, Qt::DotLine));
        painter.drawLine(QPointF(x, graph.top()), QPointF(x, graph.bottom()));
        painter.drawLine(QPointF(graph.left(), y), QPointF(graph.right(), y));
    }
    painter.setPen(QPen(palette().mid().color(), 1.5, Qt::DashLine));
    painter.drawLine(toScreen(QPointF(0, 0)), toScreen(QPointF(255, 255)));

    QPolygonF curve;
    for (const QPointF &point : m_points)
        curve.append(toScreen(point));
    painter.setPen(QPen(palette().highlight().color(), 2.2));
    painter.setBrush(Qt::NoBrush);
    painter.drawPolyline(curve);

    for (int i = 0; i < m_points.size(); ++i) {
        const QPointF center = toScreen(m_points.at(i));
        painter.setPen(QPen(palette().highlight().color(), 1.5));
        painter.setBrush(i == m_dragIndex ? palette().highlight() : palette().base());
        painter.drawEllipse(center, 5.0, 5.0);
    }
}

void CurveEditor::mousePressEvent(QMouseEvent *event)
{
    if (!graphRect().contains(event->position()))
        return;
    qreal distance = 0.0;
    const int nearest = nearestPoint(event->position(), &distance);
    if (event->button() == Qt::RightButton) {
        if (nearest > 0 && nearest < m_points.size() - 1 && distance <= 13.0) {
            m_points.remove(nearest);
            m_dragIndex = -1;
            notifyChanged();
        }
        return;
    }
    if (event->button() != Qt::LeftButton)
        return;
    if (nearest >= 0 && distance <= 12.0) {
        m_dragIndex = nearest;
    } else if (m_points.size() < 16) {
        const QPointF point = fromScreen(event->position());
        int insertAt = 0;
        while (insertAt < m_points.size() && m_points.at(insertAt).x() < point.x())
            ++insertAt;
        const qreal left = insertAt > 0 ? m_points.at(insertAt - 1).x() : -100.0;
        const qreal right = insertAt < m_points.size() ? m_points.at(insertAt).x() : 355.0;
        if (point.x() - left >= 5.0 && right - point.x() >= 5.0) {
            m_points.insert(insertAt, point);
            m_dragIndex = insertAt;
            notifyChanged();
        }
    }
    if (m_dragIndex >= 0)
        event->accept();
}

void CurveEditor::mouseMoveEvent(QMouseEvent *event)
{
    if (m_dragIndex < 0 || !(event->buttons() & Qt::LeftButton))
        return;
    QPointF point = fromScreen(event->position());
    if (m_dragIndex == 0) {
        point.setX(0.0);
    } else if (m_dragIndex == m_points.size() - 1) {
        point.setX(255.0);
    } else {
        const qreal left = m_points.at(m_dragIndex - 1).x() + 5.0;
        const qreal right = m_points.at(m_dragIndex + 1).x() - 5.0;
        point.setX(qBound(left, point.x(), right));
    }
    m_points[m_dragIndex] = point;
    notifyChanged();
    event->accept();
}

void CurveEditor::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton)
        m_dragIndex = -1;
}
