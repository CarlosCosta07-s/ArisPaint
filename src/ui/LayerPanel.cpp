#include "ui/LayerPanel.h"

#include "core/Document.h"
#include "ui/Canvas.h"
#include "ui/Icons.h"

#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QListWidget>
#include <QToolButton>
#include <QSlider>
#include <QTimer>
#include <QVBoxLayout>

LayerPanel::LayerPanel(Document *doc, Canvas *canvas, QWidget *parent)
    : QWidget(parent), m_doc(doc), m_canvas(canvas)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);

    auto *top = new QHBoxLayout;
    m_list = new QListWidget;
    m_list->setIconSize(QSize(48, 48));
    top->addWidget(m_list, 1);

    auto *buttons = new QVBoxLayout;
    buttons->setSpacing(2);
    auto addButton = [&](Icons::Id icon, const QString &tip, auto action) {
        auto *button = new QToolButton;
        button->setIcon(Icons::icon(icon));
        button->setIconSize(QSize(20, 20));
        button->setToolTip(tip);
        button->setFocusPolicy(Qt::NoFocus);
        buttons->addWidget(button);
        connect(button, &QToolButton::clicked, this, [this, action] {
            m_canvas->finishInteraction();
            action();
        });
    };
    addButton(Icons::Id::Add, tr("Nova camada"), [doc] { doc->addLayer(); });
    addButton(Icons::Id::Duplicate, tr("Duplicar"), [doc] { doc->duplicateLayer(); });
    addButton(Icons::Id::Up, tr("Subir"), [doc] { doc->moveLayer(1); });
    addButton(Icons::Id::Down, tr("Descer"), [doc] { doc->moveLayer(-1); });
    addButton(Icons::Id::Merge, tr("Mesclar para baixo"), [doc] { doc->mergeDown(); });
    addButton(Icons::Id::Delete, tr("Excluir"), [doc] { doc->removeLayer(); });
    buttons->addStretch();
    top->addLayout(buttons);
    layout->addLayout(top, 1);

    m_clipping = new QCheckBox(tr("Máscara de recorte"));
    m_clipping->setToolTip(tr("Mostra esta camada só onde a de baixo tem desenho"));
    m_alphaLock = new QCheckBox(tr("Bloquear transparência"));
    m_alphaLock->setToolTip(tr("Pinta apenas sobre o que já está desenhado"));
    layout->addWidget(m_clipping);
    layout->addWidget(m_alphaLock);

    auto *form = new QFormLayout;
    m_blend = new QComboBox;
    const QVector<QPair<QString, QPainter::CompositionMode>> modes{
        {tr("Normal"), QPainter::CompositionMode_SourceOver},
        {tr("Multiplicar"), QPainter::CompositionMode_Multiply},
        {tr("Tela"), QPainter::CompositionMode_Screen},
        {tr("Sobrepor"), QPainter::CompositionMode_Overlay},
        {tr("Escurecer"), QPainter::CompositionMode_Darken},
        {tr("Clarear"), QPainter::CompositionMode_Lighten},
        {tr("Adicionar"), QPainter::CompositionMode_Plus},
    };
    for (const auto &mode : modes)
        m_blend->addItem(mode.first, int(mode.second));
    m_opacity = new QSlider(Qt::Horizontal);
    m_opacity->setRange(0, 100);
    form->addRow(tr("Modo"), m_blend);
    form->addRow(tr("Opacidade"), m_opacity);
    layout->addLayout(form);

    connect(m_clipping, &QCheckBox::toggled, this, [this](bool on) {
        if (!m_refreshing) {
            m_canvas->finishInteraction();
            m_doc->setLayerClipping(m_doc->activeIndex(), on);
        }
    });
    connect(m_alphaLock, &QCheckBox::toggled, this, [this](bool on) {
        if (!m_refreshing) {
            m_canvas->finishInteraction();
            m_doc->setLayerAlphaLock(m_doc->activeIndex(), on);
        }
    });

    connect(m_list, &QListWidget::currentRowChanged, this, [this](int row) {
        if (m_refreshing || row < 0)
            return;
        m_canvas->finishInteraction();
        m_doc->setActiveIndex(toIndex(row));
    });
    connect(m_list, &QListWidget::itemChanged, this, [this](QListWidgetItem *item) {
        if (m_refreshing)
            return;
        m_canvas->finishInteraction();
        const int i = toIndex(m_list->row(item));
        const bool visible = item->checkState() == Qt::Checked;
        QString name = item->text().trimmed();
        if (name.startsWith(QStringLiteral("↳")))
            name = name.mid(1).trimmed();
        // Adiado: a alteração reconstrói a lista, o que não pode ocorrer dentro deste sinal.
        QTimer::singleShot(0, this, [this, i, visible, name] {
            m_doc->setLayerVisible(i, visible);
            m_doc->renameLayer(i, name);
            refresh();
        });
    });
    connect(m_opacity, &QSlider::valueChanged, this, [this](int value) {
        if (!m_refreshing) {
            m_canvas->finishInteraction();
            m_doc->setLayerOpacity(m_doc->activeIndex(), value / 100.0);
        }
    });
    connect(m_blend, &QComboBox::currentIndexChanged, this, [this](int i) {
        if (!m_refreshing) {
            m_canvas->finishInteraction();
            m_doc->setLayerBlend(m_doc->activeIndex(),
                                 static_cast<QPainter::CompositionMode>(m_blend->itemData(i).toInt()));
        }
    });

    connect(doc, &Document::layersChanged, this, &LayerPanel::refresh);
    // Atualiza as miniaturas depois de pintar, sem travar durante o traço.
    auto *thumbnails = new QTimer(this);
    thumbnails->setSingleShot(true);
    thumbnails->setInterval(150);
    connect(thumbnails, &QTimer::timeout, this, &LayerPanel::refresh);
    connect(doc, &Document::pixelsChanged, thumbnails, qOverload<>(&QTimer::start));
    refresh();
}

int LayerPanel::toIndex(int row) const
{
    return m_doc->layerCount() - 1 - row;
}

void LayerPanel::refresh()
{
    m_refreshing = true;
    m_list->clear();
    for (int i = m_doc->layerCount() - 1; i >= 0; --i) {
        const Layer &l = m_doc->layer(i);
        const QImage thumb = l.image.scaled(48, 48, Qt::KeepAspectRatio, Qt::FastTransformation);
        auto *item = new QListWidgetItem(QIcon(QPixmap::fromImage(thumb)), l.name, m_list);
        if (clippingBase(m_doc->layers(), i) >= 0)
            item->setText(QStringLiteral("↳ ") + l.name);

        item->setFlags(item->flags() | Qt::ItemIsUserCheckable | Qt::ItemIsEditable);
        item->setCheckState(l.visible ? Qt::Checked : Qt::Unchecked);
    }
    m_list->setCurrentRow(toIndex(m_doc->activeIndex()));
    m_opacity->setValue(qRound(m_doc->activeLayer().opacity * 100));
    m_blend->setCurrentIndex(qMax(0, m_blend->findData(int(m_doc->activeLayer().blend))));
    m_clipping->setChecked(m_doc->activeLayer().clipping);
    m_clipping->setEnabled(m_doc->activeIndex() > 0);
    m_alphaLock->setChecked(m_doc->activeLayer().alphaLock);
    m_refreshing = false;
}
