#include "ui/AnimatedToolButton.h"

#include <QEvent>
#include <QMenu>
#include <QPainter>
#include <QPaintEvent>
#include <QStyle>
#include <QStyleOptionToolButton>

#include <algorithm>

AnimatedToolButton::AnimatedToolButton(QWidget *parent)
    : QToolButton(parent)
{
    setObjectName(QStringLiteral("animatedToolButton"));
    setAutoRaise(true);
    setMouseTracking(true);
    setAttribute(Qt::WA_Hover, true);
    setFocusPolicy(Qt::NoFocus);

    m_hoverAnimation = new QPropertyAnimation(this, "hoverProgress", this);
    m_pressAnimation = new QPropertyAnimation(this, "pressProgress", this);
    m_activeAnimation = new QPropertyAnimation(this, "activeProgress", this);
    for (QPropertyAnimation *animation : {
             m_hoverAnimation, m_pressAnimation, m_activeAnimation}) {
        animation->setDuration(m_motionDuration);
        animation->setEasingCurve(QEasingCurve::OutCubic);
    }

    connect(this, &QToolButton::pressed, this, [this] {
        animateProperty(m_pressAnimation, "pressProgress", m_pressProgress, 1.0);
    });
    connect(this, &QToolButton::released, this, [this] {
        animateProperty(m_pressAnimation, "pressProgress", m_pressProgress, 0.0);
    });
    connect(this, &QToolButton::toggled, this, [this](bool checked) {
        animateProperty(m_activeAnimation, "activeProgress",
                        m_activeProgress, checked ? 1.0 : 0.0);
    });
    setStyleSheet(QStringLiteral(
        "QToolButton#animatedToolButton { background: transparent; "
        "border: 1px solid transparent; border-radius: 8px; padding: 6px; }"));
}

void AnimatedToolButton::setHoverProgress(qreal value)
{
    m_hoverProgress = qBound<qreal>(0.0, value, 1.0);
    update();
}

void AnimatedToolButton::setPressProgress(qreal value)
{
    m_pressProgress = qBound<qreal>(0.0, value, 1.0);
    update();
}

void AnimatedToolButton::setActiveProgress(qreal value)
{
    m_activeProgress = qBound<qreal>(0.0, value, 1.0);
    update();
}

void AnimatedToolButton::setPrimary(bool primary)
{
    m_primary = primary;
    update();
}

void AnimatedToolButton::setAccentColor(const QColor &color)
{
    if (color.isValid()) {
        m_accentColor = color;
        update();
    }
}

void AnimatedToolButton::setMotionDuration(int milliseconds)
{
    m_motionDuration = qBound(70, milliseconds, 280);
    for (QPropertyAnimation *animation : {
             m_hoverAnimation, m_pressAnimation, m_activeAnimation})
        animation->setDuration(m_motionDuration);
}

void AnimatedToolButton::animateProperty(QPropertyAnimation *animation,
                                         const QByteArray &property,
                                         qreal current, qreal target)
{
    animation->stop();
    animation->setPropertyName(property);
    animation->setStartValue(current);
    animation->setEndValue(target);
    animation->start();
}

bool AnimatedToolButton::event(QEvent *event)
{
    if (event->type() == QEvent::Enter || event->type() == QEvent::HoverEnter) {
        animateProperty(m_hoverAnimation, "hoverProgress", m_hoverProgress, 1.0);
    } else if (event->type() == QEvent::Leave || event->type() == QEvent::HoverLeave) {
        animateProperty(m_hoverAnimation, "hoverProgress", m_hoverProgress, 0.0);
    }
    return QToolButton::event(event);
}

void AnimatedToolButton::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    const QRectF surface = QRectF(rect()).adjusted(1.5, 1.5, -1.5, -1.5);

    // Desativado, o botão principal perde o destaque.
    const bool primary = m_primary && isEnabled();
    const qreal selected = m_activeProgress;
    const qreal hover = m_hoverProgress * 0.58;
    const qreal pressed = m_pressProgress * 0.75;
    const qreal intensity = qBound<qreal>(0.0, selected + hover + pressed, 1.0);

    QColor fill = (primary || selected > 0.01)
        ? m_accentColor : QColor(138, 128, 190);
    const int baseAlpha = primary ? 210 : 16;
    const int hoverAlpha = primary ? 35 : 52;
    const int activeAlpha = primary ? 0 : 98;
    fill.setAlpha(qBound(0, qRound(baseAlpha + hover * hoverAlpha
                                  + selected * activeAlpha
                                  + pressed * 30), 255));
    if (primary && hover > 0.1)
        fill = fill.lighter(105 + qRound(hover * 12));
    painter.setPen(Qt::NoPen);
    painter.setBrush(fill);
    painter.drawRoundedRect(surface, 8.0, 8.0);

    if (primary || selected > 0.01 || hover > 0.1) {
        QColor outline = m_accentColor.lighter(145);
        outline.setAlpha(qBound(0, qRound((primary ? 150 : 0)
                                          + selected * 135 + hover * 58), 255));
        painter.setPen(QPen(outline, 1.0));
        painter.setBrush(Qt::NoBrush);
        painter.drawRoundedRect(surface, 8.0, 8.0);
    }

    QStyleOptionToolButton option;
    initStyleOption(&option);
    option.state &= ~(QStyle::State_MouseOver | QStyle::State_Sunken
                      | QStyle::State_On);

    // O botão dividido precisa mostrar onde abrir o menu; sem a seta, as
    // opções extras ficam escondidas.
    if (popupMode() == QToolButton::MenuButtonPopup && menu()) {
        const QRect arrowArea = style()->subControlRect(
            QStyle::CC_ToolButton, &option, QStyle::SC_ToolButtonMenu, this);
        option.rect.setRight(arrowArea.left() - 1);
        const QColor ink = option.palette.color(QPalette::ButtonText);
        QColor divider = ink;
        divider.setAlpha(90);
        painter.setPen(QPen(divider, 1.0));
        painter.drawLine(QPointF(arrowArea.left(), 9), QPointF(arrowArea.left(), height() - 9));
        const QPointF middle = QRectF(arrowArea).center();
        painter.setPen(QPen(ink, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        painter.drawPolyline(QPolygonF({middle + QPointF(-4, -2), middle + QPointF(0, 2),
                                        middle + QPointF(4, -2)}));
    }
    style()->drawControl(QStyle::CE_ToolButtonLabel, &option, &painter, this);
}
