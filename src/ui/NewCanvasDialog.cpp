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
#include <QPainter>
#include <QPaintEvent>
#include <QPropertyAnimation>
#include <QSettings>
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

class CanvasPreviewWidget final : public QWidget
{
public:
    explicit CanvasPreviewWidget(QWidget *parent = nullptr)
        : QWidget(parent)
    {
        setObjectName(QStringLiteral("newCanvasPreview"));
        setMinimumSize(168, 148);
        setMaximumWidth(220);
        setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);
        setToolTip(tr("Prévia proporcional da tela que será criada."));
        setCanvasSpec(QSize(1920, 1080), QColor(Qt::white));
    }

    void setCanvasSpec(const QSize &size, const QColor &background)
    {
        m_size = QSize(qMax(1, size.width()), qMax(1, size.height()));
        m_background = background;
        setProperty("previewWidth", m_size.width());
        setProperty("previewHeight", m_size.height());
        setProperty("previewAspectRatio",
                    double(m_size.width()) / double(m_size.height()));
        setProperty("previewBackground",
                    m_background.alpha() == 0
                        ? QStringLiteral("transparent") : m_background.name());
        update();
    }

protected:
    void paintEvent(QPaintEvent *event) override
    {
        Q_UNUSED(event);
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.fillRect(rect(), QColor("#292d37"));
        painter.setPen(QPen(QColor("#414957"), 1));
        painter.setBrush(QColor("#20232b"));
        painter.drawRoundedRect(rect().adjusted(1, 1, -1, -1), 9, 9);

        const QRectF available = QRectF(rect()).adjusted(14, 12, -14, -34);
        const qreal scale = qMin(available.width() / qreal(m_size.width()),
                                 available.height() / qreal(m_size.height()));
        const QSizeF canvasSize(m_size.width() * scale, m_size.height() * scale);
        const QRectF canvasRect(QPointF(available.center().x() - canvasSize.width() / 2.0,
                                        available.center().y() - canvasSize.height() / 2.0),
                                canvasSize);

        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(0, 0, 0, 55));
        painter.drawRoundedRect(canvasRect.translated(0, 3), 2, 2);

        if (m_background.alpha() == 0) {
            constexpr int tile = 8;
            painter.save();
            painter.setClipRect(canvasRect);
            for (int y = int(canvasRect.top()); y < int(canvasRect.bottom()); y += tile) {
                for (int x = int(canvasRect.left()); x < int(canvasRect.right()); x += tile) {
                    const int column = (x - int(canvasRect.left())) / tile;
                    const int row = (y - int(canvasRect.top())) / tile;
                    painter.fillRect(QRect(x, y, tile, tile),
                        ((column + row) % 2 == 0) ? QColor("#f0f1f3")
                                                  : QColor("#c7cbd2"));
                }
            }
            painter.setPen(QPen(QColor("#8e98a9"), 1));
            painter.setBrush(Qt::NoBrush);
            painter.drawRect(canvasRect);
            painter.restore();
        } else {
            painter.fillRect(canvasRect, m_background);
            painter.setPen(QPen(QColor("#ffffff"), 1));
            painter.setBrush(Qt::NoBrush);
            painter.drawRect(canvasRect);
        }

        painter.setPen(QColor("#c3cad5"));
        painter.drawText(QRectF(8, height() - 26, width() - 16, 18),
                         Qt::AlignCenter,
                         QStringLiteral("%1 × %2 px").arg(m_size.width()).arg(m_size.height()));
    }

private:
    QSize m_size{1920, 1080};
    QColor m_background{Qt::white};
};
}

NewCanvasDialog::NewCanvasDialog(QWidget *parent) : QDialog(parent)
{
    setObjectName(QStringLiteral("newCanvasDialog"));
    setWindowTitle(tr("Nova ilustração"));
    setModal(true);
    resize(720, 650);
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
        button->setProperty("presetWidth", width);
        button->setProperty("presetHeight", height);
        group->addButton(button);
        grid->addWidget(button, row, column);
        connect(button, &QToolButton::clicked, this, [this, width, height] {
            m_width->setValue(width);
            m_height->setValue(height);
        });
        if (selected)
            button->setChecked(true);
    };

    // "Personalizado" lembra a última medida própria usada.
    const QSettings settings(QSettings::defaultFormat(), QSettings::UserScope,
                             QStringLiteral("ArisPaint"), QStringLiteral("ArisPaint"));
    QSize custom = settings.value(QStringLiteral("newCanvas/customSize"),
                                  QSize(1920, 1080)).toSize();
    if (custom.width() < 1 || custom.height() < 1
        || custom.width() > Document::MaxSide || custom.height() > Document::MaxSide)
        custom = QSize(1920, 1080);
    addPreset(0, 0, tr("Personalizado"), QStringLiteral("custom"),
              custom.width(), custom.height(), true);
    addPreset(1, 0, tr("QHD · Paisagem"), QStringLiteral("qhd"), 2560, 1440);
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
    m_width->setValue(custom.width());
    m_height->setValue(custom.height());
    m_width->setObjectName(QStringLiteral("newCanvasWidth"));
    m_height->setObjectName(QStringLiteral("newCanvasHeight"));
    auto *dimensions = new QWidget(this);
    auto *dimensionLayout = new QHBoxLayout(dimensions);
    dimensionLayout->setContentsMargins(0, 0, 0, 0);
    dimensionLayout->setSpacing(10);
    dimensionLayout->addWidget(m_width);
    auto *swapButton = new AnimatedToolButton(dimensions);
    swapButton->setObjectName(QStringLiteral("newCanvasSwap"));
    swapButton->setText(QStringLiteral("⇄"));
    swapButton->setToolTip(tr("Girar a tela: trocar largura e altura"));
    swapButton->setAccessibleName(tr("Trocar largura e altura"));
    swapButton->setMinimumSize(40, 34);
    connect(swapButton, &QToolButton::clicked, this, [this] {
        const int width = m_width->value();
        m_width->setValue(m_height->value());
        m_height->setValue(width);
    });
    dimensionLayout->addWidget(swapButton);
    dimensionLayout->addWidget(m_height);
    form->addRow(tr("Largura × altura"), dimensions);

    m_background = new QComboBox(this);
    m_background->setObjectName(QStringLiteral("newCanvasBackground"));
    m_background->addItem(tr("Branco"), QColor(Qt::white));
    m_background->addItem(tr("Transparente"), QColor(Qt::transparent));
    m_background->addItem(tr("Preto"), QColor(Qt::black));
    m_background->setMinimumHeight(34);
    form->addRow(tr("Cor de fundo"), m_background);

    auto *settingsRow = new QHBoxLayout;
    settingsRow->setSpacing(18);
    settingsRow->addLayout(form, 1);
    auto *preview = new CanvasPreviewWidget(this);
    settingsRow->addWidget(preview);
    root->addLayout(settingsRow);

    preview->setCanvasSpec(canvasSize(), backgroundColor());

    const auto updatePreview = [this, preview] {
        preview->setCanvasSpec(canvasSize(), backgroundColor());
    };
    connect(m_width, qOverload<int>(&QSpinBox::valueChanged),
            this, [updatePreview](int) { updatePreview(); });
    connect(m_height, qOverload<int>(&QSpinBox::valueChanged),
            this, [updatePreview](int) { updatePreview(); });
    connect(m_background, qOverload<int>(&QComboBox::currentIndexChanged),
            this, [updatePreview](int) { updatePreview(); });

    const auto updatePresetSelection = [this, group] {
        const int width = m_width->value();
        const int height = m_height->value();
        for (QAbstractButton *button : group->buttons()) {
            if (button->property("presetWidth").toInt() == width
                && button->property("presetHeight").toInt() == height) {
                button->setChecked(true);
                return;
            }
        }
        for (QAbstractButton *button : group->buttons()) {
            if (button->property("presetDimensions").toString()
                == QStringLiteral("custom")) {
                button->setChecked(true);
                return;
            }
        }
    };
    connect(m_width, qOverload<int>(&QSpinBox::valueChanged),
            this, [updatePresetSelection](int) { updatePresetSelection(); });
    connect(m_height, qOverload<int>(&QSpinBox::valueChanged),
            this, [updatePresetSelection](int) { updatePresetSelection(); });

    auto *hint = new QLabel(tr("Limite desta versão: 32 milhões de pixels."), this);
    hint->setObjectName(QStringLiteral("dialogHint"));
    root->addWidget(hint);

    auto *buttons = new QDialogButtonBox(
        QDialogButtonBox::Cancel | QDialogButtonBox::Ok, this);
    buttons->button(QDialogButtonBox::Ok)->setText(tr("Criar ilustração"));
    // Sem isto o padrão de janelas troca o texto por "Aplicar".
    buttons->button(QDialogButtonBox::Ok)->setProperty("label", tr("Criar ilustração"));
    buttons->button(QDialogButtonBox::Ok)->setProperty("primary", true);
    buttons->button(QDialogButtonBox::Ok)->setMinimumHeight(38);
    buttons->button(QDialogButtonBox::Cancel)->setMinimumHeight(38);
    connect(buttons, &QDialogButtonBox::accepted, this, [this, group] {
        const quint64 pixels = static_cast<quint64>(m_width->value())
            * static_cast<quint64>(m_height->value());
        if (pixels > Document::MaxPixels) {
            QMessageBox::warning(this, tr("Tela muito grande"),
                tr("A combinação escolhida ultrapassa o limite de 32 milhões de pixels."));
            return;
        }
        if (group->checkedButton()
            && group->checkedButton()->property("presetDimensions").toString()
                   == QStringLiteral("custom")) {
            QSettings store(QSettings::defaultFormat(), QSettings::UserScope,
                            QStringLiteral("ArisPaint"), QStringLiteral("ArisPaint"));
            store.setValue(QStringLiteral("newCanvas/customSize"), canvasSize());
        }
        accept();
    });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    root->addStretch();
    root->addWidget(buttons);
}

void NewCanvasDialog::addLibraryActions()
{
    auto *layout = qobject_cast<QVBoxLayout *>(this->layout());
    if (!layout || findChild<QWidget *>(QStringLiteral("newCanvasFolder")))
        return;
    auto *row = new QHBoxLayout;
    row->setSpacing(10);
    const auto addAction = [this, row](const QString &text, const QString &name,
                                       LibraryAction action) {
        auto *button = new AnimatedToolButton(this);
        button->setObjectName(name);
        button->setText(text);
        button->setAccentColor(QColor("#477ccc"));
        button->setMinimumHeight(44);
        button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        connect(button, &QToolButton::clicked, this, [this, action] {
            m_libraryAction = action;
            accept();
        });
        row->addWidget(button);
    };
    addAction(tr("Nova pasta"), QStringLiteral("newCanvasFolder"), LibraryAction::NewFolder);
    addAction(tr("Importar foto"), QStringLiteral("newCanvasImport"), LibraryAction::ImportPhoto);
    // Logo abaixo do título e do subtítulo.
    layout->insertLayout(2, row);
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
