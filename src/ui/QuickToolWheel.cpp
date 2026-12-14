#include "ui/QuickToolWheel.h"

#include <QFont>
#include <cmath>
#include <QPaintEvent>
#include <QPainter>
#include <QPainterPath>
#include <QtMath>

QuickToolWheel::QuickToolWheel(QWidget *parent)
    : QWidget(parent, Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint)
{
    setObjectName(QStringLiteral("quickToolWheel"));
    setFixedSize(300, 300);
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_ShowWithoutActivating);
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setAttribute(Qt::WA_NoSystemBackground);
    setAutoFillBackground(false);
    hide();
}

void QuickToolWheel::setEntries(const std::array<Entry, 6> &entries)
{
    m_entries = entries;
    update();
}

void QuickToolWheel::setAccentColor(const QColor &color)
{
    if (color.isValid()) {
        m_accentColor = color;
        update();
    }
}

void QuickToolWheel::setAppearance(int diameter, int opacity, int deadZone, bool showLabels)
{
    m_diameter = qBound(220, diameter, 420);
    m_opacity = qBound(40, opacity, 100);
    m_deadZone = qBound(20, deadZone, 80);
    m_showLabels = showLabels;
    setFixedSize(m_diameter, m_diameter);
    update();
}

int QuickToolWheel::selectedToolId() const
{
    if (m_selectedIndex < 0 || m_selectedIndex >= int(m_entries.size()))
        return -1;
    return m_entries[size_t(m_selectedIndex)].toolId;
}

void QuickToolWheel::setSelectionOrigin(const QPoint &globalPosition)
{
    m_selectionOrigin = globalPosition;
    m_hasSelectionOrigin = true;
    m_selectedIndex = -1;
    update();
}

void QuickToolWheel::updateSelection(const QPoint &globalPosition)
{
    const QPoint origin = m_hasSelectionOrigin
        ? m_selectionOrigin : mapToGlobal(rect().center());
    const QPoint delta = globalPosition - origin;
    const qreal distance = std::hypot(qreal(delta.x()), qreal(delta.y()));
    int next = -1;

    // A área central funciona como zona neutra para cancelar sem trocar de ferramenta.
    if (distance >= qreal(m_deadZone) && distance <= qreal(m_diameter) * 0.57) {
        const qreal angle = qRadiansToDegrees(
            std::atan2(qreal(delta.y()), qreal(delta.x())));
        int slot = qRound((angle + 90.0) / 60.0);
        slot = (slot % 6 + 6) % 6;
        next = slot;
    }

    if (next != m_selectedIndex) {
        m_selectedIndex = next;
        update();
    }
}

void QuickToolWheel::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);

    QPainter painter(this);
    painter.scale(qreal(m_diameter) / 300.0, qreal(m_diameter) / 300.0);
    painter.setOpacity(qreal(m_opacity) / 100.0);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::TextAntialiasing, true);

    const QPointF center(width() / 2.0, height() / 2.0);
    constexpr qreal outerRadius = 138.0;
    constexpr qreal itemRadius = 91.0;

    // Sombra e base translúcida.
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(0, 0, 0, 70));
    painter.drawEllipse(QRectF(13, 15, width() - 26, height() - 26));
    painter.setBrush(QColor(25, 30, 40, 246));
    painter.setPen(QPen(QColor(111, 128, 151, 210), 1.2));
    painter.drawEllipse(QRectF(center.x() - outerRadius, center.y() - outerRadius,
                               outerRadius * 2, outerRadius * 2));

    // Realce do setor sob o cursor.
    if (m_selectedIndex >= 0 && m_selectedIndex < 6) {
        QPainterPath selected;
        selected.moveTo(center);
        const qreal start = -120.0 + qreal(m_selectedIndex) * 60.0;
        for (int step = 0; step <= 24; ++step) {
            const qreal angle = qDegreesToRadians(start + qreal(step) * 2.5);
            selected.lineTo(center.x() + outerRadius * qCos(angle),
                            center.y() + outerRadius * qSin(angle));
        }
        selected.closeSubpath();
        QColor selectedFill = m_accentColor;
        selectedFill.setAlpha(180);
        painter.fillPath(selected, selectedFill);
        QColor selectedOutline = m_accentColor.lighter(145);
        selectedOutline.setAlpha(220);
        painter.setPen(QPen(selectedOutline, 1.4));
        painter.drawPath(selected);
    }

    // Divisórias dos seis setores.
    painter.setPen(QPen(QColor(100, 113, 132, 125), 1.0));
    for (int index = 0; index < 6; ++index) {
        const qreal angle = qDegreesToRadians(-120.0 + qreal(index) * 60.0);
        painter.drawLine(center,
            QPointF(center.x() + outerRadius * qCos(angle),
                    center.y() + outerRadius * qSin(angle)));
    }

    // Anel central de orientação.
    painter.setPen(QPen(QColor(93, 108, 129, 180), 1.0));
    painter.setBrush(QColor(31, 38, 50, 245));
    painter.drawEllipse(QRectF(center.x() - 39, center.y() - 39, 78, 78));

    QFont centerFont = painter.font();
    centerFont.setBold(true);
    centerFont.setPixelSize(9);
    painter.setFont(centerFont);
    painter.setPen(QColor(207, 216, 229));
    painter.drawText(QRectF(center.x() - 34, center.y() - 21, 68, 18),
                     Qt::AlignCenter, tr("RODA RÁPIDA"));
    centerFont.setBold(false);
    centerFont.setPixelSize(8);
    painter.setFont(centerFont);
    painter.setPen(QColor(145, 159, 180));
    painter.drawText(QRectF(center.x() - 34, center.y() - 3, 68, 27),
                     Qt::AlignCenter | Qt::TextWordWrap,
                     tr("mova para\nselecionar"));

    // Ícones e nomes ficam sempre na mesma posição, independente da ferramenta.
    for (int index = 0; index < 6; ++index) {
        const Entry &entry = m_entries[size_t(index)];
        const qreal angle = qDegreesToRadians(-90.0 + qreal(index) * 60.0);
        const QPointF itemCenter(center.x() + itemRadius * qCos(angle),
                                 center.y() + itemRadius * qSin(angle));
        const bool selected = index == m_selectedIndex;

        if (selected) {
            painter.setPen(QPen(m_accentColor.lighter(150), 1.3));
            QColor itemHighlight = m_accentColor;
            itemHighlight.setAlpha(75);
            painter.setBrush(itemHighlight);
            painter.drawEllipse(QRectF(itemCenter.x() - 27, itemCenter.y() - 27,
                                       54, 54));
        }

        const QRect iconRect(qRound(itemCenter.x() - 13),
                             qRound(itemCenter.y() - 22), 26, 26);
        if (!entry.icon.isNull())
            entry.icon.paint(&painter, iconRect);

        QFont labelFont = painter.font();
        labelFont.setPixelSize(10);
        labelFont.setBold(selected);
        painter.setFont(labelFont);
        painter.setPen(selected ? QColor(255, 255, 255) : QColor(215, 222, 233));
        if (m_showLabels) {
            const QRect labelRect(qRound(itemCenter.x() - 54),
                                  qRound(itemCenter.y() + 7), 108, 20);
            painter.drawText(labelRect, Qt::AlignHCenter | Qt::AlignTop,
                             entry.label);
        }
    }

    painter.setPen(QPen(QColor(142, 157, 178, 170), 1.0));
    painter.setBrush(Qt::NoBrush);
    painter.drawEllipse(QRectF(center.x() - outerRadius, center.y() - outerRadius,
                               outerRadius * 2, outerRadius * 2));
}
