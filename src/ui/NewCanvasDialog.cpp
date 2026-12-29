#include "ui/NewCanvasDialog.h"

#include "core/Document.h"
#include "core/Manga.h"
#include "ui/AnimatedToolButton.h"

#include <QButtonGroup>
#include <QGuiApplication>
#include <QScreen>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QPainter>
#include <QPaintEvent>
#include <QPropertyAnimation>
#include <QSettings>
#include <QShowEvent>
#include <QSpinBox>
#include <QToolButton>
#include <QTabWidget>
#include <QVBoxLayout>

namespace {
QLabel *sectionLabel(const QString &text, QWidget *parent)
{
    auto *label = new QLabel(text, parent);
    label->setObjectName(QStringLiteral("librarySectionLabel"));
    return label;
}

// Linha do painel "Nova": desenho do formato, nome e medida numa só faixa.
class PanelRow final : public QToolButton
{
public:
    PanelRow(const QString &name, const QString &detail, const QSize &shape, QWidget *parent)
        : QToolButton(parent), m_name(name), m_detail(detail), m_shape(shape)
    {
        setText(detail.isEmpty() ? name : name + QLatin1Char('\n') + detail);
        setAccessibleName(text());
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        setFixedHeight(46);
        setCursor(Qt::PointingHandCursor);
        setAttribute(Qt::WA_Hover);
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const QRectF surface = QRectF(rect()).adjusted(1, 1, -1, -1);
        const bool hover = underMouse() || hasFocus();
        painter.setPen(QPen(isChecked() ? QColor(115, 184, 255) : QColor(72, 75, 83),
                            isChecked() ? 2 : 1));
        painter.setBrush(isChecked() ? QColor(36, 61, 86)
                                     : (hover ? QColor(61, 71, 82) : QColor(48, 50, 56)));
        painter.drawRoundedRect(surface, 11, 11);

        // Ícone: a silhueta do formato, ou o sinal de pasta / foto.
        const QRectF box(12, (height() - 26) / 2.0, 26, 26);
        painter.setPen(QPen(QColor(168, 212, 255), 1.8));
        painter.setBrush(QColor(76, 159, 255, 50));
        if (m_shape.isEmpty() && objectName() == QStringLiteral("newCanvasImport")) {
            painter.drawRoundedRect(box.adjusted(1, 3, -1, -3), 3, 3);
            painter.drawPolyline(QPolygonF({box.bottomLeft() + QPointF(4, -6),
                box.topLeft() + QPointF(10, 13), box.topLeft() + QPointF(14, 17),
                box.topLeft() + QPointF(18, 12), box.bottomRight() + QPointF(-4, -6)}));
        } else if (m_shape.isEmpty()) {
            painter.drawRoundedRect(box.adjusted(1, 5, -1, -3), 3, 3);
            painter.drawLine(box.topLeft() + QPointF(3, 3), box.topLeft() + QPointF(11, 3));
        } else {
            const QSizeF size = QSizeF(m_shape).scaled(box.size(), Qt::KeepAspectRatio);
            painter.drawRoundedRect(QRectF(box.center().x() - size.width() / 2,
                                           box.center().y() - size.height() / 2,
                                           size.width(), size.height()), 3, 3);
        }

        painter.setPen(QColor(236, 235, 245));
        QFont font = painter.font();
        font.setBold(true);
        painter.setFont(font);
        painter.drawText(rect().adjusted(50, 0, -12, 0), Qt::AlignVCenter | Qt::AlignLeft, m_name);
        if (!m_detail.isEmpty()) {
            font.setBold(false);
            painter.setFont(font);
            painter.setPen(QColor(196, 192, 224));
            painter.drawText(rect().adjusted(50, 0, -14, 0),
                             Qt::AlignVCenter | Qt::AlignRight, m_detail);
        }
    }

private:
    QString m_name;
    QString m_detail;
    QSize m_shape;
};

class CanvasPreviewWidget final : public QWidget
{
public:
    explicit CanvasPreviewWidget(QWidget *parent = nullptr)
        : QWidget(parent)
    {
        setObjectName(QStringLiteral("newCanvasPreview"));
        setMinimumSize(200, 150);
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
        painter.fillRect(rect(), QColor("#303238"));
        painter.setPen(QPen(QColor("#484b53"), 1));
        painter.setBrush(QColor("#27292d"));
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
            painter.setPen(QPen(QColor("#9297a1"), 1));
            painter.setBrush(Qt::NoBrush);
            painter.drawRect(canvasRect);
            painter.restore();
        } else {
            painter.fillRect(canvasRect, m_background);
            painter.setPen(QPen(QColor("#ffffff"), 1));
            painter.setBrush(Qt::NoBrush);
            painter.drawRect(canvasRect);
        }

        painter.setPen(QColor("#c4c0e0"));
        painter.drawText(QRectF(8, height() - 26, width() - 16, 18),
                         Qt::AlignCenter,
                         QStringLiteral("%1 × %2 px").arg(m_size.width()).arg(m_size.height()));
    }

private:
    QSize m_size{1920, 1080};
    QColor m_background{Qt::white};
};
}

namespace {
int availableHeight()
{
    const QScreen *screen = QGuiApplication::primaryScreen();
    return screen ? screen->availableGeometry().height() - 120 : 640;
}
}

NewCanvasDialog::NewCanvasDialog(QWidget *parent) : QDialog(parent)
{
    setObjectName(QStringLiteral("newCanvasDialog"));
    setWindowTitle(tr("Nova"));
    setModal(true);
    resize(900, qMin(720, availableHeight()));
    setMinimumWidth(680);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(22, 18, 22, 18);
    root->setSpacing(12);

    auto *titleRow = new QHBoxLayout;
    auto *heading = new QLabel(tr("Nova"), this);
    heading->setObjectName(QStringLiteral("dialogHeading"));
    titleRow->addWidget(heading);
    titleRow->addStretch();
    auto *close = new QToolButton(this);
    close->setObjectName(QStringLiteral("newCanvasClose"));
    close->setText(QStringLiteral("✕"));
    close->setToolTip(tr("Fechar (Esc)"));
    close->setAccessibleName(tr("Fechar"));
    connect(close, &QToolButton::clicked, this, &QDialog::reject);
    titleRow->addWidget(close);
    root->addLayout(titleRow);

    // Categorias separadas tornam a escolha inicial mais curta e previsível.
    auto *columns = new QHBoxLayout;
    columns->setSpacing(18);
    auto *presetColumn = new QWidget(this);
    auto *list = new QVBoxLayout(presetColumn);
    list->setObjectName(QStringLiteral("newCanvasList"));
    list->setContentsMargins(0, 0, 0, 0);
    list->setSpacing(8);
    auto *categoryTabs = new QTabWidget(presetColumn);
    categoryTabs->setObjectName(QStringLiteral("newCanvasCategories"));
    categoryTabs->setDocumentMode(true);
    categoryTabs->setMovable(false);
    categoryTabs->setElideMode(Qt::ElideNone);

    const auto addPresetCategory = [this, categoryTabs](const QString &name,
                                                        const QString &description,
                                                        const QString &objectName) {
        auto *page = new QWidget(categoryTabs);
        page->setObjectName(objectName);
        auto *pageLayout = new QVBoxLayout(page);
        pageLayout->setContentsMargins(8, 10, 8, 8);
        pageLayout->setSpacing(8);
        auto *descriptionLabel = new QLabel(description, page);
        descriptionLabel->setObjectName(QStringLiteral("newCanvasCategoryDescription"));
        descriptionLabel->setWordWrap(true);
        pageLayout->addWidget(descriptionLabel);
        auto *scroll = new QScrollArea(categoryTabs);
        scroll->setObjectName(objectName + QStringLiteral("Scroll"));
        scroll->setWidgetResizable(true);
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        scroll->setWidget(page);
        categoryTabs->addTab(scroll, name);
        return pageLayout;
    };
    auto *illustrationList = addPresetCategory(
        tr("Ilustração"), tr("Tamanhos para desenho digital, estudos e artes finais."),
        QStringLiteral("newCanvasIllustrationPresets"));
    auto *animationList = addPresetCategory(
        tr("Animação"), tr("Escolha a proporção da cena. A taxa de quadros pode ser ajustada à direita."),
        QStringLiteral("newCanvasAnimationPresets"));
    auto *comicList = addPresetCategory(
        tr("Quadrinhos"), tr("Páginas e manuscritos preparados para quadrinhos e mangá."),
        QStringLiteral("newCanvasComicPresets"));
    auto *printList = addPresetCategory(
        tr("Impressão"), tr("Formatos de papel e páginas para impressão."),
        QStringLiteral("newCanvasPrintPresets"));
    list->addWidget(categoryTabs, 1);
    columns->addWidget(presetColumn, 3);

    auto *side = new QVBoxLayout;
    side->setSpacing(10);
    columns->addLayout(side, 2);
    root->addLayout(columns);

    auto *group = new QButtonGroup(this);
    group->setExclusive(true);

    auto addPreset = [&](QVBoxLayout *target, const QString &name,
                         const QString &dimensions, int width, int height,
                         bool selected = false, bool extra = false,
                         Kind kind = Kind::Illustration) {
        auto *button = new PanelRow(name, QStringLiteral("%1 × %2%3").arg(width).arg(height)
            .arg(dimensions == QStringLiteral("custom") ? QStringLiteral("  ✎") : QString()),
            QSize(width, height), this);
        button->setObjectName(extra ? QStringLiteral("canvasExtraPreset")
            : kind != Kind::Illustration ? QStringLiteral("canvasKindPreset")
                                         : QStringLiteral("canvasPresetCard"));
        button->setCheckable(true);
        button->setProperty("presetDimensions", dimensions);
        button->setProperty("presetWidth", width);
        button->setProperty("presetHeight", height);
        button->setProperty("presetKind", int(kind));
        group->addButton(button);
        target->addWidget(button);
        const int categoryIndex = target == illustrationList ? 0
            : target == animationList ? 1 : target == comicList ? 2 : 3;
        connect(button, &QToolButton::clicked, this,
                [this, width, height, kind, categoryTabs, categoryIndex] {
            m_width->setValue(width);
            m_height->setValue(height);
            categoryTabs->setCurrentIndex(categoryIndex);
            setKind(kind);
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
    addPreset(illustrationList, tr("Personalizado"), QStringLiteral("custom"),
              custom.width(), custom.height(), true);
    addPreset(illustrationList, tr("HD (qualidade)"), QStringLiteral("qhd"), 2560, 1440);
    addPreset(illustrationList, tr("1 : 1 (2K)"), QStringLiteral("square"), 2048, 2048);
    addPreset(illustrationList, tr("4 : 3"), QStringLiteral("classic"), 2048, 1536, false, true);
    addPreset(illustrationList, tr("Vertical 9 : 16"), QStringLiteral("story"), 1440, 2560, false, true);

    addPreset(animationList, tr("Animação 1 : 1"), QStringLiteral("anim-square"),
              1080, 1080, false, false, Kind::Animation);
    addPreset(animationList, tr("Animação 16 : 9"), QStringLiteral("anim-wide"),
              1920, 1080, false, false, Kind::Animation);
    addPreset(animationList, tr("Animação 9 : 16"), QStringLiteral("anim-tall"),
              1080, 1920, false, false, Kind::Animation);

    addPreset(comicList, tr("Manuscrito de mangá"), QStringLiteral("manuscript"),
              Manga::canvasSize(Manga::Manuscript()).width(),
              Manga::canvasSize(Manga::Manuscript()).height(),
              false, false, Kind::Manuscript);
    addPreset(printList, tr("A4 (retrato)"), QStringLiteral("a4"), 2480, 3508);
    illustrationList->addStretch();
    animationList->addStretch();
    comicList->addStretch();
    printList->addStretch();

    side->addWidget(sectionLabel(tr("DIMENSÕES E FUNDO"), this));
    auto *form = new QFormLayout;
    form->setHorizontalSpacing(10);
    form->setRowWrapPolicy(QFormLayout::WrapAllRows);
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
    m_fps = new QSpinBox(this);
    m_fps->setObjectName(QStringLiteral("newCanvasFps"));
    m_fps->setRange(1, 30);
    m_fps->setValue(12);
    m_fps->setSuffix(tr(" quadros/s"));
    m_fps->setMinimumHeight(34);
    form->addRow(tr("Velocidade"), m_fps);
    m_fpsRow = m_fps;
    m_fps->setVisible(false);
    if (auto *label = form->labelForField(m_fps))
        label->setVisible(false);
    connect(m_fps, qOverload<int>(&QSpinBox::valueChanged), this, [](int) {});

    auto *preview = new CanvasPreviewWidget(this);
    preview->setMaximumWidth(QWIDGETSIZE_MAX);
    side->addWidget(preview, 1);
    auto *sizeSummary = new QLabel(this);
    sizeSummary->setObjectName(QStringLiteral("newCanvasPixelCount"));
    sizeSummary->setAlignment(Qt::AlignCenter);
    side->addWidget(sizeSummary);
    side->addLayout(form);

    const auto updatePreview = [this, preview, sizeSummary] {
        preview->setCanvasSpec(canvasSize(), backgroundColor());
        const quint64 pixels = static_cast<quint64>(m_width->value())
            * static_cast<quint64>(m_height->value());
        sizeSummary->setText(tr("%1 × %2 px  ·  %3 MP")
            .arg(m_width->value()).arg(m_height->value())
            .arg(QString::number(pixels / 1000000.0, 'f', 2)));
        sizeSummary->setProperty("pixelCount", QVariant::fromValue<qulonglong>(pixels));
    };
    updatePreview();
    connect(m_width, qOverload<int>(&QSpinBox::valueChanged),
            this, [updatePreview](int) { updatePreview(); });
    connect(m_height, qOverload<int>(&QSpinBox::valueChanged),
            this, [updatePreview](int) { updatePreview(); });
    connect(m_background, qOverload<int>(&QComboBox::currentIndexChanged),
            this, [updatePreview](int) { updatePreview(); });

    const auto updatePresetSelection = [this, group, categoryTabs] {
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
                categoryTabs->setCurrentIndex(0);
                setKind(Kind::Illustration); // medida própria: volta a ser ilustração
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
    side->addWidget(hint);

    auto *buttons = new QDialogButtonBox(
        QDialogButtonBox::Cancel | QDialogButtonBox::Ok, this);
    buttons->button(QDialogButtonBox::Ok)->setObjectName(QStringLiteral("newCanvasCreate"));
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
    root->addWidget(buttons);
}

void NewCanvasDialog::addLibraryActions()
{
    auto *list = findChild<QVBoxLayout *>(QStringLiteral("newCanvasList"));
    if (!list || findChild<QWidget *>(QStringLiteral("newCanvasFolder")))
        return;
    int position = 0;
    const auto addAction = [this, list, &position](const QString &text, const QString &name,
                                                   LibraryAction action) {
        auto *button = new PanelRow(text, QString(), QSize(), this);
        button->setObjectName(name);
        connect(button, &QToolButton::clicked, this, [this, action] {
            m_libraryAction = action;
            accept();
        });
        list->insertWidget(position++, button);
    };
    addAction(tr("Pasta"), QStringLiteral("newCanvasFolder"), LibraryAction::NewFolder);
    addAction(tr("Importar foto"), QStringLiteral("newCanvasImport"), LibraryAction::ImportPhoto);
}

QSize NewCanvasDialog::canvasSize() const
{
    return QSize(m_width->value(), m_height->value());
}

void NewCanvasDialog::setKind(Kind kind)
{
    m_kind = kind;
    if (m_fpsRow) {
        m_fpsRow->setVisible(kind == Kind::Animation);
        if (auto *form = findChild<QFormLayout *>())
            if (auto *label = form->labelForField(m_fpsRow))
                label->setVisible(kind == Kind::Animation);
    }
    if (auto *ok = findChild<QPushButton *>(QStringLiteral("newCanvasCreate"))) {
        ok->setText(kind == Kind::Animation ? tr("Criar animação")
            : kind == Kind::Manuscript ? tr("Criar manuscrito") : tr("Criar ilustração"));
        ok->setProperty("label", ok->text());
    }
}

int NewCanvasDialog::framesPerSecond() const
{
    return m_fps->value();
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
