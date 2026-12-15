#pragma once

#include <QColor>
#include <QPropertyAnimation>
#include <QToolButton>

class QEvent;
class QPaintEvent;

class AnimatedToolButton final : public QToolButton
{
    Q_OBJECT
    Q_PROPERTY(qreal hoverProgress READ hoverProgress WRITE setHoverProgress)
    Q_PROPERTY(qreal pressProgress READ pressProgress WRITE setPressProgress)
    Q_PROPERTY(qreal activeProgress READ activeProgress WRITE setActiveProgress)

public:
    explicit AnimatedToolButton(QWidget *parent = nullptr);

    qreal hoverProgress() const { return m_hoverProgress; }
    void setHoverProgress(qreal value);
    qreal pressProgress() const { return m_pressProgress; }
    void setPressProgress(qreal value);
    qreal activeProgress() const { return m_activeProgress; }
    void setActiveProgress(qreal value);
    void setAccentColor(const QColor &color);
    void setPrimary(bool primary);
    void setMotionDuration(int milliseconds);

protected:
    bool event(QEvent *event) override;
    void paintEvent(QPaintEvent *event) override;

private:
    void animateProperty(QPropertyAnimation *animation, const QByteArray &property,
                         qreal current, qreal target);

    qreal m_hoverProgress = 0.0;
    qreal m_pressProgress = 0.0;
    qreal m_activeProgress = 0.0;
    QColor m_accentColor = QColor(124, 108, 242);
    bool m_primary = false;
    int m_motionDuration = 140;
    QPropertyAnimation *m_hoverAnimation = nullptr;
    QPropertyAnimation *m_pressAnimation = nullptr;
    QPropertyAnimation *m_activeAnimation = nullptr;
};
