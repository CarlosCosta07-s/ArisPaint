#include "ui/ViewOptionsPopup.h"

#include <QCheckBox>
#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSignalBlocker>
#include <QVBoxLayout>

ViewOptionsPopup::ViewOptionsPopup(QWidget *parent) : QFrame(parent, Qt::Popup)
{
    setObjectName(QStringLiteral("viewOptionsPopup"));
    setFrameShape(QFrame::StyledPanel);
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(14, 12, 14, 14);
    root->setSpacing(10);
    auto *title = new QLabel(tr("Exibição"));
    title->setObjectName(QStringLiteral("dialogHeading"));
    root->addWidget(title);

    auto *referenceRow = new QHBoxLayout;
    m_reference = new QCheckBox(tr("Janela de referência"));
    m_reference->setObjectName(QStringLiteral("viewReferenceCheck"));
    auto *referenceSettings = new QPushButton(tr("Abrir painel…"));
    referenceSettings->setObjectName(QStringLiteral("viewReferenceSettings"));
    referenceRow->addWidget(m_reference, 1);
    referenceRow->addWidget(referenceSettings);
    root->addLayout(referenceRow);

    auto *gridRow = new QHBoxLayout;
    m_grid = new QCheckBox(tr("Grade"));
    m_grid->setObjectName(QStringLiteral("viewGridCheck"));
    m_spacing = new QComboBox;
    m_spacing->setObjectName(QStringLiteral("viewGridSpacing"));
    for (int spacing : {1, 2, 4, 8, 16, 32, 64})
        m_spacing->addItem(tr("%1 px").arg(spacing), spacing);
    gridRow->addWidget(m_grid, 1);
    gridRow->addWidget(m_spacing);
    root->addLayout(gridRow);

    m_guides = new QCheckBox(tr("Guias do manuscrito"));
    m_guides->setObjectName(QStringLiteral("viewGuidesCheck"));
    root->addWidget(m_guides);

    root->addWidget(new QLabel(tr("Mostrar ao ampliar")));
    auto *zoomRow = new QHBoxLayout;
    zoomRow->setSpacing(0);
    const QString names[3] = {tr("Automático"), tr("Suavizar"), tr("Pixelado")};
    for (int i = 0; i < 3; ++i) {
        m_zoom[i] = new QPushButton(names[i]);
        m_zoom[i]->setObjectName(QStringLiteral("viewZoomMode%1").arg(i));
        m_zoom[i]->setCheckable(true);
        m_zoom[i]->setAutoExclusive(true);
        zoomRow->addWidget(m_zoom[i], 1);
        connect(m_zoom[i], &QPushButton::clicked, this, [this, i] { emit zoomModeChanged(i); });
    }
    root->addLayout(zoomRow);

    connect(m_reference, &QCheckBox::toggled, this, &ViewOptionsPopup::referenceToggled);
    connect(referenceSettings, &QPushButton::clicked, this, [this] {
        close();
        emit referenceSettingsRequested();
    });
    connect(m_grid, &QCheckBox::toggled, this, &ViewOptionsPopup::gridToggled);
    connect(m_spacing, &QComboBox::activated, this, [this](int index) {
        emit gridSpacingChanged(m_spacing->itemData(index).toInt());
    });
    connect(m_guides, &QCheckBox::toggled, this, &ViewOptionsPopup::guidesToggled);
}

void ViewOptionsPopup::setState(bool referenceShown, bool referenceAvailable, bool gridShown,
                                int gridSpacing, bool guidesShown, bool guidesAvailable, Zoom zoom)
{
    const QSignalBlocker a(m_reference), b(m_grid), c(m_spacing), d(m_guides);
    m_reference->setChecked(referenceShown);
    m_reference->setEnabled(referenceAvailable);
    m_grid->setChecked(gridShown);
    const int index = m_spacing->findData(gridSpacing);
    m_spacing->setCurrentIndex(index < 0 ? 4 : index);
    m_guides->setChecked(guidesShown);
    m_guides->setEnabled(guidesAvailable);
    for (int i = 0; i < 3; ++i)
        m_zoom[i]->setChecked(i == int(zoom));
}
