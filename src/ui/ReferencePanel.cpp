#include "ui/ReferencePanel.h"

#include "ui/Canvas.h"

#include <QCheckBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPixmap>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSlider>
#include <QSizePolicy>
#include <QVBoxLayout>

namespace {
constexpr int MaxReferenceImages = 8;
constexpr quint64 MaxReferencePixels = 32ULL * 1024ULL * 1024ULL;

QPushButton *makeButton(const QString &text, const QString &name, const QString &tip)
{
    auto *button = new QPushButton(text);
    button->setObjectName(name);
    button->setToolTip(tip);
    button->setFocusPolicy(Qt::NoFocus);
    button->setMinimumHeight(30);
    return button;
}
}

ReferencePanel::ReferencePanel(Canvas *canvas, QWidget *parent)
    : QDialog(parent, Qt::Tool), m_canvas(canvas)
{
    setObjectName(QStringLiteral("referencePanel"));
    setWindowTitle(tr("Imagens de referência"));
    setModal(false);
    setMinimumSize(320, 410);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(12, 12, 12, 12);
    root->setSpacing(10);

    m_thumb = new QLabel;
    m_thumb->setObjectName(QStringLiteral("referenceThumbnail"));
    m_thumb->setAlignment(Qt::AlignCenter);
    m_thumb->setMinimumSize(276, 200);
    m_thumb->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    m_thumb->setCursor(Qt::CrossCursor);
    m_thumb->installEventFilter(this);
    root->addWidget(m_thumb, 1);

    m_hint = new QLabel;
    m_hint->setObjectName(QStringLiteral("referenceHint"));
    m_hint->setWordWrap(true);
    m_hint->setAlignment(Qt::AlignCenter);
    root->addWidget(m_hint);

    auto *sources = new QHBoxLayout;
    auto *open = makeButton(tr("Abrir…"), QStringLiteral("referenceOpenButton"),
                            tr("Adicionar uma imagem de referência do computador"));
    auto *paste = makeButton(tr("Colar"), QStringLiteral("referencePasteButton"),
                             tr("Adicionar a imagem da área de transferência"));
    auto *remove = makeButton(tr("Remover"), QStringLiteral("referenceRemoveButton"),
                              tr("Remover somente a referência selecionada"));
    sources->addWidget(open);
    sources->addWidget(paste);
    sources->addWidget(remove);
    root->addLayout(sources);
    connect(open, &QPushButton::clicked, this, &ReferencePanel::openRequested);
    connect(paste, &QPushButton::clicked, this, &ReferencePanel::pasteRequested);
    connect(remove, &QPushButton::clicked, this, &ReferencePanel::removeRequested);

    auto *navigation = new QHBoxLayout;
    m_previous = makeButton(QStringLiteral("◀"), QStringLiteral("referencePreviousButton"),
                            tr("Mostrar a imagem de referência anterior"));
    m_next = makeButton(QStringLiteral("▶"), QStringLiteral("referenceNextButton"),
                        tr("Mostrar a próxima imagem de referência"));
    m_referenceCounter = new QLabel;
    m_referenceCounter->setObjectName(QStringLiteral("referenceCounter"));
    m_referenceCounter->setAlignment(Qt::AlignCenter);
    m_referenceCounter->setMinimumWidth(110);
    navigation->addWidget(m_previous);
    navigation->addWidget(m_referenceCounter, 1);
    navigation->addWidget(m_next);
    root->addLayout(navigation);
    connect(m_previous, &QPushButton::clicked, this,
            [this] { selectReference(m_activeReference - 1); });
    connect(m_next, &QPushButton::clicked, this,
            [this] { selectReference(m_activeReference + 1); });

    auto *modeRow = new QHBoxLayout;
    m_modeButton = makeButton(tr("Ver tela"), QStringLiteral("referenceModeButton"),
                              tr("Alternar entre a referência e uma prévia da tela inteira"));
    m_resetButton = makeButton(tr("Restaurar posição"), QStringLiteral("referenceResetButton"),
                               tr("Restaurar escala, orientação e posição da referência selecionada"));
    modeRow->addWidget(m_modeButton);
    modeRow->addWidget(m_resetButton);
    root->addLayout(modeRow);
    connect(m_modeButton, &QPushButton::clicked, this, [this] {
        m_canvasMode = !m_canvasMode;
        refresh();
    });
    connect(m_resetButton, &QPushButton::clicked,
            this, &ReferencePanel::resetCurrentReference);

    m_controls = new QWidget;
    auto *grid = new QGridLayout(m_controls);
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setHorizontalSpacing(8);
    grid->setVerticalSpacing(8);
    m_visible = new QCheckBox(tr("Mostrar na tela"));
    m_visible->setObjectName(QStringLiteral("referenceVisibleCheck"));
    grid->addWidget(m_visible, 0, 0, 1, 3);

    auto slider = [&](int row, const QString &label, const QString &name,
                      int min, int max, QLabel **value) {
        grid->addWidget(new QLabel(label), row, 0);
        auto *control = new QSlider(Qt::Horizontal);
        control->setObjectName(name);
        control->setRange(min, max);
        grid->addWidget(control, row, 1);
        *value = new QLabel;
        (*value)->setMinimumWidth(40);
        (*value)->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        grid->addWidget(*value, row, 2);
        return control;
    };
    m_opacity = slider(1, tr("Opacidade"), QStringLiteral("referenceOpacitySlider"),
                       0, 100, &m_opacityValue);
    m_scale = slider(2, tr("Tamanho"), QStringLiteral("referenceScaleSlider"),
                     5, 800, &m_scaleValue);

    auto *tools = new QHBoxLayout;
    auto *move = makeButton(tr("Mover"), QStringLiteral("referenceMoveButton"),
                            tr("Ativar a ferramenta para arrastar a referência na tela (K)"));
    auto *center = makeButton(tr("Centralizar"), QStringLiteral("referenceCenterButton"),
                              tr("Centralizar a referência na tela"));
    auto *flip = makeButton(tr("Espelhar"), QStringLiteral("referenceFlipButton"),
                            tr("Inverter a imagem na horizontal"));
    tools->addWidget(move);
    tools->addWidget(center);
    tools->addWidget(flip);
    grid->addLayout(tools, 3, 0, 1, 3);
    root->addWidget(m_controls);

    connect(m_visible, &QCheckBox::toggled, this, [this](bool on) {
        m_canvas->setReferenceVisible(on);
        captureCurrentReference();
        emit referenceStateChanged(m_canvas->hasReferenceImage(),
                                   m_canvas->referenceVisible());
    });
    connect(m_opacity, &QSlider::valueChanged, this, [this](int value) {
        m_canvas->setReferenceOpacity(value / 100.0);
        m_opacityValue->setText(QStringLiteral("%1%").arg(value));
        captureCurrentReference();
    });
    connect(m_scale, &QSlider::valueChanged, this, [this](int value) {
        m_canvas->setReferenceScale(value / 100.0);
        m_scaleValue->setText(QStringLiteral("%1%").arg(value));
        captureCurrentReference();
    });
    connect(move, &QPushButton::clicked, this,
            [this] { m_canvas->setTool(Canvas::Tool::Reference); });
    connect(center, &QPushButton::clicked, this, [this] {
        m_canvas->centerReferenceImage();
        captureCurrentReference();
    });
    connect(flip, &QPushButton::clicked, this, [this] {
        m_canvas->flipReferenceImage();
        captureCurrentReference();
        updatePreview();
    });

    if (m_canvas->document()) {
        const auto updateCanvasPreview = [this] {
            if (m_canvasMode && isVisible())
                updatePreview();
        };
        connect(m_canvas->document(), &Document::pixelsChanged, this,
                [updateCanvasPreview](const QRect &) { updateCanvasPreview(); });
        connect(m_canvas->document(), &Document::layersChanged, this,
                updateCanvasPreview);
        connect(m_canvas->document(), &Document::replaced, this,
                updateCanvasPreview);
        connect(m_canvas->document(), &Document::pagesChanged, this,
                updateCanvasPreview);
    }

    refresh();
}

bool ReferencePanel::addReferenceImage(
    const QImage &image, const QString &name, QString *error)
{
    if (image.isNull()) {
        if (error)
            *error = tr("A imagem selecionada está vazia ou não pôde ser lida.");
        return false;
    }

    adoptCurrentReference();
    captureCurrentReference();

    if (m_references.size() >= MaxReferenceImages) {
        if (error)
            *error = tr("O painel aceita até %1 imagens de referência por vez.")
                         .arg(MaxReferenceImages);
        return false;
    }

    quint64 totalPixels = static_cast<quint64>(image.width())
        * static_cast<quint64>(image.height());
    for (const ReferenceEntry &entry : m_references) {
        totalPixels += static_cast<quint64>(entry.image.width())
            * static_cast<quint64>(entry.image.height());
    }
    if (totalPixels > MaxReferencePixels) {
        if (error)
            *error = tr("O conjunto de referências excede o limite de memória. "
                        "Remova uma imagem ou use versões menores.");
        return false;
    }

    if (!m_canvas->setReferenceImage(image)) {
        if (error)
            *error = tr("A imagem deve ter no máximo 4096 × 4096 pixels e 16 milhões "
                        "de pixels no total.");
        return false;
    }

    ReferenceEntry entry;
    entry.name = name.trimmed();
    if (entry.name.isEmpty())
        entry.name = tr("Referência %1").arg(m_references.size() + 1);
    entry.originalImage = image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    entry.image = m_canvas->referenceImage();
    entry.position = m_canvas->referencePosition();
    entry.opacity = m_canvas->referenceOpacity();
    entry.scale = m_canvas->referenceScale();
    entry.visible = m_canvas->referenceVisible();
    m_references.append(entry);
    m_activeReference = m_references.size() - 1;
    m_canvasMode = false;
    refresh();
    return true;
}

bool ReferencePanel::removeCurrentReference()
{
    adoptCurrentReference();
    if (m_activeReference < 0 || m_activeReference >= m_references.size()) {
        if (m_canvas->hasReferenceImage())
            m_canvas->clearReferenceImage();
        refresh();
        return false;
    }

    captureCurrentReference();
    m_references.removeAt(m_activeReference);
    if (m_references.isEmpty()) {
        m_activeReference = -1;
        m_canvas->clearReferenceImage();
        m_canvasMode = false;
    } else {
        m_activeReference = qMin(m_activeReference, m_references.size() - 1);
        applyReference(m_activeReference);
    }
    refresh();
    return true;
}

void ReferencePanel::adoptCurrentReference()
{
    if (m_activeReference >= 0 || !m_references.isEmpty()
        || !m_canvas->hasReferenceImage()) {
        return;
    }

    ReferenceEntry entry;
    entry.name = tr("Referência atual");
    entry.originalImage = m_canvas->referenceImage();
    entry.image = entry.originalImage;
    entry.position = m_canvas->referencePosition();
    entry.opacity = m_canvas->referenceOpacity();
    entry.scale = m_canvas->referenceScale();
    entry.visible = m_canvas->referenceVisible();
    m_references.append(entry);
    m_activeReference = 0;
}

void ReferencePanel::captureCurrentReference()
{
    if (m_activeReference < 0 || m_activeReference >= m_references.size()
        || !m_canvas->hasReferenceImage()) {
        return;
    }

    ReferenceEntry &entry = m_references[m_activeReference];
    entry.image = m_canvas->referenceImage();
    entry.position = m_canvas->referencePosition();
    entry.opacity = m_canvas->referenceOpacity();
    entry.scale = m_canvas->referenceScale();
    entry.visible = m_canvas->referenceVisible();
}

bool ReferencePanel::applyReference(int index)
{
    if (index < 0 || index >= m_references.size())
        return false;

    const ReferenceEntry &entry = m_references.at(index);
    if (!m_canvas->setReferenceImage(entry.image))
        return false;
    m_canvas->setReferenceOpacity(entry.opacity);
    m_canvas->setReferenceScale(entry.scale);
    m_canvas->setReferencePosition(entry.position);
    m_canvas->setReferenceVisible(entry.visible);
    return true;
}

void ReferencePanel::selectReference(int index)
{
    if (index < 0 || index >= m_references.size() || index == m_activeReference)
        return;

    captureCurrentReference();
    if (!applyReference(index))
        return;
    m_activeReference = index;
    refresh();
}

void ReferencePanel::resetCurrentReference()
{
    if (m_activeReference < 0 || m_activeReference >= m_references.size())
        return;

    const qreal opacity = m_canvas->referenceOpacity();
    const bool visible = m_canvas->referenceVisible();
    const QImage original = m_references.at(m_activeReference).originalImage;
    if (!m_canvas->setReferenceImage(original))
        return;
    m_canvas->setReferenceScale(1.0);
    m_canvas->setReferenceOpacity(opacity);
    m_canvas->setReferenceVisible(visible);
    m_canvas->centerReferenceImage();
    captureCurrentReference();
    refresh();
}

void ReferencePanel::refresh()
{
    adoptCurrentReference();
    captureCurrentReference();

    const bool has = m_canvas->hasReferenceImage()
        && m_activeReference >= 0 && m_activeReference < m_references.size();
    m_controls->setEnabled(has && !m_canvasMode);
    if (auto *remove = findChild<QPushButton *>(QStringLiteral("referenceRemoveButton")))
        remove->setEnabled(has);
    m_previous->setEnabled(m_activeReference > 0);
    m_next->setEnabled(m_activeReference >= 0
                       && m_activeReference + 1 < m_references.size());
    m_modeButton->setEnabled(has);
    m_resetButton->setEnabled(has && !m_canvasMode);
    m_modeButton->setText(m_canvasMode ? tr("Ver referência") : tr("Ver tela"));

    {
        const QSignalBlocker visibleBlocker(m_visible);
        const QSignalBlocker opacityBlocker(m_opacity);
        const QSignalBlocker scaleBlocker(m_scale);
        m_visible->setChecked(has && m_canvas->referenceVisible());
        m_opacity->setValue(qRound(m_canvas->referenceOpacity() * 100));
        m_scale->setValue(qRound(m_canvas->referenceScale() * 100));
        m_opacityValue->setText(QStringLiteral("%1%").arg(m_opacity->value()));
        m_scaleValue->setText(QStringLiteral("%1%").arg(m_scale->value()));
    }

    if (has) {
        const QString name = m_references.at(m_activeReference).name;
        m_referenceCounter->setText(tr("%1 / %2 · %3")
            .arg(m_activeReference + 1)
            .arg(m_references.size())
            .arg(name));
    } else {
        m_referenceCounter->setText(tr("Nenhuma referência"));
    }
    updatePreview();
    emit referenceStateChanged(has, has && m_canvas->referenceVisible());
}

void ReferencePanel::updatePreview()
{
    m_displayImage = m_canvasMode
        ? m_canvas->artworkPreview() : m_canvas->referenceImage();

    m_thumb->setProperty("referencePreviewSource",
                         m_canvasMode ? QStringLiteral("canvas")
                                      : QStringLiteral("reference"));
    setProperty("referenceCanvasMode", m_canvasMode);

    if (m_displayImage.isNull()) {
        m_thumb->setPixmap(QPixmap());
        m_thumb->setText(m_canvasMode
            ? tr("A tela ainda não possui uma imagem para pré-visualizar.")
            : tr("Nenhuma referência.\nAbra ou cole uma imagem."));
        m_hint->setText(QString());
        return;
    }

    m_thumb->setText(QString());
    m_thumb->setPixmap(QPixmap::fromImage(m_displayImage.scaled(
        m_thumb->size() - QSize(4, 4), Qt::KeepAspectRatio, Qt::SmoothTransformation)));
    m_hint->setText(m_canvasMode
        ? tr("Prévia da tela inteira. Clique na imagem para capturar uma cor.")
        : tr("Passe para outra referência pelos botões ou clique na imagem para capturar uma cor."));
}

void ReferencePanel::showEvent(QShowEvent *event)
{
    QDialog::showEvent(event);
    refresh();
}

QColor ReferencePanel::colorAt(const QPoint &point) const
{
    const QPixmap pixmap = m_thumb->pixmap();
    if (pixmap.isNull() || m_displayImage.isNull())
        return QColor();

    const qreal deviceRatio = pixmap.devicePixelRatio();
    const QPoint origin((m_thumb->width() - pixmap.width() / deviceRatio) / 2,
                        (m_thumb->height() - pixmap.height() / deviceRatio) / 2);
    const QSizeF shown(pixmap.width() / deviceRatio, pixmap.height() / deviceRatio);
    const QPointF local = QPointF(point - origin);
    if (local.x() < 0 || local.y() < 0
        || local.x() >= shown.width() || local.y() >= shown.height()) {
        return QColor();
    }

    const int x = qBound(0, int(local.x() / shown.width() * m_displayImage.width()),
                         m_displayImage.width() - 1);
    const int y = qBound(0, int(local.y() / shown.height() * m_displayImage.height()),
                         m_displayImage.height() - 1);
    const QColor color = m_displayImage.pixelColor(x, y);
    return color.alpha() == 0
        ? QColor()
        : QColor(color.red(), color.green(), color.blue());
}

bool ReferencePanel::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_thumb && (event->type() == QEvent::MouseButtonPress
                               || event->type() == QEvent::MouseMove)) {
        auto *mouse = static_cast<QMouseEvent *>(event);
        if (mouse->buttons() & Qt::LeftButton) {
            const QColor color = colorAt(mouse->position().toPoint());
            if (color.isValid())
                emit colorPicked(color);
            return true;
        }
    }
    return QDialog::eventFilter(watched, event);
}
