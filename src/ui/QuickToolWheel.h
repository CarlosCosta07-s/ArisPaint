#pragma once

#include <QIcon>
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
};
