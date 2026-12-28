#include <QFrame>
#include <QHash>
#include <QPaintEvent>
#include <QStandardItemModel>
#include <QStyledItemDelegate>
#include <QApplication>
#include <QButtonGroup>
#include "ui/LayerPanel.h"
#include "ui/UiKit.h"

#include "core/Document.h"
#include "core/Filters.h"
#include "ui/Canvas.h"
#include "ui/Icons.h"

#include <QAbstractItemView>
#include <QAction>
#include <algorithm>
#include <QDropEvent>
#include <QCheckBox>
#include <QColorDialog>
#include <QDialog>
#include <QDialogButtonBox>
#include <QCursor>
#include <QComboBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <functional>
#include <QFont>
#include <QInputDialog>
#include <QListWidget>
#include <QMenu>
#include <QMouseEvent>
#include <QTabWidget>
#include <QPainter>
#include <QPixmap>
#include <QLineEdit>
#include <QLabel>
#include <QPushButton>
#include <QToolButton>
#include <QSlider>
#include <QSpinBox>
#include <QSignalBlocker>
#include <QScrollArea>
#include <QStringList>
#include <QTimer>
#include <QToolTip>
#include <QVBoxLayout>
#include <utility>

namespace {
constexpr int ItemKindRole = Qt::UserRole;
constexpr int ItemDataRole = Qt::UserRole + 1;
constexpr int ItemGroupRole = Qt::UserRole + 2;
constexpr int LayerLabelColorRole = Qt::UserRole + 3;
constexpr int ItemHasMaskRole = Qt::UserRole + 4;
constexpr int LayerClippingDependentsRole = Qt::UserRole + 5;
constexpr int LayerClippingBaseRole = Qt::UserRole + 6;
constexpr int LayerItem = 0;
constexpr int GroupItem = 1;

QString cleanItemName(QString text, int kind)
{
    text = text.trimmed();
    if (kind == LayerItem && text.startsWith(QStringLiteral("↳")))
        text = text.mid(1).trimmed();
    if (kind == LayerItem && text.startsWith(QStringLiteral("◇")))
        text = text.mid(1).trimmed();
    if (kind == GroupItem && (text.startsWith(QStringLiteral("▾"))
                              || text.startsWith(QStringLiteral("▸"))))
        text = text.mid(1).trimmed();
    if (kind == GroupItem && text.startsWith(QStringLiteral("🔒")))
        text = text.mid(QStringLiteral("🔒").size()).trimmed();
    return text;
}

// Miniatura sobre quadriculado. Camadas em pasta ficam recuadas e as
// recortadas ganham uma barra azul à esquerda.
QIcon layerThumbnail(const QImage &image, const QImage &mask, bool maskEnabled,
                     bool grouped, bool clipped, int clippingDependentCount,
                     const QColor &labelColor,
                     const LayerAdjustments &adjustments, bool adjustmentLayer,
                     const LayerEffects &effects, bool editingMask)
{
    QPixmap canvas(76, 48);
    canvas.fill(Qt::transparent);
    QPainter p(&canvas);
    const QSize box = image.size().scaled(48, 44, Qt::KeepAspectRatio).expandedTo(QSize(1, 1));
    const QRect area(QPoint((grouped ? 18 : 6) + (48 - box.width()) / 2,
                            (48 - box.height()) / 2), box);
    p.fillRect(area, QColor(236, 236, 238));
    for (int y = 0; y < area.height(); y += 6) {
        for (int x = (y / 6 % 2) * 6; x < area.width(); x += 12)
            p.fillRect(QRect(area.x() + x, area.y() + y, 6, 6) & area, QColor(200, 200, 205));
    }
    QImage small = image.scaled(box * 4, Qt::IgnoreAspectRatio, Qt::FastTransformation)
                       .scaled(box, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    if (adjustments.enabled) {
        if (adjustments.brightness != 0 || adjustments.contrast != 0)
            small = Filters::apply(small, Filters::Type::BrightnessContrast,
                                   adjustments.brightness, adjustments.contrast);
        if (adjustments.hue != 0 || adjustments.saturation != 0)
            small = Filters::apply(small, Filters::Type::HueSaturation,
                                   adjustments.hue, adjustments.saturation);
        Filters::ColorBalanceSettings balance;
        balance.shadowsCyanRed = adjustments.shadowsCyanRed;
        balance.shadowsMagentaGreen = adjustments.shadowsMagentaGreen;
        balance.shadowsYellowBlue = adjustments.shadowsYellowBlue;
        balance.midtonesCyanRed = adjustments.midtonesCyanRed;
        balance.midtonesMagentaGreen = adjustments.midtonesMagentaGreen;
        balance.midtonesYellowBlue = adjustments.midtonesYellowBlue;
        balance.highlightsCyanRed = adjustments.highlightsCyanRed;
        balance.highlightsMagentaGreen = adjustments.highlightsMagentaGreen;
        balance.highlightsYellowBlue = adjustments.highlightsYellowBlue;
        balance.preserveLuminosity = adjustments.preserveLuminosity;
        const bool hasBalance = balance.shadowsCyanRed != 0
            || balance.shadowsMagentaGreen != 0 || balance.shadowsYellowBlue != 0
            || balance.midtonesCyanRed != 0 || balance.midtonesMagentaGreen != 0
            || balance.midtonesYellowBlue != 0 || balance.highlightsCyanRed != 0
            || balance.highlightsMagentaGreen != 0 || balance.highlightsYellowBlue != 0;
        if (hasBalance)
            small = Filters::applyColorBalance(small, balance);
        small = applyToneAdjustments(small, adjustments);
    }
    p.drawImage(area, small);
    p.setPen(QColor(95, 100, 112));
    p.drawRect(area.adjusted(0, 0, -1, -1));
    if (clipped)
        p.fillRect(QRect(grouped ? 12 : 0, 6, 3, 36), QColor(100, 151, 232));
    if (clippingDependentCount > 0) {
        // A marca identifica uma base e informa quantas camadas dependem dela.
        // O limite mantém o selo legível mesmo em pilhas muito grandes; a
        // quantidade exata e os nomes permanecem disponíveis na linha/dica.
        const QString badgeText = clippingDependentCount <= 9
            ? QStringLiteral("B%1").arg(clippingDependentCount)
            : QStringLiteral("B+");
        const QRect badge(42, 32, 17, 13);
        p.setPen(QPen(QColor("#9bc7ff"), 1));
        p.setBrush(QColor("#263e5c"));
        p.drawRoundedRect(badge, 4, 4);
        QFont badgeFont = p.font();
        badgeFont.setBold(true);
        badgeFont.setPointSize(6);
        p.setFont(badgeFont);
        p.setPen(QColor("#e7f2ff"));
        p.drawText(badge, Qt::AlignCenter, badgeText);
    }
    if (!mask.isNull()) {
        const QRect maskRect(58, 12, 12, 24);
        p.fillRect(maskRect, QColor(245, 245, 245));
        p.drawImage(maskRect, mask.scaled(maskRect.size(), Qt::IgnoreAspectRatio,
                                          Qt::SmoothTransformation));
        if (!maskEnabled) {
            // O véu e a barra diagonal deixam claro que a máscara está guardada,
            // mas não participa da composição neste momento.
            p.fillRect(maskRect, QColor(225, 229, 234, 145));
            p.setPen(QPen(QColor("#58616d"), 2));
            p.drawLine(maskRect.bottomLeft() + QPoint(2, -2),
                       maskRect.topRight() + QPoint(-2, 2));
        }
        p.setPen(QColor(80, 86, 96));
        p.drawRect(maskRect.adjusted(0, 0, -1, -1));
        if (editingMask) {
            p.setPen(QPen(QColor("#4da3ff"), 2));
            p.setBrush(Qt::NoBrush);
            p.drawRoundedRect(maskRect.adjusted(-2, -2, 1, 2), 3, 3);
        }
    }
    if (labelColor.isValid()) {
        const QRect marker(71, 6, 4, 36);
        p.setPen(QPen(labelColor.darker(135), 1));
        p.setBrush(labelColor);
        p.drawRoundedRect(marker, 2, 2);
    }
    if (adjustmentLayer || effects.hasEffects()) {
        const QRect badge(48, 2, 25, 15);
        p.setPen(QPen(QColor("#9b83d4"), 1));
        p.setBrush(QColor("#302a42"));
        p.drawRoundedRect(badge, 4, 4);
        p.setPen(QColor("#e7ddff"));
        p.drawText(badge, Qt::AlignCenter, QStringLiteral("fx"));
    }
    p.end();
    return QIcon(canvas);
}

QIcon folderThumbnail()
{
    QPixmap canvas(76, 48);
    canvas.fill(Qt::transparent);
    QPainter p(&canvas);
    Icons::icon(Icons::Id::Folder).paint(&p, QRect(22, 10, 28, 28));
    p.end();
    return QIcon(canvas);
}

class ReorderableLayerList final : public QListWidget {
public:
    using DropHandler = std::function<void(const QList<int> &, int, bool)>;
    using ThumbnailClickHandler = std::function<void(int, bool)>;

    explicit ReorderableLayerList(QWidget *parent = nullptr)
        : QListWidget(parent)
    {
        setDragEnabled(true);
        setAcceptDrops(true);
        setDropIndicatorShown(true);
        setDragDropMode(QAbstractItemView::InternalMove);
        setDefaultDropAction(Qt::MoveAction);
        setDragDropOverwriteMode(false);
    }

    void setDropHandler(DropHandler handler) { m_dropHandler = std::move(handler); }
    void setThumbnailClickHandler(ThumbnailClickHandler handler)
    {
        m_thumbnailClickHandler = std::move(handler);
    }

protected:
    void mousePressEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton && event->modifiers() == Qt::NoModifier) {
            const QPoint position = event->position().toPoint();
            QListWidgetItem *candidate = itemAt(position);
            if (candidate && candidate->data(ItemKindRole).toInt() == LayerItem
                && candidate->data(ItemHasMaskRole).toBool()) {
                const QRect itemRect = visualItemRect(candidate);
                const int iconTop = (itemRect.height() - 48) / 2;
                const QRect maskHit(itemRect.left() + 55, itemRect.top() + iconTop + 8,
                                    19, 32);
                const QRect pixelsHit(itemRect.left() + 4, itemRect.top() + iconTop + 2,
                                      49, 44);
                const int layerIndex = candidate->data(ItemDataRole).toInt();
                if (maskHit.contains(position) && m_thumbnailClickHandler) {
                    m_thumbnailClickHandler(layerIndex, true);
                    event->accept();
                    return;
                }
                if (pixelsHit.contains(position) && m_thumbnailClickHandler) {
                    m_thumbnailClickHandler(layerIndex, false);
                    event->accept();
                    return;
                }
            }
        }
        QListWidget::mousePressEvent(event);
    }

    void startDrag(Qt::DropActions supportedActions) override
    {
        const QList<QListWidgetItem *> selected = selectedItems();
        if (selected.isEmpty())
            return;

        QSet<quint32> selectedGroups;
        for (const QListWidgetItem *selectedItem : selected) {
            if (selectedItem->data(ItemKindRole).toInt() == GroupItem) {
                const quint32 groupId = selectedItem->data(ItemDataRole).toUInt();
                if (groupId != 0)
                    selectedGroups.insert(groupId);
            }
        }

        QList<int> rows;
        for (const QListWidgetItem *selectedItem : selected) {
            const int kind = selectedItem->data(ItemKindRole).toInt();
            if (kind == LayerItem) {
                const quint32 groupId = selectedItem->data(ItemGroupRole).toUInt();
                // Membros selecionados junto com o cabeçalho já estão incluídos nele.
                if (groupId != 0) {
                    if (selectedGroups.contains(groupId))
                        continue;
                    return;
                }
            }
            if (!selectedItem->flags().testFlag(Qt::ItemIsDragEnabled))
                return;
            rows.append(row(selectedItem));
        }

        if (rows.isEmpty())
            return;
        std::sort(rows.begin(), rows.end());
        m_dragRows = rows;
        QListWidget::startDrag(supportedActions);
        m_dragRows.clear();
    }

    void dropEvent(QDropEvent *event) override
    {
        const int targetRow = indexAt(event->position().toPoint()).row();
        if (m_dragRows.isEmpty() || targetRow < 0 || targetRow >= count()) {
            event->ignore();
            return;
        }

        const QRect targetRect = visualItemRect(item(targetRow));
        const bool dropAfter = event->position().y() > targetRect.center().y();
        const QList<int> sourceRows = m_dragRows;
        event->setDropAction(Qt::MoveAction);
        event->accept();
        if (m_dropHandler)
            m_dropHandler(sourceRows, targetRow, dropAfter);
    }

    void paintEvent(QPaintEvent *event) override
    {
        QListWidget::paintEvent(event);

        // Liga visualmente cada camada recortada à sua base explícita.
        // O desenho usa apenas as linhas atualmente visíveis, portanto filtros
        // e pastas recolhidas nunca criam conectores para itens ocultos.
        QHash<int, QList<int>> rowsByLayer;
        for (int row = 0; row < count(); ++row) {
            const QListWidgetItem *entry = item(row);
            if (entry->data(ItemKindRole).toInt() == LayerItem)
                rowsByLayer.insert(entry->data(ItemDataRole).toInt(), {row});
        }

        QPainter painter(viewport());
        painter.setRenderHint(QPainter::Antialiasing, true);
        QPen pen(QColor(91, 164, 242, 190), 2.0, Qt::SolidLine,
                 Qt::RoundCap, Qt::RoundJoin);
        painter.setPen(pen);

        for (int row = 0; row < count(); ++row) {
            const QListWidgetItem *entry = item(row);
            if (entry->data(ItemKindRole).toInt() != LayerItem)
                continue;
            const int baseIndex = entry->data(LayerClippingBaseRole).toInt();
            if (baseIndex < 0 || !rowsByLayer.contains(baseIndex))
                continue;

            const QList<int> baseRows = rowsByLayer.value(baseIndex);
            if (baseRows.isEmpty())
                continue;
            const QRect childRect = visualItemRect(entry);
            const QRect baseRect = visualItemRect(item(baseRows.first()));
            if (!childRect.isValid() || !baseRect.isValid()
                || !viewport()->rect().intersects(childRect)
                || !viewport()->rect().intersects(baseRect))
                continue;

            const int spineX = childRect.left() + 69;
            const int childY = childRect.center().y();
            const int baseY = baseRect.center().y();
            painter.drawLine(spineX, baseY, spineX, childY);
            painter.drawLine(spineX, childY, childRect.left() + 76, childY);
            painter.drawLine(spineX - 5, baseY, spineX, baseY);
        }
    }

private:
    QList<int> m_dragRows;
    DropHandler m_dropHandler;
    ThumbnailClickHandler m_thumbnailClickHandler;
};
}

namespace {
constexpr int LayerInfoRole = Qt::UserRole + 31;

// Cada linha mostra o nome e, abaixo, opacidade, modo de mistura e estados da camada.
class LayerRowDelegate final : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    void paint(QPainter *painter, const QStyleOptionViewItem &option,
               const QModelIndex &index) const override
    {
        const QString info = index.data(LayerInfoRole).toString();
        if (info.isEmpty()) {
            QStyledItemDelegate::paint(painter, option, index);
            return;
        }
        QStyleOptionViewItem opt = option;
        initStyleOption(&opt, index);
        const QString name = opt.text;
        opt.text.clear();
        const QWidget *widget = opt.widget;
        QStyle *style = widget ? widget->style() : QApplication::style();
        style->drawControl(QStyle::CE_ItemViewItem, &opt, painter, widget);

        QStyleOptionViewItem measure = option;
        initStyleOption(&measure, index);
        QRect textRect = style->subElementRect(QStyle::SE_ItemViewItemText, &measure, widget);
        textRect.adjust(2, 0, -4, 0);
        const QFontMetrics fm(opt.font);
        QFont small = opt.font;
        small.setPointSizeF(std::max(7.0, opt.font.pointSizeF() - 1.5));
        const QFontMetrics sfm(small);
        const int total = fm.height() + sfm.height() + 2;
        const int top = textRect.top() + (textRect.height() - total) / 2;
        painter->save();
        painter->setFont(opt.font);
        painter->setPen(opt.state & QStyle::State_Selected ? QColor(245, 248, 255)
                                                           : QColor(232, 233, 237));
        painter->drawText(QRect(textRect.left(), top, textRect.width(), fm.height()),
                          Qt::AlignLeft | Qt::AlignVCenter,
                          fm.elidedText(name, Qt::ElideRight, textRect.width()));
        painter->setFont(small);
        painter->setPen(opt.state & QStyle::State_Selected ? QColor(190, 215, 250)
                                                           : QColor(150, 156, 168));
        painter->drawText(QRect(textRect.left(), top + fm.height() + 2, textRect.width(),
                                sfm.height()),
                          Qt::AlignLeft | Qt::AlignVCenter,
                          sfm.elidedText(info, Qt::ElideRight, textRect.width()));
        painter->restore();
    }
};

struct BlendGroup {
    QString title;
    QVector<QPair<QString, QPainter::CompositionMode>> modes;
};

QVector<BlendGroup> layerBlendGroups()
{
    using CM = QPainter::CompositionMode;
    return {
        {QObject::tr("Básico"), {{QObject::tr("Normal"), CM::CompositionMode_SourceOver}}},
        {QObject::tr("Escurecer"),
         {{QObject::tr("Escurecer"), CM::CompositionMode_Darken},
          {QObject::tr("Multiplicar"), CM::CompositionMode_Multiply},
          {QObject::tr("Queimar cor"), CM::CompositionMode_ColorBurn}}},
        {QObject::tr("Clarear"),
         {{QObject::tr("Clarear"), CM::CompositionMode_Lighten},
          {QObject::tr("Tela"), CM::CompositionMode_Screen},
          {QObject::tr("Clarear cor"), CM::CompositionMode_ColorDodge},
          {QObject::tr("Adicionar"), CM::CompositionMode_Plus}}},
        {QObject::tr("Contraste"),
         {{QObject::tr("Sobrepor"), CM::CompositionMode_Overlay},
          {QObject::tr("Luz suave"), CM::CompositionMode_SoftLight},
          {QObject::tr("Luz direta"), CM::CompositionMode_HardLight}}},
        {QObject::tr("Comparação"),
         {{QObject::tr("Diferença"), CM::CompositionMode_Difference},
          {QObject::tr("Exclusão"), CM::CompositionMode_Exclusion}}}
    };
}

QString blendModeName(QPainter::CompositionMode mode)
{
    switch (mode) {
    case QPainter::CompositionMode_Multiply: return QObject::tr("Multiplicar");
    case QPainter::CompositionMode_Screen: return QObject::tr("Tela");
    case QPainter::CompositionMode_Overlay: return QObject::tr("Sobrepor");
    case QPainter::CompositionMode_Darken: return QObject::tr("Escurecer");
    case QPainter::CompositionMode_Lighten: return QObject::tr("Clarear");
    case QPainter::CompositionMode_Plus: return QObject::tr("Adicionar");
    case QPainter::CompositionMode_ColorDodge: return QObject::tr("Clarear cor");
    case QPainter::CompositionMode_ColorBurn: return QObject::tr("Queimar cor");
    case QPainter::CompositionMode_HardLight: return QObject::tr("Luz direta");
    case QPainter::CompositionMode_SoftLight: return QObject::tr("Luz suave");
    case QPainter::CompositionMode_Difference: return QObject::tr("Diferença");
    case QPainter::CompositionMode_Exclusion: return QObject::tr("Exclusão");
    default: return QObject::tr("Normal");
    }
}
}

LayerPanel::LayerPanel(Document *doc, Canvas *canvas, QWidget *parent)
    : QWidget(parent), m_doc(doc), m_canvas(canvas)
{
    setObjectName(QStringLiteral("layerPanel"));
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);

    m_search = new QLineEdit(this);
    m_search->setObjectName(QStringLiteral("layerSearchEdit"));
    m_search->setClearButtonEnabled(true);
    m_search->setPlaceholderText(tr("Pesquisar camadas e pastas…"));
    m_search->setAccessibleName(tr("Pesquisar camadas e pastas"));
    m_search->setMinimumHeight(34);

    m_stateFilter = new QComboBox(this);
    m_stateFilter->setObjectName(QStringLiteral("layerStateFilterCombo"));
    m_stateFilter->setAccessibleName(tr("Filtrar camadas por estado"));
    m_stateFilter->setToolTip(tr("Filtra por visibilidade, máscara, recorte, bloqueios, etiquetas e ajustes."));
    m_stateFilter->setMinimumHeight(34);
    m_stateFilter->setMinimumWidth(142);
    m_stateFilter->addItem(tr("Todas"), 0);
    m_stateFilter->addItem(tr("Visíveis"), 1);
    m_stateFilter->addItem(tr("Ocultas"), 2);
    m_stateFilter->addItem(tr("Com máscara"), 3);
    m_stateFilter->addItem(tr("Recortadas"), 4);
    m_stateFilter->addItem(tr("Alfa bloqueado"), 5);
    m_stateFilter->addItem(tr("Etiquetadas"), 6);
    m_stateFilter->addItem(tr("Bloqueadas"), 7);
    m_stateFilter->addItem(tr("Com ajustes"), 8);
    m_stateFilter->addItem(tr("Camadas de ajuste"), 9);

    auto *filterRow = new QHBoxLayout;
    filterRow->setSpacing(6);
    filterRow->addWidget(m_search, 1);
    filterRow->addWidget(m_stateFilter);
    layout->addLayout(filterRow);

    // Seleção de Camada: transforma o conteúdo de uma camada em seleção ativa.
    {
        auto *card = new QFrame(this);
        card->setObjectName(QStringLiteral("layerSelectionRow"));
        auto *cardLayout = new QVBoxLayout(card);
        cardLayout->setContentsMargins(8, 6, 8, 6);
        cardLayout->setSpacing(6);
        auto *head = new QHBoxLayout;
        head->setSpacing(10);
        m_selectionPreview = new QToolButton(card);
        m_selectionPreview->setObjectName(QStringLiteral("layerSelectionPreview"));
        m_selectionPreview->setFixedSize(92, 56);
        m_selectionPreview->setIconSize(QSize(88, 52));
        m_selectionPreview->setFocusPolicy(Qt::NoFocus);
        m_selectionPreview->setToolTip(tr("Seleciona os pixels da camada ativa."));
        head->addWidget(m_selectionPreview);
        auto *texts = new QVBoxLayout;
        texts->setSpacing(2);
        auto *title = new QLabel(tr("Seleção de Camada"), card);
        title->setObjectName(QStringLiteral("layerSelectionTitle"));
        QFont titleFont = title->font();
        titleFont.setBold(true);
        title->setFont(titleFont);
        m_selectionStatus = new QLabel(card);
        m_selectionStatus->setObjectName(QStringLiteral("layerSelectionStatus"));
        m_selectionStatus->setWordWrap(true);
        texts->addStretch(1);
        texts->addWidget(title);
        texts->addWidget(m_selectionStatus);
        texts->addStretch(1);
        head->addLayout(texts, 1);
        cardLayout->addLayout(head);

        auto *actions = new QHBoxLayout;
        actions->setSpacing(4);
        struct Action { const char *name; QString text; QString tip; };
        const QList<Action> list{
            {"layerSelectionReplace", tr("Selecionar"), tr("Seleciona só os pixels da camada ativa.")},
            {"layerSelectionAdd", tr("+"), tr("Soma os pixels da camada à seleção atual.")},
            {"layerSelectionSubtract", tr("−"), tr("Tira os pixels da camada da seleção atual.")},
            {"layerSelectionIntersect", tr("∩"), tr("Mantém só o que está na seleção e na camada.")},
            {"layerSelectionInvert", tr("Inverter"), tr("Inverte a seleção atual.")},
            {"layerSelectionClear", tr("Limpar"), tr("Remove a seleção (Ctrl+D).")},
        };
        for (const Action &a : list) {
            auto *button = new QToolButton(card);
            button->setObjectName(QString::fromLatin1(a.name));
            button->setText(a.text);
            button->setToolTip(a.tip);
            button->setFocusPolicy(Qt::NoFocus);
            button->setMinimumHeight(28);
            button->setToolButtonStyle(Qt::ToolButtonTextOnly);
            button->setSizePolicy(a.text.size() <= 1 ? QSizePolicy::Fixed : QSizePolicy::Expanding,
                                  QSizePolicy::Fixed);
            if (a.text.size() <= 1)
                button->setMinimumWidth(30);
            actions->addWidget(button);
            const QString name = QString::fromLatin1(a.name);
            connect(button, &QToolButton::clicked, this, [this, name] {
                using Op = Canvas::SelectionOp;
                const int layer = m_doc->activeIndex();
                if (name == QLatin1String("layerSelectionReplace"))
                    m_canvas->selectLayerPixels(layer, Op::Replace);
                else if (name == QLatin1String("layerSelectionAdd"))
                    m_canvas->selectLayerPixels(layer, Op::Add);
                else if (name == QLatin1String("layerSelectionSubtract"))
                    m_canvas->selectLayerPixels(layer, Op::Subtract);
                else if (name == QLatin1String("layerSelectionIntersect"))
                    m_canvas->selectLayerPixels(layer, Op::Intersect);
                else if (name == QLatin1String("layerSelectionInvert"))
                    m_canvas->invertSelection();
                else
                    m_canvas->clearSelection();
                refreshSelectionRow();
            });
        }
        cardLayout->addLayout(actions);
        connect(m_selectionPreview, &QToolButton::clicked, this, [this] {
            m_canvas->selectLayerPixels(m_doc->activeIndex(), Canvas::SelectionOp::Replace);
            refreshSelectionRow();
        });
        layout->addWidget(card);
        connect(m_canvas, &Canvas::selectionChanged, this,
                [this](bool) { refreshSelectionRow(); });
    }

    auto *top = new QHBoxLayout;
    auto *reorderableList = new ReorderableLayerList;
    m_list = reorderableList;
    m_list->setObjectName(QStringLiteral("layerList"));
    m_list->setIconSize(QSize(76, 48));
    m_list->setItemDelegate(new LayerRowDelegate(m_list));
    m_list->setSpacing(3);
    m_list->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_list->setEditTriggers(QAbstractItemView::EditKeyPressed);
    m_list->setContextMenuPolicy(Qt::CustomContextMenu);
    reorderableList->setDropHandler(
        [this](const QList<int> &sourceRows, int targetRow, bool dropAfter) {
            reorderItems(sourceRows, targetRow, dropAfter);
        });
    reorderableList->setThumbnailClickHandler(
        [this](int layerIndex, bool editMask) {
            if (layerIndex < 0 || layerIndex >= m_doc->layerCount())
                return;
            for (int row = 0; row < m_list->count(); ++row) {
                QListWidgetItem *item = m_list->item(row);
                if (item->data(ItemKindRole).toInt() != LayerItem
                    || item->data(ItemDataRole).toInt() != layerIndex)
                    continue;
                m_list->clearSelection();
                item->setSelected(true);
                m_list->setCurrentItem(item);
                break;
            }
            if (editMask && !m_editMask->isEnabled())
                return;
            m_editMask->setChecked(editMask);
        });
    connect(m_search, &QLineEdit::textChanged, this, [this] { refresh(); });
    connect(m_stateFilter, &QComboBox::currentIndexChanged, this,
            [this](int) { refresh(); });
    connect(m_list, &QListWidget::customContextMenuRequested, this,
            [this](const QPoint &position) {
        QListWidgetItem *item = m_list->itemAt(position);
        if (!item)
            return;

        const int kind = item->data(ItemKindRole).toInt();
        if (kind == LayerItem) {
            const int index = item->data(ItemDataRole).toInt();
            if (index < 0 || index >= m_doc->layerCount())
                return;
        } else if (kind == GroupItem) {
            const quint32 groupId = item->data(ItemDataRole).toUInt();
            if (groupId == 0 || !m_doc->group(groupId))
                return;
        } else {
            return;
        }

        // O clique direito em um item já selecionado preserva toda a seleção;
        // em um item fora dela, inicia uma seleção somente para esse item.
        if (!item->isSelected()) {
            m_list->clearSelection();
            item->setSelected(true);
            m_list->setCurrentItem(item);
        }

        QMenu menu(this);
        menu.setObjectName(QStringLiteral("layerLabelContextMenu"));
        QMenu *colors = menu.addMenu(tr("Cor da etiqueta"));
        const QVector<QPair<QString, QString>> palette{
            {tr("Vermelho"), QStringLiteral("#e66b72")},
            {tr("Laranja"), QStringLiteral("#e99a55")},
            {tr("Amarelo"), QStringLiteral("#d9bd58")},
            {tr("Verde"), QStringLiteral("#69b987")},
            {tr("Ciano"), QStringLiteral("#55b9c4")},
            {tr("Azul"), QStringLiteral("#6795df")},
            {tr("Roxo"), QStringLiteral("#a184d1")},
            {tr("Rosa"), QStringLiteral("#d17fae")}
        };
        auto swatch = [](const QColor &color) {
            QPixmap pixmap(18, 18);
            pixmap.fill(Qt::transparent);
            QPainter painter(&pixmap);
            painter.setRenderHint(QPainter::Antialiasing, true);
            painter.setPen(QPen(color.darker(145), 1));
            painter.setBrush(color);
            painter.drawRoundedRect(QRectF(2, 2, 14, 14), 4, 4);
            return QIcon(pixmap);
        };
        QAction *clear = colors->addAction(tr("Sem etiqueta"));
        clear->setObjectName(QStringLiteral("layerLabelColor_none"));
        connect(clear, &QAction::triggered, &menu, [this] {
            setSelectedLabelColor(QColor());
        });
        colors->addSeparator();
        const QStringList colorIds{
            QStringLiteral("vermelho"), QStringLiteral("laranja"),
            QStringLiteral("amarelo"), QStringLiteral("verde"),
            QStringLiteral("ciano"), QStringLiteral("azul"),
            QStringLiteral("roxo"), QStringLiteral("rosa")
        };
        for (int i = 0; i < palette.size(); ++i) {
            const QColor color(palette.at(i).second);
            QAction *action = colors->addAction(swatch(color), palette.at(i).first);
            action->setObjectName(QStringLiteral("layerLabelColor_") + colorIds.at(i));
            action->setData(color);
            connect(action, &QAction::triggered, &menu, [this, color] {
                setSelectedLabelColor(color);
            });
        }

        const QList<QListWidgetItem *> selectedItems = m_list->selectedItems();
        int selectedLayerCount = 0;
        int selectedGroupCount = 0;
        for (const QListWidgetItem *selectedItem : selectedItems) {
            if (selectedItem->data(ItemKindRole).toInt() == LayerItem)
                ++selectedLayerCount;
            else if (selectedItem->data(ItemKindRole).toInt() == GroupItem)
                ++selectedGroupCount;
        }
        const bool hasSelection = !selectedItems.isEmpty();

        menu.addSeparator();
        QAction *duplicate = menu.addAction(tr("Duplicar seleção"));
        duplicate->setObjectName(QStringLiteral("layerContextDuplicateSelectedAction"));
        duplicate->setEnabled(hasSelection);
        connect(duplicate, &QAction::triggered, &menu, [this] {
            m_canvas->finishInteraction();
            duplicateSelectedItems();
        });

        QAction *createGroup = menu.addAction(tr("Agrupar camadas selecionadas…"));
        createGroup->setObjectName(QStringLiteral("layerContextCreateGroupAction"));
        createGroup->setEnabled(selectedLayerCount >= 2);
        connect(createGroup, &QAction::triggered, &menu, [this] {
            m_canvas->finishInteraction();
            createGroupFromSelection();
        });

        QMenu *moveMenu = menu.addMenu(tr("Mover seleção"));
        moveMenu->setObjectName(QStringLiteral("layerContextMoveSelectionMenu"));
        const auto addMoveAction = [this, moveMenu](const QString &text,
                                                    const QString &objectName,
                                                    auto operation) {
            QAction *action = moveMenu->addAction(text);
            action->setObjectName(objectName);
            action->setEnabled(!m_list->selectedItems().isEmpty());
            connect(action, &QAction::triggered, moveMenu, [this, operation] {
                m_canvas->finishInteraction();
                operation();
            });
            return action;
        };
        addMoveAction(tr("Para o topo"), QStringLiteral("layerContextMoveToTopAction"),
                      [this] { moveSelectedItemsToEdge(true); });
        addMoveAction(tr("Uma posição para cima"), QStringLiteral("layerContextMoveUpAction"),
                      [this] { moveSelectedItemsByStep(1); });
        addMoveAction(tr("Uma posição para baixo"), QStringLiteral("layerContextMoveDownAction"),
                      [this] { moveSelectedItemsByStep(-1); });
        addMoveAction(tr("Para a base"), QStringLiteral("layerContextMoveToBottomAction"),
                      [this] { moveSelectedItemsToEdge(false); });

        if (kind == GroupItem && selectedItems.size() == 1) {
            const quint32 groupId = item->data(ItemDataRole).toUInt();
            QAction *ungroup = menu.addAction(tr("Desagrupar pasta"));
            ungroup->setObjectName(QStringLiteral("layerContextUngroupAction"));
            const LayerGroup *group = m_doc->group(groupId);
            bool canUngroup = group && !group->locked;
            for (int i = 0; canUngroup && i < m_doc->layerCount(); ++i) {
                if (m_doc->layer(i).groupId == groupId && m_doc->isLayerLocked(i))
                    canUngroup = false;
            }
            ungroup->setEnabled(canUngroup);
            connect(ungroup, &QAction::triggered, &menu, [this, groupId] {
                m_canvas->finishInteraction();
                if (!m_doc->ungroup(groupId)) {
                    QToolTip::showText(QCursor::pos(),
                                       tr("A pasta ou um de seus membros está bloqueado."),
                                       m_list);
                }
            });
        }

        QAction *remove = menu.addAction(tr("Excluir seleção"));
        remove->setObjectName(QStringLiteral("layerContextDeleteSelectedAction"));
        remove->setEnabled(hasSelection);
        connect(remove, &QAction::triggered, &menu, [this] {
            m_canvas->finishInteraction();
            removeSelectedItems();
        });

        menu.exec(m_list->mapToGlobal(position));
    });
    top->addWidget(m_list, 1);

    // À direita, ações da camada ativa; abaixo da lista, pastas e seleção múltipla.
    auto *buttons = new QVBoxLayout;
    buttons->setSpacing(2);
    auto *batch = new QHBoxLayout;
    batch->setSpacing(4);
    auto *batchProperties = new QHBoxLayout;
    batchProperties->setSpacing(4);
    auto *batchOrder = new QHBoxLayout;
    batchOrder->setSpacing(4);
    QBoxLayout *target = buttons;
    auto addButton = [&](Icons::Id icon, const QString &tip,
                         const QString &objectName, auto action) {
        auto *button = new QToolButton;
        button->setIcon(Icons::icon(icon));
        button->setIconSize(QSize(19, 19));
        button->setMinimumSize(36, 36);
        button->setAutoRaise(true);
        button->setToolTip(tip);
        button->setFocusPolicy(Qt::NoFocus);
        button->setObjectName(objectName);
        target->addWidget(button);
        connect(button, &QToolButton::clicked, this, [this, action] {
            m_canvas->finishInteraction();
            action();
        });
        return button;
    };
    addButton(Icons::Id::Add, tr("Nova camada"), QStringLiteral("addLayerButton"),
              [doc] { doc->addLayer(); });
    addButton(Icons::Id::Opacity, tr("Nova camada de ajuste: afeta a composição abaixo"),
              QStringLiteral("addAdjustmentLayerButton"), [doc] { doc->addAdjustmentLayer(); });
    addButton(Icons::Id::Duplicate, tr("Duplicar camada"),
              QStringLiteral("duplicateLayerButton"), [doc] { doc->duplicateLayer(); });
    addButton(Icons::Id::Up, tr("Subir camada ou pasta"),
              QStringLiteral("moveLayerUpButton"), [this] { moveSelectedLayer(1); });
    addButton(Icons::Id::Down, tr("Descer camada ou pasta"),
              QStringLiteral("moveLayerDownButton"), [this] { moveSelectedLayer(-1); });
    addButton(Icons::Id::Merge, tr("Mesclar para baixo"),
              QStringLiteral("mergeLayerButton"), [doc] { doc->mergeDown(); });
    addButton(Icons::Id::Delete, tr("Excluir camada ativa"),
              QStringLiteral("deleteLayerButton"), [doc] { doc->removeLayer(); });

    m_soloButton = new QToolButton;
    m_soloButton->setObjectName(QStringLiteral("soloLayerButton"));
    m_soloButton->setIcon(Icons::icon(Icons::Id::Eye));
    m_soloButton->setIconSize(QSize(19, 19));
    m_soloButton->setMinimumSize(36, 36);
    m_soloButton->setAccessibleName(tr("Solo"));
    m_soloButton->setCheckable(true);
    m_soloButton->setFocusPolicy(Qt::NoFocus);
    m_soloButton->setToolTip(
        tr("Isola temporariamente a camada ativa sem alterar as visibilidades do projeto."));
    buttons->addWidget(m_soloButton);
    connect(m_soloButton, &QToolButton::toggled, this, [this](bool enabled) {
        m_canvas->finishInteraction();
        m_doc->setSoloMode(enabled);
    });
    buttons->addStretch();
    target = batch;
    addButton(Icons::Id::Folder, tr("Criar pasta com as camadas selecionadas"),
              QStringLiteral("createLayerGroupButton"), [this] { createGroupFromSelection(); });
    addButton(Icons::Id::Ungroup, tr("Desagrupar pasta selecionada"),
              QStringLiteral("ungroupLayerButton"), [this] {
        const quint32 id = selectedGroupId();
        if (id != 0 && !m_doc->ungroup(id))
            QToolTip::showText(QCursor::pos(), tr("Não foi possível desagrupar esta pasta."), m_list);
        else if (id == 0)
            QToolTip::showText(QCursor::pos(), tr("Selecione uma camada que pertença a uma pasta."), m_list);
    });
    addButton(Icons::Id::DuplicateAll, tr("Duplicar camadas e pastas selecionadas"),
              QStringLiteral("duplicateSelectedItemsButton"),
              [this] { duplicateSelectedItems(); });
    addButton(Icons::Id::Eye, tr("Mostrar camadas e pastas selecionadas"),
              QStringLiteral("showSelectedLayersButton"),
              [this] { setSelectedVisibility(true); });
    addButton(Icons::Id::EyeOff, tr("Ocultar camadas e pastas selecionadas"),
              QStringLiteral("hideSelectedLayersButton"),
              [this] { setSelectedVisibility(false); });
    addButton(Icons::Id::Opacity, tr("Definir opacidade das camadas e pastas selecionadas"),
              QStringLiteral("setSelectedOpacityButton"),
              [this] { setSelectedOpacity(); });
    target = batchProperties;
    auto *batchClipping = addButton(
        Icons::Id::Check, tr("Alternar recorte das camadas e pastas selecionadas"),
        QStringLiteral("setSelectedClippingButton"),
        [this] { toggleSelectedLayerFlag(true); });
    batchClipping->setIcon(QIcon());
    batchClipping->setText(QStringLiteral("✂"));
    batchClipping->setAccessibleName(tr("Alternar recorte"));
    batchClipping->setToolButtonStyle(Qt::ToolButtonTextOnly);
    batchClipping->setFixedWidth(34);
    auto *batchAlphaLock = addButton(
        Icons::Id::Opacity, tr("Alternar bloqueio de transparência dos itens selecionados"),
        QStringLiteral("setSelectedAlphaLockButton"),
        [this] { toggleSelectedLayerFlag(false); });
    batchAlphaLock->setIcon(QIcon());
    batchAlphaLock->setText(QStringLiteral("α"));
    batchAlphaLock->setAccessibleName(tr("Alternar bloqueio de transparência"));
    batchAlphaLock->setToolButtonStyle(Qt::ToolButtonTextOnly);
    batchAlphaLock->setFixedWidth(34);
    auto *batchContentLock = addButton(
        Icons::Id::Check, tr("Alternar bloqueio de edição das camadas e pastas selecionadas"),
        QStringLiteral("setSelectedLockButton"),
        [this] { toggleSelectedLock(); });
    batchContentLock->setIcon(QIcon());
    batchContentLock->setText(QStringLiteral("🔒"));
    batchContentLock->setAccessibleName(tr("Alternar bloqueio de edição"));
    batchContentLock->setToolButtonStyle(Qt::ToolButtonTextOnly);
    batchContentLock->setFixedWidth(34);
    auto *batchMasks = addButton(
        Icons::Id::Layers, tr("Alternar as máscaras existentes das camadas e pastas selecionadas"),
        QStringLiteral("setSelectedMaskEnabledButton"),
        [this] { toggleSelectedMasks(); });
    batchMasks->setIcon(QIcon());
    batchMasks->setText(QStringLiteral("M"));
    batchMasks->setAccessibleName(tr("Alternar ativação das máscaras"));
    batchMasks->setToolButtonStyle(Qt::ToolButtonTextOnly);
    batchMasks->setFixedWidth(34);
    auto *batchLabelColor = addButton(
        Icons::Id::Check, tr("Definir ou remover a etiqueta de cor dos itens selecionados"),
        QStringLiteral("setSelectedLabelColorButton"), [] {});
    batchLabelColor->setIcon(QIcon());
    batchLabelColor->setText(QStringLiteral("●"));
    batchLabelColor->setAccessibleName(tr("Cor da etiqueta dos itens selecionados"));
    batchLabelColor->setToolButtonStyle(Qt::ToolButtonTextOnly);
    batchLabelColor->setFixedWidth(34);
    auto *labelColorMenu = new QMenu(batchLabelColor);
    labelColorMenu->setObjectName(QStringLiteral("layerBatchLabelColorMenu"));
    QAction *clearLabel = labelColorMenu->addAction(tr("Sem etiqueta"));
    clearLabel->setObjectName(QStringLiteral("layerBatchLabelColor_none"));
    connect(clearLabel, &QAction::triggered, this, [this] {
        setSelectedLabelColor(QColor());
    });
    labelColorMenu->addSeparator();
    const QVector<QPair<QString, QString>> batchLabelPalette{
        {tr("Vermelho"), QStringLiteral("#e66b72")},
        {tr("Laranja"), QStringLiteral("#e99a55")},
        {tr("Amarelo"), QStringLiteral("#d9bd58")},
        {tr("Verde"), QStringLiteral("#69b987")},
        {tr("Ciano"), QStringLiteral("#55b9c4")},
        {tr("Azul"), QStringLiteral("#6795df")},
        {tr("Roxo"), QStringLiteral("#a184d1")},
        {tr("Rosa"), QStringLiteral("#d17fae")}
    };
    const QStringList batchLabelIds{
        QStringLiteral("vermelho"), QStringLiteral("laranja"),
        QStringLiteral("amarelo"), QStringLiteral("verde"),
        QStringLiteral("ciano"), QStringLiteral("azul"),
        QStringLiteral("roxo"), QStringLiteral("rosa")
    };
    for (int i = 0; i < batchLabelPalette.size(); ++i) {
        const QColor color(batchLabelPalette.at(i).second);
        QPixmap swatch(18, 18);
        swatch.fill(Qt::transparent);
        QPainter painter(&swatch);
        painter.setRenderHint(QPainter::Antialiasing, true);
        painter.setPen(QPen(color.darker(145), 1));
        painter.setBrush(color);
        painter.drawRoundedRect(QRectF(2, 2, 14, 14), 4, 4);
        painter.end();
        QAction *action = labelColorMenu->addAction(QIcon(swatch),
                                                     batchLabelPalette.at(i).first);
        action->setObjectName(QStringLiteral("layerBatchLabelColor_")
                              + batchLabelIds.at(i));
        action->setData(color);
        connect(action, &QAction::triggered, this, [this, color] {
            setSelectedLabelColor(color);
        });
    }
    batchLabelColor->setMenu(labelColorMenu);
    batchLabelColor->setPopupMode(QToolButton::InstantPopup);

    auto *batchBlend = addButton(
        Icons::Id::Check,
        tr("Aplicar modo de mesclagem às camadas e aos membros das pastas selecionadas"),
        QStringLiteral("setSelectedBlendButton"), [] {});
    batchBlend->setIcon(QIcon());
    batchBlend->setText(QStringLiteral("◩"));
    batchBlend->setAccessibleName(tr("Modo de mesclagem dos itens selecionados"));
    batchBlend->setToolButtonStyle(Qt::ToolButtonTextOnly);
    batchBlend->setFixedWidth(34);
    auto *batchBlendMenu = new QMenu(batchBlend);
    batchBlendMenu->setObjectName(QStringLiteral("layerBatchBlendMenu"));
    for (const BlendGroup &category : layerBlendGroups()) {
        QMenu *categoryMenu = batchBlendMenu->addMenu(category.title);
        for (const auto &mode : category.modes) {
            const QPainter::CompositionMode blend = mode.second;
            QAction *action = categoryMenu->addAction(mode.first);
            action->setObjectName(
                QStringLiteral("layerBatchBlend_%1").arg(int(blend)));
            action->setData(int(blend));
            connect(action, &QAction::triggered, this, [this, blend] {
                setSelectedBlend(blend);
            });
        }
    }
    batchBlend->setMenu(batchBlendMenu);
    batchBlend->setPopupMode(QToolButton::InstantPopup);

    target = batchOrder;
    auto *moveToTop = addButton(
        Icons::Id::Up, tr("Mover camadas e pastas selecionadas para o topo"),
        QStringLiteral("moveSelectedItemsToTopButton"),
        [this] { moveSelectedItemsToEdge(true); });
    moveToTop->setIcon(QIcon());
    moveToTop->setText(QStringLiteral("⇈"));
    moveToTop->setAccessibleName(tr("Mover seleção para o topo"));
    moveToTop->setToolButtonStyle(Qt::ToolButtonTextOnly);
    moveToTop->setFixedWidth(36);
    auto *moveToBottom = addButton(
        Icons::Id::Down, tr("Mover camadas e pastas selecionadas para a base"),
        QStringLiteral("moveSelectedItemsToBottomButton"),
        [this] { moveSelectedItemsToEdge(false); });
    moveToBottom->setIcon(QIcon());
    moveToBottom->setText(QStringLiteral("⇊"));
    moveToBottom->setAccessibleName(tr("Mover seleção para a base"));
    moveToBottom->setToolButtonStyle(Qt::ToolButtonTextOnly);
    moveToBottom->setFixedWidth(36);
    auto *moveOneUp = addButton(
        Icons::Id::Up, tr("Mover a seleção uma posição para cima"),
        QStringLiteral("moveSelectedItemsUpButton"),
        [this] { moveSelectedItemsByStep(1); });
    moveOneUp->setIcon(QIcon());
    moveOneUp->setText(QStringLiteral("↑"));
    moveOneUp->setAccessibleName(tr("Mover seleção uma posição para cima"));
    moveOneUp->setToolButtonStyle(Qt::ToolButtonTextOnly);
    moveOneUp->setFixedWidth(32);
    auto *moveOneDown = addButton(
        Icons::Id::Down, tr("Mover a seleção uma posição para baixo"),
        QStringLiteral("moveSelectedItemsDownButton"),
        [this] { moveSelectedItemsByStep(-1); });
    moveOneDown->setIcon(QIcon());
    moveOneDown->setText(QStringLiteral("↓"));
    moveOneDown->setAccessibleName(tr("Mover seleção uma posição para baixo"));
    moveOneDown->setToolButtonStyle(Qt::ToolButtonTextOnly);
    moveOneDown->setFixedWidth(32);
    batchOrder->addStretch();

    target = batchProperties;
    batchProperties->addStretch();
    target = batch;
    addButton(Icons::Id::DeleteAll, tr("Excluir camadas e pastas selecionadas"),
              QStringLiteral("deleteSelectedItemsButton"),
              [this] { removeSelectedItems(); });
    batch->addStretch();
    top->addLayout(buttons);
    layout->addLayout(top, 1);

    // Fundo: papel da tela (branco, cor própria ou transparente com três tipos de quadriculado).
    {
        auto *row = new QHBoxLayout;
        row->setSpacing(6);
        auto *label = new QLabel(tr("Fundo"));
        label->setObjectName(QStringLiteral("layerBackgroundLabel"));
        row->addWidget(label);
        row->addStretch(1);
        auto *group = new QButtonGroup(this);
        group->setExclusive(true);
        auto swatch = [](int kind, const QColor &color) {
            QPixmap pm(26, 26);
            pm.fill(Qt::transparent);
            QPainter p(&pm);
            p.setRenderHint(QPainter::Antialiasing, true);
            const QRectF box(1.5, 1.5, 23, 23);
            QPainterPath clip;
            clip.addRoundedRect(box, 6, 6);
            p.setClipPath(clip);
            if (kind == 0 || kind == 4) {
                p.fillRect(box, color);
            } else if (kind == 1 || kind == 2) {
                const bool dark = kind == 2;
                p.fillRect(box, dark ? QColor(58, 60, 66) : QColor(205, 205, 205));
                for (int y = 0; y < 3; ++y)
                    for (int x = 0; x < 3; ++x)
                        if ((x + y) % 2 == 0)
                            p.fillRect(QRectF(1.5 + x * 8, 1.5 + y * 8, 8, 8),
                                       dark ? QColor(86, 88, 96) : QColor(Qt::white));
            } else {
                p.fillRect(box, QColor(120, 124, 132));
            }
            p.setClipping(false);
            p.setPen(QPen(QColor(20, 22, 26), 1.2));
            p.setBrush(Qt::NoBrush);
            p.drawRoundedRect(box, 6, 6);
            if (kind == 3) {
                p.setPen(QPen(QColor(235, 235, 240), 1.6));
                p.drawLine(QPointF(5, 21), QPointF(21, 5));
            }
            return QIcon(pm);
        };
        struct Entry { int kind; const char *name; QString tip; };
        const QList<Entry> entries{
            {0, "layerBackgroundWhite", tr("Papel branco")},
            {1, "layerBackgroundTransparent", tr("Transparente (xadrez claro)")},
            {2, "layerBackgroundDark", tr("Transparente (xadrez escuro)")},
            {3, "layerBackgroundNone", tr("Transparente (cinza liso)")},
            {4, "layerBackgroundColor", tr("Papel com cor própria…")},
        };
        for (const Entry &entry : entries) {
            auto *button = new QToolButton;
            button->setObjectName(QString::fromLatin1(entry.name));
            button->setIcon(swatch(entry.kind, entry.kind == 4 ? QColor(240, 214, 160) : Qt::white));
            button->setIconSize(QSize(26, 26));
            button->setCheckable(true);
            button->setFixedSize(34, 34);
            button->setFocusPolicy(Qt::NoFocus);
            button->setToolTip(entry.tip);
            group->addButton(button, entry.kind);
            row->addWidget(button);
        }
        layout->addLayout(row);
        m_backgroundGroup = group;
        connect(group, &QButtonGroup::idClicked, this, [this](int kind) {
            m_canvas->finishInteraction();
            applyBackground(kind);
        });
    }
    m_batchSelectionStatus = new QLabel(this);
    m_batchSelectionStatus->setObjectName(QStringLiteral("layerBatchSelectionStatus"));
    m_batchSelectionStatus->setAccessibleName(tr("Resumo da seleção em lote"));
    m_batchSelectionStatus->setMinimumHeight(22);
    m_batchSelectionStatus->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    m_batchSelectionStatus->setToolTip(
        tr("Uma pasta selecionada representa todos os seus membros nas operações em lote."));
    connect(m_list, &QListWidget::itemSelectionChanged,
            this, &LayerPanel::refreshBatchSelectionStatus);
    layout->addWidget(m_batchSelectionStatus);
    layout->addLayout(batchProperties);
    layout->addLayout(batchOrder);
    layout->addLayout(batch);

    auto *maskActions = new QHBoxLayout;
    target = maskActions;
    m_addMaskButton = addButton(Icons::Id::Add, tr("Adicionar máscara à camada ativa"),
              QStringLiteral("addLayerMaskButton"), [this] {
        if (!m_doc->addLayerMask(m_doc->activeIndex()))
            QToolTip::showText(QCursor::pos(), tr("Não foi possível adicionar a máscara. Verifique se já existe ou se há memória disponível."), m_list);
    });
    auto *maskCreationMenu = new QMenu(m_addMaskButton);
    m_revealSelectionMaskAction = maskCreationMenu->addAction(tr("Revelar seleção"));
    m_revealSelectionMaskAction->setObjectName(QStringLiteral("layerMaskRevealSelectionAction"));
    m_revealSelectionMaskAction->setToolTip(
        tr("Cria uma máscara branca dentro da seleção e preta fora dela."));
    m_hideSelectionMaskAction = maskCreationMenu->addAction(tr("Ocultar seleção"));
    m_hideSelectionMaskAction->setObjectName(QStringLiteral("layerMaskHideSelectionAction"));
    m_hideSelectionMaskAction->setToolTip(
        tr("Cria uma máscara preta dentro da seleção e branca fora dela."));
    m_addMaskButton->setMenu(maskCreationMenu);
    m_addMaskButton->setPopupMode(QToolButton::MenuButtonPopup);
    connect(m_revealSelectionMaskAction, &QAction::triggered, this, [this] {
        m_canvas->finishInteraction();
        const QImage initialMask = m_canvas->selectionMaskImage(false);
        if (initialMask.isNull()
            || !m_doc->addLayerMask(m_doc->activeIndex(), initialMask))
            QToolTip::showText(
                QCursor::pos(),
                tr("Não foi possível criar a máscara a partir da seleção."),
                m_list);
    });
    connect(m_hideSelectionMaskAction, &QAction::triggered, this, [this] {
        m_canvas->finishInteraction();
        const QImage initialMask = m_canvas->selectionMaskImage(true);
        if (initialMask.isNull()
            || !m_doc->addLayerMask(m_doc->activeIndex(), initialMask))
            QToolTip::showText(
                QCursor::pos(),
                tr("Não foi possível criar a máscara a partir da seleção."),
                m_list);
    });
    m_revealSelectionMaskAction->setEnabled(m_canvas->hasSelection());
    m_hideSelectionMaskAction->setEnabled(m_canvas->hasSelection());
    m_removeMaskButton = addButton(Icons::Id::Delete, tr("Remover máscara da camada ativa"),
              QStringLiteral("removeLayerMaskButton"), [this] {
        if (!m_doc->removeLayerMask(m_doc->activeIndex()))
            QToolTip::showText(QCursor::pos(), tr("A camada ativa não possui máscara."), m_list);
    });
    m_invertMaskButton = addButton(Icons::Id::Mirror, tr("Inverter máscara (branco ↔ preto)"),
              QStringLiteral("invertLayerMaskButton"), [this] {
        if (!m_doc->invertLayerMask(m_doc->activeIndex()))
            QToolTip::showText(QCursor::pos(), tr("A camada ativa não possui máscara."), m_list);
    });
    maskActions->addStretch();
    for (auto [button, text] : {std::pair{m_addMaskButton, tr("Adicionar máscara")},
                                std::pair{m_removeMaskButton, tr("Remover")},
                                std::pair{m_invertMaskButton, tr("Inverter")}}) {
        auto *tool = qobject_cast<QToolButton *>(button);
        tool->setText(text);
        tool->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        tool->setMinimumSize(0, 30);
    }

    auto *applyMaskActions = new QHBoxLayout;
    target = applyMaskActions;
    m_applyMaskButton = addButton(Icons::Id::Merge,
              tr("Aplicar máscara aos pixels e remover a máscara editável"),
              QStringLiteral("applyLayerMaskButton"), [this] {
        m_canvas->setEditingMask(false);
        if (!m_doc->applyLayerMask(m_doc->activeIndex()))
            QToolTip::showText(
                QCursor::pos(),
                tr("Esta máscara não pode ser aplicada enquanto a camada usa efeitos, ajustes ou objetos editáveis."),
                m_list);
    });
    m_applyMaskButton->setText(tr("Aplicar máscara"));
    m_applyMaskButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_applyMaskButton->setMinimumSize(0, 30);
    applyMaskActions->addStretch();

    m_clipping = new QCheckBox(tr("Máscara de recorte"));
    m_clipping->setToolTip(tr("Mostra esta camada somente onde a base selecionada possui pixels"));
    m_clippingBaseSelector = new QComboBox;
    m_clippingBaseSelector->setObjectName(QStringLiteral("layerClippingBaseCombo"));
    m_clippingBaseSelector->setMinimumContentsLength(18);
    m_clippingBaseSelector->setToolTip(
        tr("Escolha uma camada raster abaixo para fornecer a transparência do recorte."));
    m_alphaLock = new QCheckBox(tr("Bloquear transparência"));
    m_alphaLock->setToolTip(tr("Pinta apenas sobre o que já está desenhado"));
    m_layerLocked = new QCheckBox(tr("Bloquear edição"));
    m_layerLocked->setObjectName(QStringLiteral("layerContentLockCheck"));
    m_layerLocked->setToolTip(
        tr("Impede alterar pixels e máscara. Visibilidade, opacidade e organização continuam disponíveis."));
    m_maskEnabled = new QCheckBox(tr("Ativar máscara"));
    m_maskEnabled->setObjectName(QStringLiteral("layerMaskEnabledCheck"));
    m_editMask = new QCheckBox(tr("Editar máscara com o pincel"));
    m_editMask->setObjectName(QStringLiteral("editLayerMaskCheck"));
    m_editMask->setToolTip(tr("Pinte com preto para ocultar, branco para revelar e cinza para transparência parcial."));
    m_maskEnabled->setToolTip(tr("Ativa ou desativa o efeito da máscara sem apagar seus dados."));
    m_clipping->setText(tr("Recorte"));
    m_alphaLock->setText(tr("Travar alfa"));
    m_maskEnabled->setText(tr("Máscara ativa"));
    m_editMask->setText(tr("Pintar máscara"));
    auto *switches = new QGridLayout;
    switches->addWidget(m_clipping, 0, 0);
    switches->addWidget(m_alphaLock, 0, 1);
    switches->addWidget(m_maskEnabled, 1, 0);
    switches->addWidget(m_editMask, 1, 1);
    switches->addWidget(m_layerLocked, 2, 0, 1, 2);
    switches->addWidget(new QLabel(tr("Base do recorte")), 3, 0);
    switches->addWidget(m_clippingBaseSelector, 3, 1);
    layout->addLayout(switches);
    layout->addLayout(maskActions);
    layout->addLayout(applyMaskActions);

    auto *adjustmentsRow = new QHBoxLayout;
    target = adjustmentsRow;
    m_layerAdjustmentsButton = addButton(
        Icons::Id::Opacity, tr("Editar brilho, contraste, matiz e saturação sem alterar os pixels"),
        QStringLiteral("layerAdjustmentsButton"), [this] { editLayerAdjustments(); });
    m_layerAdjustmentsButton->setText(tr("Ajustes não destrutivos…"));
    m_layerAdjustmentsButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_layerAdjustmentsButton->setMinimumSize(0, 32);
    adjustmentsRow->addStretch();
    layout->addLayout(adjustmentsRow);

    auto *effectsRow = new QHBoxLayout;
    target = effectsRow;
    m_layerEffectsButton = addButton(
        Icons::Id::Opacity, tr("Editar contorno, sombra e brilho sem alterar os pixels"),
        QStringLiteral("layerEffectsButton"), [this] { editLayerEffects(); });
    m_layerEffectsButton->setText(tr("Efeitos de camada…"));
    m_layerEffectsButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_layerEffectsButton->setMinimumSize(0, 32);
    effectsRow->addStretch();
    layout->addLayout(effectsRow);

    auto *form = new QFormLayout;
    m_blend = new QComboBox;
    const QVector<BlendGroup> groups = layerBlendGroups();
    for (const auto &group : groups) {
        m_blend->addItem(group.title);
        if (auto *item = qobject_cast<QStandardItemModel *>(m_blend->model())
                             ->item(m_blend->count() - 1)) {
            item->setFlags(Qt::NoItemFlags);
            item->setData(QColor(QStringLiteral("#8d97a6")), Qt::ForegroundRole);
        }
        for (const auto &mode : group.modes)
            m_blend->addItem(QStringLiteral("   ") + mode.first, int(mode.second));
    }
    m_blend->setMaxVisibleItems(20);
    m_opacity = new QSlider(Qt::Horizontal);
    m_opacity->setObjectName(QStringLiteral("groupOpacitySlider"));
    m_opacity->setRange(0, 100);
    m_opacity->setProperty("suffix", QStringLiteral("%"));
    form->addRow(tr("Modo"), m_blend);
    form->addRow(tr("Opacidade"), m_opacity);
    auto *blendTabs = new QTabWidget;
    blendTabs->setObjectName(QStringLiteral("layerBlendTabs"));
    blendTabs->setDocumentMode(true);
    auto *blendPage = new QWidget;
    blendPage->setLayout(form);
    blendTabs->addTab(blendPage, tr("Modo de mistura"));
    auto *tonePage = new QWidget;
    auto *toneLayout = new QVBoxLayout(tonePage);
    auto *toneHint = new QLabel(tr("Retículas e traços para quadrinhos aplicados à seleção."));
    toneHint->setWordWrap(true);
    toneLayout->addWidget(toneHint);
    const QList<QPair<QString, QString>> toneActions{
        {tr("Aplicar retícula…"), QStringLiteral("mangaToneAction")},
        {tr("Linhas de movimento…"), QStringLiteral("mangaSpeedLinesAction")},
        {tr("Preto e branco…"), QStringLiteral("mangaThresholdAction")},
    };
    for (const auto &entry : toneActions) {
        auto *button = new QPushButton(entry.first);
        button->setObjectName(entry.second + QStringLiteral("Button"));
        button->setFocusPolicy(Qt::NoFocus);
        const QString name = entry.second;
        connect(button, &QPushButton::clicked, this, [this, name] {
            if (auto *action = window()->findChild<QAction *>(name))
                action->trigger();
        });
        toneLayout->addWidget(button);
    }
    toneLayout->addStretch();
    blendTabs->addTab(tonePage, tr("Trama"));
    layout->addWidget(blendTabs);
    UiKit::addSliderValues(this);

    connect(m_clipping, &QCheckBox::toggled, this, [this](bool on) {
        if (!m_refreshing) {
            m_canvas->finishInteraction();
            m_doc->setLayerClipping(m_doc->activeIndex(), on);
        }
    });
    connect(m_clippingBaseSelector, qOverload<int>(&QComboBox::currentIndexChanged),
            this, [this](int index) {
        if (m_refreshing || index < 0)
            return;
        const quint64 baseId = m_clippingBaseSelector->currentData().toULongLong();
        m_canvas->finishInteraction();
        if (!m_doc->setLayerClippingBase(m_doc->activeIndex(), baseId))
            refreshProperties();
    });
    connect(m_alphaLock, &QCheckBox::toggled, this, [this](bool on) {
        if (!m_refreshing) {
            m_canvas->finishInteraction();
            m_doc->setLayerAlphaLock(m_doc->activeIndex(), on);
        }
    });
    connect(m_layerLocked, &QCheckBox::toggled, this, [this](bool on) {
        if (!m_refreshing) {
            m_canvas->finishInteraction();
            if (m_selectedGroupId != 0)
                m_doc->setGroupLocked(m_selectedGroupId, on);
            else
                m_doc->setLayerLocked(m_doc->activeIndex(), on);
        }
    });
    connect(m_maskEnabled, &QCheckBox::toggled, this, [this](bool on) {
        if (!m_refreshing) {
            m_canvas->finishInteraction();
            m_doc->setLayerMaskEnabled(m_doc->activeIndex(), on);
        }
    });
    connect(m_editMask, &QCheckBox::toggled, this, [this](bool on) {
        if (!m_refreshing) {
            m_canvas->setEditingMask(on);
            refresh();
        }
    });

    connect(m_list, &QListWidget::currentRowChanged, this, [this](int row) {
        if (m_refreshing)
            return;
        if (row < 0) {
            refreshBatchSelectionStatus();
            return;
        }
        QListWidgetItem *item = m_list->item(row);
        if (!item)
            return;
        if (item->data(ItemKindRole).toInt() == GroupItem) {
            m_selectedGroupId = item->data(ItemDataRole).toUInt();
            const bool wasEditingMask = m_canvas->editingMask();
            refreshProperties();
            if (wasEditingMask)
                refresh();
            return;
        }
        m_selectedGroupId = 0;
        if (item->data(ItemKindRole).toInt() != LayerItem)
            return;
        m_canvas->finishInteraction();
        m_doc->setActiveIndex(item->data(ItemDataRole).toInt());
    });
    connect(m_list, &QListWidget::itemChanged, this, [this](QListWidgetItem *item) {
        if (m_refreshing || !item)
            return;
        const int kind = item->data(ItemKindRole).toInt();
        const quint32 id = item->data(ItemDataRole).toUInt();
        const int index = item->data(ItemDataRole).toInt();
        const bool visible = item->checkState() == Qt::Checked;
        const QString name = cleanItemName(item->text(), kind);
        m_canvas->finishInteraction();

        // As operações emitem layersChanged e reconstruem a lista; execute-as
        // depois que o sinal itemChanged terminar.
        QTimer::singleShot(0, this, [this, kind, id, index, visible, name] {
            if (kind == GroupItem) {
                m_doc->setGroupVisible(id, visible);
                m_doc->renameGroup(id, name);
            } else {
                m_doc->setLayerVisible(index, visible);
                m_doc->renameLayer(index, name);
            }
            refresh();
        });
    });
    connect(m_list, &QListWidget::itemDoubleClicked, this,
            [this](QListWidgetItem *item) {
        if (!item)
            return;
        if (item->data(ItemKindRole).toInt() != GroupItem) {
            m_list->editItem(item);
            return;
        }
        const quint32 id = item->data(ItemDataRole).toUInt();
        toggleGroupCollapsed(id);
    });
    connect(m_opacity, &QSlider::valueChanged, this, [this](int value) {
        if (!m_refreshing) {
            m_canvas->finishInteraction();
            if (m_selectedGroupId != 0)
                m_doc->setGroupOpacity(m_selectedGroupId, value / 100.0);
            else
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
    auto *thumbnails = new QTimer(this);
    thumbnails->setSingleShot(true);
    thumbnails->setInterval(150);
    connect(thumbnails, &QTimer::timeout, this, &LayerPanel::refresh);
    connect(doc, &Document::pixelsChanged, thumbnails, qOverload<>(&QTimer::start));
    refresh();
}

void LayerPanel::editLayerAdjustments()
{
    if (m_selectedGroupId != 0)
        return;
    const int index = m_doc->activeIndex();
    if (index < 0 || index >= m_doc->layerCount())
        return;

    const LayerAdjustments initial = m_doc->layer(index).adjustments;
    QDialog dialog(this);
    dialog.setObjectName(QStringLiteral("layerAdjustmentsDialog"));
    dialog.setWindowTitle(m_doc->layer(index).adjustmentLayer
        ? tr("Ajuste da composição abaixo")
        : tr("Ajustes não destrutivos da camada"));
    dialog.setMinimumSize(430, 520);
    dialog.resize(470, 690);
    auto *layout = new QVBoxLayout(&dialog);
    auto *enabled = new QCheckBox(tr("Ativar ajustes"), &dialog);
    enabled->setObjectName(QStringLiteral("layerAdjustmentsEnabledCheck"));
    enabled->setChecked(initial.enabled);
    layout->addWidget(enabled);
    auto *tabs = new QTabWidget(&dialog);
    tabs->setObjectName(QStringLiteral("layerAdjustmentsTabs"));
    QWidget *controls = nullptr;
    QFormLayout *form = nullptr;
    auto addPage = [&](const QString &title) {
        auto *scroll = new QScrollArea;
        scroll->setWidgetResizable(true);
        scroll->setFrameShape(QFrame::NoFrame);
        controls = new QWidget;
        form = new QFormLayout(controls);
        scroll->setWidget(controls);
        tabs->addTab(scroll, title);
    };
    layout->addWidget(tabs, 1);

    auto addControl = [&](const QString &label, const QString &name,
                          int minimum, int maximum, int value) {
        auto *row = new QWidget(controls);
        auto *rowLayout = new QHBoxLayout(row);
        rowLayout->setContentsMargins(0, 0, 0, 0);
        auto *slider = new QSlider(Qt::Horizontal, row);
        slider->setObjectName(name + QStringLiteral("Slider"));
        slider->setRange(minimum, maximum);
        slider->setValue(value);
        slider->setAccessibleName(label);
        auto *spin = new QSpinBox(row);
        spin->setObjectName(name + QStringLiteral("Spin"));
        spin->setRange(minimum, maximum);
        spin->setValue(value);
        spin->setKeyboardTracking(false);
        spin->setFixedWidth(76);
        connect(slider, &QSlider::valueChanged, spin, &QSpinBox::setValue);
        connect(spin, qOverload<int>(&QSpinBox::valueChanged), slider, &QSlider::setValue);
        rowLayout->addWidget(slider, 1);
        rowLayout->addWidget(spin);
        form->addRow(label, row);
        return slider;
    };
    auto addSection = [&](const QString &title) {
        auto *heading = new QLabel(title, controls);
        QFont font = heading->font();
        font.setBold(true);
        heading->setFont(font);
        form->addRow(heading);
    };

    addPage(tr("Cor"));
    QSlider *brightness = addControl(tr("Brilho"), QStringLiteral("layerAdjustmentBrightness"),
                                     -100, 100, initial.brightness);
    QSlider *contrast = addControl(tr("Contraste"), QStringLiteral("layerAdjustmentContrast"),
                                   -100, 100, initial.contrast);
    QSlider *hue = addControl(tr("Matiz"), QStringLiteral("layerAdjustmentHue"),
                              -180, 180, initial.hue);
    QSlider *saturation = addControl(tr("Saturação"),
                                     QStringLiteral("layerAdjustmentSaturation"),
                                     -100, 100, initial.saturation);

    addPage(tr("Balanço"));
    addSection(tr("Sombras"));
    QSlider *shadowsCyanRed = addControl(tr("Ciano ↔ Vermelho"),
        QStringLiteral("layerAdjustmentShadowsCyanRed"), -100, 100, initial.shadowsCyanRed);
    QSlider *shadowsMagentaGreen = addControl(tr("Magenta ↔ Verde"),
        QStringLiteral("layerAdjustmentShadowsMagentaGreen"), -100, 100,
        initial.shadowsMagentaGreen);
    QSlider *shadowsYellowBlue = addControl(tr("Amarelo ↔ Azul"),
        QStringLiteral("layerAdjustmentShadowsYellowBlue"), -100, 100,
        initial.shadowsYellowBlue);

    addSection(tr("Meios-tons"));
    QSlider *midtonesCyanRed = addControl(tr("Ciano ↔ Vermelho"),
        QStringLiteral("layerAdjustmentMidtonesCyanRed"), -100, 100, initial.midtonesCyanRed);
    QSlider *midtonesMagentaGreen = addControl(tr("Magenta ↔ Verde"),
        QStringLiteral("layerAdjustmentMidtonesMagentaGreen"), -100, 100,
        initial.midtonesMagentaGreen);
    QSlider *midtonesYellowBlue = addControl(tr("Amarelo ↔ Azul"),
        QStringLiteral("layerAdjustmentMidtonesYellowBlue"), -100, 100,
        initial.midtonesYellowBlue);

    addSection(tr("Realces"));
    QSlider *highlightsCyanRed = addControl(tr("Ciano ↔ Vermelho"),
        QStringLiteral("layerAdjustmentHighlightsCyanRed"), -100, 100,
        initial.highlightsCyanRed);
    QSlider *highlightsMagentaGreen = addControl(tr("Magenta ↔ Verde"),
        QStringLiteral("layerAdjustmentHighlightsMagentaGreen"), -100, 100,
        initial.highlightsMagentaGreen);
    QSlider *highlightsYellowBlue = addControl(tr("Amarelo ↔ Azul"),
        QStringLiteral("layerAdjustmentHighlightsYellowBlue"), -100, 100,
        initial.highlightsYellowBlue);

    auto *preserveLuminosity = new QCheckBox(tr("Preservar luminosidade"), controls);
    preserveLuminosity->setObjectName(QStringLiteral("layerAdjustmentPreserveLuminosityCheck"));
    preserveLuminosity->setChecked(initial.preserveLuminosity);
    form->addRow(QString(), preserveLuminosity);

    addPage(tr("Tons"));
    addSection(tr("Níveis"));
    QSlider *levelsBlack = addControl(tr("Ponto preto"),
        QStringLiteral("layerAdjustmentLevelsBlack"), 0, 254, initial.levelsBlack);
    QSlider *levelsWhite = addControl(tr("Ponto branco"),
        QStringLiteral("layerAdjustmentLevelsWhite"), 1, 255, initial.levelsWhite);
    QSlider *levelsGamma = addControl(tr("Gama (%)"),
        QStringLiteral("layerAdjustmentLevelsGamma"), 10, 300, initial.levelsGamma);
    auto *posterizeOn = new QCheckBox(tr("Posterizar"), controls);
    posterizeOn->setObjectName(QStringLiteral("layerAdjustmentPosterizeCheck"));
    posterizeOn->setChecked(initial.posterize > 0);
    form->addRow(posterizeOn);
    QSlider *posterize = addControl(tr("Tons por canal"),
        QStringLiteral("layerAdjustmentPosterize"), 2, 16,
        initial.posterize > 0 ? initial.posterize : 4);
    addSection(tr("Mapa de degradê (0 = desligado)"));
    QSlider *gradientStrength = addControl(tr("Intensidade"),
        QStringLiteral("layerAdjustmentGradientStrength"), 0, 100, initial.gradientStrength);
    auto setSwatch = [](QPushButton *button, const QColor &color) {
        button->setProperty("selectedColor", color);
        QPixmap swatch(40, 16);
        swatch.fill(color);
        button->setIcon(QIcon(swatch));
        button->setIconSize(swatch.size());
    };
    auto addColor = [&](const QString &label, const QString &name, const QColor &value) {
        auto *button = new QPushButton(controls);
        button->setObjectName(name);
        button->setAutoDefault(false);
        setSwatch(button, value);
        connect(button, &QPushButton::clicked, &dialog, [button, &dialog, enabled, setSwatch] {
            const QColor picked = QColorDialog::getColor(
                button->property("selectedColor").value<QColor>(), &dialog);
            if (picked.isValid()) {
                setSwatch(button, picked);
                enabled->setChecked(true);
            }
        });
        form->addRow(label, button);
        return button;
    };
    auto *gradientFrom = addColor(tr("Cor dos escuros"),
        QStringLiteral("layerAdjustmentGradientFromButton"), initial.gradientFrom);
    auto *gradientTo = addColor(tr("Cor dos claros"),
        QStringLiteral("layerAdjustmentGradientToButton"), initial.gradientTo);
    // Mexer em qualquer controle já liga os ajustes.
    const auto sliders = tabs->findChildren<QSlider *>();
    for (QSlider *slider : sliders)
        connect(slider, &QSlider::valueChanged, &dialog, [enabled] { enabled->setChecked(true); });
    connect(posterizeOn, &QCheckBox::toggled, &dialog, [enabled] { enabled->setChecked(true); });
    auto *note = new QLabel(
        tr("Os pixels originais permanecem intactos. Os parâmetros podem ser reeditados, "
           "desativados ou desfeitos a qualquer momento."), &dialog);
    note->setWordWrap(true);
    layout->addWidget(note);

    auto *actions = new QHBoxLayout;
    auto *reset = new QPushButton(tr("Restaurar valores"), &dialog);
    reset->setObjectName(QStringLiteral("resetLayerAdjustmentsButton"));
    actions->addWidget(reset);
    actions->addStretch();
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel,
                                         Qt::Horizontal, &dialog);
    buttons->setObjectName(QStringLiteral("layerAdjustmentsDialogButtons"));
    buttons->button(QDialogButtonBox::Ok)->setText(tr("Aplicar"));
    connect(reset, &QPushButton::clicked, &dialog, [=] {
        levelsBlack->setValue(0);
        levelsWhite->setValue(255);
        levelsGamma->setValue(100);
        posterizeOn->setChecked(false);
        posterize->setValue(4);
        gradientStrength->setValue(0);
        setSwatch(gradientFrom, Qt::black);
        setSwatch(gradientTo, Qt::white);
        brightness->setValue(0);
        contrast->setValue(0);
        hue->setValue(0);
        saturation->setValue(0);
        shadowsCyanRed->setValue(0);
        shadowsMagentaGreen->setValue(0);
        shadowsYellowBlue->setValue(0);
        midtonesCyanRed->setValue(0);
        midtonesMagentaGreen->setValue(0);
        midtonesYellowBlue->setValue(0);
        highlightsCyanRed->setValue(0);
        highlightsMagentaGreen->setValue(0);
        highlightsYellowBlue->setValue(0);
        preserveLuminosity->setChecked(true);
        enabled->setChecked(false); // por último: os controles acima religam
    });
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    UiKit::standardizeButtons(buttons);
    actions->addWidget(buttons);
    layout->addLayout(actions);

    if (dialog.exec() != QDialog::Accepted)
        return;
    LayerAdjustments result;
    result.enabled = enabled->isChecked();
    result.brightness = brightness->value();
    result.contrast = contrast->value();
    result.hue = hue->value();
    result.saturation = saturation->value();
    result.shadowsCyanRed = shadowsCyanRed->value();
    result.shadowsMagentaGreen = shadowsMagentaGreen->value();
    result.shadowsYellowBlue = shadowsYellowBlue->value();
    result.midtonesCyanRed = midtonesCyanRed->value();
    result.midtonesMagentaGreen = midtonesMagentaGreen->value();
    result.midtonesYellowBlue = midtonesYellowBlue->value();
    result.highlightsCyanRed = highlightsCyanRed->value();
    result.highlightsMagentaGreen = highlightsMagentaGreen->value();
    result.highlightsYellowBlue = highlightsYellowBlue->value();
    result.preserveLuminosity = preserveLuminosity->isChecked();
    result.levelsBlack = levelsBlack->value();
    result.levelsWhite = levelsWhite->value();
    result.levelsGamma = levelsGamma->value();
    result.posterize = posterizeOn->isChecked() ? posterize->value() : 0;
    result.gradientStrength = gradientStrength->value();
    result.gradientFrom = gradientFrom->property("selectedColor").value<QColor>();
    result.gradientTo = gradientTo->property("selectedColor").value<QColor>();
    m_doc->setLayerAdjustments(index, result);
}

void LayerPanel::editLayerEffects()
{
    if (m_selectedGroupId != 0)
        return;
    const int index = m_doc->activeIndex();
    if (index < 0 || index >= m_doc->layerCount()
        || m_doc->layer(index).adjustmentLayer)
        return;

    const LayerEffects initial = m_doc->layer(index).effects;
    QDialog dialog(this);
    dialog.setObjectName(QStringLiteral("layerEffectsDialog"));
    dialog.setWindowTitle(tr("Efeitos não destrutivos da camada"));
    dialog.setMinimumWidth(430);
    auto *layout = new QVBoxLayout(&dialog);
    auto *tabs = new QTabWidget(&dialog);
    tabs->setObjectName(QStringLiteral("layerEffectsTabs"));
    QFormLayout *form = nullptr;
    auto addPage = [&](const QString &title) {
        auto *page = new QWidget;
        form = new QFormLayout(page);
        tabs->addTab(page, title);
    };

    auto addCheck = [&](const QString &label, const QString &name, bool checked) {
        auto *check = new QCheckBox(label, &dialog);
        check->setObjectName(name);
        check->setChecked(checked);
        form->addRow(QString(), check);
        return check;
    };
    auto addSpin = [&](const QString &label, const QString &name,
                       int minimum, int maximum, int value) {
        auto *spin = new QSpinBox(&dialog);
        spin->setObjectName(name);
        spin->setRange(minimum, maximum);
        spin->setValue(value);
        spin->setKeyboardTracking(false);
        form->addRow(label, spin);
        return spin;
    };
    auto setColor = [](QPushButton *button, const QColor &color) {
        button->setProperty("selectedColor", color);
        button->setText(color.name(QColor::HexArgb));
        button->setStyleSheet(QStringLiteral("QPushButton { background-color: %1; }")
                              .arg(color.name()));
    };
    auto addColor = [&](const QString &label, const QString &name, const QColor &initialColor) {
        auto *button = new QPushButton(&dialog);
        button->setObjectName(name);
        setColor(button, initialColor);
        connect(button, &QPushButton::clicked, &dialog, [button, &dialog, label, setColor] {
            const QColor current = button->property("selectedColor").value<QColor>();
            const QColor selected = QColorDialog::getColor(
                current, &dialog, label, QColorDialog::ShowAlphaChannel);
            if (selected.isValid())
                setColor(button, selected);
        });
        form->addRow(label, button);
        return button;
    };

    addPage(tr("Contorno"));
    auto *outlineEnabled = addCheck(tr("Ativar contorno"), QStringLiteral("layerOutlineEnabledCheck"),
                                    initial.outlineEnabled);
    auto *outlineSize = addSpin(tr("Espessura do contorno"), QStringLiteral("layerOutlineSizeSpin"),
                                1, 64, initial.outlineSize);
    auto *outlineColor = addColor(tr("Cor do contorno"), QStringLiteral("layerOutlineColorButton"),
                                  initial.outlineColor);

    addPage(tr("Sombra"));
    auto *shadowEnabled = addCheck(tr("Ativar sombra"), QStringLiteral("layerShadowEnabledCheck"),
                                   initial.shadowEnabled);
    auto *shadowX = addSpin(tr("Deslocamento horizontal"), QStringLiteral("layerShadowOffsetXSpin"),
                            -256, 256, initial.shadowOffsetX);
    auto *shadowY = addSpin(tr("Deslocamento vertical"), QStringLiteral("layerShadowOffsetYSpin"),
                            -256, 256, initial.shadowOffsetY);
    auto *shadowBlur = addSpin(tr("Desfoque da sombra"), QStringLiteral("layerShadowBlurSpin"),
                               0, 64, initial.shadowBlur);
    auto *shadowOpacity = addSpin(tr("Opacidade da sombra (%)"),
                                  QStringLiteral("layerShadowOpacitySpin"),
                                  0, 100, initial.shadowOpacity);
    auto *shadowColor = addColor(tr("Cor da sombra"), QStringLiteral("layerShadowColorButton"),
                                 initial.shadowColor);

    addPage(tr("Brilho"));
    auto *glowEnabled = addCheck(tr("Ativar brilho"), QStringLiteral("layerGlowEnabledCheck"),
                                 initial.glowEnabled);
    auto *glowSize = addSpin(tr("Raio do brilho"), QStringLiteral("layerGlowSizeSpin"),
                             0, 64, initial.glowSize);
    auto *glowOpacity = addSpin(tr("Opacidade do brilho (%)"),
                                QStringLiteral("layerGlowOpacitySpin"),
                                0, 100, initial.glowOpacity);
    auto *glowColor = addColor(tr("Cor do brilho"), QStringLiteral("layerGlowColorButton"),
                               initial.glowColor);

    addPage(tr("Retícula e cor"));
    auto *toneEnabled = addCheck(tr("Retícula: os tons viram pontos"),
                                 QStringLiteral("layerToneEnabledCheck"), initial.toneEnabled);
    auto *toneSpacing = addSpin(tr("Espaçamento dos pontos"),
                                QStringLiteral("layerToneSpacingSpin"), 3, 64, initial.toneSpacing);
    auto *toneAngle = addSpin(tr("Ângulo da trama"), QStringLiteral("layerToneAngleSpin"),
                              0, 90, initial.toneAngle);
    auto *tintEnabled = addCheck(tr("Cor da camada"), QStringLiteral("layerTintEnabledCheck"),
                                 initial.tintEnabled);
    auto *tintColor = addColor(tr("Cor do traço"), QStringLiteral("layerTintColorButton"),
                               initial.tintColor);
    layout->addWidget(tabs);
    auto *note = new QLabel(
        tr("Os efeitos são calculados na composição e podem ser reeditados ou desativados. "
           "Os pixels da camada permanecem intactos."), &dialog);
    note->setWordWrap(true);
    layout->addWidget(note);

    auto *actions = new QHBoxLayout;
    auto *reset = new QPushButton(tr("Restaurar valores"), &dialog);
    reset->setObjectName(QStringLiteral("resetLayerEffectsButton"));
    actions->addWidget(reset);
    actions->addStretch();
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel,
                                         Qt::Horizontal, &dialog);
    buttons->setObjectName(QStringLiteral("layerEffectsDialogButtons"));
    buttons->button(QDialogButtonBox::Ok)->setText(tr("Aplicar"));
    connect(reset, &QPushButton::clicked, &dialog, [=] {
        const LayerEffects defaults;
        outlineEnabled->setChecked(false);
        outlineSize->setValue(defaults.outlineSize);
        setColor(outlineColor, defaults.outlineColor);
        shadowEnabled->setChecked(false);
        shadowX->setValue(defaults.shadowOffsetX);
        shadowY->setValue(defaults.shadowOffsetY);
        shadowBlur->setValue(defaults.shadowBlur);
        shadowOpacity->setValue(defaults.shadowOpacity);
        setColor(shadowColor, defaults.shadowColor);
        glowEnabled->setChecked(false);
        glowSize->setValue(defaults.glowSize);
        glowOpacity->setValue(defaults.glowOpacity);
        setColor(glowColor, defaults.glowColor);
        toneEnabled->setChecked(false);
        toneSpacing->setValue(defaults.toneSpacing);
        toneAngle->setValue(defaults.toneAngle);
        tintEnabled->setChecked(false);
        setColor(tintColor, defaults.tintColor);
    });
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    UiKit::standardizeButtons(buttons);
    actions->addWidget(buttons);
    layout->addLayout(actions);

    if (dialog.exec() != QDialog::Accepted)
        return;
    LayerEffects result;
    result.outlineEnabled = outlineEnabled->isChecked();
    result.outlineSize = outlineSize->value();
    result.outlineColor = outlineColor->property("selectedColor").value<QColor>();
    result.shadowEnabled = shadowEnabled->isChecked();
    result.shadowOffsetX = shadowX->value();
    result.shadowOffsetY = shadowY->value();
    result.shadowBlur = shadowBlur->value();
    result.shadowOpacity = shadowOpacity->value();
    result.shadowColor = shadowColor->property("selectedColor").value<QColor>();
    result.glowEnabled = glowEnabled->isChecked();
    result.glowSize = glowSize->value();
    result.glowOpacity = glowOpacity->value();
    result.glowColor = glowColor->property("selectedColor").value<QColor>();
    result.toneEnabled = toneEnabled->isChecked();
    result.toneSpacing = toneSpacing->value();
    result.toneAngle = toneAngle->value();
    result.tintEnabled = tintEnabled->isChecked();
    result.tintColor = tintColor->property("selectedColor").value<QColor>();
    m_doc->setLayerEffects(index, result);
}

void LayerPanel::reorderItems(int sourceRow, int targetRow, bool dropAfter)
{
    reorderItems(QList<int>{sourceRow}, targetRow, dropAfter);
}

void LayerPanel::reorderItems(const QList<int> &sourceRows,
                              int targetRow, bool dropAfter)
{
    if (sourceRows.isEmpty() || targetRow < 0 || targetRow >= m_list->count())
        return;

    QSet<int> selectedRows;
    for (int row : sourceRows) {
        if (row < 0 || row >= m_list->count())
            return;
        selectedRows.insert(row);
    }
    if (selectedRows.isEmpty() || selectedRows.contains(targetRow))
        return;

    QSet<quint32> selectedGroups;
    for (int row : selectedRows) {
        const QListWidgetItem *item = m_list->item(row);
        if (item->data(ItemKindRole).toInt() != GroupItem)
            continue;
        const quint32 id = item->data(ItemDataRole).toUInt();
        if (id != 0)
            selectedGroups.insert(id);
    }

    QVector<int> sourceIndices;
    QSet<int> selectedLooseIndices;
    for (int row : selectedRows) {
        const QListWidgetItem *item = m_list->item(row);
        if (item->data(ItemKindRole).toInt() != LayerItem)
            continue;
        const int index = item->data(ItemDataRole).toInt();
        if (index < 0 || index >= m_doc->layerCount())
            return;
        const quint32 groupId = m_doc->layer(index).groupId;
        if (groupId != 0) {
            if (selectedGroups.contains(groupId))
                continue;
            QToolTip::showText(
                QCursor::pos(),
                tr("Para mover uma pasta, selecione o cabeçalho dela."),
                m_list);
            return;
        }
        sourceIndices.append(index);
        selectedLooseIndices.insert(index);
    }

    for (quint32 id : selectedGroups) {
        int highestIndex = -1;
        for (int i = 0; i < m_doc->layerCount(); ++i) {
            if (m_doc->layer(i).groupId == id)
                highestIndex = i;
        }
        if (highestIndex < 0)
            return;
        sourceIndices.append(highestIndex);
    }
    if (sourceIndices.isEmpty())
        return;

    const QListWidgetItem *targetItem = m_list->item(targetRow);
    int targetIndex = targetItem->data(ItemDataRole).toInt();
    if (targetItem->data(ItemKindRole).toInt() == GroupItem) {
        const quint32 id = targetItem->data(ItemDataRole).toUInt();
        targetIndex = -1;
        for (int i = 0; i < m_doc->layerCount(); ++i) {
            if (m_doc->layer(i).groupId == id)
                targetIndex = i;
        }
    }
    if (targetIndex < 0 || targetIndex >= m_doc->layerCount())
        return;
    if (selectedGroups.contains(m_doc->layer(targetIndex).groupId)
        && m_doc->layer(targetIndex).groupId != 0) {
        return;
    }

    m_canvas->finishInteraction();
    const quint32 previousSelectedGroup = m_selectedGroupId;
    m_selectedGroupId = selectedGroups.size() == 1
        ? *selectedGroups.cbegin() : 0;
    QVector<int> oldToNew;
    if (!m_doc->moveLayersTo(sourceIndices, targetIndex, !dropAfter, &oldToNew)) {
        m_selectedGroupId = previousSelectedGroup;
        return;
    }

    // changeLayers() atualiza a lista sincronamente. Restaure a seleção usando
    // os índices mapeados pelo modelo e os IDs estáveis das pastas.
    for (int row = 0; row < m_list->count(); ++row) {
        QListWidgetItem *item = m_list->item(row);
        const int kind = item->data(ItemKindRole).toInt();
        if (kind == GroupItem) {
            if (selectedGroups.contains(item->data(ItemDataRole).toUInt()))
                item->setSelected(true);
            continue;
        }
        if (kind != LayerItem)
            continue;
        const int newIndex = item->data(ItemDataRole).toInt();
        for (int oldIndex : selectedLooseIndices) {
            if (oldIndex >= 0 && oldIndex < oldToNew.size()
                && oldToNew.at(oldIndex) == newIndex) {
                item->setSelected(true);
                break;
            }
        }
    }
}

void LayerPanel::toggleGroupCollapsed(quint32 id)
{
    if (!m_doc->group(id))
        return;
    if (m_collapsedGroups.contains(id))
        m_collapsedGroups.remove(id);
    else
        m_collapsedGroups.insert(id);
    refresh();
}

quint32 LayerPanel::selectedGroupId() const
{
    if (m_selectedGroupId != 0 && m_doc->group(m_selectedGroupId))
        return m_selectedGroupId;
    QListWidgetItem *current = m_list->currentItem();
    if (current) {
        const int kind = current->data(ItemKindRole).toInt();
        if (kind == GroupItem)
            return current->data(ItemDataRole).toUInt();
        const int index = current->data(ItemDataRole).toInt();
        if (index >= 0 && index < m_doc->layerCount())
            return m_doc->layer(index).groupId;
    }
    const int active = m_doc->activeIndex();
    return active >= 0 && active < m_doc->layerCount()
        ? m_doc->layer(active).groupId : 0;
}

void LayerPanel::moveSelectedLayer(int delta)
{
    const quint32 groupId = selectedGroupId();
    if (groupId != 0) {
        for (int index = m_doc->layerCount() - 1; index >= 0; --index) {
            if (m_doc->layer(index).groupId == groupId) {
                m_doc->setActiveIndex(index);
                break;
            }
        }
    }
    m_doc->moveLayer(delta);
}

void LayerPanel::captureSelectedItems(QSet<int> &layerIndices,
                                      QSet<quint32> &groupIds) const
{
    layerIndices.clear();
    groupIds.clear();
    for (const QListWidgetItem *item : m_list->selectedItems()) {
        const int kind = item->data(ItemKindRole).toInt();
        const int index = item->data(ItemDataRole).toInt();
        if (kind == GroupItem) {
            const quint32 id = item->data(ItemDataRole).toUInt();
            if (id != 0)
                groupIds.insert(id);
        } else if (kind == LayerItem && index >= 0 && index < m_doc->layerCount()) {
            layerIndices.insert(index);
        }
    }
}

void LayerPanel::restoreSelectedItems(const QSet<int> &layerIndices,
                                      const QSet<quint32> &groupIds)
{
    // refresh() deixa a camada ativa selecionada por padrão. Ao restaurar uma
    // seleção em lote, remova esse estado implícito para manter exatamente os
    // itens escolhidos pelo usuário antes da operação.
    m_list->clearSelection();
    for (int row = 0; row < m_list->count(); ++row) {
        QListWidgetItem *item = m_list->item(row);
        const int kind = item->data(ItemKindRole).toInt();
        const int index = item->data(ItemDataRole).toInt();
        if ((kind == GroupItem && groupIds.contains(item->data(ItemDataRole).toUInt()))
            || (kind == LayerItem && layerIndices.contains(index))) {
            item->setSelected(true);
        }
    }
}

void LayerPanel::setSelectedVisibility(bool visible)
{
    const QList<QListWidgetItem *> selected = m_list->selectedItems();
    QSet<int> selectionLayers;
    QSet<quint32> selectionGroups;
    captureSelectedItems(selectionLayers, selectionGroups);
    QVector<int> layerIndices;
    QVector<quint32> groupIds;
    QSet<quint32> selectedGroups;

    for (const QListWidgetItem *item : selected) {
        if (item->data(ItemKindRole).toInt() != GroupItem)
            continue;
        const quint32 id = item->data(ItemDataRole).toUInt();
        if (id != 0 && !selectedGroups.contains(id)) {
            selectedGroups.insert(id);
            groupIds.append(id);
        }
    }

    for (const QListWidgetItem *item : selected) {
        if (item->data(ItemKindRole).toInt() != LayerItem)
            continue;
        const int index = item->data(ItemDataRole).toInt();
        if (index < 0 || index >= m_doc->layerCount())
            continue;
        const quint32 groupId = m_doc->layer(index).groupId;
        // O cabeçalho selecionado representa a pasta inteira.
        if (groupId == 0 || !selectedGroups.contains(groupId))
            layerIndices.append(index);
    }

    if (layerIndices.isEmpty() && groupIds.isEmpty()) {
        QToolTip::showText(QCursor::pos(),
                           tr("Selecione uma ou mais camadas ou pastas primeiro."),
                           m_list);
        return;
    }

    m_doc->setItemsVisible(layerIndices, groupIds, visible);
    restoreSelectedItems(selectionLayers, selectionGroups);
}


void LayerPanel::setSelectedOpacity()
{
    const QList<QListWidgetItem *> selected = m_list->selectedItems();
    QSet<int> selectionLayers;
    QSet<quint32> selectionGroups;
    captureSelectedItems(selectionLayers, selectionGroups);
    QVector<int> layerIndices;
    QVector<quint32> groupIds;
    QSet<quint32> selectedGroups;

    for (const QListWidgetItem *item : selected) {
        if (item->data(ItemKindRole).toInt() != GroupItem)
            continue;
        const quint32 id = item->data(ItemDataRole).toUInt();
        if (id != 0 && !selectedGroups.contains(id)) {
            selectedGroups.insert(id);
            groupIds.append(id);
        }
    }

    for (const QListWidgetItem *item : selected) {
        if (item->data(ItemKindRole).toInt() != LayerItem)
            continue;
        const int index = item->data(ItemDataRole).toInt();
        if (index < 0 || index >= m_doc->layerCount())
            continue;
        const quint32 groupId = m_doc->layer(index).groupId;
        // O cabeçalho já representa todos os membros da pasta.
        if (groupId == 0 || !selectedGroups.contains(groupId))
            layerIndices.append(index);
    }

    if (layerIndices.isEmpty() && groupIds.isEmpty()) {
        QToolTip::showText(
            QCursor::pos(),
            tr("Selecione uma ou mais camadas ou pastas primeiro."),
            m_list);
        return;
    }

    bool accepted = false;
    const int percentage = QInputDialog::getInt(
        this, tr("Opacidade em lote"),
        tr("Nova opacidade para os itens selecionados (%):"),
        100, 0, 100, 1, &accepted);
    if (!accepted)
        return;

    m_doc->setItemsOpacity(layerIndices, groupIds, percentage / 100.0);
    restoreSelectedItems(selectionLayers, selectionGroups);
}

void LayerPanel::toggleSelectedLayerFlag(bool clipping)
{
    const QList<QListWidgetItem *> selected = m_list->selectedItems();
    QSet<int> selectionLayers;
    QSet<quint32> selectionGroups;
    captureSelectedItems(selectionLayers, selectionGroups);
    QVector<int> layerIndices;
    QVector<quint32> groupIds;
    QSet<quint32> selectedGroups;

    for (const QListWidgetItem *item : selected) {
        if (item->data(ItemKindRole).toInt() != GroupItem)
            continue;
        const quint32 id = item->data(ItemDataRole).toUInt();
        if (id != 0 && m_doc->group(id) && !selectedGroups.contains(id)) {
            selectedGroups.insert(id);
            groupIds.append(id);
        }
    }

    for (const QListWidgetItem *item : selected) {
        if (item->data(ItemKindRole).toInt() != LayerItem)
            continue;
        const int index = item->data(ItemDataRole).toInt();
        if (index < 0 || index >= m_doc->layerCount())
            continue;
        const quint32 groupId = m_doc->layer(index).groupId;
        if (groupId == 0 || !selectedGroups.contains(groupId))
            layerIndices.append(index);
    }

    QSet<int> targetIndices;
    for (int index : layerIndices)
        targetIndices.insert(index);
    for (quint32 id : groupIds) {
        for (int i = 0; i < m_doc->layerCount(); ++i) {
            if (m_doc->layer(i).groupId == id)
                targetIndices.insert(i);
        }
    }

    bool hasEligibleLayer = false;
    bool allEnabled = true;
    for (int index : targetIndices) {
        const Layer &layer = m_doc->layer(index);
        if (layer.adjustmentLayer || (clipping && index == 0))
            continue;
        hasEligibleLayer = true;
        allEnabled = allEnabled && (clipping ? layer.clipping : layer.alphaLock);
    }

    if (!hasEligibleLayer) {
        QToolTip::showText(
            QCursor::pos(),
            clipping ? tr("Selecione camadas que possam receber recorte.")
                     : tr("Selecione camadas com pixels para bloquear a transparência."),
            m_list);
        return;
    }

    const bool enabled = !allEnabled;
    const bool changed = clipping
        ? m_doc->setItemsClipping(layerIndices, groupIds, enabled)
        : m_doc->setItemsAlphaLock(layerIndices, groupIds, enabled);
    if (!changed) {
        QToolTip::showText(
            QCursor::pos(),
            tr("Nenhuma camada selecionada precisou ser alterada."),
            m_list);
    }
    restoreSelectedItems(selectionLayers, selectionGroups);
}

void LayerPanel::toggleSelectedLock()
{
    const QList<QListWidgetItem *> selected = m_list->selectedItems();
    QSet<int> selectionLayers;
    QSet<quint32> selectionGroups;
    captureSelectedItems(selectionLayers, selectionGroups);
    QVector<int> layerIndices;
    QVector<quint32> groupIds;
    QSet<quint32> selectedGroups;

    for (const QListWidgetItem *item : selected) {
        if (item->data(ItemKindRole).toInt() != GroupItem)
            continue;
        const quint32 id = item->data(ItemDataRole).toUInt();
        if (id != 0 && m_doc->group(id) && !selectedGroups.contains(id)) {
            selectedGroups.insert(id);
            groupIds.append(id);
        }
    }

    for (const QListWidgetItem *item : selected) {
        if (item->data(ItemKindRole).toInt() != LayerItem)
            continue;
        const int index = item->data(ItemDataRole).toInt();
        if (index < 0 || index >= m_doc->layerCount())
            continue;
        const quint32 groupId = m_doc->layer(index).groupId;
        // A seleção do cabeçalho já representa todos os membros da pasta.
        if (groupId == 0 || !selectedGroups.contains(groupId))
            layerIndices.append(index);
    }

    bool hasEligibleItem = false;
    bool allLocked = true;
    for (quint32 id : groupIds) {
        const LayerGroup *group = m_doc->group(id);
        if (!group)
            continue;
        hasEligibleItem = true;
        allLocked = allLocked && group->locked;
    }

    for (int index : layerIndices) {
        const Layer &layer = m_doc->layer(index);
        if (layer.adjustmentLayer)
            continue;
        const LayerGroup *parent = m_doc->group(layer.groupId);
        // Um filho bloqueado pela pasta não pode ser desbloqueado isoladamente.
        if (parent && parent->locked)
            continue;
        hasEligibleItem = true;
        allLocked = allLocked && layer.locked;
    }

    if (!hasEligibleItem) {
        QToolTip::showText(
            QCursor::pos(),
            tr("Selecione camadas ou pastas que possam receber bloqueio de edição."),
            m_list);
        return;
    }

    const bool locked = !allLocked;
    if (!m_doc->setItemsLocked(layerIndices, groupIds, locked)) {
        QToolTip::showText(
            QCursor::pos(),
            tr("Nenhum item selecionado precisou ser alterado."),
            m_list);
    }
    restoreSelectedItems(selectionLayers, selectionGroups);
}

void LayerPanel::setSelectedBlend(QPainter::CompositionMode blend)
{
    QSet<int> selectionLayers;
    QSet<quint32> selectionGroups;
    captureSelectedItems(selectionLayers, selectionGroups);

    QVector<int> layerIndices;
    QVector<quint32> groupIds;
    QSet<quint32> selectedGroups;
    for (quint32 id : selectionGroups) {
        if (id != 0 && m_doc->group(id)) {
            selectedGroups.insert(id);
            groupIds.append(id);
        }
    }

    for (int index : selectionLayers) {
        if (index < 0 || index >= m_doc->layerCount())
            continue;
        const quint32 groupId = m_doc->layer(index).groupId;
        // O cabeçalho da pasta já inclui todos os seus membros.
        if (groupId == 0 || !selectedGroups.contains(groupId))
            layerIndices.append(index);
    }

    if (layerIndices.isEmpty() && groupIds.isEmpty()) {
        QToolTip::showText(
            QCursor::pos(),
            tr("Selecione uma ou mais camadas ou pastas primeiro."),
            m_list);
        return;
    }

    m_canvas->finishInteraction();
    if (!m_doc->setItemsBlend(layerIndices, groupIds, blend)) {
        QToolTip::showText(
            QCursor::pos(),
            tr("Nenhuma camada compatível precisou ser alterada."),
            m_list);
    }
    restoreSelectedItems(selectionLayers, selectionGroups);
}

void LayerPanel::setSelectedLabelColor(const QColor &color)
{
    QSet<int> selectionLayers;
    QSet<quint32> selectionGroups;
    captureSelectedItems(selectionLayers, selectionGroups);

    QVector<int> layerIndices;
    QVector<quint32> groupIds;
    QSet<quint32> selectedGroups;
    for (quint32 id : selectionGroups) {
        if (id != 0 && m_doc->group(id)) {
            selectedGroups.insert(id);
            groupIds.append(id);
        }
    }

    for (int index : selectionLayers) {
        if (index < 0 || index >= m_doc->layerCount())
            continue;
        const quint32 groupId = m_doc->layer(index).groupId;
        // O cabeçalho já representa todos os membros da pasta.
        if (groupId == 0 || !selectedGroups.contains(groupId))
            layerIndices.append(index);
    }

    if (layerIndices.isEmpty() && groupIds.isEmpty()) {
        QToolTip::showText(
            QCursor::pos(),
            tr("Selecione uma ou mais camadas ou pastas primeiro."),
            m_list);
        return;
    }

    m_canvas->finishInteraction();
    if (!m_doc->setItemsLabelColor(layerIndices, groupIds, color)) {
        QToolTip::showText(
            QCursor::pos(),
            tr("Os itens selecionados já possuem essa etiqueta."),
            m_list);
    }
    restoreSelectedItems(selectionLayers, selectionGroups);
}

void LayerPanel::toggleSelectedMasks()
{
    const QList<QListWidgetItem *> selected = m_list->selectedItems();
    QSet<int> selectionLayers;
    QSet<quint32> selectionGroups;
    captureSelectedItems(selectionLayers, selectionGroups);
    QVector<int> layerIndices;
    QVector<quint32> groupIds;
    QSet<quint32> selectedGroups;

    for (const QListWidgetItem *item : selected) {
        if (item->data(ItemKindRole).toInt() != GroupItem)
            continue;
        const quint32 id = item->data(ItemDataRole).toUInt();
        if (id != 0 && m_doc->group(id) && !selectedGroups.contains(id)) {
            selectedGroups.insert(id);
            groupIds.append(id);
        }
    }

    for (const QListWidgetItem *item : selected) {
        if (item->data(ItemKindRole).toInt() != LayerItem)
            continue;
        const int index = item->data(ItemDataRole).toInt();
        if (index < 0 || index >= m_doc->layerCount())
            continue;
        const quint32 groupId = m_doc->layer(index).groupId;
        if (groupId == 0 || !selectedGroups.contains(groupId))
            layerIndices.append(index);
    }

    QSet<int> targetIndices;
    for (int index : layerIndices)
        targetIndices.insert(index);
    for (quint32 id : groupIds) {
        for (int i = 0; i < m_doc->layerCount(); ++i) {
            if (m_doc->layer(i).groupId == id)
                targetIndices.insert(i);
        }
    }

    bool hasMask = false;
    bool allEnabled = true;
    for (int index : targetIndices) {
        const Layer &layer = m_doc->layer(index);
        if (layer.mask.isNull())
            continue;
        hasMask = true;
        allEnabled = allEnabled && layer.maskEnabled;
    }

    if (!hasMask) {
        QToolTip::showText(
            QCursor::pos(),
            tr("A seleção não contém máscaras para ativar ou desativar."),
            m_list);
        return;
    }

    const bool enabled = !allEnabled;
    if (!m_doc->setItemsMaskEnabled(layerIndices, groupIds, enabled)) {
        QToolTip::showText(
            QCursor::pos(),
            tr("As máscaras selecionadas já estão nesse estado."),
            m_list);
    }
    restoreSelectedItems(selectionLayers, selectionGroups);
}

void LayerPanel::moveSelectedItemsToEdge(bool toTop)
{
    const QList<QListWidgetItem *> selected = m_list->selectedItems();
    QVector<int> sourceIndices;
    QSet<int> selectedLayerIndices;
    QSet<quint32> selectedGroups;

    for (const QListWidgetItem *item : selected) {
        if (item->data(ItemKindRole).toInt() != GroupItem)
            continue;
        const quint32 id = item->data(ItemDataRole).toUInt();
        if (id != 0)
            selectedGroups.insert(id);
    }

    for (const QListWidgetItem *item : selected) {
        if (item->data(ItemKindRole).toInt() != LayerItem)
            continue;
        const int index = item->data(ItemDataRole).toInt();
        if (index <= 0 || index >= m_doc->layerCount())
            continue;
        selectedLayerIndices.insert(index);
        const quint32 groupId = m_doc->layer(index).groupId;
        if (groupId == 0 || !selectedGroups.contains(groupId))
            sourceIndices.append(index);
    }

    for (quint32 id : selectedGroups) {
        int highestIndex = -1;
        for (int i = 1; i < m_doc->layerCount(); ++i) {
            if (m_doc->layer(i).groupId == id)
                highestIndex = i;
        }
        if (highestIndex >= 1)
            sourceIndices.append(highestIndex);
    }

    if (sourceIndices.isEmpty()) {
        QToolTip::showText(
            QCursor::pos(),
            tr("Selecione uma ou mais camadas ou pastas para reordenar."),
            m_list);
        return;
    }

    const quint32 previousSelectedGroup = m_selectedGroupId;
    m_selectedGroupId = selectedGroups.size() == 1
        ? *selectedGroups.cbegin() : 0;
    QVector<int> oldToNew;
    if (!m_doc->moveItemsToEdge(sourceIndices, toTop, &oldToNew)) {
        m_selectedGroupId = previousSelectedGroup;
        QToolTip::showText(
            QCursor::pos(),
            tr("Não foi possível mover a seleção. Verifique se os itens estão desbloqueados."),
            m_list);
        return;
    }

    // A atualização da lista é síncrona; restaure as linhas selecionadas pelo
    // mapeamento de índices e os cabeçalhos pelo ID estável da pasta.
    for (int row = 0; row < m_list->count(); ++row) {
        QListWidgetItem *item = m_list->item(row);
        const int kind = item->data(ItemKindRole).toInt();
        if (kind == GroupItem) {
            if (selectedGroups.contains(item->data(ItemDataRole).toUInt()))
                item->setSelected(true);
            continue;
        }
        if (kind != LayerItem)
            continue;
        const int newIndex = item->data(ItemDataRole).toInt();
        for (int oldIndex : selectedLayerIndices) {
            if (oldIndex >= 0 && oldIndex < oldToNew.size()
                && oldToNew.at(oldIndex) == newIndex) {
                item->setSelected(true);
                break;
            }
        }
    }
}

void LayerPanel::moveSelectedItemsByStep(int delta)
{
    const QList<QListWidgetItem *> selected = m_list->selectedItems();
    QVector<int> sourceIndices;
    QSet<int> selectedLayerIndices;
    QSet<quint32> selectedGroups;

    for (const QListWidgetItem *item : selected) {
        if (item->data(ItemKindRole).toInt() != GroupItem)
            continue;
        const quint32 id = item->data(ItemDataRole).toUInt();
        if (id != 0)
            selectedGroups.insert(id);
    }

    for (const QListWidgetItem *item : selected) {
        if (item->data(ItemKindRole).toInt() != LayerItem)
            continue;
        const int index = item->data(ItemDataRole).toInt();
        if (index <= 0 || index >= m_doc->layerCount())
            continue;
        selectedLayerIndices.insert(index);
        sourceIndices.append(index);
    }

    for (quint32 id : selectedGroups) {
        int highestIndex = -1;
        for (int i = 1; i < m_doc->layerCount(); ++i) {
            if (m_doc->layer(i).groupId == id)
                highestIndex = i;
        }
        if (highestIndex >= 1)
            sourceIndices.append(highestIndex);
    }

    if (sourceIndices.isEmpty()) {
        QToolTip::showText(
            QCursor::pos(),
            tr("Selecione uma ou mais camadas ou pastas para reordenar."),
            m_list);
        return;
    }

    const quint32 previousSelectedGroup = m_selectedGroupId;
    m_selectedGroupId = selectedGroups.size() == 1
        ? *selectedGroups.cbegin() : 0;
    QVector<int> oldToNew;
    if (!m_doc->moveItemsByStep(sourceIndices, delta, &oldToNew)) {
        m_selectedGroupId = previousSelectedGroup;
        QToolTip::showText(
            QCursor::pos(),
            tr("A seleção já está nesse limite ou contém itens bloqueados."),
            m_list);
        return;
    }

    for (int row = 0; row < m_list->count(); ++row) {
        QListWidgetItem *item = m_list->item(row);
        const int kind = item->data(ItemKindRole).toInt();
        if (kind == GroupItem) {
            if (selectedGroups.contains(item->data(ItemDataRole).toUInt()))
                item->setSelected(true);
            continue;
        }
        if (kind != LayerItem)
            continue;
        const int newIndex = item->data(ItemDataRole).toInt();
        for (int oldIndex : selectedLayerIndices) {
            if (oldIndex >= 0 && oldIndex < oldToNew.size()
                && oldToNew.at(oldIndex) == newIndex) {
                item->setSelected(true);
                break;
            }
        }
    }
}

void LayerPanel::duplicateSelectedItems()
{
    const QList<QListWidgetItem *> selected = m_list->selectedItems();
    QVector<int> layerIndices;
    QVector<quint32> groupIds;
    QSet<quint32> selectedGroups;

    for (const QListWidgetItem *item : selected) {
        if (item->data(ItemKindRole).toInt() != GroupItem)
            continue;
        const quint32 id = item->data(ItemDataRole).toUInt();
        if (id != 0 && !selectedGroups.contains(id)) {
            selectedGroups.insert(id);
            groupIds.append(id);
        }
    }

    for (const QListWidgetItem *item : selected) {
        if (item->data(ItemKindRole).toInt() != LayerItem)
            continue;
        const int index = item->data(ItemDataRole).toInt();
        if (index < 0 || index >= m_doc->layerCount())
            continue;
        const quint32 groupId = m_doc->layer(index).groupId;
        if (groupId != 0) {
            if (selectedGroups.contains(groupId))
                continue;
            QToolTip::showText(
                QCursor::pos(),
                tr("Para duplicar uma pasta, selecione o cabeçalho dela."),
                m_list);
            return;
        }
        layerIndices.append(index);
    }

    if (layerIndices.isEmpty() && groupIds.isEmpty()) {
        QToolTip::showText(
            QCursor::pos(),
            tr("Selecione uma ou mais camadas soltas ou cabeçalhos de pastas."),
            m_list);
        return;
    }

    if (!m_doc->duplicateItems(layerIndices, groupIds)) {
        QToolTip::showText(
            QCursor::pos(),
            tr("Não foi possível duplicar: verifique os limites do documento e a seleção."),
            m_list);
    }
}

void LayerPanel::removeSelectedItems()
{
    const QList<QListWidgetItem *> selected = m_list->selectedItems();
    QVector<int> layerIndices;
    QVector<quint32> groupIds;
    QSet<quint32> selectedGroups;

    for (const QListWidgetItem *item : selected) {
        if (item->data(ItemKindRole).toInt() != GroupItem)
            continue;
        const quint32 id = item->data(ItemDataRole).toUInt();
        if (id != 0 && !selectedGroups.contains(id)) {
            selectedGroups.insert(id);
            groupIds.append(id);
        }
    }

    for (const QListWidgetItem *item : selected) {
        if (item->data(ItemKindRole).toInt() != LayerItem)
            continue;
        const int index = item->data(ItemDataRole).toInt();
        if (index < 0 || index >= m_doc->layerCount())
            continue;
        const quint32 groupId = m_doc->layer(index).groupId;
        if (groupId != 0) {
            if (selectedGroups.contains(groupId))
                continue;
            QToolTip::showText(
                QCursor::pos(),
                tr("Para excluir uma pasta, selecione o cabeçalho dela."),
                m_list);
            return;
        }
        layerIndices.append(index);
    }

    if (layerIndices.isEmpty() && groupIds.isEmpty()) {
        QToolTip::showText(
            QCursor::pos(),
            tr("Selecione uma ou mais camadas ou pastas primeiro."),
            m_list);
        return;
    }

    if (!m_doc->removeItems(layerIndices, groupIds)) {
        QToolTip::showText(
            QCursor::pos(),
            tr("Não é possível excluir todos os itens ou uma camada dentro de uma pasta isoladamente."),
            m_list);
    }
}

void LayerPanel::createGroupFromSelection()
{
    QVector<int> indices;
    for (QListWidgetItem *item : m_list->selectedItems()) {
        if (item->data(ItemKindRole).toInt() == LayerItem)
            indices.append(item->data(ItemDataRole).toInt());
    }
    if (indices.size() < 2) {
        QToolTip::showText(QCursor::pos(),
                           tr("Selecione pelo menos duas camadas para criar uma pasta."), m_list);
        return;
    }

    bool accepted = false;
    const QString name = QInputDialog::getText(
        this, tr("Nova pasta de camadas"), tr("Nome da pasta:"),
        QLineEdit::Normal, tr("Grupo"), &accepted);
    if (!accepted)
        return;
    if (!m_doc->createGroup(indices, name)) {
        QToolTip::showText(
            QCursor::pos(),
            tr("As camadas precisam ser contíguas e ainda não podem pertencer a outra pasta."),
            m_list);
        return;
    }
}

void LayerPanel::refresh()
{
    m_refreshing = true;
    m_list->clear();
    const QVector<int> resolvedClippingBases = clippingBases(m_doc->layers());
    QVector<QStringList> clippingDependents(m_doc->layerCount());
    for (int i = 0; i < resolvedClippingBases.size(); ++i) {
        const int base = resolvedClippingBases.at(i);
        if (base >= 0)
            clippingDependents[base].append(m_doc->layer(i).name);
    }

    QSet<quint32> existingGroups;
    for (const LayerGroup &group : m_doc->groups())
        existingGroups.insert(group.id);
    for (auto it = m_collapsedGroups.begin(); it != m_collapsedGroups.end();) {
        if (!existingGroups.contains(*it))
            it = m_collapsedGroups.erase(it);
        else
            ++it;
    }

    const QString filter = m_search ? m_search->text().trimmed().toCaseFolded()
                                    : QString();
    const int stateFilter = m_stateFilter ? m_stateFilter->currentData().toInt() : 0;
    const bool hasActiveFilter = !filter.isEmpty() || stateFilter != 0;
    const auto matchesLayerState = [this, stateFilter, &resolvedClippingBases](int index) {
        const Layer &candidate = m_doc->layer(index);
        switch (stateFilter) {
        case 1: return m_doc->isLayerShown(index);
        case 2: return !m_doc->isLayerShown(index);
        case 3: return !candidate.mask.isNull();
        case 4: return resolvedClippingBases.at(index) >= 0;
        case 5: return candidate.alphaLock;
        case 6: return candidate.labelColor.isValid();
        case 7: return m_doc->isLayerLocked(index);
        case 8: return candidate.adjustments.enabled;
        case 9: return candidate.adjustmentLayer;
        default: return true;
        }
    };

    QSet<quint32> matchingGroups;
    for (const LayerGroup &group : m_doc->groups()) {
        const bool groupNameMatches = filter.isEmpty()
            || group.name.toCaseFolded().contains(filter);
        for (int i = 0; i < m_doc->layerCount(); ++i) {
            const Layer &candidate = m_doc->layer(i);
            if (candidate.groupId != group.id || !matchesLayerState(i))
                continue;
            if (groupNameMatches || candidate.name.toCaseFolded().contains(filter)) {
                matchingGroups.insert(group.id);
                break;
            }
        }
    }

    QSet<quint32> shownGroups;
    for (int i = m_doc->layerCount() - 1; i >= 0; --i) {
        const Layer &layer = m_doc->layer(i);
        if (!matchesLayerState(i))
            continue;

        const quint32 groupId = layer.groupId;
        if (groupId != 0) {
            const LayerGroup *group = m_doc->group(groupId);
            if (!group || !matchingGroups.contains(groupId))
                continue;
            if (!filter.isEmpty() && !group->name.toCaseFolded().contains(filter)
                && !layer.name.toCaseFolded().contains(filter))
                continue;
            if (!shownGroups.contains(groupId)) {
                shownGroups.insert(groupId);
                const bool collapsed = m_collapsedGroups.contains(groupId);
                auto *header = new QListWidgetItem(
                    folderThumbnail(),
                    (collapsed ? QStringLiteral("▸ ") : QStringLiteral("▾ "))
                        + (group->locked ? QStringLiteral("🔒 ") : QString())
                        + group->name, m_list);
                header->setData(ItemKindRole, GroupItem);
                header->setData(ItemDataRole, groupId);
                Qt::ItemFlags headerFlags = header->flags() | Qt::ItemIsUserCheckable
                    | Qt::ItemIsEditable;
                if (!hasActiveFilter) {
                    headerFlags |= Qt::ItemIsDragEnabled;
                    header->setToolTip(tr("Arraste para mover a pasta inteira."));
                } else {
                    headerFlags &= ~Qt::ItemIsDragEnabled;
                    header->setToolTip(tr("Limpe os filtros para reordenar as pastas."));
                }
                if (group->locked)
                    header->setToolTip(header->toolTip()
                        + tr("\nPasta bloqueada: edição, exclusão e movimentação dos membros estão protegidas."));
                header->setFlags(headerFlags);
                header->setCheckState(group->visible ? Qt::Checked : Qt::Unchecked);
                header->setSizeHint(QSize(0, 48));
                header->setBackground(QColor("#29333f"));
                header->setForeground(QColor("#a8d4ff"));
                QFont font = header->font();
                font.setBold(true);
                header->setFont(font);
            }
            if (m_collapsedGroups.contains(groupId))
                continue;
        } else if (!filter.isEmpty() && !layer.name.toCaseFolded().contains(filter)) {
            continue;
        }

        const int clippedBaseIndex = resolvedClippingBases.at(i);
        const bool clipped = clippedBaseIndex >= 0;
        const QStringList dependentLayers = clippingDependents.at(i);
        auto *item = new QListWidgetItem(
            layerThumbnail(layer.image, layer.mask, layer.maskEnabled,
                           groupId != 0, clipped, dependentLayers.size(),
                           layer.labelColor, layer.adjustments,
                           layer.adjustmentLayer, layer.effects,
                           i == m_doc->activeIndex() && m_canvas->editingMask()
                               && !m_doc->isLayerLocked(i)),
            (groupId != 0 ? QStringLiteral("↳ ") : QString())
                + (layer.adjustmentLayer ? QStringLiteral("◇ ") : QString()) + layer.name, m_list);
        item->setSizeHint(QSize(0, 62));
        item->setData(ItemKindRole, LayerItem);
        item->setData(ItemDataRole, i);
        item->setData(ItemGroupRole, groupId);
        item->setData(ItemHasMaskRole, !layer.mask.isNull());
        item->setData(LayerLabelColorRole, layer.labelColor);
        item->setData(LayerClippingDependentsRole, dependentLayers);
        item->setData(LayerClippingBaseRole, clippedBaseIndex);
        {
            QStringList info;
            info << QStringLiteral("%1%").arg(qRound(layer.opacity * 100.0))
                 << blendModeName(layer.blend);
            if (m_doc->isLayerLocked(i))
                info << QStringLiteral("🔒");
            if (layer.alphaLock)
                info << QStringLiteral("α");
            if (clipped)
                info << tr("✂ base: %1").arg(m_doc->layer(clippedBaseIndex).name);
            if (!dependentLayers.isEmpty())
                info << tr("base de recorte (%1)").arg(dependentLayers.size());
            if (!layer.mask.isNull())
                info << (layer.maskEnabled ? tr("máscara") : tr("máscara desativada"));
            if (layer.adjustmentLayer)
                info << tr("ajuste");
            item->setData(LayerInfoRole, info.join(QStringLiteral(" · ")));
        }
        Qt::ItemFlags flags = item->flags() | Qt::ItemIsUserCheckable | Qt::ItemIsEditable;
        if (groupId == 0) {
            if (!hasActiveFilter) {
                flags |= Qt::ItemIsDragEnabled;
                item->setToolTip(tr("Arraste para reordenar esta camada."));
            } else {
                flags &= ~Qt::ItemIsDragEnabled;
                item->setToolTip(tr("Limpe os filtros para reordenar as camadas."));
            }
        } else {
            flags &= ~Qt::ItemIsDragEnabled;
            item->setToolTip(tr("Para mover a pasta, arraste o cabeçalho."));
        }
        QString hint = item->toolTip() + tr("\nDuplo clique ou F2 para renomear.");
        hint += tr("\nClique com o botão direito para definir a cor da etiqueta.");
        if (layer.labelColor.isValid())
            hint += tr("\nEsta camada possui uma etiqueta colorida.");
        if (clipped)
            hint += tr("\nRecortada pela camada: %1.")
                .arg(m_doc->layer(clippedBaseIndex).name);
        if (!dependentLayers.isEmpty())
            hint += tr("\nBase de recorte usada por %1 camada(s): %2.")
                .arg(dependentLayers.size())
                .arg(dependentLayers.join(QStringLiteral(", ")));
        if (!layer.mask.isNull()) {
            hint += layer.maskEnabled
                ? tr("\nMáscara raster ativa: branco revela e preto oculta. Clique na miniatura da máscara para editá-la; clique na arte para voltar aos pixels.")
                : tr("\nMáscara raster desativada: os dados foram preservados e não afetam a composição. Clique na miniatura para editá-la; use Ativar máscara para voltar a aplicá-la.");
        }
        if (m_doc->isLayerLocked(i))
            hint += tr("\nEdição bloqueada: pixels, máscaras e filtros não podem ser alterados.");
        if (layer.adjustments.enabled)
            hint += tr("\nAjustes não destrutivos de cor ativos.");
        if (layer.adjustmentLayer)
            hint += tr("\nEsta camada modifica a composição abaixo. Pintura direta não é permitida.");
        item->setToolTip(hint);
        item->setFlags(flags);
        item->setCheckState(layer.visible ? Qt::Checked : Qt::Unchecked);
    }

    if (m_selectedGroupId != 0 && !m_doc->group(m_selectedGroupId))
        m_selectedGroupId = 0;

    int activeRow = -1;
    for (int row = 0; row < m_list->count(); ++row) {
        QListWidgetItem *item = m_list->item(row);
        if (m_selectedGroupId != 0
            && item->data(ItemKindRole).toInt() == GroupItem
            && item->data(ItemDataRole).toUInt() == m_selectedGroupId) {
            activeRow = row;
            break;
        }
        if (m_selectedGroupId == 0
            && item->data(ItemKindRole).toInt() == LayerItem
            && item->data(ItemDataRole).toInt() == m_doc->activeIndex()) {
            activeRow = row;
            break;
        }
    }
    if (activeRow >= 0)
        m_list->setCurrentRow(activeRow);

    refreshProperties();
    refreshBackground();
    refreshSelectionRow();
    {
        const QSignalBlocker blocker(m_soloButton);
        m_soloButton->setChecked(m_doc->soloMode());
    }
    m_refreshing = false;
    refreshBatchSelectionStatus();
}

// A camada de baixo funciona como papel quando é uma cor lisa ou está vazia.
bool LayerPanel::backgroundIsPaper(QColor *color) const
{
    if (m_doc->layerCount() == 0)
        return false;
    const Layer &base = m_doc->layer(0);
    if (!base.object.isEmpty() || base.adjustmentLayer || !base.mask.isNull())
        return false;
    const QImage &image = base.image;
    if (image.isNull())
        return false;
    // O resultado fica guardado enquanto os pixels não mudam (cada traço gera outra chave).
    if (m_paperKey != image.cacheKey()) {
        m_paperKey = image.cacheKey();
        m_paperResult = true;
        const QRgb first = image.pixel(0, 0);
        m_paperColor = QColor::fromRgba(first);
        for (int y = 0; y < image.height() && m_paperResult; ++y) {
            const QRgb *line = reinterpret_cast<const QRgb *>(image.constScanLine(y));
            for (int x = 0; x < image.width(); ++x) {
                if (line[x] != first) {
                    m_paperResult = false;
                    break;
                }
            }
        }
    }
    if (m_paperResult && color)
        *color = m_paperColor;
    return m_paperResult;
}

void LayerPanel::applyBackground(int kind)
{
    QColor current;
    if (!backgroundIsPaper(&current)) {
        refreshBackground();
        QToolTip::showText(QCursor::pos(),
                           tr("A camada de baixo tem desenho; crie uma camada de fundo lisa para usar o papel."));
        return;
    }
    QColor color = Qt::white;
    if (kind == 4) {
        color = QColorDialog::getColor(current.alpha() > 0 ? current : QColor(Qt::white), this,
                                       tr("Cor do papel"));
        if (!color.isValid()) {
            refreshBackground();
            return;
        }
    }
    m_doc->beginUndoMacro(tr("Fundo"));
    if (kind == 0 || kind == 4) {
        QImage fill = m_doc->layer(0).image;
        fill.fill(color);
        m_doc->replacePixels(0, fill.rect(), fill, tr("Cor do fundo"));
        m_doc->setLayerVisible(0, true);
    } else {
        m_canvas->setCheckerStyle(kind == 1 ? 0 : kind == 2 ? 1 : 2);
        m_doc->setLayerVisible(0, false);
    }
    m_doc->endUndoMacro();
    refreshBackground();
}

void LayerPanel::refreshBackground()
{
    if (!m_backgroundGroup)
        return;
    QColor color;
    const bool paper = backgroundIsPaper(&color);
    int checked = -1;
    if (paper) {
        if (!m_doc->layer(0).visible)
            checked = m_canvas->checkerStyle() == 0 ? 1 : m_canvas->checkerStyle() == 1 ? 2 : 3;
        else
            checked = color == QColor(Qt::white) ? 0 : 4;
    }
    for (QAbstractButton *button : m_backgroundGroup->buttons()) {
        button->setEnabled(paper);
        const QSignalBlocker blocker(button);
        button->setChecked(m_backgroundGroup->id(button) == checked);
    }
}

void LayerPanel::refreshSelectionRow()
{
    if (m_revealSelectionMaskAction)
        m_revealSelectionMaskAction->setEnabled(m_canvas->hasSelection());
    if (m_hideSelectionMaskAction)
        m_hideSelectionMaskAction->setEnabled(m_canvas->hasSelection());
    if (!m_selectionPreview || !m_selectionStatus)
        return;
    const QSize box(88, 52);
    QPixmap pixmap(box);
    pixmap.fill(Qt::transparent);
    QPainter p(&pixmap);
    p.setRenderHint(QPainter::Antialiasing, true);
    QPainterPath frame;
    frame.addRoundedRect(QRectF(0, 0, box.width(), box.height()), 6, 6);
    p.setClipPath(frame);
    for (int y = 0; y < box.height(); y += 8)
        for (int x = 0; x < box.width(); x += 8)
            p.fillRect(x, y, 8, 8, ((x + y) / 8) % 2 ? QColor(188, 188, 192) : QColor(232, 232, 236));
    const QSize docSize = m_doc->size();
    const QPainterPath selection = m_canvas->currentSelectionPath();
    if (!selection.isEmpty() && docSize.width() > 0 && docSize.height() > 0) {
        const qreal scale = std::min(box.width() / qreal(docSize.width()),
                                     box.height() / qreal(docSize.height()));
        const QSizeF fit(docSize.width() * scale, docSize.height() * scale);
        const QPointF origin((box.width() - fit.width()) / 2, (box.height() - fit.height()) / 2);
        p.translate(origin);
        p.scale(scale, scale);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(255, 105, 125, 170));
        p.drawPath(selection);
    }
    p.end();
    m_selectionPreview->setIcon(QIcon(pixmap));

    const bool has = m_canvas->hasSelection();
    if (has) {
        const QRect area = m_canvas->selectionArea();
        m_selectionStatus->setText(tr("Seleção ativa · %1 × %2 px").arg(area.width()).arg(area.height()));
    } else {
        m_selectionStatus->setText(tr("Sem seleção"));
    }
    for (const char *name : {"layerSelectionInvert", "layerSelectionClear", "layerSelectionSubtract",
                             "layerSelectionIntersect"}) {
        if (auto *button = findChild<QToolButton *>(QString::fromLatin1(name)))
            button->setEnabled(has || QLatin1String(name) == QLatin1String("layerSelectionInvert"));
    }
}

void LayerPanel::refreshBatchSelectionStatus()
{
    if (!m_batchSelectionStatus || !m_list)
        return;

    QSet<quint32> selectedGroups;
    QSet<int> selectedLayers;
    for (const QListWidgetItem *item : m_list->selectedItems()) {
        const int kind = item->data(ItemKindRole).toInt();
        if (kind == GroupItem) {
            const quint32 id = item->data(ItemDataRole).toUInt();
            if (id != 0 && m_doc->group(id))
                selectedGroups.insert(id);
        } else if (kind == LayerItem) {
            const int index = item->data(ItemDataRole).toInt();
            if (index >= 0 && index < m_doc->layerCount())
                selectedLayers.insert(index);
        }
    }

    // Um cabeçalho já inclui os membros da pasta. Não os conte novamente
    // quando a seleção também contém linhas individuais desses membros.
    QSet<int> standaloneLayers;
    for (int index : selectedLayers) {
        const quint32 parentId = m_doc->layer(index).groupId;
        if (parentId == 0 || !selectedGroups.contains(parentId))
            standaloneLayers.insert(index);
    }

    QStringList parts;
    if (!selectedGroups.isEmpty()) {
        const int count = selectedGroups.size();
        parts.append(count == 1 ? tr("1 pasta") : tr("%1 pastas").arg(count));
    }
    if (!standaloneLayers.isEmpty()) {
        const int count = standaloneLayers.size();
        parts.append(count == 1 ? tr("1 camada") : tr("%1 camadas").arg(count));
    }

    m_batchSelectionStatus->setText(
        parts.isEmpty() ? tr("Nenhum item selecionado")
                        : tr("Seleção em lote: %1").arg(parts.join(QStringLiteral(" · "))));
    m_batchSelectionStatus->setAccessibleDescription(
        parts.isEmpty()
            ? tr("Nenhuma camada ou pasta selecionada para operações em lote.")
            : tr("Pastas selecionadas: %1. Camadas avulsas selecionadas: %2. "
                 "Uma pasta inclui todos os seus membros nas operações em lote.")
                  .arg(selectedGroups.size()).arg(standaloneLayers.size()));
}

void LayerPanel::showMaskControls(bool isLayer, bool hasMask)
{
    m_addMaskButton->setVisible(isLayer && !hasMask);
    for (QWidget *widget : {static_cast<QWidget *>(m_removeMaskButton),
                            static_cast<QWidget *>(m_invertMaskButton),
                            static_cast<QWidget *>(m_applyMaskButton),
                            static_cast<QWidget *>(m_maskEnabled),
                            static_cast<QWidget *>(m_editMask)})
        widget->setVisible(hasMask);
}

void LayerPanel::refreshProperties()
{
    const bool previousRefreshing = m_refreshing;
    m_refreshing = true;
    if (m_selectedGroupId != 0) {
        const LayerGroup *group = m_doc->group(m_selectedGroupId);
        if (group) {
            m_opacity->setValue(qRound(group->opacity * 100));
            m_blend->setEnabled(false);
            m_clipping->setEnabled(false);
            m_clippingBaseSelector->setEnabled(false);
            m_alphaLock->setEnabled(false);
            m_layerLocked->setText(tr("Bloquear edição da pasta"));
            m_layerLocked->setToolTip(
                tr("Protege todos os membros da pasta contra edição, exclusão e movimentação."));
            m_layerLocked->setChecked(group->locked);
            m_layerLocked->setEnabled(true);
            m_layerAdjustmentsButton->setEnabled(false);
            m_layerEffectsButton->setEnabled(false);
            m_editMask->setChecked(false);
            if (auto *mergeButton = findChild<QToolButton *>(QStringLiteral("mergeLayerButton")))
                mergeButton->setEnabled(false);
            m_maskEnabled->setEnabled(false);
            m_editMask->setEnabled(false);
            m_addMaskButton->setEnabled(false);
            m_removeMaskButton->setEnabled(false);
            m_invertMaskButton->setEnabled(false);
            m_applyMaskButton->setEnabled(false);
            m_canvas->setEditingMask(false);
            showMaskControls(false, false);
            m_refreshing = previousRefreshing;
            return;
        }
        m_selectedGroupId = 0;
    }
    const Layer &activeLayer = m_doc->activeLayer();
    const bool adjustmentLayer = activeLayer.adjustmentLayer;
    const bool contentLocked = m_doc->isLayerLocked(m_doc->activeIndex());
    const LayerGroup *parentGroup = m_doc->group(activeLayer.groupId);
    const bool inheritedLock = parentGroup && parentGroup->locked;
    m_opacity->setValue(qRound(activeLayer.opacity * 100));
    m_blend->setEnabled(!adjustmentLayer);
    {
        int blendRow = m_blend->findData(int(activeLayer.blend));
        if (blendRow < 0)
            blendRow = m_blend->findData(int(QPainter::CompositionMode_SourceOver));
        m_blend->setCurrentIndex(blendRow);
    }
    m_clipping->setChecked(activeLayer.clipping);
    m_clipping->setEnabled(m_doc->activeIndex() > 0 && !adjustmentLayer);
    {
        const QSignalBlocker blocker(m_clippingBaseSelector);
        m_clippingBaseSelector->clear();
        for (int i = 0; i < m_doc->activeIndex(); ++i) {
            const Layer &candidate = m_doc->layer(i);
            if (candidate.adjustmentLayer || candidate.clipping)
                continue;
            m_clippingBaseSelector->addItem(
                QStringLiteral("%1 · %2").arg(i + 1).arg(candidate.name),
                QVariant::fromValue<qulonglong>(candidate.id));
        }
        const int selected = m_clippingBaseSelector->findData(
            QVariant::fromValue<qulonglong>(activeLayer.clippingBaseId));
        if (selected >= 0)
            m_clippingBaseSelector->setCurrentIndex(selected);
        else if (m_clippingBaseSelector->count() > 0)
            m_clippingBaseSelector->setCurrentIndex(0);
    }
    m_clippingBaseSelector->setEnabled(activeLayer.clipping
        && !adjustmentLayer && m_clippingBaseSelector->count() > 0);
    m_alphaLock->setChecked(activeLayer.alphaLock);
    m_alphaLock->setEnabled(!adjustmentLayer);
    m_layerLocked->setText(tr("Bloquear edição da camada"));
    m_layerLocked->setToolTip(inheritedLock
        ? tr("Esta camada está protegida pelo bloqueio da pasta. Desbloqueie a pasta para editar.")
        : tr("Impede alterar pixels, máscaras e aplicar filtros destrutivos."));
    m_layerLocked->setEnabled(!adjustmentLayer && !inheritedLock);
    m_layerLocked->setChecked(m_doc->isLayerLocked(m_doc->activeIndex()));
    if (auto *mergeButton = findChild<QToolButton *>(QStringLiteral("mergeLayerButton"))) {
        const int index = m_doc->activeIndex();
        mergeButton->setEnabled(index > 0 && !activeLayer.adjustmentLayer
            && !m_doc->layer(index - 1).adjustmentLayer
            && activeLayer.groupId == m_doc->layer(index - 1).groupId
            && !m_doc->isLayerLocked(index)
            && !m_doc->isLayerLocked(index - 1));
    }
    if (auto *deleteButton = findChild<QToolButton *>(QStringLiteral("deleteLayerButton")))
        deleteButton->setEnabled(m_doc->layerCount() > 1
                                 && !m_doc->isLayerLocked(m_doc->activeIndex()));
    m_layerAdjustmentsButton->setEnabled(!contentLocked);
    m_layerEffectsButton->setEnabled(!adjustmentLayer && !contentLocked);
    const Layer &active = m_doc->activeLayer();
    const bool hasMask = !active.mask.isNull();
    m_maskEnabled->setEnabled(hasMask);
    m_maskEnabled->setChecked(hasMask && active.maskEnabled);
    m_editMask->setEnabled(hasMask && !contentLocked);
    m_addMaskButton->setEnabled(!hasMask && !contentLocked);
    m_removeMaskButton->setEnabled(hasMask && !contentLocked);
    m_invertMaskButton->setEnabled(hasMask && !contentLocked);
    const bool canApplyMask = hasMask && active.maskEnabled && !contentLocked
        && !adjustmentLayer && active.object.isEmpty()
        && !active.adjustments.enabled && !active.effects.hasEffects()
        && active.image.size() == m_doc->size();
    m_applyMaskButton->setEnabled(canApplyMask);
    showMaskControls(true, hasMask);
    if (contentLocked && m_canvas->editingMask())
        m_canvas->setEditingMask(false);
    m_editMask->setChecked(hasMask && !contentLocked && m_canvas->editingMask());
    m_canvas->setEditingMask(hasMask && !contentLocked && m_editMask->isChecked());
    m_refreshing = previousRefreshing;
}
