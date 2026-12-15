#pragma once

#include <QIcon>
#include <QColor>
#include <QPoint>
#include <QString>
#include <QWidget>
#include <QRect>

#include <array>

class QPaintEvent;
class QGraphicsOpacityEffect;
class QPropertyAnimation;

class QuickToolWheel final : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(qreal revealProgress READ revealProgress WRITE setRevealProgress)
    Q_PROPERTY(qreal selectionProgress READ selectionProgress WRITE setSelectionProgress)
public:
    struct Entry {
        int toolId = -1;
        QIcon icon;
        QString label;
    };

    explicit QuickToolWheel(QWidget *parent = nullptr, bool popupWindow = true);
    ~QuickToolWheel() override;

    void setEntries(const std::array<Entry, 6> &entries);
    void setAppearance(int diameter, int opacity, int deadZone, bool showLabels);
    void setAdvancedAppearance(int rotationOffset, int visualStyle,
                               bool showDividers, bool showCenterHint,
                               int motionDuration);
    void showAnimated(const QPoint &globalOrigin);
    void hideAnimated();
    qreal revealProgress() const { return m_revealProgress; }
    void setRevealProgress(qreal value);
    qreal selectionProgress() const { return m_selectionProgress; }
    void setSelectionProgress(qreal value);
    void setAccentColor(const QColor &color);
    int diameter() const { return m_diameter; }
    int opacity() const { return m_opacity; }
    int deadZone() const { return m_deadZone; }
    bool labelsVisible() const { return m_showLabels; }
    int rotationOffset() const { return m_rotationOffset; }
    int visualStyle() const { return m_visualStyle; }
    bool dividersVisible() const { return m_showDividers; }
    bool centerHintVisible() const { return m_showCenterHint; }
    int motionDuration() const { return m_motionDuration; }
    const std::array<Entry, 6> &entries() const { return m_entries; }
    void setSelectionOrigin(const QPoint &globalPosition);
    void updateSelection(const QPoint &globalPosition);

    int selectedIndex() const { return m_selectedIndex; }
    int selectedToolId() const;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    std::array<Entry, 6> m_entries;
    int m_selectedIndex = -1;
    QPoint m_selectionOrigin;
    bool m_hasSelectionOrigin = false;
    int m_diameter = 300;
    int m_opacity = 94;
    int m_deadZone = 34;
    bool m_showLabels = true;
    QColor m_accentColor = QColor(124, 108, 242);
    int m_rotationOffset = 0;
    int m_visualStyle = 0;
    bool m_showDividers = true;
    bool m_showCenterHint = true;
    int m_motionDuration = 180;
    qreal m_revealProgress = 1.0;
    qreal m_selectionProgress = 1.0;
    bool m_hiding = false;
    QGraphicsOpacityEffect *m_opacityEffect = nullptr;
    QPropertyAnimation *m_opacityAnimation = nullptr;
    QPropertyAnimation *m_geometryAnimation = nullptr;
    QPropertyAnimation *m_revealAnimation = nullptr;
    QPropertyAnimation *m_selectionAnimation = nullptr;
    QRect m_targetGeometry;
};
