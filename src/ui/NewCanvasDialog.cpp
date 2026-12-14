#include "ui/NewCanvasDialog.h"

#include "core/Document.h"
#include "ui/AnimatedToolButton.h"

#include <QButtonGroup>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QPropertyAnimation>
#include <QShowEvent>
#include <QSpinBox>
#include <QVBoxLayout>

namespace {
QLabel *sectionLabel(const QString &text, QWidget *parent)
{
    auto *label = new QLabel(text, parent);
    label->setObjectName(QStringLiteral("librarySectionLabel"));
    return label;
}
}

NewCanvasDialog::NewCanvasDialog(QWidget *parent) : QDialog(parent)
{
    setObjectName(QStringLiteral("newCanvasDialog"));
    setWindowTitle(tr("Nova ilustração"));
    setModal(true);
    resize(690, 540);
    setMinimumWidth(620);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(26, 24, 26, 22);
    root->setSpacing(16);

    auto *heading = new QLabel(tr("Comece uma nova ilustração"), this);
    heading->setObjectName(QStringLiteral("dialogHeading"));
    root->addWidget(heading);
    auto *subheading = new QLabel(
        tr("Escolha um formato pronto ou defina as dimensões da sua tela."), this);
    subheading->setObjectName(QStringLiteral("dialogSubheading"));
    root->addWidget(subheading);

    root->addWidget(sectionLabel(tr("FORMATOS SUGERIDOS"), this));
    auto *grid = new QGridLayout;
    grid->setHorizontalSpacing(10);
    grid->setVerticalSpacing(10);
    auto *group = new QButtonGroup(this);
    group->setExclusive(true);

    auto addPreset = [&](int column, int row, const QString &name,
                         const QString &dimensions, int width, int height,
                         bool selected = false) {
        auto *button = new AnimatedToolButton(this);
        button->setToolButtonStyle(Qt::ToolButtonTextOnly);
        button->setText(QStringLiteral("%1\n%2 × %3 px").arg(name, QString::number(width),
                                                  QString::number(height)));
        button->setObjectName(QStringLiteral("canvasPresetCard"));
        button->setCheckable(true);
        button->setAutoRaise(false);
        button->setAccentColor(QColor("#477ccc"));
        button->setMinimumHeight(78);
        button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        button->setProperty("presetDimensions", dimensions);
        group->addButton(button);
        grid->addWidget(button, row, column);
        connect(button, &QToolButton::clicked, this, [this, width, height] {
            m_width->setValue(width);
            m_height->setValue(height);
        });
        if (selected)
            button->setChecked(true);
    };

    addPreset(0, 0, tr("Personalizado"), QStringLiteral("custom"), 1920, 1080, true);
    addPreset(1, 0, tr("HD · Paisagem"), QStringLiteral("hd"), 3208, 1440);
    addPreset(0, 1, tr("Quadrado · 2K"), QStringLiteral("square"), 2048, 2048);
    addPreset(1, 1, tr("A4 · Retrato"), QStringLiteral("a4"), 2480, 3508);
    root->addLayout(grid);

    root->addWidget(sectionLabel(tr("DIMENSÕES E FUNDO"), this));
    auto *form = new QFormLayout;
    form->setHorizontalSpacing(18);
    form->setVerticalSpacing(10);
    m_width = new QSpinBox(this);
    m_height = new QSpinBox(this);
    for (QSpinBox *spin : {m_width, m_height}) {
        spin->setRange(1, Document::MaxSide);
        spin->setSuffix(tr(" px"));
        spin->setMinimumHeight(34);
    }
    m_width->setValue(1920);
    m_height->setValue(1080);
    m_width->setObjectName(QStringLiteral("newCanvasWidth"));
    m_height->setObjectName(QStringLiteral("newCanvasHeight"));
    auto *dimensions = new QWidget(this);
    auto *dimensionLayout = new QHBoxLayout(dimensions);
    dimensionLayout->setContentsMargins(0, 0, 0, 0);
    dimensionLayout->setSpacing(10);
    dimensionLayout->addWidget(m_width);
    auto *separator = new QLabel("×", dimensions);
    separator->setObjectName(QStringLiteral("dimensionSeparator"));
    dimensionLayout->addWidget(separator);
    dimensionLayout->addWidget(m_height);
    form->addRow(tr("Largura × altura"), dimensions);

    m_background = new QComboBox(this);
    m_background->setObjectName(QStringLiteral("newCanvasBackground"));
    m_background->addItem(tr("Branco"), QColor(Qt::white));
    m_background->addItem(tr("Transparente"), QColor(Qt::transparent));
    m_background->addItem(tr("Preto"), QColor(Qt::black));
    m_background->setMinimumHeight(34);
    form->addRow(tr("Cor de fundo"), m_background);
    root->addLayout(form);

    auto *hint = new QLabel(tr("Limite desta versão: 32 milhões de pixels."), this);
    hint->setObjectName(QStringLiteral("dialogHint"));
    root->addWidget(hint);

    auto *buttons = new QDialogButtonBox(
        QDialogButtonBox::Cancel | QDialogButtonBox::Ok, this);
    buttons->button(QDialogButtonBox::Ok)->setText(tr("Criar ilustração"));
    buttons->button(QDialogButtonBox::Ok)->setProperty("primary", true);
    buttons->button(QDialogButtonBox::Ok)->setMinimumHeight(38);
    buttons->button(QDialogButtonBox::Cancel)->setMinimumHeight(38);
    connect(buttons, &QDialogButtonBox::accepted, this, [this] {
        const quint64 pixels = static_cast<quint64>(m_width->value())
            * static_cast<quint64>(m_height->value());
        if (pixels > Document::MaxPixels) {
            QMessageBox::warning(this, tr("Tela muito grande"),
                tr("A combinação escolhida ultrapassa o limite de 32 milhões de pixels."));
            return;
        }
        accept();
    });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    root->addStretch();
    root->addWidget(buttons);
}

QSize NewCanvasDialog::canvasSize() const
{
    return QSize(m_width->value(), m_height->value());
}

QColor NewCanvasDialog::backgroundColor() const
{
    return m_background->currentData().value<QColor>();
}

void NewCanvasDialog::showEvent(QShowEvent *event)
{
    QDialog::showEvent(event);
    setWindowOpacity(0.0);
    auto *fade = new QPropertyAnimation(this, "windowOpacity", this);
    fade->setDuration(160);
    fade->setStartValue(0.0);
    fade->setEndValue(1.0);
    fade->setEasingCurve(QEasingCurve::OutCubic);
    fade->start(QAbstractAnimation::DeleteWhenStopped);
}
