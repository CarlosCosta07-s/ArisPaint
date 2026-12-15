#include "ui/QuickToolWheel.h"

#include <QFont>
#include <QGuiApplication>
#include <QScreen>
#include <QGraphicsOpacityEffect>
#include <QPropertyAnimation>
#include <QEasingCurve>
#include <cmath>
#include <QPaintEvent>
#include <QLineF>
#include <QPainter>
#include <QPainterPath>
#include <QtMath>

QuickToolWheel::QuickToolWheel(QWidget *parent, bool popupWindow)
    : QWidget(parent, popupWindow
        ? (Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint)
        : Qt::Widget)
{
    setObjectName(QStringLiteral("quickToolWheel"));
    setFixedSize(300, 300);
    setAttribute(Qt::WA_TranslucentBackground);
    if (popupWindow)
        setAttribute(Qt::WA_ShowWithoutActivating);
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setAttribute(Qt::WA_NoSystemBackground);
    setAutoFillBackground(false);
    m_opacityEffect = new QGraphicsOpacityEffect(this);
    m_opacityEffect->setOpacity(1.0);
    setGraphicsEffect(m_opacityEffect);
    m_opacityAnimation = new QPropertyAnimation(m_opacityEffect, "opacity", this);
    m_geometryAnimation = new QPropertyAnimation(this, "geometry", this);
    m_revealAnimation = new QPropertyAnimation(this, "revealProgress", this);
    m_selectionAnimation = new QPropertyAnimation(this, "selectionProgress", this);
    for (QPropertyAnimation *animation : {m_opacityAnimation, m_geometryAnimation,
                                          m_revealAnimation, m_selectionAnimation})
        animation->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_opacityAnimation, &QPropertyAnimation::finished, this, [this] {
        if (m_hiding) {
            hide();
            m_hiding = false;
            setRevealProgress(1.0);
        }
    });
    hide();
}

QuickToolWheel::~QuickToolWheel()
{
    // O efeito de opacidade é propriedade do QWidget; pare e destrua as
    // animações antes de o destrutor da classe-base remover esse efeito.
    const std::array<QPropertyAnimation **, 4> animations = {
        &m_opacityAnimation, &m_geometryAnimation,
        &m_revealAnimation, &m_selectionAnimation
    };
    for (QPropertyAnimation **animation : animations) {
        if (!animation || !*animation)
            continue;
        (*animation)->stop();
        (*animation)->setTargetObject(nullptr);
        delete *animation;
        *animation = nullptr;
    }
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
    if (m_opacityEffect && isHidden())
        m_opacityEffect->setOpacity(qreal(m_opacity) / 100.0);
    update();
}

void QuickToolWheel::setAdvancedAppearance(int rotationOffset, int visualStyle,
                                           bool showDividers, bool showCenterHint,
                                           int motionDuration)
{
    m_rotationOffset = ((rotationOffset % 360) + 360) % 360;
    m_rotationOffset = (m_rotationOffset / 30) * 30;
    m_visualStyle = qBound(0, visualStyle, 2);
    m_showDividers = showDividers;
    m_showCenterHint = showCenterHint;
    m_motionDuration = qBound(80, motionDuration, 360);
    update();
}

void QuickToolWheel::setRevealProgress(qreal value)
{
    m_revealProgress = qBound<qreal>(0.0, value, 1.0);
    update();
}

void QuickToolWheel::setSelectionProgress(qreal value)
{
    m_selectionProgress = qBound<qreal>(0.0, value, 1.0);
    update();
}

void QuickToolWheel::showAnimated(const QPoint &globalOrigin)
{
    m_hiding = false;
    for (QPropertyAnimation *animation : {m_opacityAnimation, m_geometryAnimation,
                                          m_revealAnimation})
        animation->stop();

    QPoint targetTopLeft = globalOrigin - QPoint(width() / 2, height() / 2);
    if (QScreen *screen = QGuiApplication::screenAt(globalOrigin)) {
        const QRect safeArea = screen->availableGeometry().adjusted(8, 8, -8, -8);
        const int maxX = qMax(safeArea.left(), safeArea.right() - width() + 1);
        const int maxY = qMax(safeArea.top(), safeArea.bottom() - height() + 1);
        targetTopLeft.setX(qBound(safeArea.left(), targetTopLeft.x(), maxX));
        targetTopLeft.setY(qBound(safeArea.top(), targetTopLeft.y(), maxY));
    }
    m_targetGeometry = QRect(targetTopLeft, size());
    const QSize initialSize(qRound(width() * 0.82), qRound(height() * 0.82));
    const QPoint visualCenter = m_targetGeometry.center();
    const QRect initialGeometry(
        visualCenter - QPoint(initialSize.width() / 2, initialSize.height() / 2),
        initialSize);

    setGeometry(initialGeometry);
    setRevealProgress(0.82);
    m_opacityEffect->setOpacity(0.0);
    show();
    raise();

    m_geometryAnimation->setDuration(m_motionDuration);
    m_geometryAnimation->setStartValue(initialGeometry);
    m_geometryAnimation->setEndValue(m_targetGeometry);
    m_opacityAnimation->setDuration(m_motionDuration);
    m_opacityAnimation->setStartValue(0.0);
    m_opacityAnimation->setEndValue(qreal(m_opacity) / 100.0);
    m_revealAnimation->setDuration(m_motionDuration);
    m_revealAnimation->setStartValue(0.82);
    m_revealAnimation->setEndValue(1.0);

    m_geometryAnimation->start();
    m_opacityAnimation->start();
    m_revealAnimation->start();
}

void QuickToolWheel::hideAnimated()
{
    if (isHidden() || m_hiding)
        return;
    m_hiding = true;

    for (QPropertyAnimation *animation : {m_opacityAnimation, m_geometryAnimation,
                                          m_revealAnimation})
        animation->stop();

    const QRect current = geometry();
    const QSize targetSize(qRound(current.width() * 0.84),
                           qRound(current.height() * 0.84));
    const QRect collapsed(
        current.center() - QPoint(targetSize.width() / 2, targetSize.height() / 2),
        targetSize);

    m_geometryAnimation->setDuration(qMax(90, m_motionDuration * 2 / 3));
    m_geometryAnimation->setStartValue(current);
    m_geometryAnimation->setEndValue(collapsed);
    m_opacityAnimation->setDuration(qMax(90, m_motionDuration * 2 / 3));
    m_opacityAnimation->setStartValue(m_opacityEffect->opacity());
    m_opacityAnimation->setEndValue(0.0);
    m_revealAnimation->setDuration(qMax(90, m_motionDuration * 2 / 3));
    m_revealAnimation->setStartValue(m_revealProgress);
    m_revealAnimation->setEndValue(0.84);

    m_geometryAnimation->start();
    m_opacityAnimation->start();
    m_revealAnimation->start();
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
    const QPoint visualCenter = mapToGlobal(rect().center());
    const QPoint gestureOrigin = m_hasSelectionOrigin
        ? m_selectionOrigin : visualCenter;
    const QPoint gestureDelta = globalPosition - gestureOrigin;
    const qreal gestureDistance = std::hypot(
        qreal(gestureDelta.x()), qreal(gestureDelta.y()));

    // A roda pode ser deslocada para caber no monitor. A zona neutra continua
    // ligada ao ponto onde a tecla foi pressionada, mas os setores seguem o
    // centro visual da roda para que o destaque corresponda ao cursor.
    const QPoint visualDelta = globalPosition - visualCenter;
    const qreal visualDistance = std::hypot(
        qreal(visualDelta.x()), qreal(visualDelta.y()));
    int next = -1;

    if (gestureDistance >= qreal(m_deadZone)
        && visualDistance <= qreal(m_diameter) * 0.57
        && visualDistance > 0.0) {
        const qreal angle = qRadiansToDegrees(
            std::atan2(qreal(visualDelta.y()), qreal(visualDelta.x())));
        int slot = qRound((angle + 90.0 - qreal(m_rotationOffset)) / 60.0);
        slot = (slot % 6 + 6) % 6;
        next = slot;
    }

    if (next != m_selectedIndex) {
        m_selectedIndex = next;
        m_selectionAnimation->stop();
        m_selectionAnimation->setDuration(130);
        m_selectionAnimation->setStartValue(0.0);
        m_selectionAnimation->setEndValue(1.0);
        m_selectionAnimation->start();
        update();
    }
}

void QuickToolWheel::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);

    QPainter painter(this);
    const qreal drawingScale = qreal(m_diameter) / 300.0 * m_revealProgress;
    painter.translate(width() / 2.0, height() / 2.0);
    painter.scale(drawingScale, drawingScale);
    painter.translate(-150.0, -150.0);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::TextAntialiasing, true);

    const QPointF center(150.0, 150.0);
    constexpr qreal outerRadius = 138.0;
    constexpr qreal itemRadius = 91.0;

    // Sombra e base translúcida.
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(0, 0, 0, 70));
    painter.drawEllipse(QRectF(13, 15, 274, 274));
    QColor baseSurface = m_visualStyle == 1 ? QColor(22, 21, 32, 255)
        : (m_visualStyle == 2 ? QColor(20, 19, 30, 150) : QColor(31, 30, 46, 246));
    painter.setBrush(baseSurface);
    painter.setPen(QPen(QColor(128, 120, 180,
        m_visualStyle == 2 ? 95 : 210), m_visualStyle == 2 ? 0.8 : 1.2));
    painter.drawEllipse(QRectF(center.x() - outerRadius, center.y() - outerRadius,
                               outerRadius * 2, outerRadius * 2));

    // Realce do setor sob o cursor.
    if (m_selectedIndex >= 0 && m_selectedIndex < 6) {
        QPainterPath selected;
        selected.moveTo(center);
        const qreal start = -120.0 + qreal(m_selectedIndex) * 60.0 + qreal(m_rotationOffset);
        for (int step = 0; step <= 24; ++step) {
            const qreal angle = qDegreesToRadians(start + qreal(step) * 2.5);
            selected.lineTo(center.x() + outerRadius * qCos(angle),
                            center.y() + outerRadius * qSin(angle));
        }
        selected.closeSubpath();
        QColor selectedFill = m_accentColor;
        selectedFill.setAlpha(qRound((m_visualStyle == 2 ? 90 : 180)
                                     * m_selectionProgress));
        painter.fillPath(selected, selectedFill);
        QColor selectedOutline = m_accentColor.lighter(145);
        selectedOutline.setAlpha(qRound(220 * m_selectionProgress));
        painter.setPen(QPen(selectedOutline, 1.4));
        painter.drawPath(selected);
    }

    // Divisórias dos seis setores.
    if (m_showDividers && m_visualStyle != 2) {
        painter.setPen(QPen(QColor(110, 103, 155,
            m_visualStyle == 1 ? 180 : 125), 1.0));
        for (int index = 0; index < 6; ++index) {
            const qreal angle = qDegreesToRadians(
                -120.0 + qreal(index) * 60.0 + qreal(m_rotationOffset));
            painter.drawLine(center,
                QPointF(center.x() + outerRadius * qCos(angle),
                        center.y() + outerRadius * qSin(angle)));
        }
    }

    // Quando a roda precisa se deslocar para caber no monitor, mostra a
    // origem real do cursor e uma ligação discreta até o centro visual.
    const QPoint localOrigin = mapFromGlobal(m_selectionOrigin);
    const QPointF originInDesign(
        qreal(localOrigin.x()) * 300.0 / qreal(m_diameter),
        qreal(localOrigin.y()) * 300.0 / qreal(m_diameter));
    if (m_hasSelectionOrigin && QLineF(originInDesign, center).length() > 18.0) {
        painter.setPen(QPen(m_accentColor, 1.3, Qt::DashLine));
        painter.drawLine(originInDesign, center);
        painter.setPen(QPen(m_accentColor.lighter(150), 1.5));
        painter.setBrush(QColor(m_accentColor.red(), m_accentColor.green(),
                                m_accentColor.blue(), 60));
        painter.drawEllipse(originInDesign, 7.0, 7.0);
        painter.setBrush(m_accentColor);
        painter.drawEllipse(originInDesign, 2.3, 2.3);
    }

    // Anel central de orientação.
    painter.setPen(QPen(QColor(124, 108, 242, 190), 1.0));
    painter.setBrush(m_visualStyle == 1 ? QColor(20, 19, 28, 250)
                                        : QColor(37, 36, 54, 245));
    painter.drawEllipse(QRectF(center.x() - 39, center.y() - 39, 78, 78));

    QFont centerFont = painter.font();
    centerFont.setBold(true);
    centerFont.setPixelSize(9);
    painter.setFont(centerFont);
    painter.setPen(QColor(207, 216, 229));
    QString centerTitle = tr("RODA RÁPIDA");
    if (m_selectedIndex >= 0)
        centerTitle = m_entries[size_t(m_selectedIndex)].label.toUpper();
    painter.drawText(QRectF(center.x() - 34, center.y() - 21, 68, 18),
                     Qt::AlignCenter, centerTitle.left(14));
    if (m_showCenterHint) {
        centerFont.setBold(false);
        centerFont.setPixelSize(8);
        painter.setFont(centerFont);
        painter.setPen(QColor(145, 159, 180));
        painter.drawText(QRectF(center.x() - 34, center.y() - 3, 68, 27),
                         Qt::AlignCenter | Qt::TextWordWrap,
                         m_selectedIndex >= 0 ? tr("solte para\nativar")
                                              : tr("mova para\nselecionar"));
    }

    // Ícones e nomes ficam sempre na mesma posição, independente da ferramenta.
    for (int index = 0; index < 6; ++index) {
        const Entry &entry = m_entries[size_t(index)];
        const qreal angle = qDegreesToRadians(-90.0 + qreal(index) * 60.0 + qreal(m_rotationOffset));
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

    painter.setPen(QPen(QColor(157, 144, 255, 170), 1.0));
    painter.setBrush(Qt::NoBrush);
    painter.drawEllipse(QRectF(center.x() - outerRadius, center.y() - outerRadius,
                               outerRadius * 2, outerRadius * 2));
}
