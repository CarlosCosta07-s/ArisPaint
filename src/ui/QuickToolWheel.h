#pragma once

#include <QIcon>
#include <QColor>
#include <QPoint>
#include <QString>
#include <QWidget>

#include <array>

class QPaintEvent;

class QuickToolWheel final : public QWidget
{
    Q_OBJECT
public:
    struct Entry {
        int toolId = -1;
        QIcon icon;
        QString label;
    };

    explicit QuickToolWheel(QWidget *parent = nullptr);

    void setEntries(const std::array<Entry, 6> &entries);
    void setAppearance(int diameter, int opacity, int deadZone, bool showLabels);
    void setAccentColor(const QColor &color);
    int diameter() const { return m_diameter; }
    int opacity() const { return m_opacity; }
    int deadZone() const { return m_deadZone; }
    bool labelsVisible() const { return m_showLabels; }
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
    QColor m_accentColor = QColor(54, 105, 174);
};
