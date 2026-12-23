#pragma once

#include <QColor>
#include <QPainter>
#include <QList>
#include <QSet>
#include <QWidget>
#include <QtGlobal>

class QAction;
class Canvas;
class Document;
class QButtonGroup;
class QCheckBox;
class QComboBox;
class QLabel;
class QListWidget;
class QLineEdit;
class QSlider;
class QToolButton;

class LayerPanel : public QWidget {
    Q_OBJECT
public:
    LayerPanel(Document *doc, Canvas *canvas, QWidget *parent = nullptr);
    void toggleGroupCollapsed(quint32 id);
    void reorderItems(int sourceRow, int targetRow, bool dropAfter);
    void reorderItems(const QList<int> &sourceRows, int targetRow, bool dropAfter);

private:
    void refresh();
    void refreshProperties();
    void showMaskControls(bool isLayer, bool hasMask);
    bool backgroundIsPaper(QColor *color = nullptr) const;
    void applyBackground(int kind);
    void refreshBackground();
    void refreshSelectionRow();
    void refreshBatchSelectionStatus();
    void editLayerAdjustments();
    void editLayerEffects();
    void createGroupFromSelection();
    void moveSelectedLayer(int delta);
    void moveSelectedItemsToEdge(bool toTop);
    void moveSelectedItemsByStep(int delta);
    void captureSelectedItems(QSet<int> &layerIndices, QSet<quint32> &groupIds) const;
    void restoreSelectedItems(const QSet<int> &layerIndices,
                              const QSet<quint32> &groupIds);
    void setSelectedVisibility(bool visible);
    void setSelectedOpacity();
    void toggleSelectedLayerFlag(bool clipping);
    void toggleSelectedLock();
    void setSelectedLabelColor(const QColor &color);
    void setSelectedBlend(QPainter::CompositionMode blend);
    void toggleSelectedMasks();
    void duplicateSelectedItems();
    void removeSelectedItems();
    quint32 selectedGroupId() const;

    Document *m_doc;
    Canvas *m_canvas;
    QListWidget *m_list;
    QLineEdit *m_search = nullptr;
    QComboBox *m_stateFilter = nullptr;
    QComboBox *m_blend;
    QSlider *m_opacity;
    QCheckBox *m_clipping;
    QComboBox *m_clippingBaseSelector = nullptr;
    QCheckBox *m_alphaLock;
    QCheckBox *m_layerLocked = nullptr;
    QCheckBox *m_maskEnabled = nullptr;
    QCheckBox *m_editMask = nullptr;
    QToolButton *m_addMaskButton = nullptr;
    QAction *m_revealSelectionMaskAction = nullptr;
    QAction *m_hideSelectionMaskAction = nullptr;
    QToolButton *m_removeMaskButton = nullptr;
    QToolButton *m_invertMaskButton = nullptr;
    QToolButton *m_applyMaskButton = nullptr;
    QToolButton *m_soloButton = nullptr;
    QToolButton *m_layerAdjustmentsButton = nullptr;
    QToolButton *m_layerEffectsButton = nullptr;
    QButtonGroup *m_backgroundGroup = nullptr;
    QToolButton *m_selectionPreview = nullptr;
    QLabel *m_selectionStatus = nullptr;
    QLabel *m_batchSelectionStatus = nullptr;
    mutable qint64 m_paperKey = 0;
    mutable bool m_paperResult = false;
    mutable QColor m_paperColor;
    QSet<quint32> m_collapsedGroups;
    quint32 m_selectedGroupId = 0;
    bool m_refreshing = false;
};
