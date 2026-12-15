#include "ui/ReferencePanel.h"

#include "ui/Canvas.h"

#include <QCheckBox>
#include <QClipboard>
#include <QGridLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPixmap>
#include <QPushButton>
#include <QSlider>
#include <QVBoxLayout>

namespace {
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
    setWindowTitle(tr("Imagem de referência"));
    setModal(false);
    setMinimumWidth(300);
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(12, 12, 12, 12);
    root->setSpacing(10);

    m_thumb = new QLabel;
    m_thumb->setObjectName(QStringLiteral("referenceThumbnail"));
    m_thumb->setAlignment(Qt::AlignCenter);
    m_thumb->setMinimumSize(276, 200);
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
                            tr("Escolher uma imagem de referência"));
    auto *paste = makeButton(tr("Colar"), QStringLiteral("referencePasteButton"),
                             tr("Usar a imagem da área de transferência"));
    auto *remove = makeButton(tr("Remover"), QStringLiteral("referenceRemoveButton"),
                              tr("Tirar a referência da tela"));
    sources->addWidget(open);
    sources->addWidget(paste);
    sources->addWidget(remove);
    root->addLayout(sources);
    connect(open, &QPushButton::clicked, this, &ReferencePanel::openRequested);
    connect(paste, &QPushButton::clicked, this, &ReferencePanel::pasteRequested);
    connect(remove, &QPushButton::clicked, this, &ReferencePanel::removeRequested);

    m_controls = new QWidget;
    auto *grid = new QGridLayout(m_controls);
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setHorizontalSpacing(8);
    grid->setVerticalSpacing(8);
    m_visible = new QCheckBox(tr("Mostrar na tela"));
    m_visible->setObjectName(QStringLiteral("referenceVisibleCheck"));
    grid->addWidget(m_visible, 0, 0, 1, 3);
    auto slider = [&](int row, const QString &label, const QString &name, int min, int max,
                      QLabel **value) {
        grid->addWidget(new QLabel(label), row, 0);
        auto *s = new QSlider(Qt::Horizontal);
        s->setObjectName(name);
        s->setRange(min, max);
        grid->addWidget(s, row, 1);
        *value = new QLabel;
        (*value)->setMinimumWidth(40);
        (*value)->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        grid->addWidget(*value, row, 2);
        return s;
    };
    m_opacity = slider(1, tr("Opacidade"), QStringLiteral("referenceOpacitySlider"), 0, 100,
                       &m_opacityValue);
    m_scale = slider(2, tr("Tamanho"), QStringLiteral("referenceScaleSlider"), 5, 400,
                     &m_scaleValue);
    auto *tools = new QHBoxLayout;
    auto *move = makeButton(tr("Mover"), QStringLiteral("referenceMoveButton"),
                            tr("Arrastar a imagem na tela (K)"));
    auto *center = makeButton(tr("Centralizar"), QStringLiteral("referenceCenterButton"),
                              tr("Colocar a imagem no meio da tela"));
    auto *flip = makeButton(tr("Espelhar"), QStringLiteral("referenceFlipButton"),
                            tr("Inverter a imagem na horizontal"));
    tools->addWidget(move);
    tools->addWidget(center);
    tools->addWidget(flip);
    grid->addLayout(tools, 3, 0, 1, 3);
    root->addWidget(m_controls);

    connect(m_visible, &QCheckBox::toggled, this, [this](bool on) {
        m_canvas->setReferenceVisible(on);
        refresh();
    });
    connect(m_opacity, &QSlider::valueChanged, this, [this](int v) {
        m_canvas->setReferenceOpacity(v / 100.0);
        m_opacityValue->setText(QStringLiteral("%1%").arg(v));
    });
    connect(m_scale, &QSlider::valueChanged, this, [this](int v) {
        m_canvas->setReferenceScale(v / 100.0);
        m_scaleValue->setText(QStringLiteral("%1%").arg(v));
    });
    connect(move, &QPushButton::clicked, this,
            [this] { m_canvas->setTool(Canvas::Tool::Reference); });
    connect(center, &QPushButton::clicked, this, [this] { m_canvas->centerReferenceImage(); });
    connect(flip, &QPushButton::clicked, this, [this] {
        m_canvas->flipReferenceImage();
        refresh();
    });
    refresh();
}

void ReferencePanel::refresh()
{
    const bool has = m_canvas->hasReferenceImage();
    m_controls->setEnabled(has);
    if (auto *remove = findChild<QPushButton *>(QStringLiteral("referenceRemoveButton")))
        remove->setEnabled(has);
    {
        const QSignalBlocker a(m_visible), b(m_opacity), c(m_scale);
        m_visible->setChecked(has && m_canvas->referenceVisible());
        m_opacity->setValue(qRound(m_canvas->referenceOpacity() * 100));
        m_scale->setValue(qRound(m_canvas->referenceScale() * 100));
        m_opacityValue->setText(QStringLiteral("%1%").arg(m_opacity->value()));
        m_scaleValue->setText(QStringLiteral("%1%").arg(m_scale->value()));
    }
    if (!has) {
        m_thumb->setPixmap(QPixmap());
        m_thumb->setText(tr("Nenhuma referência.\\nAbra ou cole uma imagem."));
        m_hint->setText(QString());
        return;
    }
    m_thumb->setText(QString());
    const QImage image = m_canvas->referenceImage();
    m_thumb->setPixmap(QPixmap::fromImage(image.scaled(m_thumb->size() - QSize(4, 4),
        Qt::KeepAspectRatio, Qt::SmoothTransformation)));
    m_hint->setText(tr("Clique na imagem para pegar uma cor dela."));
}

void ReferencePanel::showEvent(QShowEvent *event)
{
    QDialog::showEvent(event);
    refresh();
}

QColor ReferencePanel::colorAt(const QPoint &p) const
{
    const QPixmap pixmap = m_thumb->pixmap();
    if (pixmap.isNull())
        return QColor();
    const QPoint origin((m_thumb->width() - pixmap.width() / pixmap.devicePixelRatio()) / 2,
                        (m_thumb->height() - pixmap.height() / pixmap.devicePixelRatio()) / 2);
    const QImage image = m_canvas->referenceImage();
    const QSizeF shown(pixmap.width() / pixmap.devicePixelRatio(),
                       pixmap.height() / pixmap.devicePixelRatio());
    const QPointF local = QPointF(p - origin);
    if (local.x() < 0 || local.y() < 0 || local.x() >= shown.width() || local.y() >= shown.height())
        return QColor();
    const int x = qBound(0, int(local.x() / shown.width() * image.width()), image.width() - 1);
    const int y = qBound(0, int(local.y() / shown.height() * image.height()), image.height() - 1);
    const QColor c = image.pixelColor(x, y);
    return c.alpha() == 0 ? QColor() : QColor(c.red(), c.green(), c.blue());
}

bool ReferencePanel::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_thumb && (event->type() == QEvent::MouseButtonPress
                               || event->type() == QEvent::MouseMove)) {
        auto *mouse = static_cast<QMouseEvent *>(event);
        if (mouse->buttons() & Qt::LeftButton) {
            const QColor c = colorAt(mouse->position().toPoint());
            if (c.isValid())
                emit colorPicked(c);
            return true;
        }
    }
    return QDialog::eventFilter(watched, event);
}
