#include <QHash>
#include <QStyle>
#include <QStyledItemDelegate>
#include "ui/LiquifyDialog.h"
#include "ui/MangaDialogs.h"
#include "ui/ColorSliders.h"
#include "ui/ReferencePanel.h"
#include "ui/TileDialogs.h"
#include "ui/ViewOptionsPopup.h"
#include "ui/CommandPalette.h"
#include "ui/Timeline.h"
#include "ui/PageDialog.h"
#include "ui/VectorDialog.h"
#include "core/Pages.h"
#include "ui/UiKit.h"
#include "ui/Theme.h"
#include "ui/MainWindow.h"
#include "ui/AnimatedToolButton.h"

#include "core/AtomicFile.h"
#include "core/Balloon.h"
#include "core/Comic.h"
#include "core/LayerObject.h"
#include "core/Materials.h"
#include "core/Brush.h"
#include "core/FileIO.h"
#include "core/SvgExport.h"
#include "ui/ColorPicker.h"
#include "ui/CurveEditor.h"
#include "ui/LayerPanel.h"
#include "ui/Navigator.h"
#include "ui/NewCanvasDialog.h"
#include "ui/SpeedpaintDialog.h"
#include "ui/VideoExportDialog.h"
#include "ui/QuickToolWheel.h"

#include <algorithm>
#include <iterator>
#include <QTimer>
#include <QUuid>
#include <QKeyEvent>
#include <QKeySequenceEdit>
#include <QHeaderView>
#include <QTableWidget>
#include <QAbstractItemView>
#include <QCursor>
#include <QAbstractSpinBox>
#include <QSettings>
#include <QActionGroup>
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QCryptographicHash>
#include <QSet>
#include <QStandardPaths>
#include <QListWidget>
#include <QDir>
#include <QPlainTextEdit>
#include <QCloseEvent>
#include <QColorDialog>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDockWidget>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QDir>
#include <QFontComboBox>
#include <QInputDialog>
#include <QIcon>
#include <QImageReader>
#include <QFormLayout>
#include <QFrame>
#include <QGroupBox>
#include <QGraphicsOpacityEffect>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QLinearGradient>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPainter>
#include <QPropertyAnimation>
#include <QProgressDialog>
#include <QPixmap>
#include <QRegularExpression>
#include <QPushButton>
#include <QShortcut>
#include <QSlider>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QStatusBar>
#include <QUndoView>
#include <QScrollArea>
#include <QStringList>
#include <QLocale>
#include <QDateTime>
#include <QDropEvent>
#include <QMimeData>
#include <QUrl>
#include <QTabWidget>
#include <QToolButton>
#include <QToolBar>
#include <QTextEdit>
#include <QVBoxLayout>
#include <QSplitter>

#include <cmath>

class BrushPreviewWidget final : public QWidget
{
public:
    explicit BrushPreviewWidget(QWidget *parent = nullptr)
        : QWidget(parent)
    {
        setObjectName(QStringLiteral("brushPreviewWidget"));
        setMinimumHeight(94);
        setMaximumHeight(100);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        setToolTip(QStringLiteral(
            "Prévia gerada pelo motor de pincel. Pressão e inclinação são simuladas para demonstrar "
            "as dinâmicas configuradas; a coleta de cor usa uma superfície de demonstração."));
    }

    void setPreview(const BrushSettings &settings, const QColor &color)
    {
        m_settings = settings;
        m_color = color.isValid() ? color : QColor(Qt::black);
        setProperty("previewColor", m_color.name());
        setProperty("previewBrushSize", m_settings.size);
        setProperty("previewTextureIntensity", m_settings.textureIntensity);
        setProperty("previewTipShape", int(m_settings.tipShape));
        setProperty("previewPressureHardnessEnabled", m_settings.pressureHardness);
        setProperty("previewPressureHardnessMinimum", m_settings.pressureHardnessMinimum);
        setProperty("previewTiltAffectsShape", m_settings.tiltAffectsShape);
        setProperty("previewTiltShapeMinimum", m_settings.tiltShapeMinimum);
        setProperty("previewSimulatesTilt",
                    m_settings.tiltAffectsShape && m_settings.customTip.isNull());
        setProperty("previewPressureSizeEnabled", m_settings.pressureSize);
        setProperty("previewPressureOpacityEnabled", m_settings.pressureOpacity);
        setProperty("previewPressureCurve", int(m_settings.pressureCurve));
        setProperty("previewRotationFollowsStylus", m_settings.rotationFollowsStylus);
        setProperty("previewRotationFollowsTilt", m_settings.rotationFollowsTilt);
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);

        const QRectF frame = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
        painter.setPen(QPen(QColor("#50515d"), 1));
        painter.setBrush(QColor("#24252d"));
        painter.drawRoundedRect(frame, 8, 8);

        QFont heading = painter.font();
        heading.setBold(true);
        painter.setFont(heading);
        painter.setPen(QColor("#e5e5ec"));
        painter.drawText(QRectF(10, 5, width() - 20, 21),
                         Qt::AlignVCenter | Qt::AlignLeft,
                         QStringLiteral("Prévia do traço"));

        QFont detail = painter.font();
        detail.setBold(false);
        detail.setPointSizeF(qMax(7.0, detail.pointSizeF() - 1.0));
        painter.setFont(detail);
        painter.setPen(QColor("#b4b5c0"));
        painter.drawText(QRectF(10, 5, width() - 20, 21),
                         Qt::AlignVCenter | Qt::AlignRight,
                         m_color.name().toUpper());

        const QRectF sample = QRectF(rect()).adjusted(8, 29, -8, -7);
        if (sample.width() < 40 || sample.height() < 20)
            return;

        painter.save();
        painter.setClipRect(sample);
        constexpr int Cell = 10;
        for (int y = static_cast<int>(std::floor(sample.top()));
             y < static_cast<int>(std::ceil(sample.bottom())); y += Cell) {
            for (int x = static_cast<int>(std::floor(sample.left()));
                 x < static_cast<int>(std::ceil(sample.right())); x += Cell) {
                const bool alternate = ((x / Cell) + (y / Cell)) % 2 == 0;
                painter.fillRect(QRect(x, y, Cell, Cell),
                                 alternate ? QColor("#343640") : QColor("#2b2c34"));
            }
        }

        const QSize canvasSize(qMax(1, qRound(sample.width())),
                               qMax(1, qRound(sample.height())));
        BrushSettings preview = m_settings;
        const qreal requestedSize = std::isfinite(preview.size)
            ? qMax(qreal(1.0), preview.size) : qreal(12.0);
        // Limita apenas a representação visual; o tamanho real permanece intacto.
        preview.size = qMin(requestedSize, qreal(34.0));

        QImage pickupSource;
        if (preview.colorPickup > 0.0) {
            pickupSource = QImage(canvasSize, QImage::Format_ARGB32_Premultiplied);
            if (!pickupSource.isNull()) {
                QPainter pickupPainter(&pickupSource);
                QLinearGradient gradient(0, 0, canvasSize.width(), 0);
                gradient.setColorAt(0.0, QColor("#7cabc9"));
                gradient.setColorAt(0.5, QColor("#c6afd2"));
                gradient.setColorAt(1.0, QColor("#dda77d"));
                pickupPainter.fillRect(pickupSource.rect(), gradient);
            }
        }

        Stroke stroke(canvasSize, preview, m_color, pickupSource);
        constexpr int Segments = 64;
        for (int i = 0; i <= Segments; ++i) {
            const qreal t = qreal(i) / Segments;
            const qreal x = 12.0 + t * qMax(1, canvasSize.width() - 24);
            const qreal y = canvasSize.height() * 0.5
                + std::sin(t * 6.283185307179586) * canvasSize.height() * 0.16;
            const qreal pressure = 0.32 + 0.68 * std::sin(t * 3.141592653589793);
            const qreal stylusRotation = preview.rotationFollowsStylus
                ? 22.0 * std::sin(t * 3.141592653589793) : 0.0;
            const qreal tiltAngle = (preview.tiltAffectsShape || preview.rotationFollowsTilt)
                ? -28.0 : 0.0;
            const qreal tiltMagnitude = preview.tiltAffectsShape
                    && preview.customTip.isNull()
                ? 0.9 * std::sin(t * 3.141592653589793) : 0.0;
            stroke.addPoint(QPointF(x, y), pressure, stylusRotation,
                            tiltAngle, tiltMagnitude);
        }
        stroke.finish();
        painter.drawImage(sample.topLeft(), stroke.buffer());

        painter.restore();
        painter.setPen(QPen(QColor("#555661"), 1));
        painter.setBrush(Qt::NoBrush);
        painter.drawRoundedRect(sample, 5, 5);
    }

private:
    BrushSettings m_settings;
    QColor m_color = Qt::black;
};

namespace {
// Amostra do traço, desenhada com o próprio motor de pincel.
namespace {
constexpr int BrushSizeRole = Qt::UserRole + 11;

// Nome do pincel à esquerda e o tamanho padrão alinhado à direita.
class BrushSizeDelegate final : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    void paint(QPainter *painter, const QStyleOptionViewItem &option,
               const QModelIndex &index) const override
    {
        QStyleOptionViewItem opt = option;
        initStyleOption(&opt, index);
        const QString size = tr("%1 px").arg(index.data(BrushSizeRole).toInt());
        const int sizeWidth = opt.fontMetrics.horizontalAdvance(size) + 10;
        opt.text = opt.fontMetrics.elidedText(
            opt.text, Qt::ElideRight,
            qMax(20, opt.rect.width() - opt.decorationSize.width() - sizeWidth - 16));
        QApplication::style()->drawControl(QStyle::CE_ItemViewItem, &opt, painter, opt.widget);
        painter->save();
        painter->setPen(opt.state & QStyle::State_Selected ? QColor(220, 235, 255)
                                                           : QColor(150, 156, 168));
        painter->drawText(opt.rect.adjusted(0, 0, -8, 0), Qt::AlignRight | Qt::AlignVCenter, size);
        painter->restore();
    }
};
}

QIcon brushPresetIcon(const BrushPreset &preset)
{
    // As amostras só mudam quando o pincel muda; guardar evita redesenhar centenas delas.
    static QHash<QString, QIcon> cache;
    const BrushSettings &c = preset.settings;
    const QString key = QStringLiteral("%1|%2|%3|%4|%5|%6|%7|%8|%9")
        .arg(preset.name).arg(c.size).arg(c.opacity).arg(c.hardness).arg(c.spacing)
        .arg(int(c.tipShape)).arg(int(c.texturePattern))
        .arg(c.dynamics ? c.dynamics->toText() : QString())
        .arg(c.customTip.cacheKey() ^ c.customTexture.cacheKey());
    if (const auto it = cache.constFind(key); it != cache.constEnd())
        return it.value();
    const QSize size(150, 36);
    BrushSettings settings = preset.settings;
    settings.size = qBound(qreal(2.0), settings.size, qreal(20.0));
    settings.mirror = settings.mirrorVertical = false;
    settings.radial = 1;
    Stroke stroke(size, settings, QColor(235, 235, 240));
    for (int i = 0; i <= 60; ++i) {
        const qreal t = i / 60.0;
        stroke.addPoint(QPointF(14 + t * 122, 18 - 7 * std::sin(t * 6.283)),
                        0.3 + 0.7 * std::sin(t * 3.1416));
    }
    QPixmap pixmap(size);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setOpacity(qBound(qreal(0.35), preset.settings.opacity, qreal(1.0)));
    painter.drawImage(0, 0, stroke.buffer());
    painter.end();
    QIcon icon;
    icon.addPixmap(pixmap, QIcon::Normal);
    icon.addPixmap(pixmap, QIcon::Selected); // sem tingir a amostra
    cache.insert(key, icon);
    return icon;
}

struct ToolInfo {
    Canvas::Tool tool;
    const char *name;
    Icons::Id icon;
    const char *key;
};

using T = Canvas::Tool;
const ToolInfo toolInfos[] = {
    {T::Brush, QT_TRANSLATE_NOOP("MainWindow", "Pincel"), Icons::Id::Brush, "B"},
    {T::Pencil, QT_TRANSLATE_NOOP("MainWindow", "Lápis"), Icons::Id::Pencil, "P"},
    {T::Eraser, QT_TRANSLATE_NOOP("MainWindow", "Borracha"), Icons::Id::Eraser, "E"},
    {T::Smudge, QT_TRANSLATE_NOOP("MainWindow", "Borrar"), Icons::Id::Smudge, "U"},
    {T::Fill, QT_TRANSLATE_NOOP("MainWindow", "Balde"), Icons::Id::Fill, "G"},
    {T::Picker, QT_TRANSLATE_NOOP("MainWindow", "Conta-gotas"), Icons::Id::Picker, "I"},
    {T::Gradient, QT_TRANSLATE_NOOP("MainWindow", "Degradê"), Icons::Id::Gradient, "D"},
    {T::SelectRect, QT_TRANSLATE_NOOP("MainWindow", "Seleção"), Icons::Id::Select, "S"},
    {T::SelectFree, QT_TRANSLATE_NOOP("MainWindow", "Laço"), Icons::Id::Lasso, "F"},
    {T::SelectPolygon, QT_TRANSLATE_NOOP("MainWindow", "Laço poligonal"), Icons::Id::Lasso, "Shift+F"},
    {T::SelectMagnetic, QT_TRANSLATE_NOOP("MainWindow", "Laço magnético"), Icons::Id::Lasso, "Shift+M"},
    {T::SelectColor, QT_TRANSLATE_NOOP("MainWindow", "Seleção por cor"), Icons::Id::Wand, "Shift+C"},
    {T::Wand, QT_TRANSLATE_NOOP("MainWindow", "Varinha"), Icons::Id::Wand, "W"},
    {T::Move, QT_TRANSLATE_NOOP("MainWindow", "Mover"), Icons::Id::Move, "V"},
    {T::Transform, QT_TRANSLATE_NOOP("MainWindow", "Transformar"), Icons::Id::Transform, "Ctrl+T"},
    {T::Reference, QT_TRANSLATE_NOOP("MainWindow", "Referência"), Icons::Id::Reference, "K"},
    {T::Text, QT_TRANSLATE_NOOP("MainWindow", "Texto"), Icons::Id::Text, "T"},
    {T::Balloon, QT_TRANSLATE_NOOP("MainWindow", "Balão"), Icons::Id::Balloon, "Shift+B"},
    {T::Line, QT_TRANSLATE_NOOP("MainWindow", "Linha"), Icons::Id::Line, "L"},
    {T::Bezier, QT_TRANSLATE_NOOP("MainWindow", "Curva Bézier"), Icons::Id::Bezier, "C"},
    {T::Rectangle, QT_TRANSLATE_NOOP("MainWindow", "Retângulo"), Icons::Id::Rectangle, "R"},
    {T::RotatedRectangle, QT_TRANSLATE_NOOP("MainWindow", "Retângulo rotacionado"), Icons::Id::RotatedRectangle, "Shift+R"},
    {T::Ellipse, QT_TRANSLATE_NOOP("MainWindow", "Elipse"), Icons::Id::Ellipse, "O"},
    {T::Polygon, QT_TRANSLATE_NOOP("MainWindow", "Polígono"), Icons::Id::Polygon, "N"},
    {T::Star, QT_TRANSLATE_NOOP("MainWindow", "Estrela"), Icons::Id::Star, "J"},
    {T::Hand, QT_TRANSLATE_NOOP("MainWindow", "Mão"), Icons::Id::Hand, "H"},
};

void animateDialogOpening(QDialog *dialog)
{
    if (!dialog)
        return;
    dialog->setWindowOpacity(0.0);
    QTimer::singleShot(0, dialog, [dialog] {
        auto *fade = new QPropertyAnimation(dialog, "windowOpacity", dialog);
        fade->setDuration(150);
        fade->setStartValue(0.0);
        fade->setEndValue(1.0);
        fade->setEasingCurve(QEasingCurve::OutCubic);
        fade->start(QAbstractAnimation::DeleteWhenStopped);
    });
}

QToolButton *iconButton(Icons::Id icon, const QString &tip, int size = 22)
{
    auto *button = new AnimatedToolButton;
    button->setIcon(Icons::icon(icon));
    button->setIconSize(QSize(size, size));
    button->setToolTip(tip);
    button->setFocusPolicy(Qt::NoFocus);
    return button;
}

QWidget *barWidget()
{
    auto *bar = new QWidget;
    bar->setObjectName(QStringLiteral("bar"));
    bar->setAttribute(Qt::WA_StyledBackground);
    return bar;
}
} // namespace

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent),
      m_doc(new Document()),
      m_canvas(new Canvas(m_doc)),
      // O formato padrão é o nativo; os testes o trocam para isolar as preferências.
      m_settings(QSettings::defaultFormat(), QSettings::UserScope,
                 QStringLiteral("ArisPaint"), QStringLiteral("ArisPaint")),
      m_brushPresetStore(m_settings),
      m_colorPaletteStore(m_settings)
{
    // Document deve ser o primeiro filho QObject da janela. A limpeza do Qt
    // destrói os filhos em ordem inversa: assim painéis, canvas e timeline
    // desaparecem antes do documento que usam por ponteiros não proprietários.
    m_doc->setParent(this);

    m_quickWheelUsageScope = QStringLiteral("session-%1")
        .arg(QUuid::createUuid().toString(QUuid::Id128));
    setDockNestingEnabled(true);
    setTabPosition(Qt::AllDockWidgetAreas, QTabWidget::North);

    auto *central = new QWidget;
    auto *layout = new QVBoxLayout(central);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    setCentralWidget(central);
    // Os eventos de tamanho da tela e da área central não precisam de um filtro
    // instalado globalmente durante toda a vida da janela.
    central->installEventFilter(this);
    m_canvas->installEventFilter(this);
    m_canvas->setAcceptDrops(true);

    m_menu = buildMenus();
    buildTools();
    QWidget *sliders = buildSliders(); // criados antes: os pincéis prontos os atualizam
    layout->addWidget(buildTopBar());
    auto *canvasTimelineSplitter = new QSplitter(Qt::Vertical, central);
    canvasTimelineSplitter->setObjectName(QStringLiteral("canvasTimelineSplitter"));
    canvasTimelineSplitter->setHandleWidth(8);
    canvasTimelineSplitter->setChildrenCollapsible(false);
    canvasTimelineSplitter->setStretchFactor(0, 1);
    canvasTimelineSplitter->setStretchFactor(1, 0);
    canvasTimelineSplitter->addWidget(m_canvas);
    m_timeline = new Timeline(m_doc, m_canvas);
    m_timeline->setMinimumHeight(150);
    m_timeline->setMaximumHeight(440);
    canvasTimelineSplitter->addWidget(m_timeline);
    // Os índices de recolhimento só existem depois de os dois widgets entrarem no splitter.
    canvasTimelineSplitter->setCollapsible(0, false);
    canvasTimelineSplitter->setCollapsible(1, true);
    if (QWidget *handle = canvasTimelineSplitter->handle(1)) {
        handle->setAccessibleName(tr("Divisor entre desenho e linha do tempo"));
        handle->setToolTip(
            tr("Arraste para ampliar o desenho ou a linha do tempo. "
               "A linha do tempo também pode ser recolhida."));
    }
    canvasTimelineSplitter->setSizes({620, 220});
    layout->addWidget(canvasTimelineSplitter, 1);
    const auto allocateAnimationTimelineSpace = [canvasTimelineSplitter] {
        // A geometria final só é conhecida após o próximo passe de layout.
        QTimer::singleShot(0, canvasTimelineSplitter, [canvasTimelineSplitter] {
            const int available = canvasTimelineSplitter->height();
            if (available < 360)
                return;
            const int timelineHeight = qBound(180, available / 3, 320);
            canvasTimelineSplitter->setSizes(
                {qMax(240, available - timelineHeight), timelineHeight});
        });
    };
    connect(m_doc, &Document::animationChanged, this,
            allocateAnimationTimelineSpace);
    connect(m_doc, &Document::replaced, this,
            allocateAnimationTimelineSpace);
    layout->addWidget(buildBottomBar(sliders));
    buildPanels();
    layout->insertWidget(1, buildToolOptions());
    buildToolRail();
    buildMenuBar();
    m_quickToolWheel = new QuickToolWheel(this);
    updateQuickWheelEntries();
    m_quickWheelTrackingTimer.setInterval(16);
    connect(&m_quickWheelTrackingTimer, &QTimer::timeout, this, [this] {
        if (m_quickWheelActive && m_quickToolWheel)
            m_quickToolWheel->updateSelection(QCursor::pos());
    });
    connect(m_canvas, &Canvas::toolChanged, this, [this](Canvas::Tool) {
        if (!m_quickWheelActive)
            updateQuickWheelEntries();
    });
    connect(m_canvas, &Canvas::pressed, this, [this] {
        recordToolUsage(m_canvas->tool());
        if (!m_quickWheelActive)
            updateQuickWheelEntries();
    });
    const int activationKey = m_settings.value(
        QStringLiteral("quickWheel/key"), int(Qt::Key_Q)).toInt();
    m_quickWheelShortcut = new QShortcut(QKeySequence(activationKey), m_canvas);
    m_quickWheelShortcut->setObjectName(QStringLiteral("quickWheelActivationShortcut"));
    m_quickWheelShortcut->setContext(Qt::WidgetShortcut);
    m_quickWheelShortcut->setAutoRepeat(false);
    connect(m_quickWheelShortcut, &QShortcut::activated,
            this, &MainWindow::beginQuickWheel);
    setWorkspace(m_workspaceSelector ? m_workspaceSelector->currentIndex() : 0);
    m_transformBar = buildActionBar(true);
    m_selectionBar = buildActionBar(false);
    buildRulerBar();
    showToolState(m_canvas->tool());
    // The application-wide filter covers window children too, including dock widgets.

    connect(m_canvas, &Canvas::zoomChanged, this,
            [this](qreal z) { m_zoomLabel->setText(QStringLiteral("%1%").arg(qRound(z * 100))); });
    connect(m_canvas, &Canvas::brushSizeChanged, this, [this](qreal size) {
        if (m_size)
            m_size->setValue(qBound(1, qRound(size), 500));
        refreshBrushPreview();
    });
    connect(m_canvas, &Canvas::colorPicked, this, &MainWindow::setColor);
    connect(m_canvas, &Canvas::colorUsed, this, &MainWindow::addRecentColor);
    connect(m_canvas, &Canvas::textRequested, this, [this](const QPoint &position) {
        const int existing = LayerObject::layerAt(*m_doc, position, LayerObject::Kind::Text);
        if (existing >= 0)
            editObjectLayer(existing);
        else
            textDialog(position);
    });
    connect(m_canvas, &Canvas::balloonEditRequested, this, &MainWindow::editObjectLayer,
            Qt::QueuedConnection);
    // Na fila: o diálogo só abre depois que o gesto do mouse terminou.
    connect(m_canvas, &Canvas::balloonRequested, this,
            [this](const QRect &area) { balloonDialog(area); }, Qt::QueuedConnection);
    connect(m_canvas, &Canvas::toolChanged, this, &MainWindow::showToolState);
    connect(m_canvas, &Canvas::toolChanged, this,
            [this](Canvas::Tool) { refreshBrushPreview(); });
    connect(m_canvas, &Canvas::message, this,
            [this](const QString &text) { statusBar()->showMessage(text, 3000); });
    connect(m_canvas, &Canvas::selectionChanged, this, &MainWindow::updateOverlayBars);
    connect(m_canvas, &Canvas::transformingChanged, this, &MainWindow::updateOverlayBars);
    connect(m_doc, &Document::layersChanged, this, &MainWindow::updateLayerCount);
    connect(m_doc, &Document::undoHistoryTrimmed, this, [this](int retainedCommands) {
        const QString message = retainedCommands > 0
            ? tr("O histórico foi reduzido para %1 operações para proteger a memória.")
                  .arg(retainedCommands)
            : tr("O histórico foi limpo para proteger a memória; o desenho foi preservado.");
        statusBar()->showMessage(message, 5000);
    });
    connect(m_doc->undoStack(), &QUndoStack::cleanChanged, this,
            [this](bool) { updateUnsavedIndicator(); });
    connect(statusBar(), &QStatusBar::messageChanged, this,
            [this](const QString &text) { statusBar()->setVisible(!text.isEmpty()); });
    statusBar()->setSizeGripEnabled(false);
    statusBar()->hide();

    setProjectPath(QString());
    updateLayerCount();
    setColor(m_canvas->color());
    m_recordColorHistory = true;
    setSecondaryColor(m_secondary);
    setMinimumSize(900, 640);
    const QByteArray savedGeometry = m_settings.value(
        QStringLiteral("ui/windowGeometry")).toByteArray();
    if (savedGeometry.isEmpty()) {
        resize(1440, 900);
    } else {
        restoreGeometry(savedGeometry);
    }
    const QByteArray savedLayout = m_settings.value(
        QStringLiteral("ui/windowState")).toByteArray();
    if (!savedLayout.isEmpty())
        restoreState(savedLayout, 2);

    initializeShortcutActions();
    applyShortcutOverrides();
}

MainWindow::~MainWindow()
{
    // O filtro global só fica instalado enquanto a roda está aberta.
    qApp->removeEventFilter(this);

    // Desconecta os filhos antes da destruição dos membros da classe derivada.
    // Widgets podem emitir sinais durante o fechamento; nenhum callback deve
    // voltar a esta janela depois que seu estado interno começar a desaparecer.
    const auto descendants = findChildren<QObject *>();
    for (QObject *child : descendants) {
        QObject::disconnect(child, nullptr, this, nullptr);
        QObject::disconnect(this, nullptr, child, nullptr);
    }
    // A pilha de desfazer é um membro do documento, não um filho: a varredura
    // acima não a alcança. Ao ser destruída ela avisa indexChanged, que
    // capturaria um quadro num gravador já liberado.
    if (m_doc)
        QObject::disconnect(m_doc->undoStack(), nullptr, this, nullptr);

    m_captureTimer.stop();
    m_recoverySaveTimer.stop();
    m_quickWheelTrackingTimer.stop();
    for (QTimer *timer : findChildren<QTimer *>())
        timer->stop();
    m_quickWheelActive = false;
    if (m_quickToolWheel)
        m_quickToolWheel->hide();

    // AutoSave conserva um ponteiro não proprietário para o documento.
    // Finalize-o antes da limpeza da árvore de filhos da janela.
    delete m_autoSave;
    m_autoSave = nullptr;
}

void MainWindow::trimDialog()
{
    m_canvas->finishInteraction();

    const QSize currentSize = m_doc->size();
    QDialog dialog(this);
    dialog.setObjectName(QStringLiteral("trimCanvasDialog"));
    dialog.setWindowTitle(tr("Cortar e ajustar tela"));
    dialog.setModal(true);
    dialog.setMinimumWidth(360);

    auto *layout = new QVBoxLayout(&dialog);
    auto *form = new QFormLayout;

    auto makePosition = [&dialog](const QString &name, int value) {
        auto *spin = new QSpinBox(&dialog);
        spin->setObjectName(name);
        spin->setRange(-Document::MaxSide, Document::MaxSide);
        spin->setValue(value);
        spin->setSuffix(QStringLiteral(" px"));
        return spin;
    };
    auto makeDimension = [&dialog](const QString &name, int value) {
        auto *spin = new QSpinBox(&dialog);
        spin->setObjectName(name);
        spin->setRange(1, Document::MaxSide);
        spin->setValue(qBound(1, value, Document::MaxSide));
        spin->setSuffix(QStringLiteral(" px"));
        return spin;
    };

    auto *x = makePosition(QStringLiteral("trimPositionXSpinBox"), 0);
    auto *y = makePosition(QStringLiteral("trimPositionYSpinBox"), 0);
    auto *width = makeDimension(QStringLiteral("trimWidthSpinBox"), currentSize.width());
    auto *height = makeDimension(QStringLiteral("trimHeightSpinBox"), currentSize.height());
    auto *angle = new QDoubleSpinBox(&dialog);
    angle->setObjectName(QStringLiteral("trimAngleSpinBox"));
    angle->setRange(-180.0, 180.0);
    angle->setDecimals(1);
    angle->setSingleStep(0.1);
    angle->setSuffix(QStringLiteral("°"));

    form->addRow(tr("Posição X"), x);
    form->addRow(tr("Posição Y"), y);
    form->addRow(tr("Largura"), width);
    form->addRow(tr("Altura"), height);
    form->addRow(tr("Ângulo"), angle);
    layout->addLayout(form);

    auto *hint = new QLabel(
        tr("A área pode ultrapassar a tela atual. As partes sem desenho ficam transparentes."),
        &dialog);
    hint->setWordWrap(true);
    layout->addWidget(hint);

    auto *buttons = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    buttons->button(QDialogButtonBox::Ok)->setText(tr("Aplicar"));
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(buttons);

    if (dialog.exec() != QDialog::Accepted)
        return;

    const QRect area(x->value(), y->value(), width->value(), height->value());
    if (!m_canvas->trimCanvas(area, angle->value())) {
        QMessageBox::warning(
            this, tr("Não foi possível ajustar a tela"),
            tr("Verifique as dimensões e o espaço de memória disponível. "
               "A tela atual não foi alterada."));
        return;
    }
    statusBar()->showMessage(tr("Tela ajustada. Use Desfazer para restaurar o tamanho anterior."), 4000);
}

void MainWindow::textDialog(const QPoint &position, int editing)
{
    LayerObject::Text current;
    if (editing >= 0)
        current = LayerObject::unpack(m_doc->layer(editing).object, m_doc->layer(editing).image).text;
    QColor color = current.color;
    if (editing < 0) {
        color = m_canvas->color();
        color.setAlphaF(m_canvas->settings().opacity);
    }
    QDialog dialog(this);
    dialog.setObjectName(QStringLiteral("textDialog"));
    dialog.setWindowTitle(editing < 0 ? tr("Inserir texto") : tr("Editar texto"));
    dialog.setMinimumWidth(460);

    auto *layout = new QVBoxLayout(&dialog);
    auto *form = new QFormLayout;
    auto *editor = new QTextEdit;
    editor->setAcceptRichText(false);
    editor->setPlaceholderText(tr("Digite o texto…"));
    editor->setMinimumHeight(110);

    auto *fontFamily = new QFontComboBox;
    fontFamily->setCurrentFont(QFont(QStringLiteral("Sans Serif")));
    auto *fontSize = new QSpinBox;
    fontSize->setRange(6, 512);
    fontSize->setValue(24);
    auto *boxWidth = new QSpinBox;
    const int availableWidth = editing < 0 ? qMax(1, m_doc->size().width() - position.x())
                                           : Document::MaxSide;
    boxWidth->setRange(1, availableWidth);
    boxWidth->setValue(qMin(400, availableWidth));
    auto *alignment = new QComboBox;
    alignment->addItem(tr("Esquerda"), int(Qt::AlignLeft));
    alignment->addItem(tr("Centro"), int(Qt::AlignHCenter));
    alignment->addItem(tr("Direita"), int(Qt::AlignRight));
    auto *bold = new QCheckBox(tr("Negrito"));
    auto *italic = new QCheckBox(tr("Itálico"));
    auto *styleRow = new QHBoxLayout;
    styleRow->addWidget(bold);
    styleRow->addWidget(italic);

    if (editing >= 0) {
        editor->setPlainText(current.text);
        fontFamily->setCurrentFont(current.font);
        fontSize->setValue(current.font.pixelSize());
        boxWidth->setValue(current.boxWidth);
        alignment->setCurrentIndex(qMax(0, alignment->findData(current.alignment)));
        bold->setChecked(current.font.bold());
        italic->setChecked(current.font.italic());
    }
    auto *colorButton = new QPushButton(tr("Escolher…"));
    colorButton->setAutoDefault(false);

    form->addRow(tr("Conteúdo"), editor);
    form->addRow(tr("Fonte"), fontFamily);
    form->addRow(tr("Tamanho"), fontSize);
    form->addRow(tr("Largura da caixa"), boxWidth);
    form->addRow(tr("Alinhamento"), alignment);
    form->addRow(tr("Estilo"), styleRow);
    form->addRow(tr("Cor"), colorButton);
    layout->addLayout(form);

    auto *previewTitle = new QLabel(tr("Pré-visualização"));
    auto *preview = new QLabel;
    preview->setTextFormat(Qt::PlainText);
    preview->setWordWrap(true);
    preview->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    preview->setMinimumHeight(110);
    preview->setFrameShape(QFrame::StyledPanel);
    preview->setMargin(8);
    layout->addWidget(previewTitle);
    layout->addWidget(preview);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    QPushButton *insertButton = buttons->button(QDialogButtonBox::Ok);
    insertButton->setProperty("label", editing < 0 ? tr("Inserir") : tr("Aplicar"));
    insertButton->setText(editing < 0 ? tr("Inserir") : tr("Aplicar"));
    insertButton->setEnabled(false);
    layout->addWidget(buttons);

    const auto updatePreview = [=, &color] {
        QFont font = fontFamily->currentFont();
        font.setPixelSize(fontSize->value());
        font.setBold(bold->isChecked());
        font.setItalic(italic->isChecked());
        preview->setFont(font);
        preview->setText(editor->toPlainText().isEmpty()
                             ? tr("A pré-visualização aparecerá aqui.")
                             : editor->toPlainText());
        preview->setAlignment(Qt::Alignment(alignment->currentData().toInt())
                              | Qt::AlignTop);
        preview->setFixedWidth(qBound(120, boxWidth->value(), 420));
        const QColor previewColor = color;
        QPixmap swatch(48, 16);
        swatch.fill(QColor(color.rgb()));
        colorButton->setIcon(swatch);
        colorButton->setIconSize(swatch.size());
        preview->setStyleSheet(
            QStringLiteral("color: rgba(%1, %2, %3, %4);")
                .arg(previewColor.red()).arg(previewColor.green())
                .arg(previewColor.blue()).arg(previewColor.alpha()));
        insertButton->setEnabled(!editor->toPlainText().trimmed().isEmpty());
    };

    connect(editor, &QTextEdit::textChanged, &dialog, updatePreview);
    connect(fontFamily, &QFontComboBox::currentFontChanged, &dialog,
            [updatePreview](const QFont &) { updatePreview(); });
    connect(fontSize, qOverload<int>(&QSpinBox::valueChanged), &dialog,
            [updatePreview](int) { updatePreview(); });
    connect(boxWidth, qOverload<int>(&QSpinBox::valueChanged), &dialog,
            [updatePreview](int) { updatePreview(); });
    connect(alignment, qOverload<int>(&QComboBox::currentIndexChanged), &dialog,
            [updatePreview](int) { updatePreview(); });
    connect(bold, &QCheckBox::toggled, &dialog, updatePreview);
    connect(italic, &QCheckBox::toggled, &dialog, updatePreview);
    connect(colorButton, &QPushButton::clicked, &dialog, [&] {
        QColor picked = QColorDialog::getColor(QColor(color.rgb()), &dialog, tr("Cor do texto"));
        if (picked.isValid()) {
            picked.setAlpha(color.alpha());
            color = picked;
            updatePreview();
        }
    });
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    updatePreview();

    if (dialog.exec() != QDialog::Accepted)
        return;

    QFont font = fontFamily->currentFont();
    font.setPixelSize(fontSize->value());
    font.setBold(bold->isChecked());
    font.setItalic(italic->isChecked());
    LayerObject::Text object;
    object.text = editor->toPlainText().left(4096);
    object.font = font;
    object.color = color;
    object.position = editing < 0 ? position : current.position;
    object.boxWidth = boxWidth->value();
    object.alignment = alignment->currentData().toInt();
    QImage image = LayerObject::renderText(m_doc->size(), object);
    const QString name = tr("Texto: %1").arg(object.text.simplified().left(24));
    if (editing >= 0) {
        m_doc->updateObjectLayer(editing, image, name, LayerObject::pack(object, image));
        return;
    }
    // Com seleção, o texto é recortado por ela e vira um desenho comum.
    QByteArray data;
    if (m_canvas->hasSelection())
        m_canvas->clipToSelection(image);
    else
        data = LayerObject::pack(object, image);
    const int before = m_doc->layerCount();
    m_doc->addImageLayer(image, QPoint(), name, data);
    if (m_doc->layerCount() == before)
        statusBar()->showMessage(tr("Não há memória para mais uma camada."), 4000);
}

QMenu *MainWindow::buildMenus()
{
    auto *root = new QMenu(this);
    // As ações também pertencem à janela para os atalhos funcionarem com o menu fechado.
    auto add = [this](QMenu *menu, const QString &text, const QKeySequence &key, auto action,
                      bool finish = true) {
        QAction *a = menu ? menu->addAction(text) : new QAction(text, this);
        a->setShortcut(key);
        addAction(a);
        connect(a, &QAction::triggered, this, [this, action, finish] {
            if (finish)
                m_canvas->finishInteraction();
            action();
        });
        return a;
    };

    add(root, tr("Novo…"), QKeySequence::New, [this] { newDocument(); });
    add(root, tr("Abrir…"), QKeySequence::Open, [this] { open(); });
    add(root, tr("Salvar"), QKeySequence::Save, [this] { save(); });
    add(root, tr("Salvar como…"), QKeySequence(tr("Ctrl+Shift+S")), [this] { saveAs(); });
    add(root, tr("Exportar imagem…"), QKeySequence(tr("Ctrl+E")), [this] { exportAs(); });
    root->addSeparator();

    QMenu *edit = root->addMenu(tr("Editar"));
    add(edit, tr("Desfazer"), QKeySequence::Undo, [this] {
        if (m_canvas->transforming()) {
            m_canvas->undoTransform();
            return;
        }
        m_canvas->finishInteraction();
        m_doc->undoStack()->undo();
    }, false);
    QAction *redo = add(edit, tr("Refazer"), QKeySequence(), [this] {
        if (m_canvas->transforming()) {
            m_canvas->redoTransform();
            return;
        }
        m_canvas->finishInteraction();
        m_doc->undoStack()->redo();
    }, false);
    redo->setShortcuts({QKeySequence(tr("Ctrl+Y")), QKeySequence(tr("Ctrl+Shift+Z"))});
    edit->addSeparator();
    add(edit, tr("Copiar"), QKeySequence::Copy, [this] { copy(); });
    add(edit, tr("Recortar"), QKeySequence::Cut, [this] {
        copy();
        if (m_canvas->hasSelection())
            m_canvas->deleteSelection();
    });
    add(edit, tr("Colar como camada"), QKeySequence::Paste, [this] { paste(); });
    edit->addSeparator();
    add(edit, tr("Selecionar tudo"), QKeySequence::SelectAll, [this] { m_canvas->selectAll(); });
    add(edit, tr("Cancelar seleção"), QKeySequence(tr("Ctrl+D")), [this] { m_canvas->clearSelection(); });
    add(edit, tr("Apagar pixels selecionados"), QKeySequence(Qt::Key_Delete),
        [this] { m_canvas->deleteSelection(); });

    QMenu *modifySelection = edit->addMenu(tr("Modificar seleção"));
    QAction *expandOne = add(modifySelection, tr("Expandir 1 px"), QKeySequence(),
                             [this] { m_canvas->adjustSelection(1); });
    expandOne->setObjectName(QStringLiteral("expandSelection1Action"));
    QAction *expandFive = add(modifySelection, tr("Expandir 5 px"), QKeySequence(),
                              [this] { m_canvas->adjustSelection(5); });
    expandFive->setObjectName(QStringLiteral("expandSelection5Action"));
    QAction *contractOne = add(modifySelection, tr("Contrair 1 px"), QKeySequence(),
                               [this] { m_canvas->adjustSelection(-1); });
    contractOne->setObjectName(QStringLiteral("contractSelection1Action"));
    QAction *contractFive = add(modifySelection, tr("Contrair 5 px"), QKeySequence(),
                                [this] { m_canvas->adjustSelection(-5); });
    contractFive->setObjectName(QStringLiteral("contractSelection5Action"));

    QMenu *feather = modifySelection->addMenu(tr("Suavizar borda"));
    for (int radius : {1, 2, 4, 8, 16, 32}) {
        QAction *action = add(feather, tr("%1 px").arg(radius), QKeySequence(),
                              [this, radius] { m_canvas->featherSelection(radius); });
        action->setObjectName(QStringLiteral("featherSelection%1Action").arg(radius));
    }
    QAction *removeFeather = add(feather, tr("Remover suavização"), QKeySequence(),
                                 [this] { m_canvas->featherSelection(0); });
    removeFeather->setObjectName(QStringLiteral("removeSelectionFeatherAction"));

    QMenu *transform = edit->addMenu(tr("Transformar seleção"));
    add(transform, tr("Redimensionar para 50%"), QKeySequence(), [this] { m_canvas->scaleSelection(0.5); });
    add(transform, tr("Redimensionar para 200%"), QKeySequence(), [this] { m_canvas->scaleSelection(2.0); });
    add(transform, tr("Girar 90° horário"), QKeySequence(), [this] { m_canvas->rotateSelection(90.0); });
    add(transform, tr("Girar 90° anti-horário"), QKeySequence(), [this] { m_canvas->rotateSelection(-90.0); });
    add(transform, tr("Espelhar horizontalmente"), QKeySequence(),
        [this] { m_canvas->flipSelection(Qt::Horizontal); });
    add(transform, tr("Espelhar verticalmente"), QKeySequence(),
        [this] { m_canvas->flipSelection(Qt::Vertical); });
    add(transform, tr("Recortar tela à seleção"), QKeySequence(), [this] {
        if (!m_canvas->cropToSelection())
            statusBar()->showMessage(tr("Faça uma seleção menor que a tela para recortar."), 3000);
    });
    QAction *trimCanvas = add(edit, tr("Cortar e ajustar tela…"), QKeySequence(),
                              [this] { trimDialog(); });
    trimCanvas->setObjectName(QStringLiteral("trimCanvasAction"));

    QMenu *layerMenu = root->addMenu(tr("Camada"));
    add(layerMenu, tr("Carimbar camadas visíveis (nova camada)"), QKeySequence(), [this] {
        m_canvas->finishInteraction();
        const int before = m_doc->layerCount();
        m_doc->addImageLayer(m_doc->composite(), QPoint(), tr("Cópia mesclada"));
        if (m_doc->layerCount() == before)
            statusBar()->showMessage(tr("Não há memória para mais uma camada."), 4000);
    })->setObjectName(QStringLiteral("stampVisibleAction"));
    add(layerMenu, tr("Deslocar com repetição…"), QKeySequence(), [this] {
        m_canvas->finishInteraction();
        TileUi::offsetActiveLayer(this, *m_doc);
    })->setObjectName(QStringLiteral("tileOffsetAction"));
    add(layerMenu, tr("Prévia da repetição 3 × 3…"), QKeySequence(), [this] {
        m_canvas->finishInteraction();
        TileUi::previewRepeat(this, *m_doc);
    })->setObjectName(QStringLiteral("tilePreviewAction"));
    add(layerMenu, tr("Mesclar camadas visíveis"), QKeySequence(), [this] {
        m_canvas->finishInteraction();
        m_doc->mergeVisible();
    })->setObjectName(QStringLiteral("mergeVisibleAction"));

    QMenu *filters = root->addMenu(tr("Filtros"));
    const std::pair<Filters::Type, QString> types[] = {
        {Filters::Type::BrightnessContrast, tr("Brilho e contraste…")},
        {Filters::Type::HueSaturation, tr("Matiz e saturação…")},
        {Filters::Type::ColorBalance, tr("Balanço de cores…")},
        {Filters::Type::Levels, tr("Níveis…")},
        {Filters::Type::Curves, tr("Curvas…")},
        {Filters::Type::Blur, tr("Desfoque…")},
        {Filters::Type::Sharpen, tr("Nitidez…")},
        {Filters::Type::Pixelate, tr("Pixelizar…")},
        {Filters::Type::OilPaint, tr("Pintura a óleo…")},
        {Filters::Type::Posterize, tr("Posterizar…")},
        {Filters::Type::Halftone, tr("Retícula…")},
        {Filters::Type::GradientMap, tr("Mapa de degradê…")},
        {Filters::Type::Noise, tr("Ruído…")},
        {Filters::Type::ChromaticAberration, tr("Aberração cromática…")},
        {Filters::Type::Outline, tr("Contorno…")},
        {Filters::Type::Glow, tr("Brilho difuso…")},
        {Filters::Type::Grayscale, tr("Tons de cinza")},
        {Filters::Type::GrayLevels, tr("Tons de cinza em níveis…")},
        {Filters::Type::Threshold, tr("Preto e branco…")},
        {Filters::Type::Sepia, tr("Sépia")},
        {Filters::Type::Invert, tr("Inverter cores")},
    };
    for (const auto &[type, name] : types) {
        const Filters::Type id = type;
        const QString title = name;
        QAction *filterAction = add(filters, title, QKeySequence(),
            [this, id, title] { runFilter(id, title); });
        if (id == Filters::Type::ColorBalance)
            filterAction->setObjectName(QStringLiteral("colorBalanceFilterAction"));
        else if (id == Filters::Type::Levels)
            filterAction->setObjectName(QStringLiteral("levelsFilterAction"));
        else if (id == Filters::Type::Curves)
            filterAction->setObjectName(QStringLiteral("curvesFilterAction"));
        else if (id == Filters::Type::Outline)
            filterAction->setObjectName(QStringLiteral("outlineFilterAction"));
        else if (id == Filters::Type::OilPaint)
            filterAction->setObjectName(QStringLiteral("oilPaintFilterAction"));
    }
    filters->addSeparator();
    add(filters, tr("Biblioteca de filtros (86)…"), QKeySequence(),
        [this] { filterLibraryDialog(); })
        ->setObjectName(QStringLiteral("filterLibraryAction"));
    filters->addSeparator();
    add(filters, tr("Extrair linhas…"), QKeySequence(),
        [this] { runFilter(Filters::Type::ExtractLines, tr("Extrair linhas…")); })
        ->setObjectName(QStringLiteral("extractLinesAction"));
    add(filters, tr("Cor principal para transparente…"), QKeySequence(),
        [this] { runFilter(Filters::Type::ColorToAlpha, tr("Cor para transparente…")); })
        ->setObjectName(QStringLiteral("colorToAlphaAction"));
    add(filters, tr("Substituir cor principal pela secundária…"), QKeySequence(),
        [this] { runFilter(Filters::Type::ReplaceColor, tr("Substituir cor…")); })
        ->setObjectName(QStringLiteral("replaceColorAction"));
    filters->addSeparator();
    add(filters, tr("Liquefazer…"), QKeySequence(), [this] { liquifyDialog(); })
        ->setObjectName(QStringLiteral("liquifyAction"));

    add(root, tr("Editar texto ou balão…"), QKeySequence(),
        [this] { editObjectLayer(m_doc->activeIndex()); })
        ->setObjectName(QStringLiteral("editObjectAction"));
    QAction *animate = add(root, tr("Animação"), QKeySequence(), [this] {
        AnimationSettings settings = m_doc->animation();
        settings.enabled = !settings.enabled;
        m_doc->setAnimation(settings);
    });
    animate->setObjectName(QStringLiteral("animationAction"));
    animate->setCheckable(true);
    connect(m_doc, &Document::animationChanged, animate,
            [this, animate] { animate->setChecked(m_doc->animation().enabled); });
    connect(m_doc, &Document::replaced, animate,
            [this, animate] { animate->setChecked(m_doc->animation().enabled); });
    buildActionsMenu(root);
    QMenu *pages = root->addMenu(tr("Páginas"));
    add(pages, tr("Gerenciar páginas…"), QKeySequence(), [this] { pageDialog(); })
        ->setObjectName(QStringLiteral("managePagesAction"));
    add(pages, tr("Página anterior"), QKeySequence(Qt::Key_PageUp),
        [this] { turnPage(-1); })->setObjectName(QStringLiteral("previousPageAction"));
    add(pages, tr("Próxima página"), QKeySequence(Qt::Key_PageDown),
        [this] { turnPage(1); })->setObjectName(QStringLiteral("nextPageAction"));
    connect(m_doc, &Document::pagesChanged, this, [this] { updateTitle(); });
    QMenu *vector = root->addMenu(tr("Camada vetorial"));
    add(vector, tr("Nova camada vetorial"), QKeySequence(), [this] { newVectorLayer(); })
        ->setObjectName(QStringLiteral("newVectorLayerAction"));
    add(vector, tr("Editar traços…"), QKeySequence(), [this] { editStrokes(); })
        ->setObjectName(QStringLiteral("editStrokesAction"));
    QMenu *comic = root->addMenu(tr("Quadrinhos"));
    QAction *frames = add(comic, tr("Quadros de página…"), QKeySequence(), [this] { frameDialog(); });
    frames->setIcon(Icons::icon(Icons::Id::Frames));
    add(comic, tr("Novo manuscrito de mangá…"), QKeySequence(), [this] {
        m_canvas->finishInteraction();
        if (MangaUi::newManuscript(this, *m_doc))
            afterPageChange();
    })->setObjectName(QStringLiteral("mangaManuscriptAction"));
    add(comic, tr("Dividir quadro…"), QKeySequence(), [this] {
        m_canvas->finishInteraction();
        MangaUi::dividePanels(this, *m_doc);
    })->setObjectName(QStringLiteral("mangaDivideAction"));
    comic->addSeparator();
    add(comic, tr("Retícula…"), QKeySequence(), [this] {
        m_canvas->finishInteraction();
        MangaUi::addTone(this, *m_doc);
    })->setObjectName(QStringLiteral("mangaToneAction"));
    add(comic, tr("Linhas de movimento…"), QKeySequence(), [this] {
        m_canvas->finishInteraction();
        MangaUi::addSpeedLines(this, *m_doc);
    })->setObjectName(QStringLiteral("mangaSpeedLinesAction"));
    add(comic, tr("Preto e branco…"), QKeySequence(),
        [this] { runFilter(Filters::Type::Threshold, tr("Preto e branco…")); })
        ->setObjectName(QStringLiteral("mangaThresholdAction"));
    add(comic, tr("Tons de cinza em níveis…"), QKeySequence(),
        [this] { runFilter(Filters::Type::GrayLevels, tr("Tons de cinza em níveis…")); });
    comic->addSeparator();
    QAction *materials = add(comic, tr("Materiais e padrões…"), QKeySequence(),
        [this] { materialDialog(); });
    materials->setObjectName(QStringLiteral("materialsAction"));
    QAction *balloon = add(comic, tr("Balão de fala (Shift+B)"), QKeySequence(), [this] {
        m_canvas->setTool(Canvas::Tool::Balloon);
        statusBar()->showMessage(tr("Arraste na tela para definir o tamanho do balão."), 5000);
    });
    balloon->setIcon(Icons::icon(Icons::Id::Balloon));
    frames->setObjectName(QStringLiteral("comicFramesAction"));

    QMenu *reference = root->addMenu(tr("Imagem de referência"));
    QAction *openReference = reference->addAction(tr("Abrir imagem…"));
    QAction *visibility = reference->addAction(tr("Mostrar imagem de referência"));
    visibility->setObjectName(QStringLiteral("toggleReferenceVisibilityAction"));
    visibility->setCheckable(true);
    visibility->setChecked(false);
    visibility->setEnabled(false);
    connect(visibility, &QAction::toggled, this, [this](bool visible) {
        m_canvas->setReferenceVisible(visible);
        if (m_referencePanel)
            m_referencePanel->refresh();
        syncReferenceActions();
    });
    QAction *moveReference = add(reference, tr("Mover imagem (K)"), QKeySequence(),
        [this] { m_canvas->setTool(Canvas::Tool::Reference); });
    QAction *center = add(reference, tr("Centralizar"), QKeySequence(), [this] {
        m_canvas->centerReferenceImage();
    });
    QAction *opacity = add(reference, tr("Definir opacidade…"), QKeySequence(), [this] {
        bool accepted = false;
        const int value = QInputDialog::getInt(
            this, tr("Opacidade da referência"), tr("Opacidade (%):"),
            qRound(m_canvas->referenceOpacity() * 100.0), 0, 100, 5, &accepted);
        if (accepted)
            m_canvas->setReferenceOpacity(value / 100.0);
    });
    QAction *scale = add(reference, tr("Definir escala…"), QKeySequence(), [this] {
        bool accepted = false;
        const int value = QInputDialog::getInt(
            this, tr("Escala da referência"), tr("Escala (%):"),
            qRound(m_canvas->referenceScale() * 100.0), 5, 800, 5, &accepted);
        if (accepted)
            m_canvas->setReferenceScale(value / 100.0);
    });
    QAction *remove = add(reference, tr("Remover imagem de referência"), QKeySequence(),
                          [this] { clearReferenceImage(); });
    for (QAction *action : {moveReference, center, opacity, scale, remove})
        action->setEnabled(false);

    for (QAction *action : {visibility, moveReference, center, opacity, scale, remove})
        action->setProperty("referenceAction", true);
    QAction *panelAction = add(reference, tr("Painel da referência…"), QKeySequence(),
                               [this] { showReferencePanel(); });
    panelAction->setObjectName(QStringLiteral("referencePanelAction"));
    QAction *pasteReference = add(reference, tr("Colar imagem da área de transferência"),
                                  QKeySequence(), [this] { pasteReferenceImage(); });
    pasteReference->setObjectName(QStringLiteral("pasteReferenceAction"));
    connect(openReference, &QAction::triggered, this, [this] { openReferenceFile(); });

    buildRecordingMenu(root);
    buildRulerMenu(root);

    QMenu *view = root->addMenu(tr("Exibir"));
    add(view, tr("Aproximar"), QKeySequence::ZoomIn,
        [this] { m_canvas->zoomBy(1.25, m_canvas->rect().center()); }, false);
    add(view, tr("Afastar"), QKeySequence::ZoomOut,
        [this] { m_canvas->zoomBy(0.8, m_canvas->rect().center()); }, false);
    add(view, tr("Ajustar à janela"), QKeySequence(tr("Ctrl+0")), [this] { m_canvas->fitToWindow(); }, false);
    add(view, tr("Tamanho real"), QKeySequence(tr("Ctrl+1")), [this] { m_canvas->setActualSize(); }, false);
    view->addSeparator();

    m_gridAction = view->addAction(tr("Grade"));
    m_gridAction->setObjectName(QStringLiteral("toggleGridAction"));
    m_gridAction->setIcon(Icons::icon(Icons::Id::Grid));
    m_gridAction->setToolTip(tr("Mostrar ou ocultar a grade (Ctrl+G)"));
    m_gridAction->setCheckable(true);
    m_gridAction->setShortcut(QKeySequence(tr("Ctrl+G")));
    const bool gridVisible = m_settings.value(QStringLiteral("view/gridVisible"), false).toBool();
    m_gridAction->setChecked(gridVisible);
    m_canvas->setGridVisible(gridVisible);
    connect(m_gridAction, &QAction::toggled, this, [this](bool visible) {
        m_canvas->setGridVisible(visible);
        m_settings.setValue(QStringLiteral("view/gridVisible"), visible);
    });

    QMenu *gridSpacing = view->addMenu(tr("Espaçamento da grade"));
    gridSpacing->setObjectName(QStringLiteral("gridSpacingMenu"));
    auto *gridGroup = new QActionGroup(this);
    gridGroup->setExclusive(true);
    const QList<int> gridSpacings{1, 2, 4, 8, 16, 32, 64};
    const int requestedSpacing = m_settings.value(QStringLiteral("view/gridSpacing"), 16).toInt();
    const int savedSpacing = gridSpacings.contains(requestedSpacing) ? requestedSpacing : 16;
    for (const int spacing : gridSpacings) {
        QAction *spacingAction = gridSpacing->addAction(tr("%1 px").arg(spacing));
        spacingAction->setObjectName(QStringLiteral("gridSpacing%1Action").arg(spacing));
        spacingAction->setCheckable(true);
        spacingAction->setActionGroup(gridGroup);
        spacingAction->setChecked(spacing == savedSpacing);
        connect(spacingAction, &QAction::triggered, this, [this, spacing] {
            m_canvas->setGridSpacing(spacing);
            m_settings.setValue(QStringLiteral("view/gridSpacing"), spacing);
        });
    }
    m_canvas->setGridSpacing(savedSpacing);

    view->addSeparator();
    QAction *rulers = view->addAction(tr("Réguas"));
    rulers->setObjectName(QStringLiteral("toggleRulersAction"));
    rulers->setCheckable(true);
    const bool rulersVisible = m_settings.value(QStringLiteral("view/rulersVisible"), false).toBool();
    rulers->setChecked(rulersVisible);
    m_canvas->setRulersVisible(rulersVisible);
    connect(rulers, &QAction::toggled, this, [this](bool visible) {
        m_canvas->setRulersVisible(visible);
        m_settings.setValue(QStringLiteral("view/rulersVisible"), visible);
    });

    QAction *guidesVisible = view->addAction(tr("Mostrar guias de alinhamento"));
    guidesVisible->setObjectName(QStringLiteral("toggleGuidesAction"));
    guidesVisible->setCheckable(true);
    const bool guidesEnabled = m_settings.value(QStringLiteral("view/guidesVisible"), true).toBool();
    guidesVisible->setChecked(guidesEnabled);
    m_canvas->setGuidesVisible(guidesEnabled);
    connect(guidesVisible, &QAction::toggled, this, [this](bool visible) {
        m_canvas->setGuidesVisible(visible);
        m_settings.setValue(QStringLiteral("view/guidesVisible"), visible);
    });

    QAction *snapGuides = view->addAction(tr("Encaixar às guias"));
    snapGuides->setObjectName(QStringLiteral("toggleGuideSnappingAction"));
    snapGuides->setCheckable(true);
    snapGuides->setToolTip(
        tr("Alinha pontos de desenho e seleção às guias visíveis, com tolerância de 10 px na tela."));
    const bool snapGuidesEnabled =
        m_settings.value(QStringLiteral("view/guideSnappingEnabled"), false).toBool();
    snapGuides->setChecked(snapGuidesEnabled);
    m_canvas->setGuideSnappingEnabled(snapGuidesEnabled);
    connect(snapGuides, &QAction::toggled, this, [this](bool enabled) {
        m_canvas->setGuideSnappingEnabled(enabled);
        m_settings.setValue(QStringLiteral("view/guideSnappingEnabled"), enabled);
    });

    add(view, tr("Adicionar guia vertical…"), QKeySequence(), [this] {
        bool accepted = false;
        const int value = QInputDialog::getInt(
            this, tr("Guia vertical"), tr("Posição X (pixels):"),
            m_doc->size().width() / 2, 0, m_doc->size().width(), 1, &accepted);
        if (accepted && !m_canvas->addVerticalGuide(value))
            statusBar()->showMessage(tr("Já existe uma guia nessa posição."), 3000);
    });
    add(view, tr("Adicionar guia horizontal…"), QKeySequence(), [this] {
        bool accepted = false;
        const int value = QInputDialog::getInt(
            this, tr("Guia horizontal"), tr("Posição Y (pixels):"),
            m_doc->size().height() / 2, 0, m_doc->size().height(), 1, &accepted);
        if (accepted && !m_canvas->addHorizontalGuide(value))
            statusBar()->showMessage(tr("Já existe uma guia nessa posição."), 3000);
    });
    add(view, tr("Limpar guias de alinhamento"), QKeySequence(), [this] {
        m_canvas->clearGuides();
    });

    QAction *perspective = view->addAction(tr("Guias de perspectiva (1 ponto de fuga)"));
    perspective->setObjectName(QStringLiteral("togglePerspectiveGuidesAction"));
    perspective->setCheckable(true);
    const bool perspectiveEnabled =
        m_settings.value(QStringLiteral("view/perspectiveGuidesVisible"), false).toBool();
    perspective->setChecked(perspectiveEnabled);
    m_canvas->setPerspectiveGuidesVisible(perspectiveEnabled);
    connect(perspective, &QAction::toggled, this, [this](bool visible) {
        m_canvas->setPerspectiveGuidesVisible(visible);
        m_settings.setValue(QStringLiteral("view/perspectiveGuidesVisible"), visible);
    });
    add(view, tr("Definir ponto de fuga…"), QKeySequence(), [this] {
        bool acceptedX = false;
        bool acceptedY = false;
        const QPointF current = m_canvas->vanishingPoint();
        const int x = QInputDialog::getInt(
            this, tr("Ponto de fuga"), tr("Posição X (pixels):"),
            qRound(current.x()), 0, m_doc->size().width(), 1, &acceptedX);
        if (!acceptedX)
            return;
        const int y = QInputDialog::getInt(
            this, tr("Ponto de fuga"), tr("Posição Y (pixels):"),
            qRound(current.y()), 0, m_doc->size().height(), 1, &acceptedY);
        if (acceptedY)
            m_canvas->setVanishingPoint(QPointF(x, y));
    });

    view->addSeparator();
    add(view, tr("Girar a tela à esquerda"), QKeySequence(tr("4")), [this] { m_canvas->rotateView(-15); }, false);
    add(view, tr("Girar a tela à direita"), QKeySequence(tr("6")), [this] { m_canvas->rotateView(15); }, false);
    add(view, tr("Espelhar a visão"), QKeySequence(tr("M")), [this] { m_canvas->flipView(); }, false);
    add(view, tr("Restaurar a visão"), QKeySequence(tr("5")), [this] { m_canvas->resetView(); }, false);

    QMenu *settingsMenu = root->addMenu(tr("Configurações"));
    QAction *quickWheelSettings = settingsMenu->addAction(
        tr("Roda rápida de ferramentas…"));
    quickWheelSettings->setObjectName(QStringLiteral("quickWheelSettingsAction"));
    quickWheelSettings->setToolTip(
        tr("Escolha até seis ferramentas e configure a tecla de acesso rápido."));
    connect(quickWheelSettings, &QAction::triggered,
            this, &MainWindow::showQuickWheelSettings);
    QAction *shortcutSettings = settingsMenu->addAction(
        tr("Atalhos do teclado…"));
    shortcutSettings->setObjectName(QStringLiteral("shortcutSettingsAction"));
    shortcutSettings->setToolTip(
        tr("Pesquisar comandos, alterar atalhos e detectar combinações em conflito."));
    connect(shortcutSettings, &QAction::triggered,
            this, &MainWindow::showShortcutSettings);

    root->addSeparator();
    add(root, tr("Sobre o ArisPaint"), QKeySequence(), [this] {
        QMessageBox::about(this, tr("Sobre o ArisPaint"),
                           tr("<b>ArisPaint %1</b><p>Software livre de desenho e ilustração.<br>"
                              "Licença GPL-3.0.</p>").arg(QStringLiteral(ARISPAINT_VERSION)));
    });
    add(root, tr("Sair"), QKeySequence(tr("Ctrl+Q")), [this] { close(); });

    // Atalhos sem item de menu.
    add(nullptr, tr("Trocar cores"), QKeySequence(tr("X")), [this] { swapColors(); }, false);
    add(nullptr, tr("Aumentar pincel"), QKeySequence(tr("]")),
        [this] { m_size->setValue(m_size->value() + qMax(1, m_size->value() / 8)); }, false);
    add(nullptr, tr("Diminuir pincel"), QKeySequence(tr("[")),
        [this] { m_size->setValue(m_size->value() - qMax(1, m_size->value() / 8)); }, false);
    add(nullptr, tr("Aplicar"), QKeySequence(Qt::Key_Return), [this] {
        if (m_canvas->transforming())
            m_canvas->setTool(Canvas::Tool::Brush);
        else if (m_canvas->tool() == Canvas::Tool::Bezier && m_canvas->busy())
            m_canvas->finishInteraction();
    }, false);
    add(nullptr, tr("Cancelar"), QKeySequence(Qt::Key_Escape), [this] {
        // O atalho global da janela pode receber Esc antes do Canvas.
        // Prioriza cancelar o retângulo rotacionado em construção.
        if (m_canvas->tool() == Canvas::Tool::RotatedRectangle && m_canvas->busy()) {
            m_canvas->cancelRotatedRectangle();
            return;
        }
        if (m_canvas->transforming()) {
            m_canvas->cancelTransform();
            m_canvas->setTool(Canvas::Tool::Brush);
            return;
        }
        if (m_canvas->tool() == Canvas::Tool::Bezier && m_canvas->busy()) {
            m_canvas->cancelBezierCurve();
            return;
        }
        for (QDockWidget *dock : m_panelDocks)
            if (dock && !dock->isHidden())
                return closePanels();
        m_canvas->clearSelection();
    }, false);
    const struct {
        Panel panel;
        Qt::Key key;
        const char *label;
        const char *objectName;
    } panelKeys[] = {
        {Panel::Tools, Qt::Key_F4,
         QT_TRANSLATE_NOOP("MainWindow", "Mostrar painel de ferramentas"),
         "showToolsPanelAction"},
        {Panel::Brush, Qt::Key_F5,
         QT_TRANSLATE_NOOP("MainWindow", "Mostrar painel de pincéis"),
         "showBrushPanelAction"},
        {Panel::Color, Qt::Key_F6,
         QT_TRANSLATE_NOOP("MainWindow", "Mostrar painel de cores"),
         "showColorPanelAction"},
        {Panel::Layers, Qt::Key_F7,
         QT_TRANSLATE_NOOP("MainWindow", "Mostrar painel de camadas"),
         "showLayersPanelAction"},
        {Panel::Symmetry, Qt::Key_F8,
         QT_TRANSLATE_NOOP("MainWindow", "Mostrar painel de simetria"),
         "showSymmetryPanelAction"}
    };
    for (const auto &entry : panelKeys) {
        const Panel id = entry.panel;
        QAction *panelAction = add(nullptr, tr(entry.label), QKeySequence(entry.key),
                                   [this, id] { togglePanel(id); }, false);
        panelAction->setObjectName(QString::fromLatin1(entry.objectName));
    }
    // Menus e submenus usam o mesmo fade curto para evitar aberturas bruscas.
    const auto menus = root->findChildren<QMenu *>();
    for (QMenu *menu : menus) {
        connect(menu, &QMenu::aboutToShow, menu, [menu] {
            menu->setWindowOpacity(0.0);
            auto *fade = new QPropertyAnimation(menu, "windowOpacity", menu);
            fade->setDuration(120);
            fade->setStartValue(0.0);
            fade->setEndValue(1.0);
            fade->setEasingCurve(QEasingCurve::OutCubic);
            fade->start(QAbstractAnimation::DeleteWhenStopped);
        });
    }
    connect(root, &QMenu::aboutToShow, root, [root] {
        root->setWindowOpacity(0.0);
        auto *fade = new QPropertyAnimation(root, "windowOpacity", root);
        fade->setDuration(120);
        fade->setStartValue(0.0);
        fade->setEndValue(1.0);
        fade->setEasingCurve(QEasingCurve::OutCubic);
        fade->start(QAbstractAnimation::DeleteWhenStopped);
    });
    return root;
}

void MainWindow::buildTools()
{
    m_toolActions = new QActionGroup(this);
    for (const ToolInfo &info : toolInfos) {
        auto *a = new QAction(Icons::icon(info.icon), tr(info.name), m_toolActions);
        a->setCheckable(true);
        a->setShortcut(QKeySequence(info.key));
        a->setToolTip(QStringLiteral("%1 (%2)").arg(tr(info.name), info.key));
        a->setData(int(info.tool));
        if (info.tool == Canvas::Tool::Brush)
            a->setObjectName(QStringLiteral("brushToolAction"));
        else if (info.tool == Canvas::Tool::Polygon)
            a->setObjectName(QStringLiteral("polygonToolAction"));
        else if (info.tool == Canvas::Tool::SelectPolygon)
            a->setObjectName(QStringLiteral("polygonSelectionToolAction"));
        else if (info.tool == Canvas::Tool::SelectMagnetic)
            a->setObjectName(QStringLiteral("magneticSelectionToolAction"));
        else if (info.tool == Canvas::Tool::SelectColor)
            a->setObjectName(QStringLiteral("colorSelectionToolAction"));
        else if (info.tool == Canvas::Tool::Star)
            a->setObjectName(QStringLiteral("starToolAction"));
        else if (info.tool == Canvas::Tool::Bezier)
            a->setObjectName(QStringLiteral("bezierToolAction"));
        else if (info.tool == Canvas::Tool::RotatedRectangle)
            a->setObjectName(QStringLiteral("rotatedRectangleToolAction"));
        else if (info.tool == Canvas::Tool::Balloon)
            a->setObjectName(QStringLiteral("balloonToolAction"));
        a->setChecked(info.tool == Canvas::Tool::Brush);
        addAction(a);
        const Canvas::Tool tool = info.tool;
        connect(a, &QAction::triggered, this, [this, tool] { m_canvas->setTool(tool); });
    }
}

void MainWindow::initializeShortcutActions()
{
    QHash<QString, int> occurrences;
    const QList<QAction *> actions = findChildren<QAction *>();
    for (QAction *action : actions) {
        if (!action || action->isSeparator() || action->menu()
            || action->text().trimmed().isEmpty()) {
            continue;
        }

        QString id;
        QString category;
        if (action->parent() == m_toolActions && action->data().isValid()) {
            id = QStringLiteral("tool/%1").arg(action->data().toInt());
            category = tr("Ferramentas");
        } else if (!action->objectName().isEmpty()) {
            id = QStringLiteral("action/%1").arg(action->objectName());
            QObject *parent = action->parent();
            while (parent && !qobject_cast<QMenu *>(parent))
                parent = parent->parent();
            if (auto *menu = qobject_cast<QMenu *>(parent))
                category = menu->title();
            else
                category = tr("Comandos");
        } else {
            QStringList path;
            QObject *parent = action->parent();
            while (parent) {
                if (auto *menu = qobject_cast<QMenu *>(parent))
                    path.prepend(menu->title());
                parent = parent->parent();
            }
            QString label = action->text();
            label.remove(QLatin1Char('&'));
            label = label.simplified();
            if (path.isEmpty()) {
                category = tr("Janela");
                id = QStringLiteral("window/%1").arg(label);
            } else {
                category = path.join(QStringLiteral(" › "));
                path.append(label);
                id = QStringLiteral("menu/%1").arg(path.join(QLatin1Char('/')));
            }
        }

        const int occurrence = occurrences.value(id, 0);
        occurrences.insert(id, occurrence + 1);
        if (occurrence > 0)
            id += QStringLiteral("#%1").arg(occurrence + 1);

        QStringList defaults;
        for (const QKeySequence &sequence : action->shortcuts())
            defaults.append(sequence.toString(QKeySequence::PortableText));
        action->setProperty("shortcutKey", id);
        action->setProperty("shortcutCategory", category);
        action->setProperty("shortcutDefaults", defaults);
    }
}

void MainWindow::applyShortcutOverrides()
{
    const QList<QAction *> actions = findChildren<QAction *>();
    for (QAction *action : actions) {
        const QString id = action->property("shortcutKey").toString();
        if (id.isEmpty())
            continue;

        const QString settingsKey = QStringLiteral("shortcuts/") + id;
        if (m_settings.contains(settingsKey)) {
            const QStringList stored = m_settings.value(settingsKey).toStringList();
            QList<QKeySequence> sequences;
            if (!stored.contains(QStringLiteral("__ARISPAINT_NO_SHORTCUT__"))) {
                for (const QString &value : stored) {
                    if (!value.isEmpty())
                        sequences.append(QKeySequence::fromString(
                            value, QKeySequence::PortableText));
                }
            }
            action->setShortcuts(sequences);
        }

        if (action->parent() == m_toolActions) {
            QStringList shown;
            for (const QKeySequence &sequence : action->shortcuts())
                shown.append(sequence.toString(QKeySequence::NativeText));
            const QString suffix = shown.isEmpty()
                ? QString() : QStringLiteral(" (%1)").arg(shown.join(QStringLiteral(", ")));
            action->setToolTip(action->text() + suffix);
        }
    }
}

void MainWindow::showShortcutSettings()
{
    struct ShortcutEntry {
        QAction *action = nullptr;
        QString id;
        QString category;
        QString label;
        QList<QKeySequence> original;
        QList<QKeySequence> defaults;
        QKeySequenceEdit *editor = nullptr;
    };

    const auto parseSequences = [](const QStringList &values) {
        QList<QKeySequence> result;
        for (const QString &value : values) {
            if (!value.isEmpty())
                result.append(QKeySequence::fromString(
                    value, QKeySequence::PortableText));
        }
        return result;
    };
    const auto serializeSequences = [](const QList<QKeySequence> &sequences) {
        QStringList result;
        for (const QKeySequence &sequence : sequences)
            result.append(sequence.toString(QKeySequence::PortableText));
        return result;
    };

    QVector<ShortcutEntry> entries;
    for (QAction *action : findChildren<QAction *>()) {
        const QString id = action->property("shortcutKey").toString();
        if (id.isEmpty() || action->isSeparator() || action->menu())
            continue;

        QString label = action->text();
        label.remove(QLatin1Char('&'));
        label = label.simplified();
        if (label.isEmpty())
            continue;

        ShortcutEntry entry;
        entry.action = action;
        entry.id = id;
        entry.category = action->property("shortcutCategory").toString();
        entry.label = label;
        entry.original = action->shortcuts();
        entry.defaults = parseSequences(
            action->property("shortcutDefaults").toStringList());
        entries.append(entry);
    }

    std::sort(entries.begin(), entries.end(), [](const ShortcutEntry &a,
                                                  const ShortcutEntry &b) {
        const int categoryOrder = QString::compare(a.category, b.category,
                                                     Qt::CaseInsensitive);
        return categoryOrder == 0
            ? QString::compare(a.label, b.label, Qt::CaseInsensitive) < 0
            : categoryOrder < 0;
    });

    QDialog dialog(this);
    dialog.setObjectName(QStringLiteral("shortcutSettingsDialog"));
    dialog.setWindowTitle(tr("Atalhos do teclado"));
    dialog.resize(760, 620);
    auto *layout = new QVBoxLayout(&dialog);

    auto *description = new QLabel(
        tr("Pesquise um comando e selecione seu novo atalho. Combinações já usadas "
           "por outro comando serão recusadas."));
    description->setWordWrap(true);
    layout->addWidget(description);

    auto *search = new QLineEdit(&dialog);
    search->setObjectName(QStringLiteral("shortcutSearchEdit"));
    search->setPlaceholderText(tr("Pesquisar comando, categoria ou atalho…"));
    layout->addWidget(search);

    auto *table = new QTableWidget(int(entries.size()), 3, &dialog);
    table->setObjectName(QStringLiteral("shortcutTable"));
    table->setHorizontalHeaderLabels(
        {tr("Comando"), tr("Categoria"), tr("Atalho")});
    table->verticalHeader()->hide();
    table->setSelectionMode(QAbstractItemView::NoSelection);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setAlternatingRowColors(true);
    table->setShowGrid(false);
    table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    table->setMinimumHeight(360);

    for (int row = 0; row < entries.size(); ++row) {
        ShortcutEntry &entry = entries[row];
        auto *name = new QTableWidgetItem(entry.label);
        name->setToolTip(entry.action->toolTip());
        table->setItem(row, 0, name);
        table->setItem(row, 1, new QTableWidgetItem(entry.category));

        entry.editor = new QKeySequenceEdit(&dialog);
        entry.editor->setObjectName(QStringLiteral("shortcutEditor_%1").arg(
            QString(entry.id).replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9_]+")),
                                      QStringLiteral("-"))));
        entry.editor->setKeySequence(
            entry.original.isEmpty() ? QKeySequence() : entry.original.first());
        if (entry.original.size() > 1) {
            QStringList additional;
            for (int i = 1; i < entry.original.size(); ++i)
                additional.append(entry.original.at(i).toString(QKeySequence::NativeText));
            entry.editor->setToolTip(
                tr("Atalhos adicionais atuais: %1").arg(additional.join(QStringLiteral(", "))));
        }
        table->setCellWidget(row, 2, entry.editor);
    }
    layout->addWidget(table, 1);

    connect(search, &QLineEdit::textChanged, &dialog, [table, &entries](const QString &query) {
        const QString needle = query.trimmed();
        for (int row = 0; row < entries.size(); ++row) {
            const ShortcutEntry &entry = entries.at(row);
            QString searchable = entry.label + QLatin1Char(' ')
                + entry.category + QLatin1Char(' ');
            for (const QKeySequence &sequence : entry.original)
                searchable += sequence.toString(QKeySequence::NativeText) + QLatin1Char(' ');
            table->setRowHidden(row, !needle.isEmpty()
                && !searchable.contains(needle, Qt::CaseInsensitive));
        }
    });

    auto *footer = new QHBoxLayout;
    auto *restore = new QPushButton(tr("Restaurar padrões"), &dialog);
    restore->setObjectName(QStringLiteral("restoreShortcutDefaultsButton"));
    footer->addWidget(restore);
    footer->addStretch();
    auto *buttons = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    buttons->button(QDialogButtonBox::Ok)->setText(tr("Aplicar"));
    buttons->button(QDialogButtonBox::Cancel)->setText(tr("Cancelar"));
    footer->addWidget(buttons);
    layout->addLayout(footer);

    connect(restore, &QPushButton::clicked, &dialog, [&] {
        m_settings.remove(QStringLiteral("shortcuts"));
        for (ShortcutEntry &entry : entries) {
            entry.action->setShortcuts(entry.defaults);
            if (entry.action->parent() == m_toolActions) {
                QStringList shown;
                for (const QKeySequence &sequence : entry.defaults)
                    shown.append(sequence.toString(QKeySequence::NativeText));
                const QString suffix = shown.isEmpty()
                    ? QString() : QStringLiteral(" (%1)").arg(shown.join(QStringLiteral(", ")));
                entry.action->setToolTip(entry.action->text() + suffix);
            }
        }
        m_settings.sync();
        dialog.accept();
    });

    connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        QVector<QList<QKeySequence>> finalSequences(entries.size());
        QVector<bool> changed(entries.size(), false);

        for (int i = 0; i < entries.size(); ++i) {
            const QKeySequence selected = entries.at(i).editor->keySequence();
            const QKeySequence current = entries.at(i).original.isEmpty()
                ? QKeySequence() : entries.at(i).original.first();
            if (selected == current) {
                finalSequences[i] = entries.at(i).original;
            } else {
                changed[i] = true;
                if (!selected.isEmpty())
                    finalSequences[i].append(selected);
            }
        }

        QHash<QString, int> assigned;
        for (int i = 0; i < entries.size(); ++i) {
            for (const QKeySequence &sequence : finalSequences.at(i)) {
                const QString portable = sequence.toString(QKeySequence::PortableText);
                if (portable.isEmpty())
                    continue;

                if (m_quickWheelShortcut && m_quickWheelShortcut->key() == sequence) {
                    QMessageBox::warning(&dialog, tr("Atalho em conflito"),
                        tr("A combinação %1 já está reservada para a roda rápida de ferramentas.")
                            .arg(sequence.toString(QKeySequence::NativeText)));
                    return;
                }

                if (assigned.contains(portable)) {
                    const int other = assigned.value(portable);
                    if (changed.at(i) || changed.at(other)) {
                        QMessageBox::warning(&dialog, tr("Atalho em conflito"),
                            tr("A combinação %1 está atribuída a \"%2\" e \"%3\".")
                                .arg(sequence.toString(QKeySequence::NativeText),
                                     entries.at(other).label, entries.at(i).label));
                        return;
                    }
                } else {
                    assigned.insert(portable, i);
                }
            }
        }

        for (int i = 0; i < entries.size(); ++i) {
            ShortcutEntry &entry = entries[i];
            const QString settingsKey = QStringLiteral("shortcuts/") + entry.id;
            entry.action->setShortcuts(finalSequences.at(i));

            if (serializeSequences(finalSequences.at(i))
                == serializeSequences(entry.defaults)) {
                m_settings.remove(settingsKey);
            } else {
                QStringList stored = serializeSequences(finalSequences.at(i));
                if (stored.isEmpty())
                    stored.append(QStringLiteral("__ARISPAINT_NO_SHORTCUT__"));
                m_settings.setValue(settingsKey, stored);
            }

            if (entry.action->parent() == m_toolActions) {
                QStringList shown;
                for (const QKeySequence &sequence : finalSequences.at(i))
                    shown.append(sequence.toString(QKeySequence::NativeText));
                const QString suffix = shown.isEmpty()
                    ? QString() : QStringLiteral(" (%1)").arg(shown.join(QStringLiteral(", ")));
                entry.action->setToolTip(entry.action->text() + suffix);
            }
        }
        m_settings.sync();
        dialog.accept();
    });
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    dialog.exec();
}

void MainWindow::buildToolRail()
{
    m_toolRail = new QToolBar(tr("Ferramentas principais"), this);
    m_toolRail->setObjectName(QStringLiteral("primaryToolRail"));
    m_toolRail->setOrientation(Qt::Vertical);
    m_toolRail->setMovable(false);
    m_toolRail->setFloatable(false);
    m_toolRail->setAllowedAreas(Qt::LeftToolBarArea | Qt::RightToolBarArea);
    m_toolRail->setIconSize(QSize(24, 24));
    m_toolRail->setToolButtonStyle(Qt::ToolButtonIconOnly);
    m_toolRail->setMinimumWidth(48);
    m_toolRail->setMaximumWidth(54);
    m_toolRail->setContentsMargins(2, 4, 2, 4);

    const Canvas::Tool quickTools[] = {
        Canvas::Tool::Brush, Canvas::Tool::Pencil, Canvas::Tool::Eraser,
        Canvas::Tool::Smudge, Canvas::Tool::Fill, Canvas::Tool::Picker,
        Canvas::Tool::Gradient, Canvas::Tool::SelectRect, Canvas::Tool::Move,
        Canvas::Tool::Transform, Canvas::Tool::Line, Canvas::Tool::Bezier,
        Canvas::Tool::Rectangle, Canvas::Tool::Ellipse, Canvas::Tool::Text,
        Canvas::Tool::Hand
    };

    auto findAction = [this](Canvas::Tool tool) -> QAction * {
        for (QAction *action : m_toolActions->actions())
            if (action->data().toInt() == int(tool))
                return action;
        return nullptr;
    };

    auto addToolAction = [this](QAction *action, bool essentialVisible) {
        if (!action)
            return;
        auto *button = new AnimatedToolButton(m_toolRail);
        button->setDefaultAction(action);
        button->setIconSize(QSize(24, 24));
        button->setToolButtonStyle(Qt::ToolButtonIconOnly);
        button->setMinimumSize(ArisUiMetrics::ToolButtonTarget, ArisUiMetrics::ToolButtonTarget);
        button->setMaximumSize(50, 50);
        QAction *widgetAction = m_toolRail->addWidget(button);
        widgetAction->setProperty("workspaceEssential", essentialVisible);
    };

    for (int i = 0; i < int(std::size(quickTools)); ++i) {
        if (i == 3 || i == 7 || i == 10 || i == 14)
            m_toolRail->addSeparator();
        const Canvas::Tool tool = quickTools[i];
        const bool essentialVisible =
            tool == Canvas::Tool::Brush || tool == Canvas::Tool::Pencil
            || tool == Canvas::Tool::Eraser || tool == Canvas::Tool::Fill
            || tool == Canvas::Tool::Picker || tool == Canvas::Tool::SelectRect
            || tool == Canvas::Tool::Move || tool == Canvas::Tool::Line
            || tool == Canvas::Tool::Rectangle || tool == Canvas::Tool::Ellipse
            || tool == Canvas::Tool::Text || tool == Canvas::Tool::Hand;
        if (QAction *action = findAction(tool))
            addToolAction(action, essentialVisible);
    }

    m_toolRail->addSeparator();
    QAction *allTools = new QAction(
        Icons::icon(Icons::Id::Tools), tr("Biblioteca de ferramentas"), m_toolRail);
    allTools->setObjectName(QStringLiteral("openToolLibraryToolbarAction"));
    allTools->setToolTip(tr("Abrir a biblioteca completa de ferramentas (F4)"));
    connect(allTools, &QAction::triggered, this,
            [this] { togglePanel(Panel::Tools); });
    addToolAction(allTools, true);

    addToolBar(Qt::LeftToolBarArea, m_toolRail);
}

// Linha de opções: nome da ferramenta e os ajustes finos do pincel, ligados
// aos mesmos controles do painel de pincéis.
QWidget *MainWindow::buildToolOptions()
{
    QWidget *bar = barWidget();
    bar->setObjectName(QStringLiteral("toolOptionsRow"));
    bar->setAttribute(Qt::WA_StyledBackground);
    bar->setFixedHeight(ArisUiMetrics::ContextToolbarHeight);
    auto *layout = new QHBoxLayout(bar);
    layout->setContentsMargins(14, 4, 14, 4);
    layout->setSpacing(14);
    m_toolName = new QLabel(bar);
    m_toolName->setObjectName(QStringLiteral("toolOptionsName"));
    m_toolName->setMinimumWidth(110);
    layout->addWidget(m_toolName);

    m_brushOptions = new QWidget(bar);
    m_brushOptions->setObjectName(QStringLiteral("brushOptions"));
    auto *options = new QHBoxLayout(m_brushOptions);
    options->setContentsMargins(0, 0, 0, 0);
    options->setSpacing(8);
    const auto mirror = [this, options](const QString &label, QSlider *source, const char *name) {
        auto *caption = new QLabel(label, m_brushOptions);
        caption->setToolTip(source->toolTip());
        options->addWidget(caption);
        auto *slider = new QSlider(Qt::Horizontal, m_brushOptions);
        slider->setObjectName(QLatin1String(name));
        slider->setFocusPolicy(Qt::NoFocus);
        slider->setRange(source->minimum(), source->maximum());
        slider->setValue(source->value());
        slider->setToolTip(source->toolTip());
        slider->setFixedWidth(120);
        options->addWidget(slider);
        auto *number = new QLabel(QString::number(source->value()), m_brushOptions);
        number->setMinimumWidth(30);
        options->addWidget(number);
        options->addSpacing(10);
        connect(slider, &QSlider::valueChanged, source, &QSlider::setValue);
        connect(source, &QSlider::valueChanged, slider, &QSlider::setValue);
        connect(source, &QSlider::valueChanged, number,
                [number](int value) { number->setText(QString::number(value)); });
    };
    mirror(tr("Dureza"), m_hardness, "optionsHardness");
    mirror(tr("Estabilização"), m_stabilizer, "optionsStabilizer");
    auto *brushes = new QToolButton(m_brushOptions);
    brushes->setObjectName(QStringLiteral("optionsBrushes"));
    brushes->setText(tr("Pincéis e ajustes (F5)"));
    brushes->setFocusPolicy(Qt::NoFocus);
    connect(brushes, &QToolButton::clicked, this, [this] { togglePanel(Panel::Brush); });
    options->addWidget(brushes);
    layout->addWidget(m_brushOptions);
    layout->addStretch();
    return bar;
}

void MainWindow::buildMenuBar()
{
    QMenuBar *bar = menuBar();
    bar->setObjectName(QStringLiteral("editorMenuBar"));
    QMenu *file = bar->addMenu(tr("Arquivo"));
    QList<QAction *> menus;
    QAction *about = nullptr;
    for (QAction *action : m_menu->actions()) {
        if (action->menu())
            menus.append(action);
        else if (action->text() == tr("Sobre o ArisPaint"))
            about = action;
        else
            file->addAction(action);
    }
    bar->addActions(menus);

    // A régua tem ícone próprio no botão; na barra de menus vale o nome.
    m_rulerMenu->menuAction()->setIcon(QIcon());

    QMenu *window = m_menu->findChild<QMenu *>(QStringLiteral("windowMenu"));
    window->addSeparator();
    m_studioColumnAction = window->addAction(tr("Coluna de estúdio à direita"));
    m_studioColumnAction->setObjectName(QStringLiteral("studioColumnAction"));
    m_studioColumnAction->setCheckable(true);
    m_studioColumnAction->setChecked(
        m_settings.value(QStringLiteral("ui/studioColumn"), true).toBool());
    connect(m_studioColumnAction, &QAction::triggered, this, [this](bool on) {
        m_settings.setValue(QStringLiteral("ui/studioColumn"), on);
        if (on) {
            openStudioColumn();
        } else {
            closePanels();
            m_compactResponsiveLayout = false;
        }
    });
    if (about)
        bar->addMenu(tr("Ajuda"))->addAction(about);
}

void MainWindow::openStudioColumn()
{
    if (!m_studioColumnAction || !m_studioColumnAction->isChecked())
        return;
    for (Panel panel : {Panel::Navigator, Panel::Color, Panel::Brush, Panel::Layers}) {
        m_panelDocks[int(panel)]->show();
        if (m_panelButtons[int(panel)])
            m_panelButtons[int(panel)]->setChecked(true);
    }
    m_panelDocks[int(Panel::Color)]->raise();
    // Camadas ficam sempre à vista, abaixo do grupo de abas.
    QDockWidget *layers = m_panelDocks[int(Panel::Layers)];
    removeDockWidget(layers);
    addDockWidget(Qt::RightDockWidgetArea, layers, Qt::Vertical);
    layers->show();
    const QList<QDockWidget *> column = {m_panelDocks[int(Panel::Color)],
                                         m_panelDocks[int(Panel::Layers)]};
    // A coluna cresce com o monitor: estreita em notebooks, larga em telas grandes.
    const int dockWidth = qBound(340, width() / 5, 460);
    resizeDocks(column, {dockWidth, dockWidth}, Qt::Horizontal);
    const auto splitColumn = [this, column] {
        const int room = qMax(600, height() - 180);
        resizeDocks(column, {qBound(260, room * 38 / 100, 520),
                             qBound(300, room * 62 / 100, 700)}, Qt::Vertical);
    };
    splitColumn();
    QTimer::singleShot(0, this, splitColumn); // reaplica depois do primeiro layout

    m_compactResponsiveLayout = false;
    updateResponsiveLayout();
}

void MainWindow::setGalleryAvailable(bool available)
{
    m_galleryButton->setVisible(available);
}

QWidget *MainWindow::buildTopBar()
{
    QWidget *bar = barWidget();
    bar->setObjectName(QStringLiteral("editorTopBar"));
    bar->setAttribute(Qt::WA_StyledBackground);
    auto *layout = new QHBoxLayout(bar);
    layout->setContentsMargins(24, 10, 24, 10);
    layout->setSpacing(8);

    auto *brandMark = new QLabel(bar);
    brandMark->setObjectName(QStringLiteral("editorBrandMark"));
    brandMark->setPixmap(QPixmap::fromImage(Icons::applicationIconImage(30)));
    brandMark->setFixedSize(32, 32);
    brandMark->setAlignment(Qt::AlignCenter);
    brandMark->setToolTip(tr("ArisPaint"));
    layout->addWidget(brandMark);

    m_galleryButton = new QToolButton(bar);
    m_galleryButton->setObjectName(QStringLiteral("galleryButton"));
    m_galleryButton->setText(tr("‹  Galeria"));
    m_galleryButton->setToolTip(tr("Fechar o desenho e voltar à galeria"));
    m_galleryButton->setFocusPolicy(Qt::NoFocus);
    m_galleryButton->hide();
    connect(m_galleryButton, &QToolButton::clicked, this, [this] {
        m_canvas->finishInteraction();
        close();
    });
    layout->addWidget(m_galleryButton);

    auto *undo = iconButton(Icons::Id::Undo, tr("Desfazer (Ctrl+Z)"));
    undo->setObjectName(QStringLiteral("undoTransformButton"));
    auto *redo = iconButton(Icons::Id::Redo, tr("Refazer (Ctrl+Y)"));
    redo->setObjectName(QStringLiteral("redoTransformButton"));
    connect(undo, &QToolButton::clicked, this, [this] {
        if (m_canvas->transforming()) {
            m_canvas->undoTransform();
            return;
        }
        m_canvas->finishInteraction();
        m_doc->undoStack()->undo();
    });
    connect(redo, &QToolButton::clicked, this, [this] {
        if (m_canvas->transforming()) {
            m_canvas->redoTransform();
            return;
        }
        m_canvas->finishInteraction();
        m_doc->undoStack()->redo();
    });
    layout->addWidget(undo);
    layout->addWidget(redo);

    m_workspaceSelector = new QComboBox(bar);
    m_workspaceSelector->setObjectName(QStringLiteral("workspaceSelector"));
    m_workspaceSelector->setAccessibleName(tr("Espaço de trabalho"));
    m_workspaceSelector->setToolTip(
        tr("O espaço Básico mostra as ferramentas mais comuns. Todas continuam disponíveis na biblioteca de ferramentas."));
    m_workspaceSelector->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    m_workspaceSelector->setMaximumWidth(132);
    m_workspaceSelector->addItem(tr("Básico"), 0);
    m_workspaceSelector->addItem(tr("Ilustração"), 1);
    m_workspaceSelector->addItem(tr("Quadrinhos"), 2);
    const int savedWorkspace = qBound(
        0, m_settings.value(QStringLiteral("workspace/current"), 0).toInt(), 2);
    m_workspaceSelector->setCurrentIndex(savedWorkspace);
    connect(m_workspaceSelector, qOverload<int>(&QComboBox::currentIndexChanged),
            this, &MainWindow::setWorkspace);
    layout->addWidget(m_workspaceSelector);

    m_title = new QLabel;
    m_title->setObjectName(QStringLiteral("editorDocumentTitle"));
    m_title->setAlignment(Qt::AlignCenter);
    layout->addWidget(m_title, 1);
    m_zoomLabel = new QLabel;
    m_zoomLabel->setObjectName(QStringLiteral("editorZoomLabel"));
    layout->addWidget(m_zoomLabel);
    auto *viewButton = new QToolButton(bar);
    viewButton->setObjectName(QStringLiteral("viewOptionsButton"));
    viewButton->setText(tr("Exibição ▾"));
    viewButton->setToolTip(tr("Referência, grade, guias e modo de ampliação"));
    viewButton->setFocusPolicy(Qt::NoFocus);
    connect(viewButton, &QToolButton::clicked, this, [this, viewButton] { showViewOptions(viewButton); });
    layout->addWidget(viewButton);

    m_advancedWorkspaceTools = new QWidget(bar);
    m_advancedWorkspaceTools->setObjectName(QStringLiteral("advancedWorkspaceTools"));
    auto *advancedLayout = new QHBoxLayout(m_advancedWorkspaceTools);
    advancedLayout->setContentsMargins(0, 0, 0, 0);
    advancedLayout->setSpacing(2);

    auto *symmetry = iconButton(Icons::Id::Mirror, tr("Simetria (F8)"));
    m_panelButtons[int(Panel::Symmetry)] = symmetry;
    connect(symmetry, &QToolButton::clicked, this, [this] {
        togglePanel(Panel::Symmetry);
    });
    auto *ruler = iconButton(Icons::Id::Ruler, tr("Régua de desenho"));
    ruler->setObjectName(QStringLiteral("drawingRulerButton"));
    ruler->setMenu(m_rulerMenu);
    ruler->setPopupMode(QToolButton::InstantPopup);
    auto *flip = iconButton(Icons::Id::FlipH, tr("Espelhar a visão (M)"));
    connect(flip, &QToolButton::clicked, this, [this] { m_canvas->flipView(); });
    auto *rotate = iconButton(Icons::Id::Rotate, tr("Girar a tela (4 e 6, ou Shift + roda)"));
    connect(rotate, &QToolButton::clicked, this, [this] { m_canvas->rotateView(15); });
    auto *fit = iconButton(Icons::Id::Fit, tr("Restaurar a visão (5)"));
    connect(fit, &QToolButton::clicked, this, [this] { m_canvas->resetView(); });
    auto *gridButton = new QToolButton(m_advancedWorkspaceTools);
    gridButton->setDefaultAction(m_gridAction);
    gridButton->setIconSize(fit->iconSize());
    gridButton->setFocusPolicy(Qt::NoFocus);
    auto *recordButton = new QToolButton(m_advancedWorkspaceTools);
    recordButton->setObjectName(QStringLiteral("recordButton"));
    recordButton->setDefaultAction(m_recordAction);
    recordButton->setFocusPolicy(Qt::NoFocus);
    recordButton->setIconSize(fit->iconSize());
    for (QToolButton *button : {symmetry, ruler, flip, rotate, fit, gridButton, recordButton})
        advancedLayout->addWidget(button);
    layout->addWidget(m_advancedWorkspaceTools);

    m_comicWorkspaceTools = new QWidget(bar);
    m_comicWorkspaceTools->setObjectName(QStringLiteral("comicWorkspaceTools"));
    auto *comicLayout = new QHBoxLayout(m_comicWorkspaceTools);
    comicLayout->setContentsMargins(0, 0, 0, 0);
    comicLayout->setSpacing(2);
    auto *frames = iconButton(Icons::Id::Frames, tr("Criar quadros de página"));
    frames->setObjectName(QStringLiteral("comicFramesButton"));
    connect(frames, &QToolButton::clicked, this, [this] {
        m_canvas->finishInteraction();
        frameDialog();
    });
    auto *balloon = iconButton(Icons::Id::Balloon, tr("Criar balão de fala"));
    balloon->setObjectName(QStringLiteral("comicBalloonButton"));
    connect(balloon, &QToolButton::clicked, this, [this] {
        m_canvas->finishInteraction();
        m_canvas->setTool(Canvas::Tool::Balloon);
        statusBar()->showMessage(
            tr("Arraste na tela para definir o tamanho do balão."), 5000);
    });
    comicLayout->addWidget(frames);
    comicLayout->addWidget(balloon);
    layout->addWidget(m_comicWorkspaceTools);

    auto *saveButton = iconButton(Icons::Id::Save, tr("Salvar (Ctrl+S)"));
    connect(saveButton, &QToolButton::clicked, this, [this] {
        m_canvas->finishInteraction();
        save();
    });
    auto *exportButton = iconButton(Icons::Id::Export, tr("Exportar imagem (Ctrl+E)"));
    connect(exportButton, &QToolButton::clicked, this, [this] {
        m_canvas->finishInteraction();
        exportAs();
    });
    layout->addWidget(saveButton);
    layout->addWidget(exportButton);

    setWorkspace(savedWorkspace);
    return bar;
}

QWidget *MainWindow::buildSliders()
{
    // Tamanho e opacidade ficam empilhados no meio da doca de estúdio.
    auto *bar = new QWidget;
    bar->setObjectName(QStringLiteral("brushSliders"));
    auto *layout = new QGridLayout(bar);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setHorizontalSpacing(10);
    layout->setVerticalSpacing(4);
    layout->setColumnStretch(1, 1);
    bar->setMinimumWidth(290);
    bar->setMaximumWidth(440);
    int row = 0;

    layout->setColumnStretch(1, 0);
    layout->setColumnStretch(2, 1);
    auto add = [this, layout, &row](const QString &name, int min, int max, int value, const QString &unit) {
        layout->addWidget(new QLabel(name), row, 0);
        auto *slider = new QSlider(Qt::Horizontal);
        slider->setRange(min, max);
        slider->setValue(value);
        slider->setFocusPolicy(Qt::NoFocus);
        for (int side = 0; side < 2; ++side) {
            auto *step = new QToolButton;
            step->setText(side == 0 ? QStringLiteral("−") : QStringLiteral("+"));
            step->setObjectName(side == 0 ? QStringLiteral("quickSliderMinus")
                                          : QStringLiteral("quickSliderPlus"));
            step->setProperty("sliderStep", true);
            step->setAutoRepeat(true);
            step->setFocusPolicy(Qt::NoFocus);
            step->setFixedSize(24, 24);
            const int delta = side == 0 ? -1 : 1;
            connect(step, &QToolButton::clicked, slider,
                    [slider, delta] { slider->setValue(slider->value() + delta); });
            layout->addWidget(step, row, side == 0 ? 1 : 3);
        }
        layout->addWidget(slider, row, 2);
        auto *number = new QLabel(QString::number(value) + unit);
        number->setMinimumWidth(48);
        number->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        layout->addWidget(number, row, 4);
        ++row;
        connect(slider, &QSlider::valueChanged, number,
                [number, unit](int v) { number->setText(QString::number(v) + unit); });
        return slider;
    };
    const BrushSettings &initial = m_canvas->settings();
    m_size = add(tr("Tamanho"), 1, 500, qRound(initial.size), tr(" px"));
    m_size->setObjectName(QStringLiteral("brushSizeSlider"));
    m_opacity = add(tr("Opacidade"), 0, 100, qRound(initial.opacity * 100), QStringLiteral("%"));
    m_opacity->setObjectName(QStringLiteral("brushOpacitySlider"));
    connect(m_size, &QSlider::sliderPressed, this, [this] { showSizePreview(true); });
    connect(m_size, &QSlider::sliderReleased, this, [this] { showSizePreview(false); });
    connect(m_size, &QSlider::valueChanged, this, [this](int v) {
        m_canvas->settings().size = v;
        if (m_size->isSliderDown())
            showSizePreview(true);
        m_canvas->update();
        refreshBrushPreview();
    });
    connect(m_opacity, &QSlider::valueChanged, this,
            [this](int v) {
                m_canvas->settings().opacity = v / 100.0;
                refreshBrushPreview();
            });
    return bar;
}

QWidget *MainWindow::buildBottomBar(QWidget *sliders)
{
    QWidget *bar = barWidget();
    auto *outer = new QHBoxLayout(bar);
    outer->setContentsMargins(12, 6, 12, 12);
    auto *dock = new QFrame(bar);
    dock->setObjectName(QStringLiteral("studioDock"));
    auto *layout = new QHBoxLayout(dock);
    layout->setContentsMargins(12, 7, 12, 7);
    layout->setSpacing(4);
    outer->addStretch();
    outer->addWidget(dock, 20);
    outer->addStretch();
    dock->setMaximumWidth(1320);
    auto add = [layout](Icons::Id icon, const QString &tip, const QString &label) {
        QToolButton *button = iconButton(icon, tip, 24);
        button->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
        button->setText(label);
        button->setAccessibleName(label);
        button->setMinimumWidth(72);
        layout->addWidget(button);
        return button;
    };
    auto divider = [layout, dock] {
        auto *line = new QFrame(dock);
        line->setObjectName(QStringLiteral("dockDivider"));
        line->setFixedSize(1, 36);
        layout->addSpacing(6);
        layout->addWidget(line);
        layout->addSpacing(6);
    };
    m_brushButton = add(Icons::Id::Brush, tr("Pincel (B). Clique de novo para ver os pincéis"),
                        tr("Pincel"));
    m_brushButton->setObjectName(QStringLiteral("activeBrushButton"));
    m_eraserButton = add(Icons::Id::Eraser, tr("Borracha (E)"), tr("Borracha"));
    m_eraserButton->setObjectName(QStringLiteral("activeEraserButton"));
    divider();
    layout->addWidget(sliders, 1);
    divider();
    m_panelButtons[int(Panel::Color)] = add(Icons::Id::Ellipse, tr("Cor (F6)"), tr("Cor"));
    m_panelButtons[int(Panel::Layers)] = add(Icons::Id::Layers, tr("Camadas (F7)"), tr("Camadas"));
    m_panelButtons[int(Panel::Tools)] = add(Icons::Id::Tools, tr("Ferramentas (F4)"), tr("Ferramentas"));

    m_brushButton->setCheckable(true);
    m_brushButton->setChecked(true);
    m_eraserButton->setCheckable(true);
    auto pickOrOpen = [this](Canvas::Tool tool) {
        if (m_canvas->tool() == tool)
            togglePanel(Panel::Brush);
        else
            m_canvas->setTool(tool);
        showToolState(m_canvas->tool());
    };
    connect(m_brushButton, &QToolButton::clicked, this, [pickOrOpen] { pickOrOpen(Canvas::Tool::Brush); });
    connect(m_eraserButton, &QToolButton::clicked, this, [pickOrOpen] { pickOrOpen(Canvas::Tool::Eraser); });
    for (Panel panel : {Panel::Tools, Panel::Color, Panel::Layers})
        connect(m_panelButtons[int(panel)], &QToolButton::clicked, this, [this, panel] { togglePanel(panel); });
    return bar;
}

QFrame *MainWindow::buildActionBar(bool transform)
{
    auto *bar = new QFrame(centralWidget());
    bar->setObjectName(QStringLiteral("panel"));
    auto *layout = new QHBoxLayout(bar);
    layout->setContentsMargins(8, 6, 8, 6);
    auto add = [this, layout](Icons::Id icon, const QString &label, auto action) {
        QToolButton *button = iconButton(icon, label, 20);
        button->setText(label);
        button->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
        layout->addWidget(button);
        connect(button, &QToolButton::clicked, this, action);
        return button;
    };
    if (transform) {
        add(Icons::Id::Close, tr("Cancelar"), [this] {
            m_canvas->cancelTransform();
            m_canvas->setTool(Canvas::Tool::Brush);
        });
        add(Icons::Id::FlipH, tr("Inverter ↔"), [this] { m_canvas->flipTransform(true); });
        add(Icons::Id::FlipV, tr("Inverter ↕"), [this] { m_canvas->flipTransform(false); });
        add(Icons::Id::Rotate, tr("Girar 90°"), [this] { m_canvas->turnTransform(90); });
        QToolButton *mesh = add(Icons::Id::Transform, tr("Malha 3×3"),
                                [this] { m_canvas->enableMeshTransform(); });
        mesh->setObjectName(QStringLiteral("meshTransformButton"));
        mesh->setToolTip(tr("Ative a malha e arraste os nove pontos para deformar a imagem."));
        add(Icons::Id::Check, tr("Aplicar"), [this] { m_canvas->setTool(Canvas::Tool::Brush); });
    } else {
        add(Icons::Id::Duplicate, tr("Copiar"), [this] { copy(); });
        add(Icons::Id::Add, tr("Colar"), [this] { paste(); });
        add(Icons::Id::Transform, tr("Transformar"), [this] { m_canvas->setTool(Canvas::Tool::Transform); });
        add(Icons::Id::Delete, tr("Apagar"), [this] { m_canvas->deleteSelection(); });
        add(Icons::Id::Fit, tr("Cortar tela"), [this] { m_canvas->cropToSelection(); });
        add(Icons::Id::Close, tr("Desmarcar"), [this] { m_canvas->clearSelection(); });
    }
    bar->adjustSize();
    bar->hide();
    return bar;
}

void MainWindow::showSizePreview(bool visible)
{
    if (!m_sizePreview) {
        m_sizePreview = new QLabel(centralWidget());
        m_sizePreview->setObjectName(QStringLiteral("brushSizePreview"));
        m_sizePreview->setAttribute(Qt::WA_TransparentForMouseEvents);
    }
    if (!visible) {
        m_sizePreview->hide();
        return;
    }
    // Diâmetro que o pincel terá na tela, com o zoom atual.
    const QPointF edge = m_canvas->toWidget(QPointF(m_size->value(), 0))
        - m_canvas->toWidget(QPointF(0, 0));
    const qreal diameter = qMax(2.0, std::hypot(edge.x(), edge.y()));
    const int side = qCeil(qMin<qreal>(diameter, 1200)) + 4;
    QPixmap pixmap(side, side);
    pixmap.fill(Qt::transparent);
    QPainter p(&pixmap);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF circle((side - diameter) / 2, (side - diameter) / 2, diameter, diameter);
    p.setPen(QPen(QColor(0, 0, 0, 190), 3));
    p.drawEllipse(circle);
    p.setPen(QPen(Qt::white, 1.2));
    p.drawEllipse(circle);
    p.end();
    m_sizePreview->setPixmap(pixmap);
    const QRect area = m_canvas->geometry();
    m_sizePreview->setGeometry(area.center().x() - side / 2, area.center().y() - side / 2,
                               side, side);
    m_sizePreview->show();
    m_sizePreview->raise();
}

void MainWindow::updateOverlayBars()
{
    m_transformBar->setVisible(m_canvas->transforming());
    m_selectionBar->setVisible(m_canvas->hasSelection() && !m_canvas->transforming());
    if (m_optionsBar) {
        bool any = false;
        for (const auto &[holder, tools] : std::as_const(m_toolOptions)) {
            const bool wanted = tools.contains(m_canvas->tool());
            holder->setVisible(wanted);
            any = any || wanted;
        }
        m_optionsBar->setVisible(any && !m_canvas->transforming());
    }
    placeOverlays();
}

void MainWindow::togglePanel(Panel panel)
{
    QDockWidget *dock = m_panelDocks[int(panel)];
    if (!dock)
        return;

    if (dock->isHidden()) {
        dock->show();
        dock->raise();
    } else if (!dock->isVisible()) {
        // Um painel em segundo plano numa pilha de abas deve ser trazido à frente,
        // não fechado pelo primeiro clique.
        dock->raise();
    } else {
        dock->hide();
    }
    if (m_panelButtons[int(panel)])
        m_panelButtons[int(panel)]->setChecked(!dock->isHidden());
    if (m_panelButtons[int(Panel::Symmetry)])
        m_panelButtons[int(Panel::Symmetry)]->setDown(
            !m_panelDocks[int(Panel::Symmetry)]->isHidden());
    if (m_compactResponsiveLayout
        && (panel == Panel::Navigator || panel == Panel::Brush))
        m_compactDockVisibility[int(panel)] = !dock->isHidden();
}

void MainWindow::closePanels()
{
    if (m_historyDock)
        m_historyDock->hide();
    for (QDockWidget *dock : m_panelDocks)
        if (dock)
            dock->hide();
    for (QToolButton *button : m_panelButtons)
        if (button)
            button->setChecked(false);
    if (m_panelButtons[int(Panel::Symmetry)])
        m_panelButtons[int(Panel::Symmetry)]->setDown(false);
    if (m_compactResponsiveLayout) {
        m_compactDockVisibility[int(Panel::Navigator)] = false;
        m_compactDockVisibility[int(Panel::Brush)] = false;
    }
}

void MainWindow::setWorkspace(int index)
{
    const int workspace = qBound(0, index, 2);
    if (m_toolRail) {
        // No modo Básico, os nomes permanecem visíveis para quem ainda está
        // aprendendo os ícones. Os espaços avançados recuperam a barra compacta.
        const bool beginnerWorkspace = workspace == 0;
        const Qt::ToolButtonStyle toolStyle = beginnerWorkspace
            ? Qt::ToolButtonTextBesideIcon : Qt::ToolButtonIconOnly;
        m_toolRail->setToolButtonStyle(toolStyle);
        m_toolRail->setMinimumWidth(beginnerWorkspace ? 168 : 48);
        m_toolRail->setMaximumWidth(beginnerWorkspace ? 188 : 54);
        for (QToolButton *button : m_toolRail->findChildren<QToolButton *>()) {
            button->setToolButtonStyle(toolStyle);
            button->setIconSize(QSize(22, 22));
            if (beginnerWorkspace) {
                button->setMinimumSize(138, 38);
                button->setMaximumSize(182, 44);
            } else {
                button->setMinimumSize(ArisUiMetrics::ToolButtonTarget,
                                       ArisUiMetrics::ToolButtonTarget);
                button->setMaximumSize(50, 50);
            }
        }
        const QList<QAction *> actions = m_toolRail->actions();
        for (QAction *action : actions) {
            const QVariant essential = action->property("workspaceEssential");
            if (essential.isValid())
                action->setVisible(workspace != 0 || essential.toBool());
        }
        // Evita separadores soltos quando as ferramentas avançadas ficam ocultas.
        for (int i = 0; i < actions.size(); ++i) {
            QAction *action = actions.at(i);
            if (!action->isSeparator())
                continue;
            bool previousVisible = false;
            bool nextVisible = false;
            for (int j = i - 1; j >= 0; --j) {
                if (actions.at(j)->property("workspaceEssential").isValid()) {
                    previousVisible = actions.at(j)->isVisible();
                    break;
                }
            }
            for (int j = i + 1; j < actions.size(); ++j) {
                if (actions.at(j)->property("workspaceEssential").isValid()) {
                    nextVisible = actions.at(j)->isVisible();
                    break;
                }
            }
            action->setVisible(previousVisible && nextVisible);
        }
    }
    if (m_advancedWorkspaceTools)
        m_advancedWorkspaceTools->setVisible(workspace != 0);
    if (m_comicWorkspaceTools)
        m_comicWorkspaceTools->setVisible(workspace == 2);

    // O modo Básico mantém visíveis os painéis essenciais da pintura.
    // Ajustes avançados e ferramentas especializadas só ocupam espaço quando pedidos.
    if (m_panelDocks[int(Panel::Tools)]) {
        closePanels();
        m_panelDocks[int(Panel::Color)]->show();
        m_panelDocks[int(Panel::Layers)]->show();
        if (workspace >= 1)
            m_panelDocks[int(Panel::Brush)]->show();
        if (workspace == 2) {
            m_panelDocks[int(Panel::Tools)]->show();
            m_panelDocks[int(Panel::Symmetry)]->show();
        }
    }
    m_settings.setValue(QStringLiteral("workspace/current"), workspace);
    if (m_compactResponsiveLayout) {
        for (Panel panel : {Panel::Navigator, Panel::Brush}) {
            QDockWidget *dock = m_panelDocks[int(panel)];
            if (dock)
                m_compactDockVisibility[int(panel)] = !dock->isHidden();
        }
    }
}

void MainWindow::refreshFavoriteTools()
{
    if (!m_favoritesArea)
        return;

    const QStringList favoriteIds =
        m_settings.value(QStringLiteral("workspace/favoriteTools")).toStringList();
    int visibleCount = 0;
    for (QToolButton *button : std::as_const(m_favoriteToolButtons)) {
        const bool favorite = favoriteIds.contains(button->property("toolId").toString());
        button->setVisible(favorite);
        visibleCount += favorite ? 1 : 0;
    }
    m_favoritesArea->setVisible(visibleCount > 0);
}

// Painéis ficam acoplados à janela principal; apenas barras contextuais flutuam sobre a tela.
void MainWindow::placeOverlays()
{
    if (!m_selectionBar)
        return;
    const QRect area = m_canvas->geometry().adjusted(8, 8, -8, -8);
    for (QFrame *bar : {m_transformBar, m_selectionBar}) {
        bar->adjustSize();
        bar->move(area.center().x() - bar->width() / 2, area.top());
        bar->raise();
    }
    if (m_rulerBar && !m_rulerBar->isHidden()) {
        int top = area.top();
        for (QFrame *bar : {m_transformBar, m_selectionBar})
            if (!bar->isHidden())
                top = qMax(top, bar->geometry().bottom() + 7);
        m_rulerBar->adjustSize();
        m_rulerBar->move(area.center().x() - m_rulerBar->width() / 2, top);
        m_rulerBar->raise();
    }
    if (m_optionsBar && !m_optionsBar->isHidden()) {
        int top = area.top();
        for (QFrame *bar : {m_transformBar, m_selectionBar, m_rulerBar})
            if (bar && !bar->isHidden())
                top = qMax(top, bar->geometry().bottom() + 7);
        m_optionsBar->adjustSize();
        m_optionsBar->move(area.center().x() - m_optionsBar->width() / 2, top);
        m_optionsBar->raise();
    }

}

void MainWindow::buildRulerMenu(QMenu *root)
{
    m_rulerMenu = root->addMenu(tr("Régua de desenho"));
    m_rulerMenu->setIcon(Icons::icon(Icons::Id::Ruler));
    auto *group = new QActionGroup(this);
    const std::pair<DrawingRuler::Type, std::pair<QString, const char *>> items[] = {
        {DrawingRuler::Type::None, {tr("Sem régua"), "rulerNoneAction"}},
        {DrawingRuler::Type::Parallel, {tr("Linhas paralelas"), "rulerParallelAction"}},
        {DrawingRuler::Type::Radial, {tr("Linhas radiais"), "rulerRadialAction"}},
        {DrawingRuler::Type::Ellipse, {tr("Círculo ou elipse"), "rulerEllipseAction"}},
        {DrawingRuler::Type::Curved, {tr("Curva cúbica"), "rulerCurvedAction"}},
        {DrawingRuler::Type::Perspective1, {tr("Perspectiva de 1 ponto"), "rulerPerspective1Action"}},
        {DrawingRuler::Type::Perspective2, {tr("Perspectiva de 2 pontos"), "rulerPerspective2Action"}},
        {DrawingRuler::Type::Perspective3, {tr("Perspectiva de 3 pontos"), "rulerPerspective3Action"}},
    };
    for (const auto &item : items) {
        const DrawingRuler::Type type = item.first;
        QAction *action = m_rulerMenu->addAction(item.second.first);
        action->setObjectName(QString::fromLatin1(item.second.second));
        action->setCheckable(true);
        action->setChecked(type == DrawingRuler::Type::None);
        action->setData(int(type));
        group->addAction(action);
        connect(action, &QAction::triggered, this, [this, type] { setRulerType(type); });
    }

    m_rulerMenu->addSeparator();
    QAction *rulerColorAction = m_rulerMenu->addAction(tr("Cor da régua..."));
    rulerColorAction->setObjectName(QStringLiteral("rulerColorAction"));
    connect(rulerColorAction, &QAction::triggered, this, [this] {
        const QColor selected = QColorDialog::getColor(
            m_doc->rulerColor(), this, tr("Cor da régua"));
        if (selected.isValid())
            m_doc->setRulerColors(selected, m_doc->symmetryRulerColor());
    });

    QAction *symmetryColorAction = m_rulerMenu->addAction(
        tr("Cor da régua de simetria..."));
    symmetryColorAction->setObjectName(QStringLiteral("symmetryRulerColorAction"));
    connect(symmetryColorAction, &QAction::triggered, this, [this] {
        const QColor selected = QColorDialog::getColor(
            m_doc->symmetryRulerColor(), this, tr("Cor da régua de simetria"));
        if (selected.isValid())
            m_doc->setRulerColors(m_doc->rulerColor(), selected);
    });
}

void MainWindow::buildRulerBar()
{
    m_rulerBar = new QFrame(centralWidget());
    m_rulerBar->setObjectName(QStringLiteral("panel"));
    auto *layout = new QHBoxLayout(m_rulerBar);
    layout->setContentsMargins(12, 6, 8, 6);
    m_rulerName = new QLabel;
    layout->addWidget(m_rulerName);
    auto addSlider = [this, layout](const QString &label, const char *name, int min, int max,
                                    int value, QSlider *&slider) {
        auto *box = new QWidget;
        auto *row = new QHBoxLayout(box);
        row->setContentsMargins(10, 0, 0, 0);
        row->addWidget(new QLabel(label));
        slider = new QSlider(Qt::Horizontal);
        slider->setObjectName(QString::fromLatin1(name));
        slider->setRange(min, max);
        slider->setValue(value);
        slider->setFixedWidth(110);
        slider->setFocusPolicy(Qt::NoFocus);
        row->addWidget(slider);
        layout->addWidget(box);
        connect(slider, &QSlider::valueChanged, this, [this] {
            DrawingRuler ruler = m_canvas->drawingRuler();
            ruler.angle = m_rulerAngle->value();
            ruler.ratio = m_rulerRatio->value() / 100.0;
            m_canvas->setDrawingRuler(ruler);
        });
        return box;
    };
    // Os dois controles precisam existir antes do primeiro sinal.
    m_rulerAngleBox = addSlider(tr("Ângulo"), "rulerAngleSlider", 0, 179, 0, m_rulerAngle);
    m_rulerRatioBox = addSlider(tr("Altura"), "rulerRatioSlider", 10, 100, 100, m_rulerRatio);
    auto *close = iconButton(Icons::Id::Close, tr("Desligar a régua"), 18);
    connect(close, &QToolButton::clicked, this, [this] { setRulerType(DrawingRuler::Type::None); });
    layout->addWidget(close);
    m_rulerBar->hide();
}

void MainWindow::setRulerType(DrawingRuler::Type type)
{
    DrawingRuler ruler = m_canvas->drawingRuler();
    if (!ruler.active())
        ruler.center = QPointF(m_doc->size().width() / 2.0, m_doc->size().height() / 2.0);
    const bool newKind = ruler.type != type;
    ruler.type = type;
    if (newKind && ruler.isPerspective())
        ruler.placeVanishingPoints(m_doc->size());
    if (newKind && type == DrawingRuler::Type::Curved) {
        const qreal width = m_doc->size().width();
        const qreal height = m_doc->size().height();
        ruler.curveStart = QPointF(width * 0.15, height * 0.65);
        ruler.curveControl1 = QPointF(width * 0.35, height * 0.15);
        ruler.curveControl2 = QPointF(width * 0.65, height * 0.85);
        ruler.curveEnd = QPointF(width * 0.85, height * 0.35);
    }
    ruler.angle = m_rulerAngle->value();
    ruler.ratio = m_rulerRatio->value() / 100.0;
    m_canvas->setDrawingRuler(ruler);

    for (QAction *action : m_rulerMenu->actions())
        action->setChecked(action->data().toInt() == int(type));
    const bool parallel = type == DrawingRuler::Type::Parallel;
    const bool ellipse = type == DrawingRuler::Type::Ellipse;
    const bool curved = type == DrawingRuler::Type::Curved;
    m_rulerName->setText(curved ? tr("Régua curva: arraste os quatro pontos")
                         : parallel ? tr("Régua paralela")
                         : ellipse ? tr("Régua elíptica")
                         : ruler.isPerspective()
                             ? tr("Perspectiva: arraste os pontos de fuga")
                             : tr("Régua radial: arraste o centro"));
    m_rulerAngleBox->setVisible(parallel || ellipse);
    m_rulerRatioBox->setVisible(ellipse);
    m_rulerBar->setVisible(ruler.active());
    placeOverlays();
}

void MainWindow::balloonDialog(const QRect &area, int editing)
{
    using Balloon = Comic::Balloon;
    const QSize page = m_doc->size();
    Balloon current;
    if (editing >= 0)
        current = LayerObject::unpack(m_doc->layer(editing).object, m_doc->layer(editing).image).balloon;

    QDialog dialog(this);
    dialog.setObjectName(QStringLiteral("balloonDialog"));
    dialog.setWindowTitle(editing < 0 ? tr("Balão de fala") : tr("Editar balão"));
    auto *columns = new QHBoxLayout(&dialog);
    auto *preview = new QLabel;
    preview->setAlignment(Qt::AlignCenter);
    preview->setMinimumSize(420, 420);
    columns->addWidget(preview, 1);
    auto *form = new QFormLayout;
    columns->addLayout(form);

    auto *text = new QPlainTextEdit;
    text->setObjectName(QStringLiteral("balloonText"));
    text->setPlaceholderText(tr("Digite a fala…"));
    text->setFixedSize(230, 90);
    text->setTabChangesFocus(true);
    form->addRow(text);

    auto *shape = new QComboBox;
    shape->setObjectName(QStringLiteral("balloonShape"));
    shape->addItem(tr("Oval"), int(Balloon::Shape::Oval));
    shape->addItem(tr("Arredondado"), int(Balloon::Shape::Rounded));
    shape->addItem(tr("Pensamento"), int(Balloon::Shape::Thought));
    shape->addItem(tr("Grito"), int(Balloon::Shape::Shout));
    shape->addItem(tr("Narração"), int(Balloon::Shape::Caption));
    form->addRow(tr("Formato"), shape);

    auto *tail = new QComboBox;
    const std::pair<QString, Balloon::Tail> tails[] = {
        {tr("Sem rabicho"), Balloon::Tail::None},
        {tr("Abaixo, à esquerda"), Balloon::Tail::DownLeft},
        {tr("Abaixo"), Balloon::Tail::Down},
        {tr("Abaixo, à direita"), Balloon::Tail::DownRight},
        {tr("À esquerda"), Balloon::Tail::Left},
        {tr("À direita"), Balloon::Tail::Right},
        {tr("Acima, à esquerda"), Balloon::Tail::UpLeft},
        {tr("Acima"), Balloon::Tail::Up},
        {tr("Acima, à direita"), Balloon::Tail::UpRight},
    };
    for (const auto &[label, value] : tails)
        tail->addItem(label, int(value));
    tail->setCurrentIndex(1);
    form->addRow(tr("Rabicho"), tail);

    auto spin = [&](const QString &label, int max, int value) {
        auto *box = new QSpinBox;
        box->setRange(0, max);
        box->setValue(value);
        form->addRow(label, box);
        return box;
    };
    const int side = qMin(area.width(), area.height());
    auto *length = spin(tr("Comprimento"), 2000, qBound(10, side / 3, 2000));
    auto *border = spin(tr("Contorno"), 60,
                        qBound(2, qMin(page.width(), page.height()) / 250, 60));
    auto *fontFamily = new QFontComboBox;
    fontFamily->setMaximumWidth(170);
    form->addRow(tr("Fonte"), fontFamily);
    auto *fontSize = spin(tr("Tamanho"), 600, 0);
    fontSize->setSpecialValueText(tr("automático"));
    auto *bold = new QCheckBox(tr("Negrito"));
    form->addRow(bold);
    if (editing >= 0) {
        text->setPlainText(current.text);
        shape->setCurrentIndex(shape->findData(int(current.shape)));
        tail->setCurrentIndex(tail->findData(int(current.tail)));
        length->setValue(qRound(current.tailLength));
        border->setValue(qRound(current.border));
        fontFamily->setCurrentFont(current.font);
        fontSize->setValue(current.fontSize);
        bold->setChecked(current.font.bold());
    }
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    form->addRow(buttons);

    auto read = [&] {
        Balloon b;
        b.shape = Balloon::Shape(shape->currentData().toInt());
        b.tail = Balloon::Tail(tail->currentData().toInt());
        b.body = area;
        b.tailLength = length->value();
        b.border = border->value();
        b.text = text->toPlainText();
        b.font = fontFamily->currentFont();
        b.font.setBold(bold->isChecked());
        b.fontSize = fontSize->value();
        return b;
    };
    // A prévia mostra o balão no lugar, sobre o desenho, em escala reduzida.
    QImage art = m_doc->composite();
    if (editing >= 0) { // a prévia não mostra o balão antigo por baixo
        const QImage blank = Document::blankImage(page);
        art = Document::blankImage(page);
        QPainter p(&art);
        composeLayers(p, m_doc->layers(), m_doc->groups(), m_doc->rect(), editing, &blank);
    }
    const int reach = length->value() + side / 4;
    const QRect window = area.adjusted(-reach, -reach, reach, reach).intersected(m_doc->rect());
    auto refresh = [&] {
        const Balloon b = read();
        const bool caption = b.shape == Balloon::Shape::Caption;
        tail->setEnabled(!caption);
        length->setEnabled(!caption && b.tail != Balloon::Tail::None);
        QImage shown = art.copy(window);
        QPainter(&shown).drawImage(-window.topLeft(), Comic::balloonLayer(page, b));
        preview->setPixmap(QPixmap::fromImage(
            shown.scaled(420, 420, Qt::KeepAspectRatio, Qt::SmoothTransformation)));
    };
    connect(text, &QPlainTextEdit::textChanged, &dialog, refresh);
    for (QComboBox *box : {shape, tail, static_cast<QComboBox *>(fontFamily)})
        connect(box, qOverload<int>(&QComboBox::currentIndexChanged), &dialog, refresh);
    for (QSpinBox *box : {length, border, fontSize})
        connect(box, qOverload<int>(&QSpinBox::valueChanged), &dialog, refresh);
    connect(bold, &QCheckBox::toggled, &dialog, refresh);
    refresh();
    text->setFocus();
    if (dialog.exec() != QDialog::Accepted)
        return;

    const Balloon result = read();
    const QImage image = Comic::balloonLayer(page, result);
    const QString summary = result.text.simplified().left(24);
    const QString name = summary.isEmpty() ? tr("Balão") : tr("Balão: %1").arg(summary);
    if (editing >= 0) {
        m_doc->updateObjectLayer(editing, image, name, LayerObject::pack(result, image));
        return;
    }
    const int before = m_doc->layerCount();
    const int active = m_doc->activeIndex();
    m_doc->setActiveIndex(before - 1); // balões ficam acima da arte e dos quadros
    m_doc->addImageLayer(image, QPoint(), name, LayerObject::pack(result, image));
    const bool added = m_doc->layerCount() > before;
    m_doc->setActiveIndex(active);
    if (!added)
        statusBar()->showMessage(tr("Não há memória para mais uma camada."), 4000);
}

void MainWindow::editObjectLayer(int layer)
{
    if (layer < 0 || layer >= m_doc->layerCount())
        return;
    const LayerObject::Object object =
        LayerObject::unpack(m_doc->layer(layer).object, m_doc->layer(layer).image);
    if (object.kind == LayerObject::Kind::None) {
        statusBar()->showMessage(
            tr("A camada atual não é um texto nem um balão editável."), 4000);
        return;
    }
    if (m_doc->isLayerLocked(layer)) {
        statusBar()->showMessage(tr("A camada está bloqueada."), 3000);
        return;
    }
    if (object.kind == LayerObject::Kind::Text)
        textDialog(object.text.position, layer);
    else
        balloonDialog(object.balloon.body.toAlignedRect(), layer);
}

void MainWindow::materialDialog()
{
    using Kind = Materials::Kind;
    const QSize page = m_doc->size();
    const QRect area = m_canvas->selectionArea();
    const QString folder = m_materialFolder.isEmpty()
        ? QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/materiais"
        : m_materialFolder;
    constexpr int MaxMaterialSide = 2048;

    QDialog dialog(this);
    dialog.setObjectName(QStringLiteral("materialDialog"));
    dialog.setWindowTitle(tr("Materiais e padrões"));
    auto *columns = new QHBoxLayout(&dialog);
    auto *left = new QVBoxLayout;
    auto *list = new QListWidget;
    list->setObjectName(QStringLiteral("materialList"));
    list->setViewMode(QListView::IconMode);
    list->setIconSize(QSize(72, 72));
    list->setGridSize(QSize(104, 100));
    list->setResizeMode(QListView::Adjust);
    list->setMovement(QListView::Static);
    list->setFixedSize(340, 410);
    left->addWidget(list);
    auto *fileButtons = new QHBoxLayout;
    auto *import = new QPushButton(tr("Importar imagem…"));
    auto *remove = new QPushButton(tr("Remover"));
    fileButtons->addWidget(import);
    fileButtons->addWidget(remove);
    left->addLayout(fileButtons);
    columns->addLayout(left);

    auto *right = new QVBoxLayout;
    auto *preview = new QLabel;
    preview->setAlignment(Qt::AlignCenter);
    preview->setMinimumSize(360, 260);
    right->addWidget(preview, 1);
    auto *form = new QFormLayout;
    auto addSlider = [&](const QString &label, int min, int max, int value) {
        auto *slider = new QSlider(Qt::Horizontal);
        slider->setRange(min, max);
        slider->setValue(value);
        form->addRow(label, slider);
        return slider;
    };
    auto *scale = addSlider(tr("Escala"), 25, 400, 100);
    scale->setObjectName(QStringLiteral("materialScale"));
    scale->setProperty("suffix", QStringLiteral("%"));
    auto *angle = addSlider(tr("Ângulo"), 0, 359, 0);
    angle->setProperty("suffix", QStringLiteral("°"));
    auto *colorButton = new QPushButton;
    QColor color = Qt::black;
    form->addRow(tr("Cor"), colorButton);
    right->addLayout(form);
    auto *where = new QLabel(m_canvas->hasSelection()
        ? tr("Preenche a seleção, em uma camada nova.")
        : tr("Sem seleção: preenche a página inteira, em uma camada nova."));
    where->setWordWrap(true);
    right->addWidget(where);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    right->addWidget(buttons);
    columns->addLayout(right, 1);

    auto read = [&] {
        Materials::Spec spec;
        QListWidgetItem *item = list->currentItem();
        if (!item)
            return spec;
        spec.kind = Kind(item->data(Qt::UserRole).toInt());
        if (spec.kind == Kind::Image)
            spec.image = QImage(item->data(Qt::UserRole + 1).toString());
        spec.color = color;
        spec.scale = scale->value();
        spec.angle = angle->value();
        return spec;
    };
    auto build = [&] {
        QImage layer = Materials::render(page, area, read());
        m_canvas->clipToSelection(layer);
        return layer;
    };
    const QImage art = m_doc->composite();
    const QRect window = m_canvas->hasSelection()
        ? area.adjusted(-area.width() / 6, -area.height() / 6,
                        area.width() / 6, area.height() / 6).intersected(m_doc->rect())
        : m_doc->rect();
    auto refresh = [&] {
        QListWidgetItem *item = list->currentItem();
        const bool custom = item && item->data(Qt::UserRole).toInt() == int(Kind::Image);
        remove->setEnabled(custom);
        colorButton->setEnabled(!custom);
        QPixmap swatch(48, 16);
        swatch.fill(color);
        colorButton->setIcon(swatch);
        colorButton->setIconSize(swatch.size());
        const QImage layer = build();
        buttons->button(QDialogButtonBox::Ok)->setEnabled(!layer.isNull());
        QImage shown = art.copy(window);
        QPainter(&shown).drawImage(-window.topLeft(), layer);
        preview->setPixmap(QPixmap::fromImage(
            shown.scaled(360, 260, Qt::KeepAspectRatio, Qt::SmoothTransformation)));
    };

    auto addItem = [&](const QString &name, Kind kind, const QString &file) {
        Materials::Spec spec;
        spec.kind = kind;
        spec.scale = 100;
        if (kind == Kind::Image)
            spec.image = QImage(file);
        QImage thumb(96, 96, QImage::Format_ARGB32_Premultiplied);
        thumb.fill(Qt::white);
        QPainter(&thumb).drawImage(0, 0, Materials::render(thumb.size(), thumb.rect(), spec));
        auto *item = new QListWidgetItem(QIcon(QPixmap::fromImage(thumb)), name, list);
        item->setData(Qt::UserRole, int(kind));
        item->setData(Qt::UserRole + 1, file);
        item->setToolTip(name);
        return item;
    };
    const std::pair<QString, Kind> builtIn[] = {
        {tr("Pontos claros"), Kind::DotsLight}, {tr("Pontos médios"), Kind::DotsMedium},
        {tr("Pontos densos"), Kind::DotsDark},  {tr("Linhas"), Kind::Lines},
        {tr("Diagonais"), Kind::Diagonal},      {tr("Hachura cruzada"), Kind::CrossHatch},
        {tr("Quadriculado"), Kind::Grid},       {tr("Xadrez"), Kind::Checker},
        {tr("Velocidade"), Kind::SpeedLines},   {tr("Foco"), Kind::FocusLines},
    };
    for (const auto &[name, kind] : builtIn)
        addItem(name, kind, QString());
    const QFileInfoList saved = QDir(folder).entryInfoList({QStringLiteral("*.png")}, QDir::Files,
                                                           QDir::Name);
    for (const QFileInfo &file : saved)
        addItem(file.completeBaseName(), Kind::Image, file.absoluteFilePath());

    connect(list, &QListWidget::currentItemChanged, &dialog, refresh);
    connect(scale, &QSlider::valueChanged, &dialog, refresh);
    connect(angle, &QSlider::valueChanged, &dialog, refresh);
    connect(colorButton, &QPushButton::clicked, &dialog, [&] {
        const QColor picked = QColorDialog::getColor(color, &dialog, tr("Cor do material"));
        if (picked.isValid()) {
            color = picked;
            refresh();
        }
    });
    connect(import, &QPushButton::clicked, &dialog, [&] {
        const QString source = QFileDialog::getOpenFileName(
            &dialog, tr("Importar padrão"), QString(), tr("Imagens (*.png *.jpg *.jpeg *.bmp)"));
        if (source.isEmpty())
            return;
        const QImage image(source);
        if (image.isNull() || image.width() > MaxMaterialSide || image.height() > MaxMaterialSide) {
            QMessageBox::warning(&dialog, tr("Importar padrão"),
                                 tr("Use uma imagem válida de até %1 px por lado.").arg(MaxMaterialSide));
            return;
        }
        const QString base = QFileInfo(source).completeBaseName();
        QString target = QDir(folder).filePath(base + ".png");
        for (int n = 2; QFile::exists(target); ++n)
            target = QDir(folder).filePath(QStringLiteral("%1 %2.png").arg(base).arg(n));
        if (!QDir().mkpath(folder) || !image.save(target, "PNG")) {
            QMessageBox::warning(&dialog, tr("Importar padrão"),
                                 tr("Não foi possível guardar o padrão."));
            return;
        }
        list->setCurrentItem(addItem(QFileInfo(target).completeBaseName(), Kind::Image, target));
    });
    connect(remove, &QPushButton::clicked, &dialog, [&] {
        QListWidgetItem *item = list->currentItem();
        if (!item || item->data(Qt::UserRole).toInt() != int(Kind::Image))
            return;
        if (QMessageBox::question(&dialog, tr("Remover padrão"),
                                  tr("Remover \"%1\" da biblioteca?").arg(item->text()))
            != QMessageBox::Yes)
            return;
        QFile::remove(item->data(Qt::UserRole + 1).toString());
        delete item;
    });
    list->setCurrentRow(1);
    refresh();
    if (dialog.exec() != QDialog::Accepted || !list->currentItem())
        return;

    const int before = m_doc->layerCount();
    m_doc->addImageLayer(build(), QPoint(), tr("Material: %1").arg(list->currentItem()->text()));
    if (m_doc->layerCount() == before)
        statusBar()->showMessage(tr("Não há memória para mais uma camada."), 4000);
}

void MainWindow::frameDialog()
{
    const QSize page = m_doc->size();
    const int shorter = qMin(page.width(), page.height());
    Comic::FrameLayout layout;

    QDialog dialog(this);
    dialog.setWindowTitle(tr("Quadros de página"));
    auto *form = new QFormLayout(&dialog);
    auto *preview = new QLabel;
    preview->setAlignment(Qt::AlignCenter);
    preview->setMinimumSize(260, 260);
    form->addRow(preview);
    auto add = [&](const QString &label, const char *name, int min, int max, int value) {
        auto *box = new QSpinBox;
        box->setObjectName(QString::fromLatin1(name));
        box->setRange(min, max);
        box->setValue(value);
        form->addRow(label, box);
        return box;
    };
    auto *rows = add(tr("Linhas"), "frameRows", 1, 12, 3);
    auto *columns = add(tr("Colunas"), "frameColumns", 1, 12, 2);
    auto *margin = add(tr("Margem (px)"), "frameMargin", 0, shorter / 3, shorter / 20);
    auto *gutter = add(tr("Espaço entre quadros (px)"), "frameGutter", 0, shorter / 4, shorter / 50);
    auto *border = add(tr("Contorno (px)"), "frameBorder", 0, 100, qMax(2, shorter / 250));
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    form->addRow(buttons);

    auto read = [&] {
        layout = {rows->value(), columns->value(), margin->value(), gutter->value(), border->value()};
    };
    auto refresh = [&] {
        read();
        // A prévia é montada em escala reduzida para responder na hora.
        const QSize small = page.scaled(260, 260, Qt::KeepAspectRatio);
        const qreal scale = qreal(small.width()) / page.width();
        const Comic::FrameLayout reduced{layout.rows, layout.columns, qRound(layout.margin * scale),
                                         qRound(layout.gutter * scale),
                                         layout.border ? qMax(1, qRound(layout.border * scale)) : 0};
        const bool fits = !Comic::frames(page, layout).isNull();
        buttons->button(QDialogButtonBox::Ok)->setEnabled(fits);
        const QImage frames = Comic::frames(small, reduced);
        if (!fits || frames.isNull()) {
            preview->setText(tr("Os quadros não cabem na página."));
            return;
        }
        QImage shown(small, QImage::Format_ARGB32_Premultiplied);
        shown.fill(QColor(150, 190, 235)); // onde a arte vai aparecer
        QPainter(&shown).drawImage(0, 0, frames);
        preview->setPixmap(QPixmap::fromImage(shown));
    };
    for (QSpinBox *box : {rows, columns, margin, gutter, border})
        connect(box, qOverload<int>(&QSpinBox::valueChanged), &dialog, refresh);
    refresh();
    if (dialog.exec() != QDialog::Accepted)
        return;

    read();
    const int before = m_doc->layerCount();
    m_doc->setActiveIndex(before - 1); // os quadros ficam acima de toda a arte
    m_doc->addImageLayer(Comic::frames(page, layout), QPoint(), tr("Quadros"));
    if (m_doc->layerCount() == before) {
        statusBar()->showMessage(tr("Não há memória para mais uma camada."), 4000);
        return;
    }
    // Volta à camada de baixo, pronta para desenhar dentro dos quadros.
    m_doc->setActiveIndex(before - 1);
    statusBar()->showMessage(tr("Quadros criados. Desenhe nas camadas abaixo deles."), 5000);
}

void MainWindow::resizeEvent(QResizeEvent *event)
{
    QMainWindow::resizeEvent(event);
    updateResponsiveLayout();
    placeOverlays();
}

void MainWindow::updateResponsiveLayout()
{
    if (!m_studioColumnAction)
        return;

    if (!m_studioColumnAction->isChecked()) {
        m_compactResponsiveLayout = false;
        return;
    }

    constexpr int CompactBreakpoint = 1180;
    const bool compact = width() < CompactBreakpoint;
    if (compact == m_compactResponsiveLayout)
        return;

    m_updatingResponsiveLayout = true;
    if (compact) {
        for (Panel panel : {Panel::Navigator, Panel::Brush}) {
            QDockWidget *dock = m_panelDocks[int(panel)];
            if (!dock)
                continue;
            m_compactDockVisibility[int(panel)] = !dock->isHidden();
            dock->hide();
        }
    } else {
        for (Panel panel : {Panel::Navigator, Panel::Brush}) {
            QDockWidget *dock = m_panelDocks[int(panel)];
            if (dock)
                dock->setVisible(m_compactDockVisibility[int(panel)]);
        }
    }
    m_compactResponsiveLayout = compact;
    m_updatingResponsiveLayout = false;

    const QList<QDockWidget *> column = {
        m_panelDocks[int(Panel::Color)], m_panelDocks[int(Panel::Layers)]
    };
    const int dockWidth = compact ? qBound(210, width() / 5, 250)
                                  : qBound(340, width() / 5, 380);
    resizeDocks(column, {dockWidth, dockWidth}, Qt::Horizontal);
}

bool MainWindow::eventFilter(QObject *object, QEvent *event)
{
    if (object == m_canvas
        && (event->type() == QEvent::DragEnter || event->type() == QEvent::DragMove)) {
        auto *drop = static_cast<QDropEvent *>(event);
        const auto urls = drop->mimeData()->urls();
        for (const QUrl &url : urls) {
            if (url.isLocalFile() && QFileInfo::exists(url.toLocalFile())) {
                drop->acceptProposedAction();
                return true;
            }
        }
    } else if (object == m_canvas && event->type() == QEvent::Drop) {
        auto *drop = static_cast<QDropEvent *>(event);
        for (const QUrl &url : drop->mimeData()->urls()) {
            if (!url.isLocalFile())
                continue;
            if (importDroppedImage(url.toLocalFile(), drop->position())) {
                drop->acceptProposedAction();
                return true;
            }
            drop->ignore();
            return true;
        }
    }

    // O filtro é global: a tecla também pode ser solta em outro widget ou
    // janela do mesmo processo depois que o foco muda.
    if (event->type() == QEvent::KeyRelease && m_quickWheelActive) {
        auto *keyEvent = static_cast<QKeyEvent *>(event);
        const int activationKey = m_settings.value(
            QStringLiteral("quickWheel/key"), int(Qt::Key_Q)).toInt();
        if (keyEvent->key() == activationKey) {
            if (!keyEvent->isAutoRepeat()) {
                if (m_quickToolWheel)
                    m_quickToolWheel->updateSelection(QCursor::pos());
                endQuickWheel(true);
            }
            return true;
        }
    } else if (event->type() == QEvent::ApplicationDeactivate && m_quickWheelActive) {
        endQuickWheel(false);
    }

    if ((object == centralWidget() || object == m_canvas)
        && (event->type() == QEvent::Resize || event->type() == QEvent::Move)) {
        placeOverlays();
    }
    return QMainWindow::eventFilter(object, event);
}

bool MainWindow::canOpenQuickWheel() const
{
    if (QApplication::activeModalWidget() || QApplication::activePopupWidget())
        return false;
    QWidget *active = QApplication::activeWindow();
    if (active && active != this && !isAncestorOf(active))
        return false;

    QWidget *focus = QApplication::focusWidget();
    if (!focus)
        return true;
    if (focus != this && !isAncestorOf(focus))
        return false;

    // Não intercepta a tecla enquanto o usuário está digitando ou editando um valor.
    return !qobject_cast<QLineEdit *>(focus)
        && !qobject_cast<QTextEdit *>(focus)
        && !qobject_cast<QPlainTextEdit *>(focus)
        && !qobject_cast<QAbstractSpinBox *>(focus)
        && !qobject_cast<QComboBox *>(focus);
}

void MainWindow::beginQuickWheel()
{
    if (!m_quickToolWheel || m_quickWheelActive || !canOpenQuickWheel())
        return;

    // A tecla de ativação já foi processada pelo QShortcut. O filtro global é
    // temporário e só observa a soltura da tecla e a perda de foco.
    m_quickWheelActive = true;
    qApp->installEventFilter(this);
    updateQuickWheelEntries();

    const QPoint globalCursor = QCursor::pos();
    m_quickToolWheel->move(
        globalCursor - QPoint(m_quickToolWheel->width() / 2,
                              m_quickToolWheel->height() / 2));
    m_quickToolWheel->setSelectionOrigin(globalCursor);
    m_quickToolWheel->showAnimated(globalCursor);
    m_quickToolWheel->updateSelection(globalCursor);

    m_quickWheelTrackingTimer.start();
}

void MainWindow::endQuickWheel(bool commitSelection)
{
    if (!m_quickWheelActive)
        return;

    m_quickWheelActive = false;
    qApp->removeEventFilter(this);
    m_quickWheelTrackingTimer.stop();

    const int selectedTool = m_quickToolWheel
        ? m_quickToolWheel->selectedToolId() : -1;
    if (m_quickToolWheel)
        m_quickToolWheel->hideAnimated();

    if (commitSelection && selectedTool >= 0)
        m_canvas->setTool(static_cast<Canvas::Tool>(selectedTool));
}

void MainWindow::recordToolUsage(Canvas::Tool tool)
{
    if (m_quickWheelUsageScope.isEmpty())
        return;
    const QString key = QStringLiteral("quickWheel/artworkUsage/%1/%2")
        .arg(m_quickWheelUsageScope).arg(int(tool));
    const int previous = qMax(0, m_settings.value(key, 0).toInt());
    m_settings.setValue(key, qMin(previous + 1, 1000000));
}

void MainWindow::setQuickWheelUsageScope(const QString &projectPath, bool inheritCurrent)
{
    const QString previousScope = m_quickWheelUsageScope;
    QString nextScope;
    if (projectPath.trimmed().isEmpty()) {
        nextScope = QStringLiteral("session-%1")
            .arg(QUuid::createUuid().toString(QUuid::Id128));
    } else {
        const QString normalizedPath = QDir::cleanPath(
            QFileInfo(projectPath).absoluteFilePath());
        nextScope = QString::fromLatin1(QCryptographicHash::hash(
            normalizedPath.toUtf8(), QCryptographicHash::Sha256).toHex());
    }

    if (nextScope == previousScope)
        return;

    const QString usageRoot = QStringLiteral("quickWheel/artworkUsage/");
    const QString previousGroup = usageRoot + previousScope;
    const QString nextGroup = usageRoot + nextScope;

    if (inheritCurrent && !previousScope.isEmpty()) {
        // Salvar como transfere o aprendizado do documento sem nome para o novo projeto.
        m_settings.remove(nextGroup);
        for (const ToolInfo &info : toolInfos) {
            const QString oldKey = previousGroup + QLatin1Char('/') + QString::number(int(info.tool));
            if (m_settings.contains(oldKey)) {
                const QString newKey = nextGroup + QLatin1Char('/') + QString::number(int(info.tool));
                m_settings.setValue(newKey, m_settings.value(oldKey));
            }
        }
        if (previousScope.startsWith(QStringLiteral("session-")))
            m_settings.remove(previousGroup);
    } else if (previousScope.startsWith(QStringLiteral("session-"))) {
        // Não mistura o histórico temporário com um arquivo que está sendo aberto.
        m_settings.remove(previousGroup);
    }

    m_quickWheelUsageScope = nextScope;
    updateQuickWheelEntries();
}

void MainWindow::updateQuickWheelEntries()
{
    if (!m_quickToolWheel)
        return;

    m_quickToolWheel->setAppearance(
        m_settings.value(QStringLiteral("quickWheel/diameter"), 300).toInt(),
        m_settings.value(QStringLiteral("quickWheel/opacity"), 94).toInt(),
        m_settings.value(QStringLiteral("quickWheel/deadZone"), 34).toInt(),
        m_settings.value(QStringLiteral("quickWheel/showLabels"), true).toBool());
    QColor wheelAccent = m_settings.value(
        QStringLiteral("quickWheel/accentColor"), QColor(76, 159, 255)).value<QColor>();
    if (wheelAccent == QColor::fromRgb(124, 108, 242)) {
        wheelAccent = QColor(76, 159, 255);
        m_settings.setValue(QStringLiteral("quickWheel/accentColor"), wheelAccent);
    }
    m_quickToolWheel->setAccentColor(wheelAccent);
    m_quickToolWheel->setAdvancedAppearance(
        m_settings.value(QStringLiteral("quickWheel/rotationOffset"), 0).toInt(),
        m_settings.value(QStringLiteral("quickWheel/visualStyle"), 0).toInt(),
        m_settings.value(QStringLiteral("quickWheel/showDividers"), true).toBool(),
        m_settings.value(QStringLiteral("quickWheel/showCenterHint"), true).toBool(),
        m_settings.value(QStringLiteral("quickWheel/motionDuration"), 180).toInt());

    const std::array<Canvas::Tool, 6> defaults = {
        Canvas::Tool::Brush, Canvas::Tool::Eraser, Canvas::Tool::Pencil,
        Canvas::Tool::Fill, Canvas::Tool::Picker, Canvas::Tool::Line
    };
    std::array<QuickToolWheel::Entry, 6> entries{};

    const auto makeEntry = [this](Canvas::Tool tool) {
        const auto info = std::find_if(std::begin(toolInfos), std::end(toolInfos),
            [tool](const ToolInfo &candidate) { return candidate.tool == tool; });
        if (info == std::end(toolInfos))
            return QuickToolWheel::Entry{};
        return QuickToolWheel::Entry{int(tool), Icons::icon(info->icon), tr(info->name)};
    };

    const bool automatic = m_settings.value(
        QStringLiteral("quickWheel/automatic"), true).toBool();

    if (automatic) {
        QVector<Canvas::Tool> candidates;
        candidates.reserve(int(std::size(toolInfos)));
        for (const ToolInfo &info : toolInfos)
            candidates.append(info.tool);

        const auto fallbackRank = [&defaults](Canvas::Tool tool) {
            for (int i = 0; i < int(defaults.size()); ++i)
                if (defaults[size_t(i)] == tool)
                    return i;
            return int(defaults.size()) + int(tool);
        };
        std::stable_sort(candidates.begin(), candidates.end(),
            [this, &fallbackRank](Canvas::Tool a, Canvas::Tool b) {
                const QString usagePrefix = QStringLiteral("quickWheel/artworkUsage/%1/")
                    .arg(m_quickWheelUsageScope);
                const int usesA = m_settings.value(
                    usagePrefix + QString::number(int(a)), 0).toInt();
                const int usesB = m_settings.value(
                    usagePrefix + QString::number(int(b)), 0).toInt();
                if (usesA != usesB)
                    return usesA > usesB;
                return fallbackRank(a) < fallbackRank(b);
            });

        for (int slot = 0; slot < 6 && slot < candidates.size(); ++slot)
            entries[size_t(slot)] = makeEntry(candidates.at(slot));
    } else {
        const QStringList saved = m_settings.value(
            QStringLiteral("quickWheel/tools")).toStringList();
        QSet<int> assigned;
        for (int slot = 0; slot < 6; ++slot) {
            int id = int(defaults[size_t(slot)]);
            if (slot < saved.size()) {
                bool valid = false;
                const int parsed = saved.at(slot).toInt(&valid);
                if (valid)
                    id = parsed;
            }

            // -1 representa uma posição vazia; posições vazias preservam seu lugar.
            if (id < 0 || assigned.contains(id))
                continue;

            const auto tool = static_cast<Canvas::Tool>(id);
            const bool exists = std::any_of(std::begin(toolInfos), std::end(toolInfos),
                [tool](const ToolInfo &info) { return info.tool == tool; });
            if (!exists)
                continue;

            assigned.insert(id);
            entries[size_t(slot)] = makeEntry(tool);
        }
    }

    m_quickToolWheel->setEntries(entries);
}

void MainWindow::showQuickWheelSettings()
{
    QDialog dialog(this);
    dialog.setObjectName(QStringLiteral("quickWheelSettingsDialog"));
    dialog.setWindowTitle(tr("Roda rápida de ferramentas"));
    dialog.setMinimumWidth(470);

    auto *layout = new QVBoxLayout(&dialog);
    layout->setSpacing(14);

    auto *form = new QFormLayout;
    auto *mode = new QComboBox(&dialog);
    mode->setObjectName(QStringLiteral("quickWheelModeCombo"));
    mode->addItem(tr("Automática — mais usadas nesta ilustração"), true);
    mode->addItem(tr("Personalizada — escolher ferramentas"), false);
    const bool automatic = m_settings.value(
        QStringLiteral("quickWheel/automatic"), true).toBool();
    mode->setCurrentIndex(automatic ? 0 : 1);
    form->addRow(tr("Seleção"), mode);

    auto *key = new QComboBox(&dialog);
    key->setObjectName(QStringLiteral("quickWheelActivationKeyCombo"));
    const std::pair<QString, int> keyChoices[] = {
        {QStringLiteral("Q"), int(Qt::Key_Q)},
        {QStringLiteral("Tab"), int(Qt::Key_Tab)},
        {QStringLiteral("F2"), int(Qt::Key_F2)},
        {QStringLiteral("F3"), int(Qt::Key_F3)},
        {QStringLiteral("F9"), int(Qt::Key_F9)},
        {QStringLiteral("F10"), int(Qt::Key_F10)},
        {QStringLiteral("F11"), int(Qt::Key_F11)}
    };
    for (const auto &choice : keyChoices)
        key->addItem(choice.first, choice.second);
    const int savedKey = m_settings.value(
        QStringLiteral("quickWheel/key"), int(Qt::Key_Q)).toInt();
    int keyIndex = key->findData(savedKey);
    key->setCurrentIndex(keyIndex >= 0 ? keyIndex : 0);
    form->addRow(tr("Segurar para abrir"), key);
    layout->addLayout(form);

    auto *rotationOffset = new QSpinBox(&dialog);
    rotationOffset->setObjectName(QStringLiteral("quickWheelRotationOffsetSpin"));
    rotationOffset->setRange(0, 330);
    rotationOffset->setSingleStep(30);
    rotationOffset->setSuffix(QStringLiteral("°"));
    rotationOffset->setValue(m_settings.value(QStringLiteral("quickWheel/rotationOffset"), 0).toInt());
    form->addRow(tr("Girar a distribuição"), rotationOffset);

    auto *appearanceGroup = new QGroupBox(tr("Aparência e comportamento"), &dialog);
    auto *appearanceForm = new QFormLayout(appearanceGroup);

    auto *diameter = new QSpinBox(appearanceGroup);
    diameter->setObjectName(QStringLiteral("quickWheelDiameterSpin"));
    diameter->setRange(220, 420);
    diameter->setSingleStep(20);
    diameter->setSuffix(tr(" px"));
    diameter->setValue(m_settings.value(QStringLiteral("quickWheel/diameter"), 300).toInt());
    appearanceForm->addRow(tr("Tamanho da roda"), diameter);

    auto *opacity = new QSpinBox(appearanceGroup);
    opacity->setObjectName(QStringLiteral("quickWheelOpacitySpin"));
    opacity->setRange(40, 100);
    opacity->setSuffix(QStringLiteral(" %"));
    opacity->setValue(m_settings.value(QStringLiteral("quickWheel/opacity"), 94).toInt());
    appearanceForm->addRow(tr("Opacidade"), opacity);

    auto *deadZone = new QSpinBox(appearanceGroup);
    deadZone->setObjectName(QStringLiteral("quickWheelDeadZoneSpin"));
    deadZone->setRange(20, 80);
    deadZone->setSuffix(tr(" px"));
    deadZone->setValue(m_settings.value(QStringLiteral("quickWheel/deadZone"), 34).toInt());
    appearanceForm->addRow(tr("Zona central para cancelar"), deadZone);

    auto *showLabels = new QCheckBox(tr("Mostrar nomes das ferramentas"), appearanceGroup);
    showLabels->setObjectName(QStringLiteral("quickWheelShowLabelsCheck"));
    showLabels->setChecked(m_settings.value(QStringLiteral("quickWheel/showLabels"), true).toBool());
    appearanceForm->addRow(QString(), showLabels);

    QColor accentColor = m_settings.value(
        QStringLiteral("quickWheel/accentColor"), QColor(76, 159, 255)).value<QColor>();
    auto *accentButton = new QPushButton(tr("Escolher cor…"), appearanceGroup);
    accentButton->setObjectName(QStringLiteral("quickWheelAccentColorButton"));
    accentButton->setProperty("accentColor", accentColor.name());
    accentButton->setStyleSheet(QStringLiteral(
        "QPushButton { background: %1; color: white; font-weight: 600; padding: 6px; }")
        .arg(accentColor.name()));
    connect(accentButton, &QPushButton::clicked, &dialog, [&dialog, accentButton, &accentColor] {
        const QColor chosen = QColorDialog::getColor(
            accentColor, &dialog, QObject::tr("Cor de destaque da roda"));
        if (!chosen.isValid())
            return;
        accentColor = chosen;
        accentButton->setProperty("accentColor", chosen.name());
        accentButton->setStyleSheet(QStringLiteral(
            "QPushButton { background: %1; color: white; font-weight: 600; padding: 6px; }")
            .arg(chosen.name()));
    });
    appearanceForm->addRow(tr("Cor de destaque"), accentButton);

    auto *visualStyle = new QComboBox(appearanceGroup);
    visualStyle->setObjectName(QStringLiteral("quickWheelVisualStyleCombo"));
    visualStyle->addItem(tr("Vidro escuro"), 0);
    visualStyle->addItem(tr("Sólida"), 1);
    visualStyle->addItem(tr("Minimalista"), 2);
    visualStyle->setCurrentIndex(qBound(0,
        m_settings.value(QStringLiteral("quickWheel/visualStyle"), 0).toInt(), 2));
    appearanceForm->addRow(tr("Estilo visual"), visualStyle);

    auto *showDividers = new QCheckBox(tr("Mostrar divisórias entre setores"), appearanceGroup);
    showDividers->setObjectName(QStringLiteral("quickWheelShowDividersCheck"));
    showDividers->setChecked(m_settings.value(QStringLiteral("quickWheel/showDividers"), true).toBool());
    appearanceForm->addRow(QString(), showDividers);

    auto *showCenterHint = new QCheckBox(tr("Mostrar instrução no centro"), appearanceGroup);
    showCenterHint->setObjectName(QStringLiteral("quickWheelShowCenterHintCheck"));
    showCenterHint->setChecked(m_settings.value(QStringLiteral("quickWheel/showCenterHint"), true).toBool());
    appearanceForm->addRow(QString(), showCenterHint);

    auto *motionDuration = new QSpinBox(appearanceGroup);
    motionDuration->setObjectName(QStringLiteral("quickWheelMotionDurationSpin"));
    motionDuration->setRange(80, 360);
    motionDuration->setSingleStep(20);
    motionDuration->setSuffix(tr(" ms"));
    motionDuration->setValue(m_settings.value(QStringLiteral("quickWheel/motionDuration"), 180).toInt());
    appearanceForm->addRow(tr("Duração das animações"), motionDuration);

    layout->addWidget(appearanceGroup);

    auto *selectionGroup = new QGroupBox(tr("Ferramentas em cada posição"), &dialog);
    selectionGroup->setObjectName(QStringLiteral("quickWheelToolGroup"));
    auto *grid = new QGridLayout(selectionGroup);
    const QStringList savedTools = m_settings.value(
        QStringLiteral("quickWheel/tools")).toStringList();
    const std::array<Canvas::Tool, 6> defaults = {
        Canvas::Tool::Brush, Canvas::Tool::Eraser, Canvas::Tool::Pencil,
        Canvas::Tool::Fill, Canvas::Tool::Picker, Canvas::Tool::Line
    };
    QComboBox *slotCombos[6] = {};
    for (int i = 0; i < 6; ++i) {
        auto *label = new QLabel(tr("Posição %1").arg(i + 1), selectionGroup);
        slotCombos[i] = new QComboBox(selectionGroup);
        slotCombos[i]->setObjectName(QStringLiteral("quickWheelSlot%1Combo").arg(i + 1));
        slotCombos[i]->addItem(tr("Vazio"), -1);
        for (const ToolInfo &info : toolInfos)
            slotCombos[i]->addItem(Icons::icon(info.icon), tr(info.name), int(info.tool));

        int requested = int(defaults[size_t(i)]);
        if (i < savedTools.size()) {
            bool valid = false;
            const int parsed = savedTools.at(i).toInt(&valid);
            if (valid)
                requested = parsed;
        }
        const int option = slotCombos[i]->findData(requested);
        slotCombos[i]->setCurrentIndex(option >= 0 ? option : 0);
        grid->addWidget(label, i / 2, (i % 2) * 2);
        grid->addWidget(slotCombos[i], i / 2, (i % 2) * 2 + 1);
    }
    layout->addWidget(selectionGroup);

    auto *assignmentWarning = new QLabel(
        tr("Cada posição precisa de uma ferramenta diferente. Ajuste as posições repetidas para salvar."),
        &dialog);
    assignmentWarning->setObjectName(QStringLiteral("quickWheelDuplicateWarning"));
    assignmentWarning->setWordWrap(true);
    assignmentWarning->hide();
    layout->addWidget(assignmentWarning);

    auto *previewGroup = new QGroupBox(tr("Prévia ao vivo"), &dialog);
    previewGroup->setObjectName(QStringLiteral("quickWheelPreviewGroup"));
    auto *previewLayout = new QHBoxLayout(previewGroup);
    auto *preview = new QuickToolWheel(previewGroup, false);
    preview->setObjectName(QStringLiteral("quickWheelSettingsPreview"));
    preview->setAppearance(200 + (diameter->value() - 220) * 3 / 10,
                           opacity->value(), deadZone->value(), showLabels->isChecked());
    preview->setAccentColor(accentColor);
    preview->setAdvancedAppearance(rotationOffset->value(), visualStyle->currentData().toInt(),
                                   showDividers->isChecked(), showCenterHint->isChecked(),
                                   motionDuration->value());
    previewLayout->addWidget(preview, 0, Qt::AlignCenter);
    preview->show();
    auto *previewDescription = new QLabel(
        tr("Esta prévia acompanha as posições, o estilo e as opções visuais configuradas. "
           "Na tela de desenho, a roda aparece junto ao cursor."),
        previewGroup);
    previewDescription->setWordWrap(true);
    previewDescription->setObjectName(QStringLiteral("quickWheelPreviewDescription"));
    previewLayout->addWidget(previewDescription, 1);
    layout->addWidget(previewGroup);

    auto refreshPreview = [=, &accentColor] {
        const int previewDiameter = 200 + (diameter->value() - 220) * 3 / 10;
        const int previewDeadZone = qMax(12,
            qRound(qreal(deadZone->value()) * previewDiameter / diameter->value()));
        preview->setAppearance(previewDiameter, opacity->value(), previewDeadZone,
                               showLabels->isChecked());
        preview->setAccentColor(accentColor);
        preview->setAdvancedAppearance(rotationOffset->value(),
            visualStyle->currentData().toInt(), showDividers->isChecked(),
            showCenterHint->isChecked(), motionDuration->value());

        std::array<QuickToolWheel::Entry, 6> previewEntries;
        if (mode->currentData().toBool() && m_quickToolWheel) {
            previewEntries = m_quickToolWheel->entries();
        } else {
            for (int slot = 0; slot < 6; ++slot) {
                const int toolId = slotCombos[slot]->currentData().toInt();
                if (toolId < 0)
                    continue;
                const auto info = std::find_if(std::begin(toolInfos), std::end(toolInfos),
                    [toolId](const ToolInfo &candidate) {
                        return int(candidate.tool) == toolId;
                    });
                if (info != std::end(toolInfos))
                    previewEntries[size_t(slot)] = {
                        toolId, Icons::icon(info->icon), tr(info->name)
                    };
            }
        }
        preview->setEntries(previewEntries);
        const QPoint origin = preview->mapToGlobal(preview->rect().center());
        preview->setSelectionOrigin(origin);
        preview->updateSelection(origin + QPoint(0, -82));
    };

    for (QComboBox *slot : slotCombos)
        connect(slot, qOverload<int>(&QComboBox::currentIndexChanged),
                &dialog, [refreshPreview](int) { refreshPreview(); });
    connect(mode, qOverload<int>(&QComboBox::currentIndexChanged),
            &dialog, [refreshPreview](int) { refreshPreview(); });
    connect(rotationOffset, qOverload<int>(&QSpinBox::valueChanged),
            &dialog, [refreshPreview](int) { refreshPreview(); });
    connect(diameter, qOverload<int>(&QSpinBox::valueChanged),
            &dialog, [refreshPreview](int) { refreshPreview(); });
    connect(opacity, qOverload<int>(&QSpinBox::valueChanged),
            &dialog, [refreshPreview](int) { refreshPreview(); });
    connect(deadZone, qOverload<int>(&QSpinBox::valueChanged),
            &dialog, [refreshPreview](int) { refreshPreview(); });
    connect(visualStyle, qOverload<int>(&QComboBox::currentIndexChanged),
            &dialog, [refreshPreview](int) { refreshPreview(); });
    connect(showDividers, &QCheckBox::toggled, &dialog, [refreshPreview](bool) {
        refreshPreview();
    });
    connect(showCenterHint, &QCheckBox::toggled, &dialog, [refreshPreview](bool) {
        refreshPreview();
    });
    connect(showLabels, &QCheckBox::toggled, &dialog, [refreshPreview](bool) {
        refreshPreview();
    });
    connect(motionDuration, qOverload<int>(&QSpinBox::valueChanged),
            &dialog, [refreshPreview](int) { refreshPreview(); });
    connect(accentButton, &QPushButton::clicked, &dialog, [refreshPreview] {
        refreshPreview();
    });
    refreshPreview();

    auto updateCustomState = [mode, selectionGroup] {
        selectionGroup->setEnabled(!mode->currentData().toBool());
    };
    connect(mode, qOverload<int>(&QComboBox::currentIndexChanged),
            &dialog, [updateCustomState](int) { updateCustomState(); });
    updateCustomState();

    auto *resetLearning = new QPushButton(tr("Zerar histórico de uso"), &dialog);
    resetLearning->setObjectName(QStringLiteral("quickWheelResetLearningButton"));
    resetLearning->setToolTip(tr("Apaga as estatísticas de uso de todos os projetos."));
    connect(resetLearning, &QPushButton::clicked, &dialog, [this, &dialog] {
        if (QMessageBox::question(&dialog, tr("Zerar histórico"),
                tr("Apagar o histórico de uso das ferramentas?"),
                QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
            return;
        m_settings.remove(QStringLiteral("quickWheel/artworkUsage"));
        m_settings.remove(QStringLiteral("quickWheel/usage")); // remove dados globais de versões anteriores
        updateQuickWheelEntries();
        statusBar()->showMessage(tr("Histórico da roda rápida zerado em todos os projetos."), 3000);
    });
    layout->addWidget(resetLearning);

    auto *hint = new QLabel(
        tr("No modo automático, o ArisPaint aprende quais ferramentas você usa em cada "
           "ilustração e mantém as seis mais frequentes daquele projeto na roda. No modo "
           "personalizado, você escolhe de uma a seis ferramentas e pode deixar posições vazias. "
           "Segure a tecla, mova o cursor e solte para selecionar."),
        &dialog);
    hint->setObjectName(QStringLiteral("quickWheelSettingsHint"));
    hint->setWordWrap(true);
    layout->addWidget(hint);

    auto *buttons = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    buttons->button(QDialogButtonBox::Ok)->setText(tr("Salvar configurações"));

    // As seis posições são opcionais individualmente, mas as ferramentas
    // escolhidas precisam ser únicas e pelo menos uma deve estar preenchida.
    auto updateAssignmentValidity = [slotCombos, mode, assignmentWarning, buttons] {
        QSet<int> assigned;
        bool hasDuplicates = false;
        for (QComboBox *slot : slotCombos) {
            const int toolId = slot->currentData().toInt();
            if (toolId < 0)
                continue;
            if (assigned.contains(toolId))
                hasDuplicates = true;
            assigned.insert(toolId);
        }

        QString warning;
        if (assigned.isEmpty()) {
            warning = QObject::tr("Escolha pelo menos uma ferramenta para a roda rápida.");
        } else if (hasDuplicates) {
            warning = QObject::tr("Cada ferramenta pode aparecer uma única vez. Ajuste as posições repetidas.");
        }
        const bool invalid = !mode->currentData().toBool() && !warning.isEmpty();
        assignmentWarning->setText(warning);
        assignmentWarning->setVisible(invalid);
        buttons->button(QDialogButtonBox::Ok)->setEnabled(!invalid);
    };
    for (QComboBox *slot : slotCombos) {
        connect(slot, qOverload<int>(&QComboBox::currentIndexChanged),
                &dialog, [updateAssignmentValidity](int) {
                    updateAssignmentValidity();
                });
    }
    connect(mode, qOverload<int>(&QComboBox::currentIndexChanged),
            &dialog, [updateAssignmentValidity](int) {
                updateAssignmentValidity();
            });
    updateAssignmentValidity();

    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(buttons);

    animateDialogOpening(&dialog);
    if (dialog.exec() != QDialog::Accepted)
        return;

    QStringList chosen;
    QSet<int> unique;
    for (QComboBox *slot : slotCombos) {
        const int id = slot->currentData().toInt();
        if (!mode->currentData().toBool() && id >= 0 && unique.contains(id)) {
            QMessageBox::warning(
                this, tr("Ferramentas repetidas"),
                tr("Cada ferramenta pode aparecer uma única vez na roda rápida."));
            return;
        }
        if (id >= 0)
            unique.insert(id);
        chosen.append(QString::number(id));
    }
    if (!mode->currentData().toBool() && unique.isEmpty()) {
        QMessageBox::warning(
            this, tr("Roda rápida vazia"),
            tr("Escolha pelo menos uma ferramenta para continuar."));
        return;
    }

    m_settings.setValue(QStringLiteral("quickWheel/automatic"),
                        mode->currentData().toBool());
    const int activationKey = key->currentData().toInt();
    m_settings.setValue(QStringLiteral("quickWheel/key"), activationKey);
    if (m_quickWheelShortcut)
        m_quickWheelShortcut->setKey(QKeySequence(activationKey));
    m_settings.setValue(QStringLiteral("quickWheel/tools"), chosen);
    m_settings.setValue(QStringLiteral("quickWheel/diameter"), diameter->value());
    m_settings.setValue(QStringLiteral("quickWheel/opacity"), opacity->value());
    m_settings.setValue(QStringLiteral("quickWheel/deadZone"), deadZone->value());
    m_settings.setValue(QStringLiteral("quickWheel/showLabels"), showLabels->isChecked());
    m_settings.setValue(QStringLiteral("quickWheel/accentColor"), accentColor);
    m_settings.setValue(QStringLiteral("quickWheel/rotationOffset"), rotationOffset->value());
    m_settings.setValue(QStringLiteral("quickWheel/visualStyle"), visualStyle->currentData().toInt());
    m_settings.setValue(QStringLiteral("quickWheel/showDividers"), showDividers->isChecked());
    m_settings.setValue(QStringLiteral("quickWheel/showCenterHint"), showCenterHint->isChecked());
    m_settings.setValue(QStringLiteral("quickWheel/motionDuration"), motionDuration->value());
    m_settings.sync();
    updateQuickWheelEntries();
    statusBar()->showMessage(tr("Roda rápida atualizada."), 3500);
}

void MainWindow::showToolState(Canvas::Tool tool)
{
    for (QAction *a : m_toolActions->actions())
        if (a->data().toInt() == int(tool))
            a->setChecked(true);
    m_brushButton->setChecked(tool == Canvas::Tool::Brush);
    m_eraserButton->setChecked(tool == Canvas::Tool::Eraser);

    if (m_toolName) {
        QString name = tool == Canvas::Tool::Brush ? tr("Pincel")
            : (tool == Canvas::Tool::Eraser ? tr("Borracha") : QString());
        for (const ToolInfo &info : toolInfos)
            if (name.isEmpty() && info.tool == tool)
                name = tr(info.name);
        m_toolName->setText(name);
        m_brushOptions->setVisible(tool == Canvas::Tool::Brush || tool == Canvas::Tool::Eraser
                                   || tool == Canvas::Tool::Pencil);
    }

    // O botão "Ferramentas" mostra qual ferramenta está ativa.
    const bool basic = tool == Canvas::Tool::Brush || tool == Canvas::Tool::Eraser;
    QToolButton *toolsButton = m_panelButtons[int(Panel::Tools)];
    toolsButton->setIcon(Icons::icon(Icons::Id::Tools));
    toolsButton->setText(tr("Ferramentas"));
    for (const ToolInfo &info : toolInfos) {
        if (info.tool == tool && !basic) {
            toolsButton->setIcon(Icons::icon(info.icon));
            toolsButton->setText(tr(info.name));
        }
    }
    // Pincel e borracha têm ajustes próprios: reflete os da ferramenta atual.
    applyBrushSettings(m_canvas->settings());
    updateOverlayBars();
}

void MainWindow::updateLayerCount()
{
    m_panelButtons[int(Panel::Layers)]->setText(
        tr("Camadas %1/%2").arg(m_doc->activeIndex() + 1).arg(m_doc->layerCount()));
}

void MainWindow::copy()
{
    QApplication::clipboard()->setImage(m_canvas->copySelection());
}

void MainWindow::paste()
{
    const QImage image = QApplication::clipboard()->image();
    if (image.isNull()) {
        statusBar()->showMessage(tr("Não há imagem para colar."), 3000);
        return;
    }
    const QPoint at((m_doc->size().width() - image.width()) / 2,
                    (m_doc->size().height() - image.height()) / 2);
    m_doc->addImageLayer(image.convertToFormat(QImage::Format_ARGB32_Premultiplied), at);
}

bool MainWindow::importDroppedImage(const QString &path, const QPointF &widgetPosition)
{
    const QFileInfo info(path);
    if (!info.exists() || !info.isFile())
        return false;

    QImageReader reader(path);
    reader.setAutoTransform(true);
    const QSize sourceSize = reader.size();
    if (!sourceSize.isValid()
        || sourceSize.width() > Document::MaxSide
        || sourceSize.height() > Document::MaxSide
        || quint64(sourceSize.width()) * quint64(sourceSize.height()) > Document::MaxPixels) {
        statusBar()->showMessage(
            tr("A imagem excede os limites de tamanho aceitos pelo documento."), 6000);
        return false;
    }

    const QImage image = reader.read();
    if (image.isNull()) {
        statusBar()->showMessage(
            tr("Não foi possível importar a imagem: %1").arg(reader.errorString()), 6000);
        return false;
    }
    if (image.width() > Document::MaxSide || image.height() > Document::MaxSide
        || quint64(image.width()) * quint64(image.height()) > Document::MaxPixels) {
        statusBar()->showMessage(
            tr("A imagem transformada excede os limites de tamanho aceitos pelo documento."),
            6000);
        return false;
    }

    m_canvas->finishInteraction();
    const QPointF imagePosition = m_canvas->toImage(widgetPosition);
    const QPoint topLeft(
        qRound(imagePosition.x() - image.width() / 2.0),
        qRound(imagePosition.y() - image.height() / 2.0));
    const int previousLayerCount = m_doc->layerCount();
    m_doc->addImageLayer(
        image.convertToFormat(QImage::Format_ARGB32_Premultiplied),
        topLeft, info.completeBaseName());
    if (m_doc->layerCount() == previousLayerCount) {
        statusBar()->showMessage(
            tr("Não foi possível criar a camada. Verifique o limite de camadas e os bloqueios."),
            5000);
        return false;
    }

    statusBar()->showMessage(
        tr("Imagem importada como nova camada: %1").arg(info.fileName()), 4000);
    return true;
}

void MainWindow::newVectorLayer()
{
    m_canvas->finishInteraction();
    const QImage blank = Document::blankImage(m_doc->size());
    const int before = m_doc->layerCount();
    m_doc->addImageLayer(blank, QPoint(), tr("Vetor %1").arg(before),
                        LayerObject::pack(QVector<VectorStroke>(), blank));
    if (m_doc->layerCount() == before) {
        QMessageBox::information(this, tr("Camada vetorial"),
                                 tr("Não há espaço para mais uma camada."));
        return;
    }
    m_canvas->setTool(Canvas::Tool::Brush);
    statusBar()->showMessage(tr("Desenhe com pincel ou lápis. A borracha apaga traços inteiros."),
                             5000);
}

void MainWindow::editStrokes()
{
    m_canvas->finishInteraction();
    const int layer = m_doc->activeIndex();
    const Layer &active = m_doc->activeLayer();
    const LayerObject::Object object = LayerObject::unpack(active.object, active.image);
    if (object.kind != LayerObject::Kind::Vector || object.strokes.isEmpty()
        || m_doc->isLayerLocked(m_doc->activeIndex())) {
        QMessageBox::information(
            this, tr("Editar traços"),
            tr("Escolha uma camada vetorial desbloqueada que já tenha traços."));
        return;
    }
    VectorDialog dialog(*m_doc, layer, object.strokes, this);
    if (dialog.exec() != QDialog::Accepted || dialog.strokes() == object.strokes)
        return;
    const QImage image = VectorLayer::render(m_doc->size(), dialog.strokes());
    m_doc->updateVectorLayer(layer, m_doc->rect(), image, LayerObject::pack(dialog.strokes(), image),
                            tr("Editar traços"));
}

void MainWindow::pageDialog()
{
    m_canvas->finishInteraction();
    m_timeline->setPlaying(false);
    PageDialog dialog(*m_doc, this);
    connect(&dialog, &PageDialog::pageChanged, this, &MainWindow::afterPageChange);
    dialog.exec();
}

void MainWindow::turnPage(int delta)
{
    m_canvas->finishInteraction();
    const int page = m_doc->currentPage() + delta;
    if (page < 0 || page >= m_doc->pageCount())
        return;
    QString error;
    if (!Pages::goTo(*m_doc, page, &error))
        QMessageBox::warning(this, tr("Páginas"), error);
    else
        afterPageChange();
}

void MainWindow::afterPageChange()
{
    m_canvas->clearSelection();
    m_canvas->fitToWindow();
    updateUnsavedIndicator();
    if (m_autoSave)
        m_autoSave->saveNow(); // a troca de página descarta a cópia anterior
}

namespace {

QVector<AutoAction::Action> savedActions()
{
    return AutoAction::fromJson(QSettings().value(QStringLiteral("autoActions")).toByteArray());
}

void storeActions(const QVector<AutoAction::Action> &actions)
{
    QSettings().setValue(QStringLiteral("autoActions"), AutoAction::toJson(actions));
}

}

void MainWindow::buildActionsMenu(QMenu *root)
{
    m_actionsMenu = root->addMenu(tr("Ações automáticas"));
    connect(m_doc, &Document::stepDone, this, [this](const AutoAction::Step &step) {
        if (m_recordingSteps)
            AutoAction::append(m_steps, step);
    });
    refreshActionsMenu();
}

void MainWindow::refreshActionsMenu()
{
    m_actionsMenu->clear();
    QAction *record = m_actionsMenu->addAction(tr("Gravar nova ação"));
    record->setObjectName(QStringLiteral("recordStepsAction"));
    record->setCheckable(true);
    record->setChecked(m_recordingSteps);
    connect(record, &QAction::triggered, this, &MainWindow::setRecordingSteps);
    const QVector<AutoAction::Action> actions = savedActions();
    if (actions.isEmpty())
        return;
    m_actionsMenu->addSeparator();
    for (int i = 0; i < actions.size(); ++i) {
        const AutoAction::Action &action = actions.at(i);
        QAction *run = m_actionsMenu->addAction(action.name);
        run->setObjectName(QStringLiteral("autoAction_%1").arg(i));
        QStringList steps;
        for (const AutoAction::Step &step : action.steps)
            steps << AutoAction::describe(step);
        run->setToolTip(steps.join(QLatin1Char('\n')));
        connect(run, &QAction::triggered, this,
                [this, list = action.steps] { playAction(list); });
    }
    m_actionsMenu->setToolTipsVisible(true);
    m_actionsMenu->addSeparator();
    QMenu *remove = m_actionsMenu->addMenu(tr("Excluir ação"));
    for (int i = 0; i < actions.size(); ++i) {
        QAction *entry = remove->addAction(actions.at(i).name);
        connect(entry, &QAction::triggered, this, [this, i] {
            QVector<AutoAction::Action> list = savedActions();
            if (i < list.size())
                list.removeAt(i);
            storeActions(list);
            // O menu não pode ser refeito enquanto ainda trata este clique.
            QTimer::singleShot(0, this, [this] { refreshActionsMenu(); });
        });
    }
}

void MainWindow::setRecordingSteps(bool on)
{
    m_canvas->finishInteraction();
    m_recordingSteps = on;
    if (on) {
        m_steps.clear();
        statusBar()->showMessage(tr("Gravando ação: faça os passos e desmarque "
                                    "\"Gravar nova ação\" para salvar."));
        return;
    }
    statusBar()->clearMessage();
    if (m_steps.isEmpty()) {
        statusBar()->showMessage(tr("Nenhum passo gravado."), 4000);
    } else {
        QVector<AutoAction::Action> actions = savedActions();
        bool accepted = false;
        const QString name = QInputDialog::getText(
            this, tr("Salvar ação"), tr("Nome da ação:"), QLineEdit::Normal,
            tr("Ação %1").arg(actions.size() + 1), &accepted).trimmed();
        if (accepted && !name.isEmpty()) {
            actions.append({name, m_steps});
            storeActions(actions);
        }
        m_steps.clear();
    }
    QTimer::singleShot(0, this, [this] { refreshActionsMenu(); });
}

void MainWindow::recordFilter(Filters::Type type, int a, int b, double c)
{
    if (m_recordingSteps)
        AutoAction::append(m_steps, {AutoAction::Op::Filter, int(type), a, b, c,
                                     m_canvas->color(), m_secondary});
}

void MainWindow::playAction(const QVector<AutoAction::Step> &steps)
{
    if (m_recordingSteps)
        return; // evita gravar uma ação dentro de outra
    m_canvas->finishInteraction();
    AutoAction::play(*m_doc, steps, [this](const AutoAction::Step &step) {
        m_canvas->previewLayer(Filters::apply(m_doc->activeLayer().image,
                                              Filters::Type(step.value), step.a, step.b, step.c,
                                              step.from, step.to));
        m_canvas->applyPreview(tr("Filtro"));
    });
}

void MainWindow::runFilter(Filters::Type type, const QString &title)
{
    if (!m_doc->isLayerShown(m_doc->activeIndex())) {
        statusBar()->showMessage(tr("A camada está oculta."), 3000);
        return;
    }
    const QImage source = m_doc->activeLayer().image;
    QString name = title;
    name.remove(QStringLiteral("…"));
    if (type == Filters::Type::Grayscale || type == Filters::Type::Invert
        || type == Filters::Type::Sepia) {
        m_canvas->previewLayer(Filters::apply(source, type));
        m_canvas->applyPreview(name);
        recordFilter(type);
        return;
    }

    if (type == Filters::Type::ColorBalance) {
        QDialog dialog(this);
        dialog.setWindowTitle(name);
        dialog.setMinimumWidth(390);
        auto *layout = new QVBoxLayout(&dialog);
        QVector<QSlider *> sliders;
        const QStringList tonalRanges = {tr("Sombras"), tr("Tons médios"), tr("Realces")};
        const QStringList axes = {tr("Ciano ↔ vermelho"), tr("Magenta ↔ verde"),
                                  tr("Amarelo ↔ azul")};
        const QStringList objectPrefixes = {QStringLiteral("Shadows"),
                                            QStringLiteral("Midtones"),
                                            QStringLiteral("Highlights")};
        for (int range = 0; range < tonalRanges.size(); ++range) {
            auto *group = new QGroupBox(tonalRanges.at(range));
            auto *form = new QFormLayout(group);
            for (int axis = 0; axis < axes.size(); ++axis) {
                auto *slider = new QSlider(Qt::Horizontal);
                slider->setRange(-100, 100);
                slider->setValue(0);
                const QString axisName = axis == 0 ? QStringLiteral("Red")
                    : axis == 1 ? QStringLiteral("Green") : QStringLiteral("Blue");
                slider->setObjectName(QStringLiteral("colorBalance%1%2Slider")
                                      .arg(objectPrefixes.at(range), axisName));
                form->addRow(axes.at(axis), slider);
                sliders.append(slider);
            }
            layout->addWidget(group);
        }
        auto *preserve = new QCheckBox(tr("Preservar luminosidade"));
        preserve->setObjectName(QStringLiteral("colorBalancePreserveLuminosity"));
        preserve->setChecked(true);
        layout->addWidget(preserve);

        auto preview = [&] {
            Filters::ColorBalanceSettings settings;
            settings.shadowsCyanRed = sliders.at(0)->value();
            settings.shadowsMagentaGreen = sliders.at(1)->value();
            settings.shadowsYellowBlue = sliders.at(2)->value();
            settings.midtonesCyanRed = sliders.at(3)->value();
            settings.midtonesMagentaGreen = sliders.at(4)->value();
            settings.midtonesYellowBlue = sliders.at(5)->value();
            settings.highlightsCyanRed = sliders.at(6)->value();
            settings.highlightsMagentaGreen = sliders.at(7)->value();
            settings.highlightsYellowBlue = sliders.at(8)->value();
            settings.preserveLuminosity = preserve->isChecked();
            m_canvas->previewLayer(Filters::applyColorBalance(source, settings));
        };
        for (QSlider *slider : sliders)
            connect(slider, &QSlider::sliderReleased, &dialog, preview);
        connect(preserve, &QCheckBox::toggled, &dialog, preview);

        auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
        connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        layout->addWidget(buttons);
        preview();
        if (dialog.exec() == QDialog::Accepted) {
            preview();
            m_canvas->applyPreview(name);
        } else {
            m_canvas->discardPreview();
        }
        return;
    }

    if (type == Filters::Type::Curves) {
        QDialog dialog(this);
        dialog.setWindowTitle(name);
        dialog.setMinimumWidth(390);
        auto *layout = new QVBoxLayout(&dialog);
        auto *form = new QFormLayout;
        auto *channel = new QComboBox;
        channel->setObjectName(QStringLiteral("curveChannelCombo"));
        channel->addItem(tr("RGB — todos os canais"), int(Filters::CurveChannel::RGB));
        channel->addItem(tr("Vermelho"), int(Filters::CurveChannel::Red));
        channel->addItem(tr("Verde"), int(Filters::CurveChannel::Green));
        channel->addItem(tr("Azul"), int(Filters::CurveChannel::Blue));
        auto *editor = new CurveEditor;
        editor->setObjectName(QStringLiteral("curveEditor"));
        form->addRow(tr("Canal"), channel);
        layout->addLayout(form);
        layout->addWidget(editor, 1);
        auto *hint = new QLabel(
            tr("Clique para adicionar pontos. Arraste para ajustar; clique com o botão direito para remover."));
        hint->setWordWrap(true);
        layout->addWidget(hint);
        auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
        connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        layout->addWidget(buttons);
        auto preview = [&] {
            const auto selected = static_cast<Filters::CurveChannel>(channel->currentData().toInt());
            m_canvas->previewLayer(Filters::applyCurves(source, selected, editor->points()));
        };
        connect(editor, &CurveEditor::curveChanged, &dialog,
                [preview](const QVector<QPointF> &) { preview(); });
        connect(channel, qOverload<int>(&QComboBox::currentIndexChanged), &dialog,
                [preview](int) { preview(); });
        preview();
        if (dialog.exec() == QDialog::Accepted) {
            preview();
            m_canvas->applyPreview(name);
        } else {
            m_canvas->discardPreview();
        }
        return;
    }

    QDialog dialog(this);
    dialog.setWindowTitle(name);
    dialog.setMinimumWidth(360);
    auto *form = new QFormLayout(&dialog);
    auto add = [&](const QString &label, int min, int max, int value) {
        auto *slider = new QSlider(Qt::Horizontal);
        slider->setRange(min, max);
        slider->setValue(value);
        form->addRow(label, slider);
        return slider;
    };
    QSlider *first = nullptr;
    QSlider *second = nullptr;
    QSlider *third = nullptr;
    if (type == Filters::Type::BrightnessContrast) {
        first = add(tr("Brilho"), -100, 100, 0);
        second = add(tr("Contraste"), -100, 100, 0);
    } else if (type == Filters::Type::HueSaturation) {
        first = add(tr("Matiz"), -180, 180, 0);
        second = add(tr("Saturação"), -100, 100, 0);
    } else if (type == Filters::Type::Levels) {
        first = add(tr("Ponto preto"), 0, 254, 0);
        first->setObjectName(QStringLiteral("filterBlackPointSlider"));
        second = add(tr("Ponto branco"), 1, 255, 255);
        second->setObjectName(QStringLiteral("filterWhitePointSlider"));
        third = add(tr("Gama"), 10, 300, 100);
        third->setObjectName(QStringLiteral("filterGammaSlider"));
        third->setProperty("decimals", 2);
    } else if (type == Filters::Type::Posterize) {
        first = add(tr("Tons por canal"), 2, 16, 4);
    } else if (type == Filters::Type::ExtractLines) {
        first = add(tr("Ponto branco"), 60, 255, 235);
        first->setObjectName(QStringLiteral("extractWhitePointSlider"));
        second = add(tr("Manter a cor do traço (0 = preto)"), 0, 1, 0);
        auto *hint = new QLabel(tr("Tira o papel branco e deixa só o desenho, pronto para colorir por baixo."));
        hint->setWordWrap(true);
        form->addRow(hint);
    } else if (type == Filters::Type::ColorToAlpha || type == Filters::Type::ReplaceColor) {
        first = add(tr("Tolerância"), 0, 100, 20);
        first->setObjectName(QStringLiteral("colorToleranceSlider"));
        first->setProperty("suffix", QStringLiteral("%"));
        auto *hint = new QLabel(type == Filters::Type::ColorToAlpha
            ? tr("A cor principal vira transparente.")
            : tr("A cor principal é trocada pela secundária."));
        hint->setWordWrap(true);
        form->addRow(hint);
    } else if (type == Filters::Type::Threshold) {
        first = add(tr("Limiar"), 1, 254, 128);
        first->setObjectName(QStringLiteral("thresholdSlider"));
        auto *hint = new QLabel(tr("Tons mais claros que o limiar viram branco; os outros, preto."));
        hint->setWordWrap(true);
        form->addRow(hint);
    } else if (type == Filters::Type::GrayLevels) {
        first = add(tr("Quantidade de tons"), 2, 16, 5);
        first->setObjectName(QStringLiteral("grayLevelsSlider"));
    } else if (type == Filters::Type::Halftone) {
        first = add(tr("Espaçamento dos pontos"), 4, 40, 10);
        second = add(tr("Ângulo da trama"), 0, 90, 45);
        second->setProperty("suffix", QStringLiteral("°"));
    } else if (type == Filters::Type::GradientMap) {
        first = add(tr("Intensidade"), 1, 100, 100);
        first->setProperty("suffix", QStringLiteral("%"));
        auto *hint = new QLabel(tr("Escuros recebem a cor principal; claros, a secundária."));
        hint->setWordWrap(true);
        form->addRow(hint);
    } else if (type == Filters::Type::Noise) {
        first = add(tr("Força"), 1, 100, 25);
        first->setProperty("suffix", QStringLiteral("%"));
    } else if (type == Filters::Type::ChromaticAberration) {
        first = add(tr("Deslocamento"), 1, 40, 6);
        first->setProperty("suffix", tr(" px"));
    } else if (type == Filters::Type::Outline) {
        first = add(tr("Espessura"), 1, 40, 6);
        first->setProperty("suffix", tr(" px"));
        auto *hint = new QLabel(tr("Usa a cor principal, em volta do desenho da camada."));
        hint->setWordWrap(true);
        form->addRow(hint);
    } else if (type == Filters::Type::Glow) {
        first = add(tr("Raio"), 1, 50, 12);
        second = add(tr("Intensidade"), 1, 100, 70);
        second->setProperty("suffix", QStringLiteral("%"));
    } else if (type == Filters::Type::Sharpen) {
        first = add(tr("Intensidade"), 1, 100, 40);
    } else if (type == Filters::Type::Pixelate) {
        first = add(tr("Tamanho do bloco"), 2, 64, 8);
    } else if (type == Filters::Type::OilPaint) {
        first = add(tr("Raio da pincelada"), 1, 8, 2);
        first->setObjectName(QStringLiteral("oilPaintRadiusSlider"));
        second = add(tr("Níveis de cor"), 2, 32, 8);
        second->setObjectName(QStringLiteral("oilPaintLevelsSlider"));
    } else {
        first = add(tr("Intensidade"), 1, 50, 4);
    }
    auto preview = [&] {
        const qreal gamma = type == Filters::Type::Levels && third
            ? third->value() / 100.0 : 1.0;
        m_canvas->previewLayer(Filters::apply(source, type, first->value(),
                                               second ? second->value() : 0, gamma,
                                               m_canvas->color(), m_secondary));
    };
    connect(first, &QSlider::sliderReleased, &dialog, preview);
    if (second)
        connect(second, &QSlider::sliderReleased, &dialog, preview);
    if (third)
        connect(third, &QSlider::sliderReleased, &dialog, preview);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    form->addRow(buttons);
    preview();
    if (dialog.exec() == QDialog::Accepted) {
        preview(); // inclui ajustes feitos pelo teclado
        m_canvas->applyPreview(name);
        recordFilter(type, first->value(), second ? second->value() : 0,
                     type == Filters::Type::Levels && third ? third->value() / 100.0 : 1.0);
    } else {
        m_canvas->discardPreview();
    }
}


void MainWindow::filterLibraryDialog()
{
    const int sourceLayer = m_doc->activeIndex();
    if (sourceLayer < 0 || sourceLayer >= m_doc->layerCount()
        || !m_doc->isLayerShown(sourceLayer) || m_doc->activeLayer().adjustmentLayer) {
        statusBar()->showMessage(tr("Selecione uma camada de desenho visível para usar a biblioteca."), 3500);
        return;
    }

    const QImage source = m_doc->activeLayer().image;
    const QImage thumbnailSource = source.scaled(
        QSize(360, 260), Qt::KeepAspectRatio, Qt::SmoothTransformation);
    if (source.isNull() || thumbnailSource.isNull()) {
        statusBar()->showMessage(tr("Não foi possível preparar a prévia do filtro."), 3500);
        return;
    }

    QDialog dialog(this);
    dialog.setObjectName(QStringLiteral("filterLibraryDialog"));
    dialog.setWindowTitle(tr("Biblioteca de filtros"));
    dialog.setMinimumSize(760, 520);
    dialog.resize(900, 590);

    auto *root = new QVBoxLayout(&dialog);
    auto *categoryRow = new QHBoxLayout;
    auto *categoryLabel = new QLabel(tr("Categoria:"), &dialog);
    auto *category = new QComboBox(&dialog);
    category->setObjectName(QStringLiteral("filterLibraryCategory"));
    category->addItem(tr("Todos os filtros"), -1);
    const Filters::Category categories[] = {
        Filters::Category::Color, Filters::Category::Blur, Filters::Category::Artistic,
        Filters::Category::Retro, Filters::Category::Painting, Filters::Category::Texture,
        Filters::Category::Lighting, Filters::Category::Distortion, Filters::Category::Perspective
    };
    for (Filters::Category value : categories)
        category->addItem(QString::fromUtf8(Filters::categoryName(value)), int(value));
    categoryRow->addWidget(categoryLabel);
    categoryRow->addWidget(category, 1);
    root->addLayout(categoryRow);

    auto *searchRow = new QHBoxLayout;
    auto *search = new QLineEdit(&dialog);
    search->setObjectName(QStringLiteral("filterLibrarySearch"));
    search->setPlaceholderText(tr("Buscar filtro pelo nome ou descrição…"));
    auto *favoritesOnly = new QCheckBox(tr("Somente favoritos"), &dialog);
    favoritesOnly->setObjectName(QStringLiteral("filterLibraryFavoritesOnly"));
    searchRow->addWidget(search, 1);
    searchRow->addWidget(favoritesOnly);
    root->addLayout(searchRow);

    QSet<QString> favorites;
    const QVariantList savedFavorites =
        m_settings.value(QStringLiteral("filters/favorites")).toList();
    for (const QVariant &value : savedFavorites) {
        bool isLegacyId = false;
        const int legacyId = value.toInt(&isLegacyId);
        if (isLegacyId) {
            if (const Filters::Preset *legacyPreset = Filters::preset(legacyId))
                favorites.insert(QString::fromUtf8(legacyPreset->name));
        } else if (!value.toString().isEmpty()) {
            favorites.insert(value.toString());
        }
    }

    auto *content = new QHBoxLayout;
    auto *list = new QListWidget(&dialog);
    list->setObjectName(QStringLiteral("filterLibraryList"));
    list->setMinimumWidth(250);
    list->setMaximumWidth(330);
    auto *details = new QVBoxLayout;
    auto *preview = new QLabel(&dialog);
    preview->setObjectName(QStringLiteral("filterLibraryPreview"));
    preview->setAlignment(Qt::AlignCenter);
    preview->setMinimumSize(360, 260);
    preview->setFrameShape(QFrame::StyledPanel);
    preview->setText(tr("Selecione um filtro"));
    preview->setStyleSheet(QStringLiteral("background:#202126; color:#a9adb6;"));
    auto *name = new QLabel(&dialog);
    name->setObjectName(QStringLiteral("filterLibraryName"));
    QFont nameFont = name->font();
    nameFont.setBold(true);
    nameFont.setPointSize(nameFont.pointSize() + 2);
    name->setFont(nameFont);
    auto *description = new QLabel(&dialog);
    description->setObjectName(QStringLiteral("filterLibraryDescription"));
    description->setWordWrap(true);
    auto *strengthRow = new QHBoxLayout;
    auto *strengthLabel = new QLabel(tr("Intensidade"), &dialog);
    auto *strength = new QSlider(Qt::Horizontal, &dialog);
    strength->setObjectName(QStringLiteral("filterLibraryStrength"));
    strength->setRange(0, 100);
    strength->setValue(100);
    auto *strengthValue = new QLabel(QStringLiteral("100%"), &dialog);
    strengthValue->setMinimumWidth(42);
    strengthRow->addWidget(strengthLabel);
    strengthRow->addWidget(strength, 1);
    strengthRow->addWidget(strengthValue);
    details->addWidget(preview, 1);
    details->addWidget(name);
    details->addWidget(description);
    details->addLayout(strengthRow);
    content->addWidget(list);
    content->addLayout(details, 1);
    root->addLayout(content, 1);

    const QVector<Filters::Preset> &presets = Filters::library();
    auto reloadList = [&] {
        list->clear();
        const int selectedCategory = category->currentData().toInt();
        const QString query = search->text().trimmed();
        for (const Filters::Preset &preset : presets) {
            if (selectedCategory >= 0 && int(preset.category) != selectedCategory)
                continue;
            const QString presetName = QString::fromUtf8(preset.name);
            if (favoritesOnly->isChecked() && !favorites.contains(presetName))
                continue;
            const QString presetDescription = QString::fromUtf8(preset.description);
            if (!query.isEmpty()
                && !presetName.contains(query, Qt::CaseInsensitive)
                && !presetDescription.contains(query, Qt::CaseInsensitive))
                continue;
            auto *item = new QListWidgetItem(
                QStringLiteral("%1. %2").arg(preset.id + 1, 2, 10, QLatin1Char('0'))
                    .arg(presetName), list);
            item->setData(Qt::UserRole, preset.id);
            item->setToolTip(presetDescription);
        }
        if (list->count() > 0)
            list->setCurrentRow(0);
    };

    QPushButton *applyButton = nullptr;
    QPushButton *adjustmentButton = nullptr;
    QPushButton *favoriteButton = nullptr;
    int selectedAction = 0;
    auto updatePreview = [&] {
        const QListWidgetItem *item = list->currentItem();
        if (!item) {
            preview->setText(tr("Nenhum filtro corresponde à busca."));
            preview->setPixmap(QPixmap());
            name->clear();
            description->clear();
            applyButton->setEnabled(false);
            adjustmentButton->setVisible(false);
            favoriteButton->setEnabled(false);
            favoriteButton->setText(tr("☆ Adicionar aos favoritos"));
            return;
        }
        const int id = item->data(Qt::UserRole).toInt();
        const Filters::Preset *preset = Filters::preset(id);
        if (!preset)
            return;
        favoriteButton->setEnabled(true);
        favoriteButton->setText(favorites.contains(QString::fromUtf8(preset->name))
            ? tr("★ Remover dos favoritos") : tr("☆ Adicionar aos favoritos"));
        const QImage result = Filters::applyPreset(thumbnailSource, id, strength->value());
        if (result.isNull()) {
            preview->setText(tr("Prévia indisponível."));
            preview->setPixmap(QPixmap());
        } else {
            preview->setPixmap(QPixmap::fromImage(result).scaled(
                QSize(360, 260), Qt::KeepAspectRatio, Qt::SmoothTransformation));
        }
        name->setText(QStringLiteral("%1 / %2")
            .arg(id + 1).arg(QString::fromUtf8(preset->name)));
        description->setText(QString::fromUtf8(preset->description));
        applyButton->setEnabled(!result.isNull());
        const bool canAdjust = preset->supportsAdjustmentLayer && preset->steps.size() == 1
            && (preset->steps.first().type == Filters::Type::BrightnessContrast
                || preset->steps.first().type == Filters::Type::HueSaturation
                || preset->steps.first().type == Filters::Type::ColorBalance
                || preset->steps.first().type == Filters::Type::Levels
                || preset->steps.first().type == Filters::Type::Posterize
                || preset->steps.first().type == Filters::Type::GradientMap);
        adjustmentButton->setVisible(canAdjust);
        adjustmentButton->setEnabled(canAdjust);
    };

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, &dialog);
    applyButton = buttons->addButton(tr("Aplicar à camada"), QDialogButtonBox::AcceptRole);
    applyButton->setObjectName(QStringLiteral("applyFilterPresetButton"));
    adjustmentButton = buttons->addButton(
        tr("Criar camada de ajuste"), QDialogButtonBox::ActionRole);
    adjustmentButton->setObjectName(QStringLiteral("createFilterAdjustmentButton"));
    adjustmentButton->hide();
    favoriteButton = new QPushButton(tr("☆ Adicionar aos favoritos"), &dialog);
    favoriteButton->setObjectName(QStringLiteral("toggleFilterFavoriteButton"));
    favoriteButton->setEnabled(false);
    buttons->addButton(favoriteButton, QDialogButtonBox::ActionRole);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    root->addWidget(buttons);

    connect(category, qOverload<int>(&QComboBox::currentIndexChanged),
            &dialog, [&] { reloadList(); updatePreview(); });
    connect(search, &QLineEdit::textChanged, &dialog, [&] {
        reloadList();
        updatePreview();
    });
    connect(favoritesOnly, &QCheckBox::toggled, &dialog, [&] {
        reloadList();
        updatePreview();
    });
    connect(favoriteButton, &QPushButton::clicked, &dialog, [&] {
        const QListWidgetItem *item = list->currentItem();
        if (!item)
            return;
        const int id = item->data(Qt::UserRole).toInt();
        const Filters::Preset *preset = Filters::preset(id);
        if (!preset)
            return;
        const QString favoriteName = QString::fromUtf8(preset->name);
        if (favorites.contains(favoriteName))
            favorites.remove(favoriteName);
        else
            favorites.insert(favoriteName);
        QStringList orderedFavorites = favorites.values();
        orderedFavorites.sort(Qt::CaseInsensitive);
        QVariantList saved;
        for (const QString &favorite : orderedFavorites)
            saved.append(favorite);
        m_settings.setValue(QStringLiteral("filters/favorites"), saved);
        reloadList();
        updatePreview();
    });
    connect(list, &QListWidget::currentItemChanged, &dialog,
            [&](QListWidgetItem *, QListWidgetItem *) { updatePreview(); });
    connect(strength, &QSlider::valueChanged, &dialog, [&](int value) {
        strengthValue->setText(QStringLiteral("%1%").arg(value));
        updatePreview();
    });
    connect(applyButton, &QPushButton::clicked, &dialog, [&] {
        selectedAction = 1;
        dialog.accept();
    });
    connect(adjustmentButton, &QPushButton::clicked, &dialog, [&] {
        selectedAction = 2;
        dialog.accept();
    });
    reloadList();
    updatePreview();

    if (dialog.exec() != QDialog::Accepted || selectedAction == 0)
        return;

    const QListWidgetItem *selected = list->currentItem();
    if (!selected)
        return;
    const int id = selected->data(Qt::UserRole).toInt();
    const Filters::Preset *preset = Filters::preset(id);
    if (!preset)
        return;
    const int intensity = strength->value();
    const QString filterName = QString::fromUtf8(preset->name);

    if (selectedAction == 2) {
        if (!preset->supportsAdjustmentLayer || preset->steps.size() != 1) {
            statusBar()->showMessage(tr("Este filtro não pode ser representado por uma camada de ajuste."), 3500);
            return;
        }
        const Filters::Step step = preset->steps.first();
        LayerAdjustments adjustments;
        adjustments.enabled = true;
        switch (step.type) {
        case Filters::Type::BrightnessContrast:
            adjustments.brightness = step.a;
            adjustments.contrast = step.b;
            break;
        case Filters::Type::HueSaturation:
            adjustments.hue = step.a;
            adjustments.saturation = step.b;
            break;
        case Filters::Type::ColorBalance:
            adjustments.midtonesCyanRed = step.a;
            adjustments.midtonesMagentaGreen = step.b;
            adjustments.midtonesYellowBlue = qBound(-100, qRound(step.c), 100);
            break;
        case Filters::Type::Levels:
            adjustments.levelsBlack = step.a;
            adjustments.levelsWhite = step.b;
            adjustments.levelsGamma = qBound(10, qRound(step.c * 100.0), 300);
            break;
        case Filters::Type::Posterize:
            adjustments.posterize = step.a;
            break;
        case Filters::Type::GradientMap:
            adjustments.gradientStrength = step.a;
            adjustments.gradientFrom = step.from;
            adjustments.gradientTo = step.to;
            break;
        default:
            statusBar()->showMessage(tr("Este efeito exige uma camada rasterizada."), 3500);
            return;
        }
        const int previousCount = m_doc->layerCount();
        m_doc->beginUndoMacro(tr("Criar camada de ajuste: %1").arg(filterName));
        m_doc->addAdjustmentLayer();
        if (m_doc->layerCount() == previousCount) {
            m_doc->endUndoMacro();
            statusBar()->showMessage(tr("Não há memória disponível para criar outra camada."), 3500);
            return;
        }
        const int adjustmentIndex = m_doc->activeIndex();
        m_doc->setLayerAdjustments(adjustmentIndex, adjustments);
        m_doc->setLayerOpacity(adjustmentIndex, intensity / 100.0);
        m_doc->endUndoMacro();
        statusBar()->showMessage(tr("Camada de ajuste criada: %1").arg(filterName), 3000);
        return;
    }

    QImage result = Filters::applyPreset(source, id, intensity);
    if (result.isNull()) {
        QMessageBox::warning(this, tr("Biblioteca de filtros"),
                             tr("Não foi possível calcular este filtro."));
        return;
    }
    // Canvas::previewLayer keeps pixels outside the current selection unchanged.
    m_canvas->previewLayer(result);
    m_canvas->applyPreview(filterName);
    statusBar()->showMessage(tr("Filtro aplicado: %1").arg(filterName), 2500);
}

void MainWindow::liquifyDialog()
{
    if (!m_doc->isLayerShown(m_doc->activeIndex())) {
        statusBar()->showMessage(tr("A camada está oculta."), 3000);
        return;
    }
    if (m_canvas->editingMask()) {
        statusBar()->showMessage(tr("Saia da edição da máscara para liquefazer."), 4000);
        return;
    }
    QImage coverage;
    if (m_canvas->hasSelection()) {
        coverage = Document::blankImage(m_doc->size());
        coverage.fill(Qt::white);
        m_canvas->clipToSelection(coverage);
    }
    LiquifyDialog dialog(*m_doc, coverage, this);
    if (dialog.exec() != QDialog::Accepted || !dialog.isChanged())
        return;
    m_canvas->previewLayer(dialog.result());
    m_canvas->applyPreview(tr("Liquefazer"));
}

void MainWindow::buildPanels()
{
    auto make = [this](Panel id, const QString &title, const QSize &size) {
        auto *dock = new QDockWidget(title, this);
        dock->setObjectName(QStringLiteral("panelDock_%1").arg(int(id)));
        dock->setFeatures(QDockWidget::DockWidgetClosable
                          | QDockWidget::DockWidgetMovable
                          | QDockWidget::DockWidgetFloatable);
        dock->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);
        dock->setMinimumWidth(id == Panel::Tools ? 320 : 210);
        dock->setMinimumHeight(220);

        auto *frame = new QFrame(dock);
        frame->setObjectName(QStringLiteral("panel"));
        frame->setProperty("panelSize", size);
        auto *layout = new QVBoxLayout(frame);
        layout->setContentsMargins(10, 8, 10, 10);
        layout->setSpacing(7);
        auto *label = new QLabel(title, frame);
        label->setObjectName(QStringLiteral("title"));
        label->hide(); // O título do próprio painel acoplável já identifica seu conteúdo.

        if (id == Panel::Brush) {
            // O conteúdo rola em vez de impor altura mínima ao grupo de abas da coluna.
            auto *scroll = new QScrollArea(dock);
            scroll->setObjectName(QStringLiteral("brushPanelScroll"));
            scroll->setFrameShape(QFrame::NoFrame);
            scroll->setWidgetResizable(true);
            scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
            scroll->setWidget(frame);
            dock->setWidget(scroll);
        } else {
            dock->setWidget(frame);
        }
        m_panels[int(id)] = frame;
        m_panelDocks[int(id)] = dock;
        if (id == Panel::Brush || id == Panel::Color) {
            // A aba ativa do grupo ganha mais altura: pincéis precisam de espaço, cor não.
            connect(dock, &QDockWidget::visibilityChanged, this, [this, id](bool visible) {
                QDockWidget *color = m_panelDocks[int(Panel::Color)];
                QDockWidget *layers = m_panelDocks[int(Panel::Layers)];
                if (!visible || !color || !layers || !layers->isVisible()
                    || dockWidgetArea(color) != dockWidgetArea(layers)) {
                    return;
                }
                const int room = qMax(600, height() - 180);
                const int top = id == Panel::Brush ? qBound(300, room * 62 / 100, 720)
                                                   : qBound(260, room * 38 / 100, 520);
                resizeDocks({color, layers}, {top, qMax(300, room - top)}, Qt::Vertical);
            });
        }

        const Qt::DockWidgetArea area = id == Panel::Tools
            ? Qt::LeftDockWidgetArea : Qt::RightDockWidgetArea;
        addDockWidget(area, dock);

        if (id == Panel::Brush && m_panelDocks[int(Panel::Color)])
            tabifyDockWidget(m_panelDocks[int(Panel::Color)], dock);
        else if (id == Panel::Symmetry && m_panelDocks[int(Panel::Color)])
            tabifyDockWidget(m_panelDocks[int(Panel::Color)], dock);
        else if (id == Panel::Navigator)
            tabifyDockWidget(m_panelDocks[int(Panel::Color)], dock);

        auto *contentOpacity = new QGraphicsOpacityEffect(frame);
        contentOpacity->setOpacity(1.0);
        frame->setGraphicsEffect(contentOpacity);

        dock->hide();
        if (m_panelButtons[int(id)])
            m_panelButtons[int(id)]->setCheckable(true);
        connect(dock, &QDockWidget::visibilityChanged, this,
                [this, id, contentOpacity, dock](bool visible) {
            if (m_panelButtons[int(id)])
                m_panelButtons[int(id)]->setChecked(visible);
            if (m_compactResponsiveLayout && !m_updatingResponsiveLayout
                && (id == Panel::Navigator || id == Panel::Brush))
                m_compactDockVisibility[int(id)] = !dock->isHidden();
            if (!visible)
                return;
            auto *fade = new QPropertyAnimation(contentOpacity, "opacity", dock);
            fade->setDuration(145);
            fade->setStartValue(0.0);
            fade->setEndValue(1.0);
            fade->setEasingCurve(QEasingCurve::OutCubic);
            fade->start(QAbstractAnimation::DeleteWhenStopped);
        });
        return layout;
    };

    auto *colorLayout = make(Panel::Color, tr("Cor"), QSize(360, 640));
    auto *colorPanelScroll = new QScrollArea;
    colorPanelScroll->setObjectName(QStringLiteral("colorPanelScroll"));
    colorPanelScroll->setWidgetResizable(true);
    colorPanelScroll->setFrameShape(QFrame::NoFrame);
    colorPanelScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto *colorContent = new QWidget;
    colorContent->setObjectName(QStringLiteral("colorPanelContent"));
    auto *colorContentLayout = new QVBoxLayout(colorContent);
    colorContentLayout->setContentsMargins(8, 8, 8, 8);
    colorContentLayout->setSpacing(9);
    colorPanelScroll->setWidget(colorContent);
    colorLayout->addWidget(colorPanelScroll, 1);
    m_picker = new ColorPicker;
    m_picker->setMinimumHeight(170);
    {
        auto *titleRow = new QHBoxLayout;
        auto *activeTitleLabel = new QLabel(tr("Cores ativas"));
        activeTitleLabel->setObjectName(QStringLiteral("colorSectionHeading"));
        titleRow->addWidget(activeTitleLabel, 1);
        auto *wheelToggle = new QToolButton;
        wheelToggle->setObjectName(QStringLiteral("colorWheelToggle"));
        wheelToggle->setText(tr("Roda"));
        wheelToggle->setCheckable(true);
        wheelToggle->setFocusPolicy(Qt::NoFocus);
        wheelToggle->setToolTip(tr("Alternar entre roda de cores e quadrado de cores"));
        const bool wheelOn = m_settings.value(QStringLiteral("color/wheel"), true).toBool();
        wheelToggle->setChecked(wheelOn);
        m_picker->setWheel(wheelOn);
        connect(wheelToggle, &QToolButton::toggled, this, [this](bool on) {
            m_picker->setWheel(on);
            m_settings.setValue(QStringLiteral("color/wheel"), on);
        });
        titleRow->addWidget(wheelToggle);
        colorContentLayout->addLayout(titleRow);
    }
    m_swatch = new QPushButton;
    m_swatch->setObjectName(QStringLiteral("primaryColorButton"));
    m_swatch->setMinimumHeight(34);
    m_swatch->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_swatch->setFocusPolicy(Qt::NoFocus);
    m_swatch->setToolTip(tr("Editar a cor principal"));
    m_secondarySwatch = new QPushButton;
    m_secondarySwatch->setObjectName(QStringLiteral("secondaryColorButton"));
    m_secondarySwatch->setMinimumHeight(34);
    m_secondarySwatch->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_secondarySwatch->setFocusPolicy(Qt::NoFocus);
    m_secondarySwatch->setToolTip(tr("Editar a cor secundária"));

    auto *swapButton = new QToolButton;
    swapButton->setObjectName(QStringLiteral("swapColorsButton"));
    swapButton->setText(QStringLiteral("⇄"));
    swapButton->setFixedSize(34, 34);
    swapButton->setToolTip(tr("Trocar as cores principal e secundária (X)"));
    swapButton->setAccessibleName(tr("Trocar cores"));
    swapButton->setFocusPolicy(Qt::NoFocus);
    connect(swapButton, &QToolButton::clicked, this, &MainWindow::swapColors);

    auto *resetButton = new QToolButton;
    resetButton->setObjectName(QStringLiteral("resetColorsButton"));
    resetButton->setText(tr("P/B"));
    resetButton->setFixedSize(42, 34);
    resetButton->setToolTip(tr("Restaurar cores padrão: preto e branco"));
    resetButton->setAccessibleName(tr("Restaurar preto e branco"));
    resetButton->setFocusPolicy(Qt::NoFocus);
    connect(resetButton, &QToolButton::clicked, this, &MainWindow::resetColors);

    auto *swatchRow = new QHBoxLayout;
    swatchRow->setContentsMargins(0, 0, 0, 0);
    swatchRow->setSpacing(5);
    swatchRow->addWidget(m_swatch, 1);
    swatchRow->addWidget(swapButton);
    swatchRow->addWidget(m_secondarySwatch, 1);
    swatchRow->addWidget(resetButton);
    colorContentLayout->addWidget(m_picker, 1);
    m_colorSliders = new ColorSliders;
    colorContentLayout->addWidget(m_colorSliders);
    colorContentLayout->addLayout(swatchRow);

    auto *sampleControls = new QHBoxLayout;
    auto *sampleLabel = new QLabel(tr("Área do conta-gotas"));
    sampleLabel->setObjectName(QStringLiteral("colorFieldLabel"));
    sampleControls->addWidget(sampleLabel);
    m_colorSampleSize = new QComboBox;
    m_colorSampleSize->setObjectName(QStringLiteral("colorSampleSizeCombo"));
    m_colorSampleSize->addItem(tr("1 × 1 — ponto"), 1);
    m_colorSampleSize->addItem(tr("3 × 3"), 3);
    m_colorSampleSize->addItem(tr("5 × 5"), 5);
    m_colorSampleSize->addItem(tr("9 × 9"), 9);
    m_colorSampleSize->addItem(tr("15 × 15"), 15);
    m_colorSampleSize->setToolTip(
        tr("Calcula a média das cores visíveis ao redor do ponto selecionado."));
    sampleControls->addWidget(m_colorSampleSize, 1);
    colorContentLayout->addLayout(sampleControls);
    connect(m_colorSampleSize, &QComboBox::currentIndexChanged, this, [this](int index) {
        if (index >= 0)
            m_canvas->setColorSampleSize(m_colorSampleSize->itemData(index).toInt());
    });

    auto *sourceControls = new QHBoxLayout;
    auto *sourceLabel = new QLabel(tr("Referência"));
    sourceLabel->setObjectName(QStringLiteral("colorSampleSourceLabel"));
    sourceControls->addWidget(sourceLabel);
    m_colorSampleSource = new QComboBox;
    m_colorSampleSource->setObjectName(QStringLiteral("colorSampleSourceCombo"));
    m_colorSampleSource->addItem(tr("Tela composta"),
        int(Canvas::ColorPickerReference::Canvas));
    m_colorSampleSource->addItem(tr("Camada atual"),
        int(Canvas::ColorPickerReference::CurrentLayer));
    m_colorSampleSource->setToolTip(tr(
        "Escolhe se o conta-gotas captura o resultado de todas as camadas "
        "ou os pixels originais da camada selecionada."));
    const int savedSampleSource = m_settings.value(
        QStringLiteral("colorPicker/reference"), 0).toInt();
    const int sourceIndex = m_colorSampleSource->findData(
        qBound(0, savedSampleSource, 1));
    m_colorSampleSource->setCurrentIndex(qMax(0, sourceIndex));
    m_canvas->setColorPickerReference(static_cast<Canvas::ColorPickerReference>(
        m_colorSampleSource->currentData().toInt()));
    sourceControls->addWidget(m_colorSampleSource, 1);
    colorContentLayout->addLayout(sourceControls);
    connect(m_colorSampleSource, qOverload<int>(&QComboBox::currentIndexChanged),
            this, [this](int index) {
        if (index < 0)
            return;
        const int reference = m_colorSampleSource->itemData(index).toInt();
        m_canvas->setColorPickerReference(
            static_cast<Canvas::ColorPickerReference>(reference));
        m_settings.setValue(QStringLiteral("colorPicker/reference"), reference);
    });

    auto *paletteTitleLabel = new QLabel(tr("Paletas de cores"));
    paletteTitleLabel->setObjectName(QStringLiteral("colorSectionHeading"));
    colorContentLayout->addWidget(paletteTitleLabel);
    auto *paletteControls = new QHBoxLayout;
    m_colorPaletteCombo = new QComboBox;
    m_colorPaletteCombo->setObjectName(QStringLiteral("colorPaletteCombo"));
    colorContentLayout->addWidget(m_colorPaletteCombo);
    m_createPaletteButton = new QPushButton(tr("Nova"));
    m_createPaletteButton->setObjectName(QStringLiteral("createColorPaletteButton"));
    m_createPaletteButton->setToolTip(tr("Criar uma paleta personalizada"));
    paletteControls->addWidget(m_createPaletteButton);
    m_addPaletteColorButton = new QPushButton(tr("+ Cor"));
    m_addPaletteColorButton->setObjectName(QStringLiteral("addColorToPaletteButton"));
    m_addPaletteColorButton->setToolTip(tr("Adicionar a cor atual à paleta"));
    paletteControls->addWidget(m_addPaletteColorButton);
    m_removePaletteColorButton = new QPushButton(tr("− Cor"));
    m_removePaletteColorButton->setObjectName(QStringLiteral("removePaletteColorButton"));
    m_removePaletteColorButton->setToolTip(tr("Remover a última cor da paleta"));
    paletteControls->addWidget(m_removePaletteColorButton);
    m_deletePaletteButton = new QPushButton(tr("Excluir"));
    m_deletePaletteButton->setObjectName(QStringLiteral("deleteColorPaletteButton"));
    m_deletePaletteButton->setToolTip(tr("Excluir a paleta personalizada selecionada"));
    paletteControls->addWidget(m_deletePaletteButton);
    colorContentLayout->addLayout(paletteControls);
    auto *paletteFileControls = new QHBoxLayout;
    m_importPaletteButton = new QPushButton(tr("Importar .gpl"));
    m_importPaletteButton->setObjectName(QStringLiteral("importColorPaletteButton"));
    m_importPaletteButton->setToolTip(tr("Importar uma paleta de arquivo .gpl"));
    m_exportPaletteButton = new QPushButton(tr("Exportar .gpl"));
    m_exportPaletteButton->setObjectName(QStringLiteral("exportColorPaletteButton"));
    m_exportPaletteButton->setToolTip(tr("Exportar a paleta selecionada para .gpl"));
    paletteFileControls->addWidget(m_importPaletteButton);
    paletteFileControls->addWidget(m_exportPaletteButton);
    colorContentLayout->addLayout(paletteFileControls);

    auto *harmonyControls = new QHBoxLayout;
    m_colorHarmonyCombo = new QComboBox;
    m_colorHarmonyCombo->setObjectName(QStringLiteral("colorHarmonyCombo"));
    m_colorHarmonyCombo->addItem(tr("Complementar"), int(ColorHarmony::Complementary));
    m_colorHarmonyCombo->addItem(tr("Análoga"), int(ColorHarmony::Analogous));
    m_colorHarmonyCombo->addItem(tr("Tríade"), int(ColorHarmony::Triadic));
    m_colorHarmonyCombo->addItem(tr("Tétrade"), int(ColorHarmony::Tetradic));
    m_colorHarmonyCombo->addItem(tr("Monocromática"), int(ColorHarmony::Monochromatic));
    harmonyControls->addWidget(m_colorHarmonyCombo, 1);
    m_generateHarmonyButton = new QPushButton(tr("Gerar"));
    m_generateHarmonyButton->setToolTip(tr("Gerar harmonia a partir da cor principal"));
    m_generateHarmonyButton->setObjectName(QStringLiteral("generateColorHarmonyButton"));
    harmonyControls->addWidget(m_generateHarmonyButton);
    colorContentLayout->addLayout(harmonyControls);
    connect(m_generateHarmonyButton, &QPushButton::clicked,
            this, &MainWindow::generatePaletteHarmony);

    connect(m_importPaletteButton, &QPushButton::clicked,
            this, &MainWindow::importColorPalette);
    connect(m_exportPaletteButton, &QPushButton::clicked,
            this, &MainWindow::exportColorPalette);

    m_paletteSwatchWidget = new QWidget;
    m_paletteSwatchWidget->setObjectName(QStringLiteral("paletteSwatchesWidget"));
    m_paletteSwatchesLayout = new QGridLayout(m_paletteSwatchWidget);
    m_paletteSwatchesLayout->setContentsMargins(2, 2, 2, 2);
    m_paletteSwatchesLayout->setSpacing(4);
    colorContentLayout->addWidget(m_paletteSwatchWidget);

    connect(m_colorPaletteCombo, &QComboBox::currentTextChanged,
            this, [this] { refreshColorPalette(); });
    connect(m_createPaletteButton, &QPushButton::clicked,
            this, &MainWindow::createColorPalette);
    connect(m_addPaletteColorButton, &QPushButton::clicked,
            this, &MainWindow::addColorToPalette);
    connect(m_removePaletteColorButton, &QPushButton::clicked,
            this, &MainWindow::removeLastPaletteColor);
    connect(m_deletePaletteButton, &QPushButton::clicked,
            this, &MainWindow::deleteColorPalette);
    reloadColorPalettes();

    auto *recentHeader = new QHBoxLayout;
    auto *recentTitle = new QLabel(tr("Histórico de cores · até 100"));
    recentTitle->setObjectName(QStringLiteral("recentColorHistoryTitle"));
    recentHeader->addWidget(recentTitle, 1);
    auto *clearRecent = new QPushButton(tr("Limpar"));
    clearRecent->setObjectName(QStringLiteral("clearRecentColorsButton"));
    clearRecent->setToolTip(tr("Limpar o histórico de cores recentes."));
    recentHeader->addWidget(clearRecent);
    colorContentLayout->addLayout(recentHeader);

    auto *recentScroll = new QScrollArea;
    recentScroll->setObjectName(QStringLiteral("recentColorHistoryScroll"));
    recentScroll->setWidgetResizable(true);
    recentScroll->setFrameShape(QFrame::NoFrame);
    recentScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    recentScroll->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    recentScroll->setMinimumHeight(78);
    recentScroll->setMaximumHeight(142);
    auto *recentColorsWidget = new QWidget;
    recentColorsWidget->setObjectName(QStringLiteral("recentColorHistoryGrid"));
    m_recentLayout = new QGridLayout(recentColorsWidget);
    m_recentLayout->setContentsMargins(2, 2, 2, 2);
    m_recentLayout->setHorizontalSpacing(4);
    m_recentLayout->setVerticalSpacing(4);
    recentScroll->setWidget(recentColorsWidget);
    colorContentLayout->addWidget(recentScroll);
    connect(clearRecent, &QPushButton::clicked, this, [this] {
        m_recent.clear();
        m_settings.remove(QStringLiteral("color/recentColors"));
        refreshRecentColors();
    });
    const QStringList storedRecentColors =
        m_settings.value(QStringLiteral("color/recentColors")).toStringList();
    for (const QString &value : storedRecentColors) {
        const QColor color(value);
        if (!color.isValid() || m_recent.contains(color))
            continue;
        m_recent.append(color);
        if (m_recent.size() >= 100)
            break;
    }
    refreshRecentColors();
    connect(m_colorSliders, &ColorSliders::colorChanged, this, [this](const QColor &c) {
        m_canvas->setColor(c);
        setColor(c);
    });
    connect(m_picker, &ColorPicker::colorChanged, this, [this](const QColor &c) {
        m_canvas->setColor(c);
        setColor(c);
    });
    connect(m_swatch, &QPushButton::clicked, this, [this] {
        const QColor c = QColorDialog::getColor(
            m_canvas->color(), this, tr("Escolher cor principal"),
            QColorDialog::ShowAlphaChannel);
        if (c.isValid())
            setColor(c);
    });
    connect(m_secondarySwatch, &QPushButton::clicked, this, [this] {
        const QColor c = QColorDialog::getColor(
            m_secondary, this, tr("Escolher cor secundária"),
            QColorDialog::ShowAlphaChannel);
        if (c.isValid())
            setSecondaryColor(c);
    });

    for (QPushButton *button : colorContent->findChildren<QPushButton *>())
        button->setStyleSheet(button == m_swatch || button == m_secondarySwatch
                                  ? QString() : QStringLiteral("padding: 7px 8px;"));
    colorPanelScroll->setMinimumWidth(colorContent->minimumSizeHint().width() + 14);

    // Ferramentas: navegação por categoria e busca com correspondência sem acentos.
    auto *toolsLayout = make(Panel::Tools, tr("Ferramentas"), QSize(420, 720));
    using Tool = Canvas::Tool;
    const std::pair<QString, QVector<Tool>> groups[] = {
        {tr("Desenho"), {Tool::Brush, Tool::Pencil, Tool::Eraser, Tool::Smudge, Tool::Fill,
                         Tool::Gradient, Tool::Picker}},
        {tr("Seleção"), {Tool::SelectRect, Tool::SelectFree, Tool::SelectPolygon,
                         Tool::SelectMagnetic, Tool::SelectColor, Tool::Wand}},
        {tr("Formas"), {Tool::Line, Tool::Bezier, Tool::Rectangle, Tool::Ellipse, Tool::Polygon,
                        Tool::RotatedRectangle, Tool::Star}},
        {tr("Outros"), {Tool::Move, Tool::Transform, Tool::Text, Tool::Balloon,
                        Tool::Reference, Tool::Hand}},
    };

    auto *toolSearch = new QLineEdit;
    toolSearch->setObjectName(QStringLiteral("toolSearchField"));
    toolSearch->setPlaceholderText(tr("Buscar ferramenta ou atalho…"));
    toolSearch->setClearButtonEnabled(true);
    toolSearch->setMinimumHeight(34);
    toolSearch->setToolTip(
        tr("Pesquise pelo nome da ferramenta, pela categoria ou pelo atalho do teclado."));
    toolsLayout->addWidget(toolSearch);

    m_favoritesArea = new QWidget;
    m_favoritesArea->setObjectName(QStringLiteral("favoriteToolsArea"));
    auto *favoritesLayout = new QVBoxLayout(m_favoritesArea);
    favoritesLayout->setContentsMargins(0, 0, 0, 0);
    favoritesLayout->setSpacing(3);
    auto *favoritesTitle = new QLabel(tr("Favoritas"));
    favoritesTitle->setObjectName(QStringLiteral("favoriteToolsTitle"));
    favoritesLayout->addWidget(favoritesTitle);
    auto *favoritesScroll = new QScrollArea;
    favoritesScroll->setObjectName(QStringLiteral("favoriteToolsScroll"));
    favoritesScroll->setWidgetResizable(true);
    favoritesScroll->setFrameShape(QFrame::NoFrame);
    favoritesScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    favoritesScroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    favoritesScroll->setMinimumHeight(78);
    auto *favoritesContent = new QWidget;
    auto *favoritesRow = new QHBoxLayout(favoritesContent);
    favoritesRow->setContentsMargins(2, 2, 2, 2);
    favoritesRow->setSpacing(5);
    favoritesRow->setSizeConstraint(QLayout::SetMinimumSize);
    favoritesScroll->setWidget(favoritesContent);
    favoritesLayout->addWidget(favoritesScroll);
    m_favoritesArea->setMaximumHeight(108);
    toolsLayout->addWidget(m_favoritesArea);

    auto *toolTabs = new QTabWidget;
    toolTabs->setObjectName(QStringLiteral("toolCategoryTabs"));
    toolTabs->setDocumentMode(true);
    toolTabs->setMovable(false);
    toolTabs->setMinimumHeight(220);
    toolsLayout->addWidget(toolTabs, 1);

    auto *emptySearch = new QLabel(tr("Nenhuma ferramenta encontrada."));
    emptySearch->setObjectName(QStringLiteral("toolSearchEmptyState"));
    emptySearch->setAlignment(Qt::AlignCenter);
    emptySearch->setMinimumHeight(50);
    emptySearch->hide();
    toolsLayout->addWidget(emptySearch);

    struct ToolEntry {
        QAction *action = nullptr;
        QToolButton *button = nullptr;
    };
    QList<QList<ToolEntry>> entriesByCategory;
    QList<QGridLayout *> categoryGrids;
    QStringList categoryNames;

    for (const auto &group : groups) {
        const QString &title = group.first;
        auto *page = new QWidget;
        auto *scroll = new QScrollArea;
        scroll->setWidgetResizable(true);
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        scroll->setWidget(page);
        auto *grid = new QGridLayout(page);
        grid->setContentsMargins(8, 8, 8, 8);
        grid->setHorizontalSpacing(6);
        grid->setVerticalSpacing(6);
        for (int column = 0; column < 4; ++column)
            grid->setColumnStretch(column, 1);
        toolTabs->addTab(scroll, title);
        entriesByCategory.append(QList<ToolEntry>());
        categoryGrids.append(grid);
        categoryNames.append(title);
    }

    QSet<QAction *> placed;
    auto placeTool = [&](int category, QAction *action) {
        auto *button = new QToolButton;
        button->setDefaultAction(action);
        button->setIconSize(QSize(25, 25));
        button->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
        button->setFocusPolicy(Qt::NoFocus);
        button->setMinimumSize(98, 72);
        button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        button->setAccessibleName(action->text());
        button->setObjectName(QStringLiteral("toolButton_%1").arg(action->data().toInt()));
        button->setToolTip(action->toolTip() + QLatin1Char('\n')
                           + tr("Clique com o botão direito para gerenciar favoritas."));
        button->setContextMenuPolicy(Qt::CustomContextMenu);
        const QString toolId = QString::number(action->data().toInt());
        const QString favoriteKey = QStringLiteral("workspace/favoriteTools");
        const QStringList favoriteIds = m_settings.value(favoriteKey).toStringList();
        auto *favoriteAction = new QAction(button);
        favoriteAction->setObjectName(
            QStringLiteral("favoriteToolAction_%1").arg(toolId));
        favoriteAction->setCheckable(true);
        favoriteAction->setChecked(favoriteIds.contains(toolId));
        favoriteAction->setText(favoriteAction->isChecked()
                                    ? tr("Remover das favoritas")
                                    : tr("Adicionar às favoritas"));
        connect(button, &QWidget::customContextMenuRequested, this,
                [button, favoriteAction](const QPoint &position) {
            QMenu menu(button);
            menu.addAction(favoriteAction);
            menu.exec(button->mapToGlobal(position));
        });
        connect(favoriteAction, &QAction::toggled, this,
                [this, favoriteAction, toolId, favoriteKey](bool favorite) {
            QStringList ids = m_settings.value(favoriteKey).toStringList();
            if (favorite) {
                if (!ids.contains(toolId))
                    ids.append(toolId);
            } else {
                ids.removeAll(toolId);
            }
            m_settings.setValue(favoriteKey, ids);
            favoriteAction->setText(favorite ? tr("Remover das favoritas")
                                             : tr("Adicionar às favoritas"));
            refreshFavoriteTools();
        });

        auto *favoriteButton = new QToolButton(favoritesContent);
        favoriteButton->setDefaultAction(action);
        favoriteButton->setObjectName(
            QStringLiteral("favoriteToolButton_%1").arg(toolId));
        favoriteButton->setProperty("toolId", toolId);
        favoriteButton->setIconSize(QSize(22, 22));
        favoriteButton->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
        favoriteButton->setMinimumSize(78, 68);
        favoriteButton->setMaximumWidth(92);
        favoriteButton->setFocusPolicy(Qt::NoFocus);
        favoriteButton->setAccessibleName(tr("%1, ferramenta favorita").arg(action->text()));
        favoriteButton->setToolTip(action->toolTip());
        connect(favoriteButton, &QToolButton::clicked, this, [this] { closePanels(); });
        favoritesRow->addWidget(favoriteButton);
        m_favoriteToolButtons.append(favoriteButton);

        connect(button, &QToolButton::clicked, this, [this] { closePanels(); });
        const int position = entriesByCategory[category].size();
        categoryGrids[category]->addWidget(button, position / 4, position % 4);
        entriesByCategory[category].append({action, button});
        placed.insert(action);
    };

    constexpr int CategoryCount = int(sizeof(groups) / sizeof(groups[0]));
    for (int category = 0; category < CategoryCount; ++category) {
        const auto &tools = groups[category].second;
        for (const Tool tool : tools) {
            for (QAction *action : m_toolActions->actions()) {
                if (action->data().toInt() == int(tool) && !placed.contains(action))
                    placeTool(category, action);
            }
        }
    }

    // Ferramentas futuras que ainda não tenham categoria continuam acessíveis.
    const int otherCategory = CategoryCount - 1;
    for (QAction *action : m_toolActions->actions())
        if (!placed.contains(action))
            placeTool(otherCategory, action);

    auto normalizeSearch = [](QString value) {
        value = value.normalized(QString::NormalizationForm_D).toCaseFolded();
        value.remove(QRegularExpression(QStringLiteral("\\p{M}")));
        return value.trimmed();
    };
    const auto updateToolSearch =
        [toolTabs, emptySearch, entriesByCategory, categoryNames, normalizeSearch]
        (const QString &text) {
        const QString query = normalizeSearch(text);
        int visibleCategories = 0;
        int firstVisible = -1;
        for (int category = 0; category < entriesByCategory.size(); ++category) {
            const bool categoryMatches = query.isEmpty()
                || normalizeSearch(categoryNames.at(category)).contains(query);
            int visibleTools = 0;
            for (const ToolEntry &entry : entriesByCategory.at(category)) {
                const QString shortcut = entry.action->shortcut().toString(QKeySequence::NativeText);
                const QString searchable = entry.action->text() + QLatin1Char(' ')
                    + entry.action->toolTip() + QLatin1Char(' ') + shortcut;
                const bool visible = query.isEmpty() || categoryMatches
                    || normalizeSearch(searchable).contains(query);
                entry.button->setVisible(visible);
                visibleTools += visible ? 1 : 0;
            }
            const bool visible = query.isEmpty() || visibleTools > 0;
            toolTabs->setTabVisible(category, visible);
            if (visible) {
                if (firstVisible < 0)
                    firstVisible = category;
                ++visibleCategories;
            }
        }
        // Uma pesquisa não vazia deve levar diretamente à primeira
        // categoria com resultados; não dependa do estado da aba que acabou
        // de ser ocultada por setTabVisible().
        if (firstVisible >= 0 && !query.isEmpty())
            toolTabs->setCurrentIndex(firstVisible);
        emptySearch->setVisible(!query.isEmpty() && visibleCategories == 0);
        toolTabs->setVisible(visibleCategories > 0);
    };
    connect(toolSearch, &QLineEdit::textChanged, this, updateToolSearch);
    // Aplica também o estado inicial: antes da primeira busca, todas as
    // ferramentas e categorias devem estar disponíveis para inspeção/acesso.
    updateToolSearch(toolSearch->text());
    toolsLayout->addStretch();
    refreshFavoriteTools();
    m_optionsBar = new QFrame(centralWidget());
    m_optionsBar->setObjectName(QStringLiteral("panel"));
    auto *options = new QHBoxLayout(m_optionsBar);
    options->setContentsMargins(12, 6, 12, 6);
    options->setSpacing(14);
    auto addOption = [&](const QList<Tool> &tools) {
        auto *holder = new QWidget;
        auto *layout = new QHBoxLayout(holder);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(7);
        options->addWidget(holder);
        m_toolOptions.append({holder, tools});
        return layout;
    };

    auto *gradientRow = addOption({Tool::Gradient});
    gradientRow->addWidget(new QLabel(tr("Tipo de degradê")));
    auto *gradientMode = new QComboBox;
    gradientMode->setObjectName(QStringLiteral("gradientModeCombo"));
    gradientMode->addItem(tr("Linear"), int(Canvas::GradientType::Linear));
    gradientMode->addItem(tr("Radial"), int(Canvas::GradientType::Radial));
    connect(gradientMode, qOverload<int>(&QComboBox::currentIndexChanged), this,
            [this, gradientMode](int index) {
                if (index >= 0)
                    m_canvas->setGradientType(
                        static_cast<Canvas::GradientType>(gradientMode->itemData(index).toInt()));
            });
    gradientRow->addWidget(gradientMode);

    auto *shapeSidesRow = addOption({Tool::Polygon, Tool::Star});
    shapeSidesRow->addWidget(new QLabel(tr("Lados / pontas")));
    auto *shapeSides = new QSlider(Qt::Horizontal);
    shapeSides->setObjectName(QStringLiteral("shapeSidesSlider"));
    shapeSides->setRange(3, 12);
    const int initialShapeSides = qBound(
        3, m_settings.value(QStringLiteral("shapes/sides"), 5).toInt(), 12);
    shapeSides->setValue(initialShapeSides);
    shapeSides->setToolTip(
        tr("Número de lados do polígono ou pontas da estrela."));
    shapeSides->setFocusPolicy(Qt::NoFocus);
    auto *shapeSidesValue = new QLabel(QString::number(initialShapeSides));
    shapeSidesValue->setMinimumWidth(22);
    shapeSides->setFixedWidth(130);
    shapeSidesRow->addWidget(shapeSides);
    shapeSidesRow->addWidget(shapeSidesValue);
    m_canvas->setShapeSides(initialShapeSides);
    connect(shapeSides, &QSlider::valueChanged, this, [this, shapeSidesValue](int value) {
        m_canvas->setShapeSides(value);
        shapeSidesValue->setNum(value);
        m_settings.setValue(QStringLiteral("shapes/sides"), value);
    });

    auto *toleranceRow = addOption({Tool::Fill, Tool::Wand, Tool::SelectColor});
    toleranceRow->addWidget(new QLabel(tr("Tolerância")));
    auto *tolerance = new QSlider(Qt::Horizontal);
    tolerance->setRange(0, 255);
    tolerance->setValue(m_canvas->fillTolerance());
    tolerance->setFocusPolicy(Qt::NoFocus);
    tolerance->setFixedWidth(130);
    connect(tolerance, &QSlider::valueChanged, this, [this](int v) { m_canvas->setFillTolerance(v); });
    toleranceRow->addWidget(tolerance);

    auto *gapClosureRow = addOption({Tool::Fill, Tool::Wand});
    gapClosureRow->addWidget(new QLabel(tr("Fechar lacunas")));
    auto *gapClosure = new QComboBox;
    gapClosure->setObjectName(QStringLiteral("fillGapClosureCombo"));
    gapClosure->addItem(tr("Desativado"), 0);
    gapClosure->addItem(tr("Pequenas — 1 px"), 1);
    gapClosure->addItem(tr("Médias — 2 px"), 2);
    gapClosure->addItem(tr("Maiores — 3 px"), 3);
    gapClosure->setToolTip(tr("Fecha aberturas estreitas no contorno antes de preencher."));
    gapClosureRow->addWidget(gapClosure);
    connect(gapClosure, qOverload<int>(&QComboBox::currentIndexChanged), this,
            [this, gapClosure](int index) {
                if (index >= 0)
                    m_canvas->setFillGapClosure(gapClosure->itemData(index).toInt());
            });

    auto *fillAllLayers = new QCheckBox(tr("Todas as camadas"));
    fillAllLayers->setToolTip(tr("Considera o desenho de todas as camadas, não só da atual."));
    auto *fillShapes = new QCheckBox(tr("Preenchida"));
    for (QCheckBox *box : {fillAllLayers, fillShapes})
        box->setFocusPolicy(Qt::NoFocus);
    addOption({Tool::Fill, Tool::Wand, Tool::SelectColor})->addWidget(fillAllLayers);
    addOption({Tool::Rectangle, Tool::Ellipse, Tool::Polygon, Tool::Star})->addWidget(fillShapes);
    connect(fillAllLayers, &QCheckBox::toggled, this, [this](bool on) { m_canvas->setFillAllLayers(on); });
    connect(fillShapes, &QCheckBox::toggled, this, [this](bool on) { m_canvas->setFillShapes(on); });
    m_optionsBar->hide();

    // Simetria
    auto *symmetryLayout = make(Panel::Symmetry, tr("Simetria"), QSize(290, 285));
    m_mirror = new QCheckBox(tr("Espelho horizontal"));
    auto *vertical = new QCheckBox(tr("Espelho vertical"));
    auto *radial = new QSpinBox;
    radial->setObjectName(QStringLiteral("radialSymmetrySpinBox"));
    radial->setRange(1, 32);
    radial->setSpecialValueText(tr("desligado"));
    auto updateSymmetry = [this, vertical, radial] {
        m_canvas->setSymmetry(m_mirror->isChecked(), vertical->isChecked(), radial->value());
    };
    connect(m_mirror, &QCheckBox::toggled, this, updateSymmetry);
    connect(vertical, &QCheckBox::toggled, this, updateSymmetry);
    connect(radial, qOverload<int>(&QSpinBox::valueChanged), this, updateSymmetry);
    symmetryLayout->addWidget(m_mirror);
    symmetryLayout->addWidget(vertical);
    auto *tileH = new QCheckBox(tr("Textura contínua · horizontal"));
    tileH->setObjectName(QStringLiteral("tileHorizontalCheck"));
    auto *tileV = new QCheckBox(tr("Textura contínua · vertical"));
    tileV->setObjectName(QStringLiteral("tileVerticalCheck"));
    for (QCheckBox *box : {tileH, tileV}) {
        box->setToolTip(tr("O que o pincel e a borracha passam da borda reaparece do lado oposto, "
                           "para criar texturas sem emenda."));
        connect(box, &QCheckBox::toggled, this, [this, tileH, tileV] {
            m_canvas->setTiling(tileH->isChecked(), tileV->isChecked());
        });
        symmetryLayout->addWidget(box);
    }
    radial->setToolTip(
        tr("Repete o traço em torno do centro. O ângulo abaixo gira o conjunto de eixos."));
    auto *radialRow = new QHBoxLayout;
    radialRow->addWidget(new QLabel(tr("Simetria de rotação · repetições")));
    radialRow->addWidget(radial);
    symmetryLayout->addLayout(radialRow);

    auto *angleRow = new QHBoxLayout;
    angleRow->addWidget(new QLabel(tr("Rotação dos eixos")));
    auto *symmetryAngle = new QSlider(Qt::Horizontal);
    symmetryAngle->setObjectName(QStringLiteral("symmetryAngleSlider"));
    symmetryAngle->setRange(0, 180);
    symmetryAngle->setToolTip(tr("Gira os eixos de reflexão e a distribuição radial."));
    symmetryAngle->setValue(0);
    auto *angleValue = new QLabel(QStringLiteral("0°"));
    angleValue->setMinimumWidth(34);
    angleRow->addWidget(symmetryAngle, 1);
    angleRow->addWidget(angleValue);
    symmetryLayout->addLayout(angleRow);
    connect(symmetryAngle, &QSlider::valueChanged, this, [this, angleValue](int value) {
        m_canvas->setSymmetryAngle(value);
        angleValue->setText(QStringLiteral("%1°").arg(value));
    });

    auto *resetSymmetryCenter = new QPushButton(tr("Centralizar origem"));
    resetSymmetryCenter->setObjectName(QStringLiteral("resetSymmetryCenterButton"));
    resetSymmetryCenter->setToolTip(tr("Também é possível arrastar o marcador azul na tela."));
    connect(resetSymmetryCenter, &QPushButton::clicked, this, [this] {
        m_canvas->setSymmetryCenter(QPointF(m_doc->size().width() / 2.0,
                                             m_doc->size().height() / 2.0));
    });
    symmetryLayout->addWidget(resetSymmetryCenter);

    // Pincéis: biblioteca e ajustes em abas
    auto *brushLayout = make(Panel::Brush, tr("Pincéis"), QSize(470, 580));
    m_brushPreview = new BrushPreviewWidget;
    brushLayout->addWidget(m_brushPreview);
    auto *tabs = new QTabWidget;
    tabs->setObjectName(QStringLiteral("brushPanelTabs"));
    tabs->setDocumentMode(true);
    brushLayout->addWidget(tabs);
    auto *libraryPage = new QWidget;
    libraryPage->setObjectName(QStringLiteral("brushLibraryPage"));
    auto *library = new QVBoxLayout(libraryPage);
    library->setContentsMargins(0, 8, 0, 0);
    tabs->addTab(libraryPage, tr("Biblioteca"));

    auto *settingsTabs = new QTabWidget;
    settingsTabs->setObjectName(QStringLiteral("brushSettingsSections"));
    settingsTabs->setDocumentMode(true);
    tabs->addTab(settingsTabs, tr("Ajustes"));
    auto makeSettingsForm = [settingsTabs](const QString &title) {
        auto *pageScroll = new QScrollArea;
        pageScroll->setWidgetResizable(true);
        pageScroll->setFrameShape(QFrame::NoFrame);
        pageScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        auto *page = new QWidget;
        auto *pageLayout = new QFormLayout(page);
        pageLayout->setContentsMargins(12, 10, 12, 12);
        pageLayout->setHorizontalSpacing(10);
        pageLayout->setVerticalSpacing(10);
        pageLayout->setRowWrapPolicy(QFormLayout::WrapAllRows);
        pageScroll->setWidget(page);
        settingsTabs->addTab(pageScroll, title);
        return pageLayout;
    };

    QFormLayout *form = makeSettingsForm(tr("Ponta"));
    auto slider = [this, &form](const QString &label, int min, int max, int value, auto onChange) {
        auto *s = new QSlider(Qt::Horizontal);
        s->setRange(min, max);
        s->setFocusPolicy(Qt::NoFocus);
        auto *number = new QLabel;
        number->setMinimumWidth(32);
        auto *row = new QHBoxLayout;
        row->setSpacing(6);
        auto makeStep = [s](const QString &text, const QString &name, int delta) {
            auto *b = new QToolButton;
            b->setText(text);
            b->setObjectName(name);
            b->setProperty("sliderStep", true);
            b->setAutoRepeat(true);
            b->setFocusPolicy(Qt::NoFocus);
            b->setFixedSize(24, 24);
            QObject::connect(b, &QToolButton::clicked, s,
                             [s, delta] { s->setValue(s->value() + delta); });
            return b;
        };
        row->addWidget(makeStep(QStringLiteral("−"), QStringLiteral("brushSliderMinus"), -1));
        row->addWidget(s, 1);
        row->addWidget(makeStep(QStringLiteral("+"), QStringLiteral("brushSliderPlus"), 1));
        row->addWidget(number);
        QObject::connect(s, &QSlider::valueChanged, number, [this, number, onChange](int v) {
            number->setNum(v);
            onChange(v);
            if (m_brushPreview)
                refreshBrushPreview();
        });
        s->setValue(value);
        number->setNum(value);
        form->addRow(label, row);
        return s;
    };

    const BrushSettings initial = m_canvas->settings();
    m_hardness = slider(tr("Dureza"), 0, 100, qRound(initial.hardness * 100),
                        [this](int v) { m_canvas->settings().hardness = v / 100.0; });

    m_tipShape = new QComboBox;
    m_tipShape->setObjectName(QStringLiteral("brushTipShapeCombo"));
    m_tipShape->addItem(tr("Redonda"), int(BrushTipShape::Round));
    m_tipShape->addItem(tr("Quadrada"), int(BrushTipShape::Square));
    m_tipShape->addItem(tr("Diamante"), int(BrushTipShape::Diamond));
    m_tipShape->setCurrentIndex(m_tipShape->findData(int(initial.tipShape)));
    connect(m_tipShape, qOverload<int>(&QComboBox::currentIndexChanged),
            this, [this](int index) {
                if (index < 0)
                    return;
                m_canvas->settings().tipShape = static_cast<BrushTipShape>(m_tipShape->itemData(index).toInt());
                m_canvas->update();
                refreshBrushPreview();
            });
    form->addRow(tr("Forma da ponta"), m_tipShape);

    auto *customTipRow = new QWidget;
    auto *customTipLayout = new QHBoxLayout(customTipRow);
    customTipLayout->setContentsMargins(0, 0, 0, 0);
    auto *loadCustomTip = new QPushButton(tr("Importar PNG"));
    loadCustomTip->setObjectName(QStringLiteral("loadCustomBrushTipButton"));
    m_editCustomTipButton = new QToolButton;
    m_editCustomTipButton->setObjectName(QStringLiteral("editCustomBrushTipButton"));
    m_editCustomTipButton->setText(tr("Editar"));
    m_editCustomTipButton->setToolTip(
        tr("Cortar margens transparentes, inverter a máscara ou espelhar a ponta."));
    m_editCustomTipButton->setPopupMode(QToolButton::InstantPopup);
    auto *tipMenu = new QMenu(m_editCustomTipButton);
    QAction *cropTipAction = tipMenu->addAction(tr("Cortar margens transparentes"));
    cropTipAction->setObjectName(QStringLiteral("cropCustomBrushTipAction"));
    QAction *invertTipAction = tipMenu->addAction(tr("Inverter máscara alfa"));
    invertTipAction->setObjectName(QStringLiteral("invertCustomBrushTipAction"));
    tipMenu->addSeparator();
    QAction *flipTipHorizontalAction = tipMenu->addAction(tr("Espelhar horizontalmente"));
    flipTipHorizontalAction->setObjectName(QStringLiteral("flipHorizontalCustomBrushTipAction"));
    QAction *flipTipVerticalAction = tipMenu->addAction(tr("Espelhar verticalmente"));
    flipTipVerticalAction->setObjectName(QStringLiteral("flipVerticalCustomBrushTipAction"));
    QAction *rotateTipAction = tipMenu->addAction(tr("Girar 90°"));
    rotateTipAction->setObjectName(QStringLiteral("rotateCustomBrushTipAction"));
    m_editCustomTipButton->setMenu(tipMenu);
    m_clearCustomTipButton = new QPushButton(tr("Remover"));
    m_clearCustomTipButton->setObjectName(QStringLiteral("clearCustomBrushTipButton"));
    m_customTipInfo = new QLabel(tr("Nenhuma"));
    m_customTipInfo->setMinimumWidth(70);
    customTipLayout->addWidget(loadCustomTip);
    customTipLayout->addWidget(m_editCustomTipButton);
    customTipLayout->addWidget(m_clearCustomTipButton);
    customTipLayout->addWidget(m_customTipInfo, 1);
    form->addRow(tr("Ponta personalizada"), customTipRow);

    auto editCustomTip = [this](const QString &description,
                                const auto &operation) {
        BrushSettings updated = m_canvas->settings();
        const QImage edited = operation(updated.customTip);
        if (edited.isNull()) {
            QMessageBox::warning(this, tr("Ponta não alterada"),
                tr("A operação não produziu uma máscara válida. Verifique se a imagem "
                   "contém pixels visíveis e tente novamente."));
            return;
        }
        updated.customTip = edited;
        applyBrushSettings(updated);
        statusBar()->showMessage(description, 3000);
    };
    connect(cropTipAction, &QAction::triggered, this, [editCustomTip] {
        editCustomTip(tr("Margens transparentes removidas da ponta."),
                      cropBrushTipTransparentMargins);
    });
    connect(invertTipAction, &QAction::triggered, this, [editCustomTip] {
        editCustomTip(tr("Máscara alfa da ponta invertida."),
                      invertBrushTipAlphaMask);
    });
    connect(flipTipHorizontalAction, &QAction::triggered, this, [editCustomTip] {
        editCustomTip(tr("Ponta espelhada horizontalmente."),
                      [](const QImage &image) { return image.mirrored(true, false); });
    });
    connect(flipTipVerticalAction, &QAction::triggered, this, [editCustomTip] {
        editCustomTip(tr("Ponta espelhada verticalmente."),
                      [](const QImage &image) { return image.mirrored(false, true); });
    });
    connect(rotateTipAction, &QAction::triggered, this, [editCustomTip] {
        editCustomTip(tr("Ponta girada em 90 graus."),
                      [](const QImage &image) {
                          return image.transformed(QTransform().rotate(90));
                      });
    });

    connect(loadCustomTip, &QPushButton::clicked, this, [this] {
        const QString path = QFileDialog::getOpenFileName(
            this, tr("Importar ponta de pincel"), QString(),
            tr("Imagens PNG (*.png)"));
        if (path.isEmpty())
            return;

        QImageReader reader(path, QByteArrayLiteral("png"));
        const QSize sourceSize = reader.size();
        if (!sourceSize.isValid() || sourceSize.width() > 2048
            || sourceSize.height() > 2048
            || static_cast<qint64>(sourceSize.width()) * sourceSize.height() > 4194304) {
            QMessageBox::warning(this, tr("Ponta inválida"),
                tr("A imagem precisa ter no máximo 2048 × 2048 pixels."));
            return;
        }

        QImage image = reader.read();
        if (image.isNull() || !image.hasAlphaChannel()) {
            QMessageBox::warning(this, tr("Ponta inválida"),
                tr("Escolha um PNG com canal alfa e fundo transparente."));
            return;
        }

        image = image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
        if (image.width() > 256 || image.height() > 256) {
            image = image.scaled(QSize(256, 256), Qt::KeepAspectRatio,
                                 Qt::SmoothTransformation);
        }
        if (image.isNull()) {
            QMessageBox::warning(this, tr("Ponta inválida"),
                tr("Não foi possível preparar essa imagem."));
            return;
        }

        BrushSettings updated = m_canvas->settings();
        updated.customTip = image;
        applyBrushSettings(updated);
        statusBar()->showMessage(
            tr("Ponta personalizada importada: %1 × %2 px")
                .arg(image.width()).arg(image.height()), 4000);
    });

    connect(m_clearCustomTipButton, &QPushButton::clicked, this, [this] {
        BrushSettings updated = m_canvas->settings();
        updated.customTip = QImage();
        applyBrushSettings(updated);
        statusBar()->showMessage(tr("Ponta personalizada removida."), 3000);
    });

    m_rotation = slider(tr("Rotação da ponta"), 0, 359,
                        qRound(initial.tipRotation), [this](int v) {
                            m_canvas->settings().tipRotation = v;
                        });
    m_spacing = slider(tr("Espaçamento"), 5, 300, qRound(initial.spacing),
                       [this](int v) { m_canvas->settings().spacing = v; });
    form = makeSettingsForm(tr("Dinâmica"));
    m_scatterAmount = slider(tr("Dispersão"), 0, 100,
                             qRound(initial.scatterAmount),
                             [this](int v) { m_canvas->settings().scatterAmount = v; });
    m_scatterAmount->setObjectName(QStringLiteral("brushScatterAmountSlider"));
    m_scatterAmount->setToolTip(
        tr("Distância máxima dos carimbos extras, em porcentagem do tamanho do pincel."));
    m_scatterCount = slider(tr("Quantidade dispersa"), 1, 16,
                            initial.scatterCount,
                            [this](int v) { m_canvas->settings().scatterCount = v; });
    m_scatterCount->setObjectName(QStringLiteral("brushScatterCountSlider"));
    m_scatterCount->setToolTip(
        tr("Número total de carimbos por ponto; 1 mantém o pincel normal."));
    m_sizeVariation = slider(tr("Variação do tamanho"), 0, 100,
                             qRound(initial.sizeVariation),
                             [this](int v) { m_canvas->settings().sizeVariation = v; });
    m_sizeVariation->setObjectName(QStringLiteral("brushSizeVariationSlider"));
    m_sizeVariation->setToolTip(
        tr("Varia o diâmetro de cada carimbo de forma determinística. Zero mantém tamanho uniforme."));
    m_rotationVariation = slider(tr("Variação do ângulo"), 0, 180,
                                  qRound(initial.rotationVariation),
                                  [this](int v) {
                                      m_canvas->settings().rotationVariation = v;
                                  });
    m_rotationVariation->setObjectName(QStringLiteral("brushRotationVariationSlider"));
    m_rotationVariation->setToolTip(
        tr("Aplica uma rotação aleatória e determinística a cada carimbo. Zero desativa."));
    m_hueVariation = slider(tr("Variação de matiz"), 0, 180,
                            qRound(initial.hueVariation),
                            [this](int v) { m_canvas->settings().hueVariation = v; });
    m_hueVariation->setObjectName(QStringLiteral("brushHueVariationSlider"));
    m_hueVariation->setToolTip(
        tr("Varia o tom de cada carimbo em até ±180 graus. Zero mantém a cor escolhida."));
    m_saturationVariation = slider(tr("Variação de saturação"), 0, 100,
                                   qRound(initial.saturationVariation),
                                   [this](int v) {
                                       m_canvas->settings().saturationVariation = v;
                                   });
    m_saturationVariation->setObjectName(
        QStringLiteral("brushSaturationVariationSlider"));
    m_saturationVariation->setToolTip(
        tr("Varia a saturação de cada carimbo em até ±100 pontos percentuais."));
    m_valueVariation = slider(tr("Variação de brilho"), 0, 100,
                              qRound(initial.valueVariation),
                              [this](int v) { m_canvas->settings().valueVariation = v; });
    m_valueVariation->setObjectName(QStringLiteral("brushValueVariationSlider"));
    m_valueVariation->setToolTip(
        tr("Varia o brilho de cada carimbo em até ±100 pontos percentuais."));
    form = makeSettingsForm(tr("Fluxo e tinta"));
    m_colorPickup = slider(tr("Coleta de cor da camada"), 0, 100,
                           qRound(initial.colorPickup),
                           [this](int v) { m_canvas->settings().colorPickup = v; });
    m_colorPickup->setObjectName(QStringLiteral("brushColorPickupSlider"));
    m_colorPickup->setToolTip(
        tr("Mistura a tinta escolhida com a cor já existente na camada sob a ponta. Zero desativa."));
    m_colorPickupVisibleLayers = new QCheckBox(
        tr("Coletar da composição visível"));
    m_colorPickupVisibleLayers->setObjectName(
        QStringLiteral("brushColorPickupVisibleLayersCheck"));
    m_colorPickupVisibleLayers->setChecked(initial.colorPickupVisibleLayers);
    m_colorPickupVisibleLayers->setToolTip(
        tr("Lê a cor final mostrada na tela, considerando as camadas visíveis, "
           "máscaras, opacidade e modos de mesclagem."));
    m_colorPickupVisibleLayers->setFocusPolicy(Qt::NoFocus);
    connect(m_colorPickupVisibleLayers, &QCheckBox::toggled, this, [this](bool on) {
        m_canvas->settings().colorPickupVisibleLayers = on;
    });
    form->addRow(m_colorPickupVisibleLayers);
    m_wetMix = slider(tr("Mistura entre carimbos"), 0, 100,
                      qRound(initial.wetMix),
                      [this](int v) { m_canvas->settings().wetMix = v; });
    m_wetMix->setObjectName(QStringLiteral("brushWetMixSlider"));
    m_wetMix->setToolTip(
        tr("Carrega parte da cor do carimbo anterior para o próximo, criando transições contínuas."));
    m_fadeStart = slider(tr("Afilamento inicial"), 0, 500, qRound(initial.fadeStart),
                         [this](int v) { m_canvas->settings().fadeStart = v; });
    m_fadeStart->setObjectName(QStringLiteral("brushFadeStartSlider"));
    m_fadeStart->setToolTip(
        tr("Afina o início do traço. 100% corresponde a um diâmetro do pincel; zero desativa."));
    m_fadeEnd = slider(tr("Afilamento final"), 0, 500, qRound(initial.fadeEnd),
                       [this](int v) { m_canvas->settings().fadeEnd = v; });
    m_fadeEnd->setObjectName(QStringLiteral("brushFadeEndSlider"));
    m_fadeEnd->setToolTip(
        tr("Afina o final do traço. 100% corresponde a um diâmetro do pincel; zero desativa."));

    form = makeSettingsForm(tr("Textura"));
    m_texturePattern = new QComboBox;
    m_texturePattern->setObjectName(QStringLiteral("brushTexturePatternCombo"));
    m_texturePattern->addItem(tr("Nenhuma"), int(BrushTexturePattern::None));
    m_texturePattern->addItem(tr("Papel"), int(BrushTexturePattern::Paper));
    m_texturePattern->addItem(tr("Tela"), int(BrushTexturePattern::Canvas));
    m_texturePattern->addItem(tr("Grãos"), int(BrushTexturePattern::Grain));
    m_texturePattern->addItem(tr("Pontos"), int(BrushTexturePattern::Dots));
    m_texturePattern->setCurrentIndex(
        m_texturePattern->findData(int(initial.texturePattern)));
    connect(m_texturePattern, qOverload<int>(&QComboBox::currentIndexChanged),
            this, [this](int index) {
                if (index >= 0) {
                    m_canvas->settings().texturePattern = static_cast<BrushTexturePattern>(
                        m_texturePattern->itemData(index).toInt());
                }
            });
    form->addRow(tr("Padrão de textura"), m_texturePattern);

    m_textureIntensity = slider(tr("Intensidade da textura"), 0, 100,
                                qRound(initial.textureIntensity),
                                [this](int v) { m_canvas->settings().textureIntensity = v; });
    m_textureIntensity->setObjectName(QStringLiteral("brushTextureIntensitySlider"));
    m_textureIntensity->setToolTip(
        tr("Controla quanto o padrão reduz a opacidade dos carimbos do pincel."));

    m_textureScale = slider(tr("Escala da textura"), 25, 400,
                            qRound(initial.textureScale),
                            [this](int v) { m_canvas->settings().textureScale = v; });
    m_textureScale->setObjectName(QStringLiteral("brushTextureScaleSlider"));
    m_textureScale->setToolTip(
        tr("Controla o tamanho do padrão repetido. Valores maiores deixam a textura mais ampla."));

    auto *customTextureRow = new QWidget;
    auto *customTextureLayout = new QHBoxLayout(customTextureRow);
    customTextureLayout->setContentsMargins(0, 0, 0, 0);
    m_loadCustomTextureButton = new QPushButton(tr("Importar PNG"));
    m_loadCustomTextureButton->setObjectName(
        QStringLiteral("loadCustomBrushTextureButton"));
    m_invertCustomTextureButton = new QPushButton(tr("Inverter"));
    m_invertCustomTextureButton->setObjectName(
        QStringLiteral("invertCustomBrushTextureButton"));
    m_invertCustomTextureButton->setToolTip(
        tr("Inverte os tons da máscara: áreas claras passam a reduzir a tinta e vice-versa."));
    m_invertCustomTextureButton->setMaximumWidth(66);
    m_clearCustomTextureButton = new QPushButton(tr("Remover"));
    m_clearCustomTextureButton->setObjectName(
        QStringLiteral("clearCustomBrushTextureButton"));
    m_customTextureInfo = new QLabel(tr("Nenhuma"));
    m_customTextureInfo->setMinimumWidth(70);
    customTextureLayout->addWidget(m_loadCustomTextureButton);
    customTextureLayout->addWidget(m_invertCustomTextureButton);
    customTextureLayout->addWidget(m_clearCustomTextureButton);
    customTextureLayout->addWidget(m_customTextureInfo, 1);
    form->addRow(tr("Textura personalizada"), customTextureRow);

    connect(m_loadCustomTextureButton, &QPushButton::clicked, this, [this] {
        const QString path = QFileDialog::getOpenFileName(
            this, tr("Importar textura do pincel"), QString(),
            tr("Imagens PNG (*.png)"));
        if (path.isEmpty())
            return;

        QImageReader reader(path, QByteArrayLiteral("png"));
        const QSize sourceSize = reader.size();
        if (!sourceSize.isValid() || sourceSize.width() > 4096
            || sourceSize.height() > 4096
            || static_cast<qint64>(sourceSize.width()) * sourceSize.height() > 16777216) {
            QMessageBox::warning(this, tr("Textura inválida"),
                tr("A imagem precisa ter no máximo 4096 × 4096 pixels."));
            return;
        }

        QImage image = reader.read();
        if (image.isNull()) {
            QMessageBox::warning(this, tr("Textura inválida"),
                tr("Não foi possível ler essa imagem PNG."));
            return;
        }
        if (image.width() > 256 || image.height() > 256) {
            image = image.scaled(QSize(256, 256), Qt::KeepAspectRatio,
                                 Qt::SmoothTransformation);
        }

        const QImage texture = normalizeBrushTextureImage(image);
        if (texture.isNull()) {
            QMessageBox::warning(this, tr("Textura inválida"),
                tr("Não foi possível preparar a imagem como uma máscara de textura."));
            return;
        }

        BrushSettings updated = m_canvas->settings();
        updated.customTexture = texture;
        if (updated.textureIntensity <= 0.0)
            updated.textureIntensity = 75.0;
        applyBrushSettings(updated);
        statusBar()->showMessage(
            tr("Textura importada: %1 × %2 px. Branco mantém a tinta; preto reduz a cobertura.")
                .arg(texture.width()).arg(texture.height()), 5000);
    });

    connect(m_invertCustomTextureButton, &QPushButton::clicked, this, [this] {
        BrushSettings updated = m_canvas->settings();
        const QImage inverted = invertBrushTextureMask(updated.customTexture);
        if (inverted.isNull()) {
            statusBar()->showMessage(tr("Não há textura personalizada válida para inverter."), 3000);
            return;
        }
        updated.customTexture = inverted;
        applyBrushSettings(updated);
        statusBar()->showMessage(tr("Máscara de textura invertida."), 3000);
    });

    connect(m_clearCustomTextureButton, &QPushButton::clicked, this, [this] {
        BrushSettings updated = m_canvas->settings();
        updated.customTexture = QImage();
        applyBrushSettings(updated);
        statusBar()->showMessage(tr("Textura personalizada removida."), 3000);
    });

    form = makeSettingsForm(tr("Pressão e estabilização"));
    m_stabilizer = slider(tr("Estabilização básica"), 0, 95,
                          qRound(initial.stabilizer * 100.0), [this](int v) {
                              m_canvas->settings().stabilizer = v / 100.0;
                          });
    m_stabilizer->setObjectName(QStringLiteral("brushStabilizerSlider"));
    m_stabilizer->setToolTip(
        tr("Controla o compromisso entre resposta e suavidade por pincel. "
           "Valores menores acompanham a caneta mais diretamente; valores maiores "
           "suavizam oscilações, mas podem aumentar o atraso."));

    m_constantStabilizer = slider(tr("Correção constante"), 0, 100,
                                  qRound(initial.constantStabilizer),
                                  [this](int v) {
                                      m_canvas->settings().constantStabilizer = v;
                                  });
    m_constantStabilizer->setObjectName(
        QStringLiteral("brushConstantStabilizerSlider"));
    m_constantStabilizer->setToolTip(
        tr("Aplica a mesma força de correção durante todo o movimento, "
           "independentemente da velocidade da caneta."));

    m_fastStabilizer = slider(tr("Correção em traços rápidos"), 0, 100,
                              qRound(initial.fastStabilizer),
                              [this](int v) { m_canvas->settings().fastStabilizer = v; });
    m_fastStabilizer->setObjectName(QStringLiteral("brushFastStabilizerSlider"));
    m_fastStabilizer->setToolTip(
        tr("Aumenta a correção conforme a velocidade da caneta aumenta."));

    auto *strokePrediction = new QCheckBox(tr("Ativar previsão global do traçado"));
    strokePrediction->setObjectName(QStringLiteral("strokePredictionCheckBox"));
    strokePrediction->setToolTip(
        tr("Controla a previsão visual para todos os pincéis. "
           "Uma predefinição pode desativá-la individualmente; a previsão nunca é incorporada à pintura."));
    const bool predictionEnabled =
        m_settings.value(QStringLiteral("brush/strokePredictionEnabled"), true).toBool();
    strokePrediction->setChecked(predictionEnabled);
    m_canvas->setStrokePredictionEnabled(predictionEnabled);
    connect(strokePrediction, &QCheckBox::toggled, this, [this](bool enabled) {
        m_canvas->setStrokePredictionEnabled(enabled);
        m_settings.setValue(QStringLiteral("brush/strokePredictionEnabled"), enabled);
    });
    form->addRow(strokePrediction);

    m_disableStrokePrediction = new QCheckBox(
        tr("Desativar previsão neste pincel"));
    m_disableStrokePrediction->setObjectName(
        QStringLiteral("brushDisableStrokePredictionCheck"));
    m_disableStrokePrediction->setToolTip(
        tr("Substitui a preferência global apenas para esta predefinição de pincel."));
    m_disableStrokePrediction->setChecked(initial.disableStrokePrediction);
    connect(m_disableStrokePrediction, &QCheckBox::toggled, this, [this](bool disabled) {
        m_canvas->setBrushStrokePredictionDisabled(disabled);
    });
    form->addRow(m_disableStrokePrediction);

    m_pressureSize = new QCheckBox(tr("Pressão altera o tamanho"));
    m_pressureSize->setObjectName(QStringLiteral("brushPressureSizeCheck"));
    m_pressureSize->setChecked(initial.pressureSize);
    m_pressureSize->setFocusPolicy(Qt::NoFocus);
    connect(m_pressureSize, &QCheckBox::toggled, this, [this](bool on) {
        m_canvas->settings().pressureSize = on;
        refreshBrushPreview();
    });
    form->addRow(m_pressureSize);

    m_pressureOpacity = new QCheckBox(tr("Pressão altera a opacidade"));
    m_pressureOpacity->setObjectName(QStringLiteral("brushPressureOpacityCheck"));
    m_pressureOpacity->setChecked(initial.pressureOpacity);
    m_pressureOpacity->setFocusPolicy(Qt::NoFocus);
    connect(m_pressureOpacity, &QCheckBox::toggled, this, [this](bool on) {
        m_canvas->settings().pressureOpacity = on;
        refreshBrushPreview();
    });
    form->addRow(m_pressureOpacity);

    m_pressureCurve = new QComboBox;
    m_pressureCurve->setObjectName(QStringLiteral("brushPressureCurveCombo"));
    m_pressureCurve->addItem(tr("Linear"), int(PressureCurve::Linear));
    m_pressureCurve->addItem(tr("Mais sensível"), int(PressureCurve::Sensitive));
    m_pressureCurve->addItem(tr("Mais firme"), int(PressureCurve::Firm));
    m_pressureCurve->addItem(tr("Curva S"), int(PressureCurve::S));
    m_pressureCurve->setCurrentIndex(m_pressureCurve->findData(int(initial.pressureCurve)));
    m_pressureCurve->setToolTip(
        tr("Ajusta como a pressão da caneta afeta o tamanho e a opacidade do pincel."));
    connect(m_pressureCurve, qOverload<int>(&QComboBox::currentIndexChanged),
            this, [this](int index) {
                if (index >= 0) {
                    m_canvas->settings().pressureCurve = static_cast<PressureCurve>(
                        m_pressureCurve->itemData(index).toInt());
                    refreshBrushPreview();
                }
            });
    form->addRow(tr("Resposta da pressão"), m_pressureCurve);

    auto openPressureCurveDialog = [this](bool forSize) {
        const BrushSettings current = m_canvas->settings();
        QVector<QPointF> initialPoints = forSize
            ? current.pressureSizeCurve : current.pressureOpacityCurve;
        if (initialPoints.isEmpty()) {
            for (int sample = 0; sample <= 8; ++sample) {
                const qreal input = sample / 8.0;
                initialPoints.append(QPointF(
                    input * 255.0,
                    brushPressureResponse(input, current.pressureCurve) * 255.0));
            }
        }

        QDialog dialog(this);
        dialog.setWindowTitle(forSize
            ? tr("Curva de pressão do tamanho")
            : tr("Curva de pressão da opacidade"));
        dialog.setMinimumSize(390, 420);
        auto *layout = new QVBoxLayout(&dialog);
        auto *editor = new CurveEditor(&dialog);
        editor->setObjectName(forSize
            ? QStringLiteral("brushPressureSizeCurveEditor")
            : QStringLiteral("brushPressureOpacityCurveEditor"));
        editor->setPoints(initialPoints);
        layout->addWidget(editor, 1);

        auto *hint = new QLabel(
            tr("Clique para adicionar pontos. Arraste para ajustar; "
               "clique com o botão direito para remover. A entrada representa a pressão "
               "da caneta e a saída representa a resposta do parâmetro."));
        hint->setWordWrap(true);
        layout->addWidget(hint);
        auto *buttons = new QDialogButtonBox(
            QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
        connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        layout->addWidget(buttons);

        if (dialog.exec() != QDialog::Accepted)
            return;

        const QVector<QPointF> curve = normalizeBrushPressureCurve(editor->points());
        BrushSettings updated = m_canvas->settings();
        if (forSize)
            updated.pressureSizeCurve = curve;
        else
            updated.pressureOpacityCurve = curve;
        m_canvas->settings() = updated;
        const bool custom = !curve.isEmpty();
        if (forSize) {
            m_pressureSizeCurveButton->setText(custom
                ? tr("Editar curva… (personalizada)") : tr("Editar curva… (padrão)"));
            m_pressureSizeCurveResetButton->setEnabled(custom);
        } else {
            m_pressureOpacityCurveButton->setText(custom
                ? tr("Editar curva… (personalizada)") : tr("Editar curva… (padrão)"));
            m_pressureOpacityCurveResetButton->setEnabled(custom);
        }
        refreshBrushPreview();
    };

    auto resetPressureCurve = [this](bool forSize) {
        if (forSize) {
            m_canvas->settings().pressureSizeCurve.clear();
            m_pressureSizeCurveButton->setText(tr("Editar curva… (padrão)"));
            m_pressureSizeCurveResetButton->setEnabled(false);
        } else {
            m_canvas->settings().pressureOpacityCurve.clear();
            m_pressureOpacityCurveButton->setText(tr("Editar curva… (padrão)"));
            m_pressureOpacityCurveResetButton->setEnabled(false);
        }
        refreshBrushPreview();
    };

    auto *sizeCurveRow = new QWidget;
    auto *sizeCurveLayout = new QHBoxLayout(sizeCurveRow);
    sizeCurveLayout->setContentsMargins(0, 0, 0, 0);
    m_pressureSizeCurveButton = new QPushButton(tr("Editar curva… (padrão)"));
    m_pressureSizeCurveButton->setObjectName(
        QStringLiteral("brushPressureSizeCurveButton"));
    m_pressureSizeCurveResetButton = new QPushButton(tr("Padrão"));
    m_pressureSizeCurveResetButton->setObjectName(
        QStringLiteral("brushPressureSizeCurveResetButton"));
    m_pressureSizeCurveResetButton->setEnabled(!initial.pressureSizeCurve.isEmpty());
    sizeCurveLayout->addWidget(m_pressureSizeCurveButton, 1);
    sizeCurveLayout->addWidget(m_pressureSizeCurveResetButton);
    connect(m_pressureSizeCurveButton, &QPushButton::clicked, this,
            [openPressureCurveDialog] { openPressureCurveDialog(true); });
    connect(m_pressureSizeCurveResetButton, &QPushButton::clicked, this,
            [resetPressureCurve] { resetPressureCurve(true); });
    form->addRow(tr("Curva de tamanho"), sizeCurveRow);

    auto *opacityCurveRow = new QWidget;
    auto *opacityCurveLayout = new QHBoxLayout(opacityCurveRow);
    opacityCurveLayout->setContentsMargins(0, 0, 0, 0);
    m_pressureOpacityCurveButton = new QPushButton(tr("Editar curva… (padrão)"));
    m_pressureOpacityCurveButton->setObjectName(
        QStringLiteral("brushPressureOpacityCurveButton"));
    m_pressureOpacityCurveResetButton = new QPushButton(tr("Padrão"));
    m_pressureOpacityCurveResetButton->setObjectName(
        QStringLiteral("brushPressureOpacityCurveResetButton"));
    m_pressureOpacityCurveResetButton->setEnabled(!initial.pressureOpacityCurve.isEmpty());
    opacityCurveLayout->addWidget(m_pressureOpacityCurveButton, 1);
    opacityCurveLayout->addWidget(m_pressureOpacityCurveResetButton);
    connect(m_pressureOpacityCurveButton, &QPushButton::clicked, this,
            [openPressureCurveDialog] { openPressureCurveDialog(false); });
    connect(m_pressureOpacityCurveResetButton, &QPushButton::clicked, this,
            [resetPressureCurve] { resetPressureCurve(false); });
    form->addRow(tr("Curva de opacidade"), opacityCurveRow);

    m_pressureSizeMinimum = slider(
        tr("Tamanho mínimo sob pressão"), 0, 100,
        qRound(initial.pressureSizeMinimum),
        [this](int value) {
            m_canvas->settings().pressureSizeMinimum = value;
        });
    m_pressureSizeMinimum->setObjectName(
        QStringLiteral("brushPressureSizeMinimumSlider"));
    m_pressureSizeMinimum->setToolTip(
        tr("Define o menor diâmetro, em porcentagem do tamanho atual, quando a pressão é baixa."));
    m_pressureSizeMinimum->setEnabled(initial.pressureSize);

    m_pressureOpacityMinimum = slider(
        tr("Opacidade mínima sob pressão"), 0, 100,
        qRound(initial.pressureOpacityMinimum),
        [this](int value) {
            m_canvas->settings().pressureOpacityMinimum = value;
        });
    m_pressureOpacityMinimum->setObjectName(
        QStringLiteral("brushPressureOpacityMinimumSlider"));
    m_pressureOpacityMinimum->setToolTip(
        tr("Define a opacidade mínima do traço quando a pressão é baixa."));
    m_pressureOpacityMinimum->setEnabled(initial.pressureOpacity);

    connect(m_pressureSize, &QCheckBox::toggled,
            m_pressureSizeMinimum, &QWidget::setEnabled);
    connect(m_pressureOpacity, &QCheckBox::toggled,
            m_pressureOpacityMinimum, &QWidget::setEnabled);

    m_pressureHardness = new QCheckBox(tr("Pressão altera a dureza"));
    m_pressureHardness->setObjectName(QStringLiteral("brushPressureHardnessCheck"));
    m_pressureHardness->setChecked(initial.pressureHardness);
    m_pressureHardness->setEnabled(initial.customTip.isNull());
    m_pressureHardness->setFocusPolicy(Qt::NoFocus);
    m_pressureHardness->setToolTip(
        tr("Varia a dureza da borda das pontas geométricas conforme a pressão. "
           "Pontas PNG mantêm sua própria máscara."));
    connect(m_pressureHardness, &QCheckBox::toggled, this, [this](bool on) {
        m_canvas->settings().pressureHardness = on;
        m_pressureHardnessMinimum->setEnabled(
            on && m_canvas->settings().customTip.isNull());
        m_canvas->update();
        refreshBrushPreview();
    });
    form->addRow(m_pressureHardness);

    m_pressureHardnessMinimum = slider(
        tr("Dureza mínima sob pressão"), 0, 100,
        qRound(initial.pressureHardnessMinimum),
        [this](int value) {
            m_canvas->settings().pressureHardnessMinimum = value;
            m_canvas->update();
        });
    m_pressureHardnessMinimum->setObjectName(
        QStringLiteral("brushPressureHardnessMinimumSlider"));
    m_pressureHardnessMinimum->setToolTip(
        tr("Define a dureza mínima em baixa pressão. A dureza configurada no pincel "
           "é atingida com pressão total."));
    m_pressureHardnessMinimum->setEnabled(
        initial.pressureHardness && initial.customTip.isNull());

    m_tiltAffectsShape = new QCheckBox(tr("Inclinação afina a ponta"));
    m_tiltAffectsShape->setObjectName(QStringLiteral("brushTiltAffectsShapeCheck"));
    m_tiltAffectsShape->setChecked(initial.tiltAffectsShape);
    m_tiltAffectsShape->setEnabled(initial.customTip.isNull());
    m_tiltAffectsShape->setFocusPolicy(Qt::NoFocus);
    m_tiltAffectsShape->setToolTip(
        tr("Usa a intensidade e a direção da inclinação para achatar a ponta geométrica. "
           "Pontas PNG mantêm sua própria máscara."));
    connect(m_tiltAffectsShape, &QCheckBox::toggled, this, [this](bool on) {
        m_canvas->settings().tiltAffectsShape = on;
        m_tiltShapeMinimum->setEnabled(
            on && m_canvas->settings().customTip.isNull());
        m_canvas->update();
        refreshBrushPreview();
    });
    form->addRow(m_tiltAffectsShape);

    m_tiltShapeMinimum = slider(
        tr("Espessura mínima pela inclinação"), 10, 100,
        qRound(initial.tiltShapeMinimum),
        [this](int value) {
            m_canvas->settings().tiltShapeMinimum = value;
            m_canvas->update();
        });
    m_tiltShapeMinimum->setObjectName(QStringLiteral("brushTiltShapeMinimumSlider"));
    m_tiltShapeMinimum->setToolTip(
        tr("Espessura relativa da ponta quando a caneta atinge a inclinação máxima."));
    m_tiltShapeMinimum->setEnabled(
        initial.tiltAffectsShape && initial.customTip.isNull());

    m_rotationFollowsDirection = new QCheckBox(tr("Rotacionar ponta conforme o traço"));
    m_rotationFollowsDirection->setObjectName(QStringLiteral("brushFollowDirectionCheck"));
    m_rotationFollowsDirection->setChecked(initial.rotationFollowsDirection);
    m_rotationFollowsDirection->setFocusPolicy(Qt::NoFocus);
    connect(m_rotationFollowsDirection, &QCheckBox::toggled, this, [this](bool on) {
        m_canvas->settings().rotationFollowsDirection = on;
        m_canvas->update();
    });
    form->addRow(m_rotationFollowsDirection);

    m_rotationFollowsStylus = new QCheckBox(tr("Rotacionar pela orientação da caneta"));
    m_rotationFollowsStylus->setObjectName(QStringLiteral("brushRotateWithStylusCheck"));
    m_rotationFollowsStylus->setChecked(initial.rotationFollowsStylus);
    m_rotationFollowsStylus->setFocusPolicy(Qt::NoFocus);
    m_rotationFollowsStylus->setToolTip(
        tr("Usa a rotação do corpo da caneta, quando o dispositivo oferece esse dado."));
    connect(m_rotationFollowsStylus, &QCheckBox::toggled, this, [this](bool on) {
        m_canvas->settings().rotationFollowsStylus = on;
        m_canvas->update();
        refreshBrushPreview();
    });
    form->addRow(m_rotationFollowsStylus);

    m_rotationFollowsTilt = new QCheckBox(tr("Rotacionar pela inclinação da caneta"));
    m_rotationFollowsTilt->setObjectName(QStringLiteral("brushRotateWithTiltCheck"));
    m_rotationFollowsTilt->setChecked(initial.rotationFollowsTilt);
    m_rotationFollowsTilt->setFocusPolicy(Qt::NoFocus);
    m_rotationFollowsTilt->setToolTip(
        tr("Usa a direção da inclinação X/Y informada pela mesa digitalizadora."));
    connect(m_rotationFollowsTilt, &QCheckBox::toggled, this, [this](bool on) {
        m_canvas->settings().rotationFollowsTilt = on;
        m_canvas->update();
        refreshBrushPreview();
    });
    form->addRow(m_rotationFollowsTilt);

    m_antialias = new QCheckBox(tr("Suavização de borda"));
    m_antialias->setChecked(initial.antialias);
    m_antialias->setFocusPolicy(Qt::NoFocus);
    connect(m_antialias, &QCheckBox::toggled, this, [this](bool on) {
        m_canvas->settings().antialias = on;
        m_canvas->update();
    });
    form->addRow(m_antialias);

    auto *smartShapes = new QCheckBox(tr("Formas inteligentes"));
    smartShapes->setObjectName(QStringLiteral("smartShapeEnableCheck"));
    smartShapes->setChecked(
        m_settings.value(QStringLiteral("brush/smartShapesEnabled"), false).toBool());
    smartShapes->setToolTip(
        tr("Ao terminar um traço livre, corrige linhas, retângulos alinhados e elipses. "
           "Desative para manter todos os traços exatamente como foram desenhados."));
    m_canvas->setSmartShapesEnabled(smartShapes->isChecked());
    connect(smartShapes, &QCheckBox::toggled, this, [this](bool enabled) {
        m_canvas->setSmartShapesEnabled(enabled);
        m_settings.setValue(QStringLiteral("brush/smartShapesEnabled"), enabled);
    });
    form->addRow(smartShapes);

    m_brushPresetSearch = new QLineEdit;
    m_brushPresetSearch->setObjectName(QStringLiteral("brushPresetSearch"));
    m_brushPresetSearch->setPlaceholderText(tr("Pesquisar por nome…"));
    m_brushPresetSearch->setClearButtonEnabled(true);
    m_brushPresetSearch->setToolTip(tr("Filtrar predefinições pelo nome. Use o X para limpar."));
    library->addWidget(m_brushPresetSearch);

    m_brushPresetCategory = new QComboBox(this);
    m_brushPresetCategory->setObjectName(QStringLiteral("brushPresetCategoryCombo"));
    m_brushPresetCategory->hide();

    auto *presetSummary = new QHBoxLayout;
    auto *presetHeading = new QLabel(tr("Predefinições disponíveis"));
    presetHeading->setObjectName(QStringLiteral("brushPresetHeading"));
    m_brushPresetCount = new QLabel;
    m_brushPresetCount->setObjectName(QStringLiteral("brushPresetCountLabel"));
    m_brushPresetCount->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    presetSummary->addWidget(presetHeading, 1);
    presetSummary->addWidget(m_brushPresetCount);
    library->addLayout(presetSummary);

    // A caixa oculta guarda a seleção; a lista mostra o mesmo conteúdo com amostras.
    m_brushPresets = new QComboBox(this);
    m_brushPresets->setObjectName(QStringLiteral("brushPresetCombo"));
    m_brushPresets->hide();
    m_presetList = new QListView;
    m_presetList->setObjectName(QStringLiteral("brushPresetList"));
    m_presetList->setModel(m_brushPresets->model());
    m_presetList->setIconSize(QSize(104, 32));
    m_presetList->setSpacing(3);
    m_presetList->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_presetList->setItemDelegate(new BrushSizeDelegate(m_presetList));
    m_presetList->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_presetList->setFocusPolicy(Qt::NoFocus);
    m_brushCategoryList = new QListWidget;
    m_brushCategoryList->setObjectName(QStringLiteral("brushCategoryList"));
    m_brushCategoryList->setFixedWidth(112);
    m_brushCategoryList->setSpacing(2);
    m_brushCategoryList->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_brushCategoryList->setFocusPolicy(Qt::NoFocus);
    m_brushCategoryList->setToolTip(tr("Categorias de pincéis"));
    auto *presetColumns = new QHBoxLayout;
    presetColumns->setSpacing(6);
    presetColumns->addWidget(m_brushCategoryList);
    presetColumns->addWidget(m_presetList, 1);
    library->addLayout(presetColumns, 1);
    connect(m_brushCategoryList, &QListWidget::currentRowChanged, this, [this](int row) {
        if (row >= 0 && row != m_brushPresetCategory->currentIndex())
            m_brushPresetCategory->setCurrentIndex(row);
    });
    connect(m_brushPresetCategory, qOverload<int>(&QComboBox::currentIndexChanged), this,
            [this](int row) {
        const QSignalBlocker block(m_brushCategoryList);
        m_brushCategoryList->setCurrentRow(row);
    });
    m_activeBrushPresetLabel = new QLabel(tr("Pincel ativo: nenhum"));
    m_activeBrushPresetLabel->setObjectName(QStringLiteral("activeBrushPresetLabel"));
    m_activeBrushPresetLabel->setWordWrap(true);
    library->addWidget(m_activeBrushPresetLabel);
    connect(m_presetList, &QListView::clicked, this, [this](const QModelIndex &index) {
        if (m_brushPresets->currentIndex() == index.row())
            activateBrushPreset(index.row());
        else
            m_brushPresets->setCurrentIndex(index.row());
    });
    connect(m_brushPresets, qOverload<int>(&QComboBox::currentIndexChanged), this, [this](int row) {
        m_presetList->setCurrentIndex(m_brushPresets->model()->index(row, 0));
    });

    m_saveBrushPresetButton = new QPushButton(tr("Salvar"));
    m_saveBrushPresetButton->setObjectName(QStringLiteral("saveBrushPresetButton"));
    m_duplicateBrushPresetButton = new QPushButton(tr("Duplicar"));
    m_duplicateBrushPresetButton->setObjectName(QStringLiteral("duplicateBrushPresetButton"));
    m_updateBrushPresetButton = new QPushButton(tr("Atualizar"));
    m_updateBrushPresetButton->setObjectName(QStringLiteral("updateBrushPresetButton"));
    m_deleteBrushPresetButton = new QPushButton(tr("Excluir"));
    m_deleteBrushPresetButton->setObjectName(QStringLiteral("deleteBrushPresetButton"));
    auto *presetRow = new QHBoxLayout;
    for (QPushButton *button : {m_saveBrushPresetButton, m_duplicateBrushPresetButton,
                                m_updateBrushPresetButton, m_deleteBrushPresetButton})
        presetRow->addWidget(button);
    library->addLayout(presetRow);

    m_brushPresetAssignmentCategory = new QComboBox;
    m_brushPresetAssignmentCategory->setObjectName(
        QStringLiteral("brushPresetAssignmentCategoryCombo"));
    m_moveBrushPresetButton = new QPushButton(tr("Mover"));
    m_moveBrushPresetButton->setObjectName(QStringLiteral("moveBrushPresetCategoryButton"));
    m_addBrushPresetCategoryButton = new QPushButton(tr("Nova categoria"));
    m_addBrushPresetCategoryButton->setObjectName(QStringLiteral("addBrushPresetCategoryButton"));
    auto *categoryRow = new QHBoxLayout;
    categoryRow->addWidget(m_brushPresetAssignmentCategory, 1);
    categoryRow->addWidget(m_moveBrushPresetButton);
    categoryRow->addWidget(m_addBrushPresetCategoryButton);
    library->addLayout(categoryRow);

    reloadBrushPresetCategories();
    connect(m_brushPresetCategory, qOverload<int>(&QComboBox::currentIndexChanged),
            this, [this](int) { reloadBrushPresets(); });
    connect(m_brushPresetSearch, &QLineEdit::textChanged,
            this, [this](const QString &) { reloadBrushPresets(); });
    connect(m_brushPresets, qOverload<int>(&QComboBox::currentIndexChanged),
            this, &MainWindow::activateBrushPreset);
    connect(m_saveBrushPresetButton, &QPushButton::clicked, this, [this] {
        bool accepted = false;
        const QString name = QInputDialog::getText(
            this, tr("Salvar predefinição de pincel"), tr("Nome da predefinição:"),
            QLineEdit::Normal, QString(), &accepted).trimmed();
        if (!accepted)
            return;
        if (!m_brushPresetStore.save(name, m_canvas->settings(),
                                     QStringLiteral("Personalizados"))) {
            QMessageBox::warning(
                this, tr("Predefinição não salva"),
                tr("Use um nome único de até 32 caracteres. O limite é de 30 predefinições personalizadas."));
            return;
        }
        m_brushPresetCategory->setCurrentIndex(
            m_brushPresetCategory->findData(QStringLiteral("Personalizados")));
        m_brushPresetSearch->clear();
        reloadBrushPresets(name);
        activateBrushPreset(m_brushPresets->currentIndex());
        statusBar()->showMessage(tr("Predefinição salva."), 3000);
    });
    connect(m_duplicateBrushPresetButton, &QPushButton::clicked, this, [this] {
        const int currentIndex = m_brushPresets->currentIndex();
        if (currentIndex < 0)
            return;

        const QString sourceName = m_brushPresets->itemText(currentIndex);
        QString category = QStringLiteral("Personalizados");
        BrushSettings sourceSettings;
        bool sourceFound = false;
        for (const BrushPreset &preset : m_brushPresetStore.presets()) {
            if (preset.name.compare(sourceName, Qt::CaseInsensitive) == 0) {
                category = preset.category;
                sourceSettings = preset.settings;
                sourceFound = true;
                break;
            }
        }
        if (!sourceFound)
            return;

        bool accepted = false;
        const QString copyName = QInputDialog::getText(
            this, tr("Duplicar predefinição de pincel"), tr("Nome da cópia:"),
            QLineEdit::Normal, tr("%1 cópia").arg(sourceName), &accepted).trimmed();
        if (!accepted)
            return;

        if (!m_brushPresetStore.save(copyName, sourceSettings, category)) {
            QMessageBox::warning(
                this, tr("Cópia não criada"),
                tr("Use um nome único de até 32 caracteres. O limite é de 30 predefinições personalizadas."));
            return;
        }

        m_brushPresetCategory->setCurrentIndex(
            m_brushPresetCategory->findData(category));
        m_brushPresetSearch->clear();
        reloadBrushPresets(copyName);
        activateBrushPreset(m_brushPresets->currentIndex());
        statusBar()->showMessage(tr("Predefinição duplicada."), 3000);
    });
    connect(m_updateBrushPresetButton, &QPushButton::clicked, this, [this] {
        const int index = m_brushPresets->currentIndex();
        if (index < 0 || !m_brushPresets->currentData().toBool())
            return;

        const QString name = m_brushPresets->currentText();
        if (name.compare(m_activeBrushPresetName, Qt::CaseInsensitive) != 0)
            return;
        for (const BrushPreset &preset : m_brushPresetStore.presets()) {
            if (preset.name.compare(name, Qt::CaseInsensitive) == 0) {
                if (m_brushPresetStore.save(preset.name, m_canvas->settings(),
                                            preset.category)) {
                    reloadBrushPresets(preset.name);
                    statusBar()->showMessage(tr("Predefinição atualizada."), 3000);
                }
                return;
            }
        }
    });
    connect(m_moveBrushPresetButton, &QPushButton::clicked, this, [this] {
        const int index = m_brushPresets->currentIndex();
        if (index < 0 || !m_brushPresets->currentData().toBool())
            return;
        const QString name = m_brushPresets->currentText();
        const QString category = m_brushPresetAssignmentCategory->currentData().toString();
        if (m_brushPresetStore.setCategory(name, category)) {
            m_brushPresetCategory->setCurrentIndex(
                m_brushPresetCategory->findData(category));
            reloadBrushPresets(name);
            statusBar()->showMessage(tr("Categoria do pincel atualizada."), 3000);
        }
    });
    connect(m_addBrushPresetCategoryButton, &QPushButton::clicked, this, [this] {
        bool accepted = false;
        const QString name = QInputDialog::getText(
            this, tr("Criar categoria"), tr("Nome da categoria:"),
            QLineEdit::Normal, QString(), &accepted).trimmed();
        if (!accepted)
            return;
        if (!m_brushPresetStore.addCategory(name)) {
            QMessageBox::warning(
                this, tr("Categoria não criada"),
                tr("Use um nome único de até 24 caracteres. O limite é de 20 categorias personalizadas."));
            return;
        }
        reloadBrushPresetCategories();
        const int categoryIndex = m_brushPresetAssignmentCategory->findText(
            name, Qt::MatchFixedString);
        if (categoryIndex >= 0)
            m_brushPresetAssignmentCategory->setCurrentIndex(categoryIndex);
        statusBar()->showMessage(tr("Categoria criada. Selecione um preset personalizado e use Mover."), 4000);
    });
    connect(m_deleteBrushPresetButton, &QPushButton::clicked, this, [this] {
        if (m_brushPresets->currentIndex() < 0
            || !m_brushPresets->currentData().toBool()) {
            return;
        }
        const QString name = m_brushPresets->currentText();
        if (QMessageBox::question(
                this, tr("Excluir predefinição"),
                tr("Deseja excluir a predefinição “%1”?").arg(name))
            != QMessageBox::Yes) {
            return;
        }
        if (m_brushPresetStore.remove(name)) {
            const bool removedActive =
                name.compare(m_activeBrushPresetName, Qt::CaseInsensitive) == 0;
            if (removedActive) {
                m_activeBrushPresetName.clear();
                m_brushPresetSearch->clear();
                m_brushPresetCategory->setCurrentIndex(
                    m_brushPresetCategory->findData(QString()));
            }
            reloadBrushPresets(removedActive ? QStringLiteral("Pincel básico") : QString());
            if (removedActive)
                activateBrushPreset(m_brushPresets->currentIndex());
            statusBar()->showMessage(tr("Predefinição excluída."), 3000);
        }
    });

    reloadBrushPresets();
    activateBrushPreset(m_brushPresets->currentIndex());

    QFrame *brushPanel = m_panels[int(Panel::Brush)];
    for (QSlider *control : brushPanel->findChildren<QSlider *>()) {
        connect(control, &QSlider::valueChanged, this,
                [this](int) { refreshBrushPreview(); });
    }
    for (QComboBox *control : brushPanel->findChildren<QComboBox *>()) {
        connect(control, qOverload<int>(&QComboBox::currentIndexChanged), this,
                [this](int) { refreshBrushPreview(); });
    }
    for (QCheckBox *control : brushPanel->findChildren<QCheckBox *>()) {
        connect(control, &QCheckBox::toggled, this,
                [this](bool) { refreshBrushPreview(); });
    }
    refreshBrushPreview();

    auto *layersLayout = make(Panel::Layers, tr("Camadas"), QSize(340, 580));
    {
        // Em janelas baixas os controles do rodapé continuam alcançáveis, rolando.
        auto *layersScroll = new QScrollArea;
        layersScroll->setObjectName(QStringLiteral("layersPanelScroll"));
        layersScroll->setWidgetResizable(true);
        layersScroll->setFrameShape(QFrame::NoFrame);
        layersScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        auto *layerPanel = new LayerPanel(m_doc, m_canvas);
        layerPanel->setMinimumHeight(520);
        layersScroll->setWidget(layerPanel);
        layersLayout->addWidget(layersScroll, 1);
    }
    for (QFrame *frame : m_panels)
        if (frame)
            UiKit::addSliderValues(frame);

    auto *navigatorLayout = make(Panel::Navigator, tr("Navegador"), QSize(300, 260));
    navigatorLayout->addWidget(makeNavigatorPanel(m_doc, m_canvas), 1);

    m_historyDock = new QDockWidget(tr("Histórico"), this);
    m_historyDock->setObjectName(QStringLiteral("historyDock"));
    m_historyDock->setFeatures(QDockWidget::DockWidgetClosable
                               | QDockWidget::DockWidgetMovable
                               | QDockWidget::DockWidgetFloatable);
    m_historyDock->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);
    m_historyDock->setMinimumWidth(220);
    m_historyDock->setMinimumHeight(220);
    m_historyView = new QUndoView(m_doc->undoStack(), m_historyDock);
    m_historyView->setObjectName(QStringLiteral("historyView"));
    m_historyView->setEmptyLabel(tr("Nenhuma operação no histórico."));
    m_historyDock->setWidget(m_historyView);
    addDockWidget(Qt::RightDockWidgetArea, m_historyDock);
    tabifyDockWidget(m_panelDocks[int(Panel::Layers)], m_historyDock);
    m_historyDock->hide();

    QMenu *panelsMenu = m_menu->addMenu(tr("Janela"));
    panelsMenu->setObjectName(QStringLiteral("windowMenu"));
    const char *panelNames[] = {"Ferramentas", "Pincéis", "Cor", "Camadas", "Simetria",
                                "Navegador"};
    for (int i = 0; i < PanelCount; ++i) {
        if (!m_panelDocks[i])
            continue;
        QAction *action = m_panelDocks[i]->toggleViewAction();
        action->setText(tr(panelNames[i]));
        panelsMenu->addAction(action);
    }
    QAction *floatingLayersAction = new QAction(tr("Destacar painel de camadas"), this);
    floatingLayersAction->setObjectName(QStringLiteral("floatingLayerWindowAction"));
    floatingLayersAction->setCheckable(true);
    QDockWidget *layersDock = m_panelDocks[int(Panel::Layers)];
    if (layersDock) {
        floatingLayersAction->setChecked(layersDock->isFloating());
        connect(floatingLayersAction, &QAction::toggled, this,
                [layersDock](bool floating) {
            layersDock->show();
            if (layersDock->isFloating() != floating)
                layersDock->setFloating(floating);
            if (floating)
                layersDock->raise();
        });
        connect(layersDock, &QDockWidget::topLevelChanged, this,
                [floatingLayersAction](bool floating) {
            floatingLayersAction->setChecked(floating);
        });
    }
    panelsMenu->addAction(floatingLayersAction);

    QAction *historyAction = m_historyDock->toggleViewAction();
    historyAction->setObjectName(QStringLiteral("historyDockAction"));
    historyAction->setText(tr("Histórico"));
    panelsMenu->addAction(historyAction);
    panelsMenu->addSeparator();
    QAction *paletteAction = panelsMenu->addAction(tr("Paleta de comandos…"));
    paletteAction->setObjectName(QStringLiteral("commandPaletteAction"));
    paletteAction->setShortcut(QKeySequence(tr("Ctrl+K")));
    paletteAction->setShortcutContext(Qt::WindowShortcut);
    paletteAction->setProperty("paletteHidden", true);
    connect(paletteAction, &QAction::triggered, this, &MainWindow::showCommandPalette);
}

void MainWindow::showCommandPalette()
{
    auto *palette = new CommandPalette(
        m_menu, m_settings.value(QStringLiteral("palette/recent")).toStringList(), this);
    connect(palette, &CommandPalette::recentChanged, this, [this](const QStringList &recent) {
        m_settings.setValue(QStringLiteral("palette/recent"), recent);
    });
    palette->adjustSize();
    palette->move(mapToGlobal(QPoint((width() - palette->width()) / 2, 90)));
    palette->show();
    palette->raise();
}

void MainWindow::refreshBrushPreview()
{
    if (m_brushPreview && m_canvas)
        m_brushPreview->setPreview(m_canvas->settings(), m_canvas->color());
}

void MainWindow::reloadBrushPresetCategories()
{
    const QString selectedFilter = m_brushPresetCategory->currentData().toString();
    const QString selectedAssignment =
        m_brushPresetAssignmentCategory->currentData().toString();
    const QStringList categories = m_brushPresetStore.categories();

    {
        const QSignalBlocker filterBlocker(m_brushPresetCategory);
        m_brushPresetCategory->clear();
        m_brushPresetCategory->addItem(tr("Todas"), QString());
        for (const QString &category : categories)
            m_brushPresetCategory->addItem(category, category);
        int filterIndex = m_brushPresetCategory->findData(selectedFilter);
        m_brushPresetCategory->setCurrentIndex(filterIndex >= 0 ? filterIndex : 0);
        if (m_brushCategoryList) {
            const QSignalBlocker listBlocker(m_brushCategoryList);
            m_brushCategoryList->clear();
            for (int i = 0; i < m_brushPresetCategory->count(); ++i)
                m_brushCategoryList->addItem(m_brushPresetCategory->itemText(i));
            m_brushCategoryList->setCurrentRow(m_brushPresetCategory->currentIndex());
        }
    }
    {
        const QSignalBlocker assignmentBlocker(m_brushPresetAssignmentCategory);
        m_brushPresetAssignmentCategory->clear();
        for (const QString &category : categories)
            m_brushPresetAssignmentCategory->addItem(category, category);
        int assignmentIndex = m_brushPresetAssignmentCategory->findData(selectedAssignment);
        if (assignmentIndex < 0)
            assignmentIndex = m_brushPresetAssignmentCategory->findData(
                QStringLiteral("Personalizados"));
        m_brushPresetAssignmentCategory->setCurrentIndex(assignmentIndex);
    }
}

void MainWindow::reloadBrushPresets(const QString &preferredName)
{
    QString selectedName = preferredName;
    if (selectedName.isEmpty())
        selectedName = m_activeBrushPresetName;
    if (selectedName.isEmpty() && m_brushPresets->currentIndex() >= 0)
        selectedName = m_brushPresets->currentText();
    if (selectedName.isEmpty())
        selectedName = QStringLiteral("Pincel básico");

    const QString category = m_brushPresetCategory->currentData().toString();
    const QString query = m_brushPresetSearch->text().trimmed();
    const QList<BrushPreset> available = m_brushPresetStore.presets();

    int selectedIndex = -1;
    bool selectedIsCustom = false;
    bool selectedIsActive = false;
    QString selectedCategory;
    {
        const QSignalBlocker blocker(m_brushPresets);
        m_brushPresets->clear();
        for (const BrushPreset &preset : available) {
            if (!category.isEmpty() && preset.category != category)
                continue;
            if (!query.isEmpty()
                && !preset.name.contains(query, Qt::CaseInsensitive)) {
                continue;
            }

            const int itemIndex = m_brushPresets->count();
            m_brushPresets->addItem(brushPresetIcon(preset), preset.name,
                                    !preset.builtIn);
            m_brushPresets->setItemData(itemIndex,
                tr("Categoria: %1").arg(preset.category), Qt::ToolTipRole);
            m_brushPresets->setItemData(itemIndex, qRound(preset.settings.size),
                                        BrushSizeRole);
            if (preset.name.compare(selectedName, Qt::CaseInsensitive) == 0) {
                selectedIndex = itemIndex;
                selectedIsCustom = !preset.builtIn;
                selectedIsActive =
                    preset.name.compare(m_activeBrushPresetName, Qt::CaseInsensitive) == 0;
                selectedCategory = preset.category;
            }
        }
        m_brushPresets->setCurrentIndex(selectedIndex);
    }
    m_presetList->setCurrentIndex(m_brushPresets->model()->index(selectedIndex, 0));

    const bool hasSelection = selectedIndex >= 0;
    m_duplicateBrushPresetButton->setEnabled(hasSelection);
    m_deleteBrushPresetButton->setEnabled(hasSelection && selectedIsCustom);
    m_updateBrushPresetButton->setEnabled(
        hasSelection && selectedIsCustom && selectedIsActive);
    m_moveBrushPresetButton->setEnabled(hasSelection && selectedIsCustom);
    m_brushPresetCount->setText(
        m_brushPresets->count() > 0
            ? tr("%n predefinição(ões)", nullptr, m_brushPresets->count())
            : tr("Nenhum resultado"));
    if (hasSelection) {
        const QSignalBlocker assignmentBlocker(m_brushPresetAssignmentCategory);
        const int assignmentIndex =
            m_brushPresetAssignmentCategory->findData(selectedCategory);
        if (assignmentIndex >= 0)
            m_brushPresetAssignmentCategory->setCurrentIndex(assignmentIndex);
    }
}

void MainWindow::activateBrushPreset(int index)
{
    if (index < 0 || index >= m_brushPresets->count())
        return;

    const QString name = m_brushPresets->itemText(index);
    const QList<BrushPreset> available = m_brushPresetStore.presets();
    for (const BrushPreset &preset : available) {
        if (preset.name.compare(name, Qt::CaseInsensitive) == 0) {
            m_activeBrushPresetName = preset.name;
            m_activeBrushPresetLabel->setText(
                tr("Pincel ativo: %1").arg(preset.name));
            applyBrushSettings(preset.settings);
            m_deleteBrushPresetButton->setEnabled(!preset.builtIn);
            m_duplicateBrushPresetButton->setEnabled(true);
            m_updateBrushPresetButton->setEnabled(!preset.builtIn);
            m_moveBrushPresetButton->setEnabled(!preset.builtIn);
            const QSignalBlocker assignmentBlocker(m_brushPresetAssignmentCategory);
            const int assignmentIndex =
                m_brushPresetAssignmentCategory->findData(preset.category);
            if (assignmentIndex >= 0)
                m_brushPresetAssignmentCategory->setCurrentIndex(assignmentIndex);
            return;
        }
    }
}

void MainWindow::applyBrushSettings(const BrushSettings &requested)
{
    BrushSettings safe = requested;
    safe.size = qBound(qreal(1.0), std::isfinite(requested.size) ? requested.size : 12.0,
                       qreal(500.0));
    safe.opacity = qBound(qreal(0.0),
                           std::isfinite(requested.opacity) ? requested.opacity : 1.0,
                           qreal(1.0));
    safe.hardness = qBound(qreal(0.0),
                           std::isfinite(requested.hardness) ? requested.hardness : 0.8,
                           qreal(1.0));
    safe.spacing = qBound(qreal(5.0),
                           std::isfinite(requested.spacing) ? requested.spacing : 8.0,
                           qreal(300.0));
    safe.scatterAmount = qBound(
        qreal(0.0), std::isfinite(requested.scatterAmount)
            ? requested.scatterAmount : qreal(0.0), qreal(100.0));
    safe.scatterCount = qBound(1, requested.scatterCount, 16);
    safe.sizeVariation = qBound(
        qreal(0.0), std::isfinite(requested.sizeVariation)
            ? requested.sizeVariation : qreal(0.0), qreal(100.0));
    safe.rotationVariation = qBound(
        qreal(0.0), std::isfinite(requested.rotationVariation)
            ? requested.rotationVariation : qreal(0.0), qreal(180.0));
    safe.hueVariation = qBound(
        qreal(0.0), std::isfinite(requested.hueVariation)
            ? requested.hueVariation : qreal(0.0), qreal(180.0));
    safe.saturationVariation = qBound(
        qreal(0.0), std::isfinite(requested.saturationVariation)
            ? requested.saturationVariation : qreal(0.0), qreal(100.0));
    safe.valueVariation = qBound(
        qreal(0.0), std::isfinite(requested.valueVariation)
            ? requested.valueVariation : qreal(0.0), qreal(100.0));
    safe.colorPickup = qBound(
        qreal(0.0), std::isfinite(requested.colorPickup)
            ? requested.colorPickup : qreal(0.0), qreal(100.0));
    safe.colorPickupVisibleLayers = requested.colorPickupVisibleLayers;
    safe.wetMix = qBound(
        qreal(0.0), std::isfinite(requested.wetMix)
            ? requested.wetMix : qreal(0.0), qreal(100.0));
    safe.pressureSizeMinimum = qBound(
        qreal(0.0), std::isfinite(requested.pressureSizeMinimum)
            ? requested.pressureSizeMinimum : qreal(5.0), qreal(100.0));
    safe.pressureOpacityMinimum = qBound(
        qreal(0.0), std::isfinite(requested.pressureOpacityMinimum)
            ? requested.pressureOpacityMinimum : qreal(0.0), qreal(100.0));
    safe.pressureHardnessMinimum = qBound(
        qreal(0.0), std::isfinite(requested.pressureHardnessMinimum)
            ? requested.pressureHardnessMinimum : qreal(0.0), qreal(100.0));
    safe.tiltShapeMinimum = qBound(
        qreal(10.0), std::isfinite(requested.tiltShapeMinimum)
            ? requested.tiltShapeMinimum : qreal(35.0), qreal(100.0));
    safe.fadeStart = qBound(qreal(0.0),
        std::isfinite(requested.fadeStart) ? requested.fadeStart : qreal(0.0), qreal(500.0));
    safe.fadeEnd = qBound(qreal(0.0),
        std::isfinite(requested.fadeEnd) ? requested.fadeEnd : qreal(0.0), qreal(500.0));
    safe.stabilizer = qBound(qreal(0.0),
        std::isfinite(requested.stabilizer) ? requested.stabilizer : qreal(0.2), qreal(0.95));
    safe.constantStabilizer = qBound(qreal(0.0),
        std::isfinite(requested.constantStabilizer) ? requested.constantStabilizer : qreal(0.0),
        qreal(100.0));
    safe.fastStabilizer = qBound(qreal(0.0),
        std::isfinite(requested.fastStabilizer) ? requested.fastStabilizer : qreal(0.0),
        qreal(100.0));
    safe.textureIntensity = qBound(
        qreal(0.0), std::isfinite(requested.textureIntensity)
            ? requested.textureIntensity : qreal(0.0), qreal(100.0));
    const int texturePattern = static_cast<int>(requested.texturePattern);
    safe.texturePattern = texturePattern >= 0 && texturePattern <= 4
        ? requested.texturePattern : BrushTexturePattern::None;
    safe.customTexture = normalizeBrushTextureImage(requested.customTexture);
    safe.textureScale = qBound(
        qreal(25.0), std::isfinite(requested.textureScale)
            ? requested.textureScale : qreal(100.0), qreal(400.0));
    safe.tipRotation = qBound(qreal(0.0),
                              std::isfinite(requested.tipRotation) ? requested.tipRotation : 0.0,
                              qreal(359.0));
    const int tipShape = static_cast<int>(requested.tipShape);
    safe.tipShape = tipShape >= 0 && tipShape <= 2
        ? requested.tipShape : BrushTipShape::Round;
    const int pressureCurve = static_cast<int>(requested.pressureCurve);
    safe.pressureCurve = pressureCurve >= int(PressureCurve::Linear)
        && pressureCurve <= int(PressureCurve::S)
        ? requested.pressureCurve : PressureCurve::Linear;
    safe.pressureSizeCurve = normalizeBrushPressureCurve(requested.pressureSizeCurve);
    safe.pressureOpacityCurve = normalizeBrushPressureCurve(requested.pressureOpacityCurve);
    if (!requested.customTip.isNull()
        && requested.customTip.width() <= 256 && requested.customTip.height() <= 256
        && static_cast<qint64>(requested.customTip.width()) * requested.customTip.height() <= 65536) {
        safe.customTip = requested.customTip.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    } else {
        safe.customTip = QImage();
    }

    safe.mirrorVertical = m_canvas->settings().mirrorVertical;
    safe.radial = m_canvas->settings().radial;
    safe.tileX = m_canvas->settings().tileX;
    safe.tileY = m_canvas->settings().tileY;
    if (!m_canvas->transforming())
        m_canvas->finishInteraction();
    m_size->setValue(qRound(safe.size));
    m_opacity->setValue(qRound(safe.opacity * 100.0));
    m_hardness->setValue(qRound(safe.hardness * 100.0));
    m_rotation->setValue(qRound(safe.tipRotation));
    m_spacing->setValue(qRound(safe.spacing));
    m_scatterAmount->setValue(qRound(safe.scatterAmount));
    m_scatterCount->setValue(safe.scatterCount);
    m_sizeVariation->setValue(qRound(safe.sizeVariation));
    m_rotationVariation->setValue(qRound(safe.rotationVariation));
    m_hueVariation->setValue(qRound(safe.hueVariation));
    m_saturationVariation->setValue(qRound(safe.saturationVariation));
    m_valueVariation->setValue(qRound(safe.valueVariation));
    m_colorPickup->setValue(qRound(safe.colorPickup));
    m_colorPickupVisibleLayers->setChecked(safe.colorPickupVisibleLayers);
    m_wetMix->setValue(qRound(safe.wetMix));
    m_fadeStart->setValue(qRound(safe.fadeStart));
    m_fadeEnd->setValue(qRound(safe.fadeEnd));
    m_stabilizer->setValue(qRound(safe.stabilizer * 100.0));
    m_constantStabilizer->setValue(qRound(safe.constantStabilizer));
    m_fastStabilizer->setValue(qRound(safe.fastStabilizer));
    m_disableStrokePrediction->setChecked(safe.disableStrokePrediction);
    const bool hasPressureSizeCurve = !safe.pressureSizeCurve.isEmpty();
    const bool hasPressureOpacityCurve = !safe.pressureOpacityCurve.isEmpty();
    m_pressureSizeCurveButton->setText(hasPressureSizeCurve
        ? tr("Editar curva… (personalizada)") : tr("Editar curva… (padrão)"));
    m_pressureOpacityCurveButton->setText(hasPressureOpacityCurve
        ? tr("Editar curva… (personalizada)") : tr("Editar curva… (padrão)"));
    m_pressureSizeCurveResetButton->setEnabled(hasPressureSizeCurve);
    m_pressureOpacityCurveResetButton->setEnabled(hasPressureOpacityCurve);
    m_texturePattern->setCurrentIndex(
        m_texturePattern->findData(int(safe.texturePattern)));
    m_textureIntensity->setValue(qRound(safe.textureIntensity));
    m_textureScale->setValue(qRound(safe.textureScale));
    const bool hasCustomTexture = !safe.customTexture.isNull();
    m_texturePattern->setEnabled(!hasCustomTexture);
    m_clearCustomTextureButton->setEnabled(hasCustomTexture);
    m_invertCustomTextureButton->setEnabled(hasCustomTexture);
    m_customTextureInfo->setText(hasCustomTexture
        ? tr("%1 × %2 px").arg(safe.customTexture.width())
              .arg(safe.customTexture.height())
        : tr("Nenhuma"));
    m_tipShape->setCurrentIndex(m_tipShape->findData(int(safe.tipShape)));
    const bool hasCustomTip = !safe.customTip.isNull();
    m_tipShape->setEnabled(!hasCustomTip);
    m_clearCustomTipButton->setEnabled(hasCustomTip);
    m_editCustomTipButton->setEnabled(hasCustomTip);
    m_customTipInfo->setText(hasCustomTip
        ? tr("%1 × %2 px").arg(safe.customTip.width()).arg(safe.customTip.height())
        : tr("Nenhuma"));
    m_pressureSize->setChecked(safe.pressureSize);
    m_pressureOpacity->setChecked(safe.pressureOpacity);
    m_pressureSizeMinimum->setValue(qRound(safe.pressureSizeMinimum));
    m_pressureOpacityMinimum->setValue(qRound(safe.pressureOpacityMinimum));
    m_pressureSizeMinimum->setEnabled(safe.pressureSize);
    m_pressureOpacityMinimum->setEnabled(safe.pressureOpacity);
    m_pressureHardness->setChecked(safe.pressureHardness);
    m_pressureHardness->setEnabled(safe.customTip.isNull());
    m_pressureHardnessMinimum->setValue(qRound(safe.pressureHardnessMinimum));
    m_pressureHardnessMinimum->setEnabled(
        safe.pressureHardness && safe.customTip.isNull());
    m_tiltAffectsShape->setChecked(safe.tiltAffectsShape);
    m_tiltAffectsShape->setEnabled(safe.customTip.isNull());
    m_tiltShapeMinimum->setValue(qRound(safe.tiltShapeMinimum));
    m_tiltShapeMinimum->setEnabled(
        safe.tiltAffectsShape && safe.customTip.isNull());
    m_pressureCurve->setCurrentIndex(m_pressureCurve->findData(int(safe.pressureCurve)));
    m_rotationFollowsDirection->setChecked(safe.rotationFollowsDirection);
    m_rotationFollowsStylus->setChecked(safe.rotationFollowsStylus);
    m_rotationFollowsTilt->setChecked(safe.rotationFollowsTilt);
    m_antialias->setChecked(safe.antialias);
    m_mirror->setChecked(safe.mirror);
    m_canvas->settings() = safe;
    m_canvas->update();
    refreshBrushPreview();
}

void MainWindow::reloadColorPalettes(const QString &preferredName)
{
    if (!m_colorPaletteCombo)
        return;
    const QString preferred = preferredName.isEmpty()
        ? m_colorPaletteCombo->currentText() : preferredName;
    const QSignalBlocker blocker(m_colorPaletteCombo);
    m_colorPaletteCombo->clear();
    for (const ColorPalette &palette : m_colorPaletteStore.palettes())
        m_colorPaletteCombo->addItem(palette.name);
    int index = m_colorPaletteCombo->findText(preferred, Qt::MatchFixedString);
    if (index < 0 && m_colorPaletteCombo->count() > 0)
        index = 0;
    m_colorPaletteCombo->setCurrentIndex(index);
    refreshColorPalette();
}

void MainWindow::refreshColorPalette()
{
    if (!m_paletteSwatchesLayout)
        return;
    while (QLayoutItem *item = m_paletteSwatchesLayout->takeAt(0)) {
        delete item->widget();
        delete item;
    }
    const QString name = m_colorPaletteCombo
        ? m_colorPaletteCombo->currentText() : QString();
    const QList<ColorPalette> palettes = m_colorPaletteStore.palettes();
    const auto found = std::find_if(palettes.cbegin(), palettes.cend(),
        [&name](const ColorPalette &palette) { return palette.name == name; });
    if (found == palettes.cend()) {
        m_addPaletteColorButton->setEnabled(false);
        m_removePaletteColorButton->setEnabled(false);
        m_deletePaletteButton->setEnabled(false);
        return;
    }
    const bool editable = !found->builtIn;
    m_addPaletteColorButton->setEnabled(editable
        && found->colors.size() < ColorPaletteStore::MaxColorsPerPalette);
    m_removePaletteColorButton->setEnabled(editable && !found->colors.isEmpty());
    m_deletePaletteButton->setEnabled(editable);
    if (found->colors.isEmpty()) {
        auto *empty = new QLabel(tr("Adicione cores a esta paleta."));
        empty->setObjectName(QStringLiteral("emptyColorPaletteLabel"));
        m_paletteSwatchesLayout->addWidget(empty, 0, 0, 1, 6);
        return;
    }
    constexpr int Columns = 6;
    for (int i = 0; i < found->colors.size(); ++i) {
        const QColor color = found->colors.at(i);
        auto *button = new QToolButton(m_paletteSwatchWidget);
        button->setObjectName(QStringLiteral("paletteSwatchButton"));
        button->setProperty("colorHex", color.name(QColor::HexArgb));
        button->setToolTip(color.name(QColor::HexArgb));
        button->setAccessibleName(tr("Selecionar cor %1").arg(color.name()));
        button->setFixedSize(28, 28);
        button->setStyleSheet(QStringLiteral(
            "QToolButton { background: %1; border: 1px solid #777; border-radius: 4px; }"
            "QToolButton:hover { border: 2px solid palette(highlight); }")
            .arg(color.name(QColor::HexArgb)));
        connect(button, &QToolButton::clicked, this, [this, color] {
            setColor(color);
            addRecentColor(color);
        });
        m_paletteSwatchesLayout->addWidget(button, i / Columns, i % Columns);
    }
}

void MainWindow::createColorPalette()
{
    bool accepted = false;
    const QString name = QInputDialog::getText(
        this, tr("Nova paleta"), tr("Nome da paleta:"),
        QLineEdit::Normal, QString(), &accepted);
    if (!accepted)
        return;
    if (!m_colorPaletteStore.create(name)) {
        statusBar()->showMessage(tr("Nome inválido ou já utilizado."), 3000);
        return;
    }
    reloadColorPalettes(name.trimmed());
}

void MainWindow::addColorToPalette()
{
    const QString name = m_colorPaletteCombo->currentText();
    if (!m_colorPaletteStore.addColor(name, m_canvas->color())) {
        statusBar()->showMessage(
            tr("Não foi possível adicionar: cor repetida ou limite atingido."), 3000);
        return;
    }
    refreshColorPalette();
}

void MainWindow::removeLastPaletteColor()
{
    const QString name = m_colorPaletteCombo->currentText();
    const QList<ColorPalette> palettes = m_colorPaletteStore.palettes();
    const auto found = std::find_if(palettes.cbegin(), palettes.cend(),
        [&name](const ColorPalette &palette) { return palette.name == name; });
    if (found == palettes.cend() || found->colors.isEmpty()
        || !m_colorPaletteStore.removeColor(name, found->colors.size() - 1)) {
        statusBar()->showMessage(tr("Não há cor personalizada para remover."), 2500);
        return;
    }
    refreshColorPalette();
}

void MainWindow::importColorPalette()
{
    const QString path = QFileDialog::getOpenFileName(
        this, tr("Importar paleta"), QString(),
        tr("Paletas (*.gpl);;Todos os arquivos (*)"));
    if (path.isEmpty())
        return;

    QString importedName;
    if (!m_colorPaletteStore.importGpl(path, &importedName)) {
        QMessageBox::warning(
            this, tr("Importar paleta"),
            tr("O arquivo não é uma paleta válida, tem cores demais ou usa um nome já existente."));
        return;
    }
    reloadColorPalettes(importedName);
    statusBar()->showMessage(tr("Paleta importada: %1").arg(importedName), 3000);
}

void MainWindow::exportColorPalette()
{
    const QString name = m_colorPaletteCombo->currentText();
    if (name.isEmpty())
        return;
    QString suggested = name;
    const QString forbidden = QStringLiteral("\\\\/:*?\"<>|");
    for (QChar &character : suggested) {
        if (forbidden.contains(character))
            character = QLatin1Char('_');
    }
    const QString path = QFileDialog::getSaveFileName(
        this, tr("Exportar paleta"), suggested + QStringLiteral(".gpl"),
        tr("Paletas (*.gpl)"));
    if (path.isEmpty())
        return;
    if (!m_colorPaletteStore.exportGpl(name, path)) {
        QMessageBox::warning(
            this, tr("Exportar paleta"),
            tr("Não foi possível salvar a paleta selecionada."));
        return;
    }
    statusBar()->showMessage(tr("Paleta exportada."), 3000);
}

void MainWindow::generatePaletteHarmony()
{
    const QString paletteName = m_colorPaletteCombo->currentText();
    const ColorHarmony harmony =
        static_cast<ColorHarmony>(m_colorHarmonyCombo->currentData().toInt());
    const QList<QColor> colors = generateColorHarmony(m_canvas->color(), harmony);
    if (!m_colorPaletteStore.addColors(paletteName, colors)) {
        statusBar()->showMessage(
            tr("Selecione uma paleta personalizada com espaço disponível."),
            3000);
        return;
    }
    refreshColorPalette();
    statusBar()->showMessage(tr("Harmonia adicionada à paleta."), 3000);
}

void MainWindow::deleteColorPalette()
{
    const QString name = m_colorPaletteCombo->currentText();
    if (!m_colorPaletteStore.remove(name)) {
        statusBar()->showMessage(tr("As paletas iniciais não podem ser excluídas."), 2500);
        return;
    }
    reloadColorPalettes();
}

void MainWindow::setColor(const QColor &color)
{
    if (!color.isValid())
        return;
    m_canvas->setColor(color);
    if (m_picker->color().rgba() != color.rgba())
        m_picker->setColor(color);
    if (m_colorSliders && m_colorSliders->color().rgba() != color.rgba())
        m_colorSliders->setColor(color);
    m_swatch->setText(color.name(QColor::HexArgb).toUpper());
    const QString rgba = QStringLiteral("rgba(%1, %2, %3, %4)")
        .arg(color.red()).arg(color.green()).arg(color.blue())
        .arg(color.alphaF(), 0, 'f', 3);
    m_swatch->setStyleSheet(
        QStringLiteral("background:%1; color:%2; padding:5px; "
                       "border:1px solid #55555f; border-radius:6px;")
            .arg(rgba, color.lightness() > 127 ? "black" : "white"));

    QPixmap pixmap(64, 64);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(Qt::white, 4));
    painter.setBrush(color);
    painter.drawEllipse(QRectF(4, 4, 56, 56));
    painter.end();
    m_panelButtons[int(Panel::Color)]->setIcon(QIcon(pixmap));
    refreshBrushPreview();
    if (m_recordColorHistory)
        addRecentColor(color);
}

void MainWindow::addRecentColor(const QColor &color)
{
    if (!color.isValid())
        return;
    if (!m_recent.isEmpty() && m_recent.first() == color)
        return;

    m_recent.removeAll(color);
    m_recent.prepend(color);
    while (m_recent.size() > 100)
        m_recent.removeLast();

    QStringList stored;
    stored.reserve(m_recent.size());
    for (const QColor &recent : std::as_const(m_recent))
        stored.append(recent.name(QColor::HexArgb));
    m_settings.setValue(QStringLiteral("color/recentColors"), stored);
    refreshRecentColors();
}

void MainWindow::refreshRecentColors()
{
    if (!m_recentLayout)
        return;
    while (QLayoutItem *item = m_recentLayout->takeAt(0)) {
        if (QWidget *widget = item->widget())
            delete widget;
        delete item;
    }

    constexpr int Columns = 8;
    for (int i = 0; i < m_recent.size(); ++i) {
        const QColor color = m_recent.at(i);
        auto *button = new QToolButton;
        button->setObjectName(QStringLiteral("recentColorButton_%1").arg(i));
        button->setFixedSize(25, 25);
        button->setFocusPolicy(Qt::NoFocus);
        button->setAccessibleName(tr("Cor recente %1").arg(color.name(QColor::HexArgb)));
        button->setToolTip(color.name(QColor::HexArgb).toUpper());
        const QString rgba = QStringLiteral("rgba(%1, %2, %3, %4)")
            .arg(color.red()).arg(color.green()).arg(color.blue())
            .arg(color.alphaF(), 0, 'f', 3);
        button->setStyleSheet(
            QStringLiteral("background-color:%1; border:1px solid #777; border-radius:12px;")
                .arg(rgba));
        connect(button, &QToolButton::clicked, this, [this, color] { setColor(color); });
        m_recentLayout->addWidget(button, i / Columns, i % Columns);
    }
}

void MainWindow::setSecondaryColor(const QColor &color)
{
    if (!color.isValid())
        return;
    m_secondary = color;
    m_canvas->setSecondaryColor(color);
    if (!m_secondarySwatch)
        return;
    const QString foreground = color.lightness() > 127 ? QStringLiteral("#17171b")
                                                         : QStringLiteral("#ffffff");
    m_secondarySwatch->setText(color.name(QColor::HexArgb).toUpper());
    const QString rgba = QStringLiteral("rgba(%1, %2, %3, %4)")
        .arg(color.red()).arg(color.green()).arg(color.blue())
        .arg(color.alphaF(), 0, 'f', 3);
    m_secondarySwatch->setStyleSheet(
        QStringLiteral("background:%1; color:%2; padding:5px; border:1px solid #55555f;")
            .arg(rgba, foreground));
}

void MainWindow::swapColors()
{
    const QColor previous = m_canvas->color();
    const QColor next = m_canvas->secondaryColor();
    setColor(next);
    setSecondaryColor(previous);
}

void MainWindow::resetColors()
{
    setColor(Qt::black);
    setSecondaryColor(Qt::white);
}

void MainWindow::newDocument()
{
    NewCanvasDialog dialog(this);
    if (dialog.exec() != QDialog::Accepted || !confirmDiscard())
        return;

    m_captureTimer.stop();
    finishCaptureSegment();
    if (m_recordAction)
        m_recordAction->setChecked(false);
    m_recorder.clear();
    m_projectSnapshotLimitWarned = false;
    m_recordingActiveElapsedMs = 0;
    m_recordingSaved = true;
    refreshRecordingActions();
    m_doc->reset(dialog.canvasSize(), dialog.backgroundColor());
    m_canvas->clearSelection();
    setProjectPath(QString());
    setQuickWheelUsageScope(QString(), false);
    m_canvas->fitToWindow();
    if (m_recordAction)
        m_recordAction->setChecked(true); // novos desenhos já começam a gerar speedpaint
}
void MainWindow::open()
{
    const QString initialDirectory = !m_path.isEmpty()
        ? QFileInfo(m_path).absolutePath() : m_defaultProjectFolder;
    const QString path = QFileDialog::getOpenFileName(
        this, tr("Abrir"), initialDirectory,
        tr("Projetos, gravações e imagens (*.aris *.speedpaint *.psd *.png *.jpg *.jpeg *.bmp)"));
    if (!path.isEmpty())
        openPath(path);
}

void MainWindow::initializeNewDocument(const QSize &size, const QColor &background)
{
    m_captureTimer.stop();
    finishCaptureSegment();
    if (m_recordAction)
        m_recordAction->setChecked(false);
    m_recorder.clear();
    m_recordingActiveElapsedMs = 0;
    m_recordingSaved = true;
    refreshRecordingActions();
    m_doc->reset(size, background);
    m_canvas->clearSelection();
    setProjectPath(QString());
    setQuickWheelUsageScope(QString(), false);
    m_canvas->fitToWindow();
    if (m_recordAction)
        m_recordAction->setChecked(true);
}

void MainWindow::startAnimation(int framesPerSecond)
{
    AnimationSettings settings = m_doc->animation();
    settings.enabled = true;
    settings.fps = framesPerSecond;
    m_doc->loadAnimation(settings); // faz parte da criação do documento: sem desfazer
    m_doc->undoStack()->clear();
    statusBar()->showMessage(tr("Animação criada: desenhe o primeiro quadro e adicione os próximos na linha do tempo."), 8000);
}

void MainWindow::startManuscript()
{
    MangaUi::populateManuscript(this, *m_doc, Manga::Manuscript(), 3, 2, true);
    m_doc->undoStack()->clear();
    m_canvas->fitToWindow();
}

void MainWindow::openReferenceFile()
{
    m_canvas->finishInteraction();
    const QString path = QFileDialog::getOpenFileName(
        this, tr("Abrir imagem de referência"), QString(),
        tr("Imagens (*.png *.jpg *.jpeg *.bmp *.webp)"));
    if (path.isEmpty())
        return;
    QImageReader reader(path);
    reader.setAutoTransform(true);
    const QSize sourceSize = reader.size();
    if (!sourceSize.isValid() || sourceSize.width() > 4096
        || sourceSize.height() > 4096
        || static_cast<qint64>(sourceSize.width()) * sourceSize.height() > 16777216) {
        QMessageBox::warning(this, tr("Imagem inválida"),
            tr("A imagem de referência deve ter no máximo 4096 × 4096 pixels e 16 milhões de pixels no total."));
        return;
    }
    const QImage image = reader.read();
    if (!useReferenceImage(image, QFileInfo(path).fileName())) {
        QMessageBox::warning(this, tr("Falha ao abrir imagem"),
            reader.errorString().isEmpty()
                ? tr("Não foi possível preparar a imagem de referência.")
                : reader.errorString());
    }
}

void MainWindow::pasteReferenceImage()
{
    const QImage image = QGuiApplication::clipboard()->image();
    if (image.isNull()) {
        statusBar()->showMessage(tr("Não há imagem na área de transferência."), 4000);
        return;
    }
    if (!useReferenceImage(image, tr("Imagem colada")))
        QMessageBox::warning(this, tr("Imagem inválida"),
            tr("A imagem de referência deve ter no máximo 4096 × 4096 pixels e 16 milhões de pixels no total."));
}

bool MainWindow::useReferenceImage(const QImage &image, const QString &name)
{
    if (image.isNull())
        return false;
    if (!m_referencePanel)
        showReferencePanel();

    QString error;
    if (!m_referencePanel->addReferenceImage(image, name, &error)) {
        if (!error.isEmpty())
            statusBar()->showMessage(error, 6000);
        return false;
    }

    syncReferenceActions();
    statusBar()->showMessage(
        tr("Referência adicionada. Use os controles do painel para alternar, ajustar ou capturar cores."), 5000);
    return true;
}

void MainWindow::clearReferenceImage()
{
    const bool removed = m_referencePanel
        ? m_referencePanel->removeCurrentReference() : false;
    if (!removed && m_canvas->hasReferenceImage())
        m_canvas->clearReferenceImage();
    syncReferenceActions();
}

void MainWindow::syncReferenceActions()
{
    const bool has = m_canvas->hasReferenceImage();
    const bool visible = has && m_canvas->referenceVisible();
    for (QAction *action : findChildren<QAction *>()) {
        if (!action->property("referenceAction").toBool())
            continue;
        action->setEnabled(has);
        if (action->isCheckable()) {
            const QSignalBlocker blocker(action);
            action->setChecked(visible);
        }
    }
}

void MainWindow::showViewOptions(QWidget *anchor)
{
    auto guideLayers = [this] {
        QVector<int> found;
        for (int i = 0; i < m_doc->layerCount(); ++i)
            if (m_doc->layer(i).name == tr("Guias do manuscrito"))
                found.append(i);
        return found;
    };
    auto *popup = new ViewOptionsPopup(this);
    popup->setAttribute(Qt::WA_DeleteOnClose);
    const QVector<int> guides = guideLayers();
    popup->setState(m_canvas->referenceVisible(), m_canvas->hasReferenceImage(),
                    m_canvas->gridVisible(), m_canvas->gridSpacing(),
                    !guides.isEmpty() && m_doc->layer(guides.first()).visible, !guides.isEmpty(),
                    ViewOptionsPopup::Zoom(m_canvas->zoomRenderMode()));
    connect(popup, &ViewOptionsPopup::referenceToggled, this,
            [this](bool on) {
        m_canvas->setReferenceVisible(on);
        if (m_referencePanel)
            m_referencePanel->refresh();
        syncReferenceActions();
    });
    connect(popup, &ViewOptionsPopup::referenceSettingsRequested, this,
            [this] { showReferencePanel(); });
    connect(popup, &ViewOptionsPopup::gridToggled, this,
            [this](bool on) { m_gridAction->setChecked(on); });
    connect(popup, &ViewOptionsPopup::gridSpacingChanged, this, [this](int spacing) {
        if (auto *action = findChild<QAction *>(QStringLiteral("gridSpacing%1Action").arg(spacing)))
            action->trigger();
    });
    connect(popup, &ViewOptionsPopup::guidesToggled, this, [this, guideLayers](bool on) {
        for (int i : guideLayers())
            m_doc->setLayerVisible(i, on);
    });
    connect(popup, &ViewOptionsPopup::zoomModeChanged, this,
            [this](int mode) { m_canvas->setZoomRenderMode(mode); });
    popup->adjustSize();
    popup->move(anchor->mapToGlobal(QPoint(anchor->width() - popup->width(), anchor->height() + 4)));
    popup->show();
}

void MainWindow::showReferencePanel()
{
    if (!m_referencePanel) {
        m_referencePanel = new ReferencePanel(m_canvas, this);
        connect(m_referencePanel, &ReferencePanel::openRequested, this, [this] { openReferenceFile(); });
        connect(m_referencePanel, &ReferencePanel::pasteRequested, this, [this] { pasteReferenceImage(); });
        connect(m_referencePanel, &ReferencePanel::removeRequested,
                this, &MainWindow::clearReferenceImage);
        connect(m_referencePanel, &ReferencePanel::colorPicked,
                this, &MainWindow::setColor);
        connect(m_referencePanel, &ReferencePanel::referenceStateChanged,
                this, [this](bool, bool) { syncReferenceActions(); });
        m_referencePanel->move(mapToGlobal(QPoint(width() - 360, 120)));
    }
    m_referencePanel->show();
    m_referencePanel->raise();
    m_referencePanel->refresh();
}

void MainWindow::openPath(const QString &path)
{
    if (QFileInfo(path).suffix().compare(
            QStringLiteral("speedpaint"), Qt::CaseInsensitive) == 0) {
        ProcessRecorder recorder;
        QString recordingError;
        if (!recorder.loadArchive(path, &recordingError)) {
            QMessageBox::warning(this, tr("Não foi possível abrir o processo"),
                                 recordingError);
            return;
        }
        SpeedpaintDialog playback(recorder, this);
        bool markersChanged = false;
        connect(&playback, &SpeedpaintDialog::timelineMarkersChanged, this,
                [&markersChanged] { markersChanged = true; });
        playback.exec();
        if (markersChanged) {
            QString saveError;
            if (!recorder.saveArchive(path, &saveError)) {
                QMessageBox::warning(
                    this, tr("Não foi possível salvar os capítulos"),
                    tr("As alterações nos capítulos não foram gravadas no arquivo: %1")
                        .arg(saveError));
            }
        }
        return;
    }

    // Valida e carrega o projeto em um documento temporário. O documento atual
    // só é substituído depois que o arquivo foi lido e o usuário confirmou descarte.
    Document candidate;
    QString error;
    const bool project = QFileInfo(path).suffix().compare("aris", Qt::CaseInsensitive) == 0;
    const bool ok = project ? FileIO::loadProject(candidate, path, &error)
                            : FileIO::importImage(candidate, path, &error);
    if (!ok) {
        QMessageBox::warning(this, tr("Não foi possível abrir"), error);
        return;
    }
    if (!confirmDiscard())
        return;

    m_timeline->setPlaying(false);
    m_captureTimer.stop();
    finishCaptureSegment();
    if (m_recordAction)
        m_recordAction->setChecked(false);
    m_recorder.clear();
    m_projectSnapshotLimitWarned = false;
    m_recordingActiveElapsedMs = 0;
    m_recordingSaved = true;
    m_doc->adopt(candidate);
    m_canvas->clearSelection();
    // Uma imagem importada não é sobrescrita por "Salvar": vira um novo projeto.
    setProjectPath(project ? path : QString());
    setQuickWheelUsageScope(project ? path : QString(), false);
    QString recordingStatusMessage;
    int recordingStatusDuration = 8000;
    if (project) {
        const QString archivePath = path + QStringLiteral(".speedpaint");
        const QString pendingArchivePath = archivePath + QStringLiteral(".pending");
        QString recordingError;
        bool recordingLoaded = false;
        bool recordingPromotionFailed = false;

        const bool primaryExists = QFileInfo::exists(archivePath);
        if (primaryExists)
            recordingLoaded = m_recorder.loadArchive(archivePath, &recordingError);

        // Um .pending mais recente representa uma gravação preparada por uma
        // tentativa que não concluiu a confirmação. Se for antigo, mantenha o
        // auxiliar principal: ele pode ser o resultado mais novo de um save sem
        // Speedpaint, cujo temporário antigo ainda não foi removido.
        const QFileInfo pendingInfo(pendingArchivePath);
        const QFileInfo primaryInfo(archivePath);
        const bool pendingIsNewer = pendingInfo.exists()
            && (!recordingLoaded
                || pendingInfo.lastModified() > primaryInfo.lastModified());
        if (pendingIsNewer) {
            QString pendingError;
            if (m_recorder.loadArchive(pendingArchivePath, &pendingError)) {
                recordingLoaded = true;
                QString promoteError;
                if (!AtomicFile::replaceFromFile(
                        pendingArchivePath, archivePath, &promoteError)) {
                    m_recordingSaved = false;
                    recordingPromotionFailed = true;
                    recordingError = tr("A gravação foi recuperada do temporário, "
                                        "mas não pôde ser confirmada: %1")
                        .arg(promoteError);
                } else {
                    recordingStatusMessage =
                        tr("Speedpaint recuperado do arquivo temporário.");
                    recordingStatusDuration = 5000;
                }
            } else if (!recordingLoaded) {
                if (recordingError.isEmpty()) {
                    recordingError = pendingError;
                } else {
                    recordingError = tr("Arquivo principal: %1; arquivo temporário: %2")
                        .arg(recordingError, pendingError);
                }
            } else {
                // O arquivo principal já foi validado; um temporário mais
                // recente, mas inválido, não deve bloquear a abertura.
                recordingStatusMessage =
                    tr("O Speedpaint principal foi aberto, mas o temporário mais "
                       "recente está inválido: %1").arg(pendingError);
            }
        } else if (pendingInfo.exists() && recordingLoaded
                   && pendingInfo.lastModified() == primaryInfo.lastModified()) {
            // Datas iguais não permitem estabelecer a ordem com segurança.
            // Preserve ambos para não descartar uma gravação possivelmente nova.
            recordingStatusMessage =
                tr("O Speedpaint principal foi aberto. Um temporário com a mesma "
                   "data foi mantido para verificação: %1").arg(pendingArchivePath);
        }
        // Mesmo quando os metadados indicam que o principal é mais recente,
        // mantenha o temporário antigo como cópia de segurança. Uma diferença
        // de relógio ou de resolução do sistema de arquivos não prova a ordem
        // absoluta; uma gravação bem-sucedida substituirá esse arquivo depois.

        if (!recordingLoaded && !recordingError.isEmpty()) {
            recordingStatusMessage =
                tr("O projeto abriu, mas o speedpaint não pôde ser carregado: %1")
                    .arg(recordingError);
            recordingStatusDuration = 7000;
        } else if (recordingPromotionFailed) {
            recordingStatusMessage =
                tr("Speedpaint recuperado, mas a cópia principal não foi atualizada. "
                   "Salve o projeto para confirmar a gravação: %1")
                    .arg(recordingError);
        }
    }
    refreshRecordingActions();
    m_canvas->fitToWindow();
    if (m_recordAction)
        m_recordAction->setChecked(true); // continua a gravação após abrir o projeto
    if (!m_recordingSaved)
        updateUnsavedIndicator();
    // A reativação da gravação também publica uma mensagem de status. Exiba
    // por último os avisos sobre arquivos auxiliares para que não desapareçam.
    if (!recordingStatusMessage.isEmpty())
        statusBar()->showMessage(recordingStatusMessage, recordingStatusDuration);
}

bool MainWindow::save(bool *projectSaved)
{
    if (projectSaved)
        *projectSaved = false;
    m_canvas->finishInteraction();
    // Não deixa o último estado da gravação preso no temporizador ao salvar.
    if (m_captureTimer.isActive()) {
        m_captureTimer.stop();
        captureFrame(true);
        finishCaptureSegment();
    }
    if (m_path.isEmpty())
        return saveAs();
    QString error;
    const QString archivePath = m_path + QStringLiteral(".speedpaint");
    const QString pendingArchivePath = archivePath + QStringLiteral(".pending");
    const bool hasSpeedpaint = m_recorder.frameCount() > 1;
    // Prepara o auxiliar antes de gravar o projeto. Se a exportação interna
    // falhar, nenhum dos dois arquivos do projeto atual é substituído.
    if (hasSpeedpaint && !m_recorder.saveArchive(pendingArchivePath, &error)) {
        QMessageBox::warning(this, tr("Não foi possível salvar o Speedpaint"),
                             tr("O projeto não foi substituído porque a gravação "
                                "não pôde ser preparada: %1").arg(error));
        return false;
    }
    if (!FileIO::saveProject(*m_doc, m_path, &error)) {
        // A gravação preparada é um arquivo completo. Preserve-a mesmo que o
        // projeto falhe, pois pode ser a única cópia válida do processo.
        QMessageBox::warning(this, tr("Não foi possível salvar"), error);
        return false;
    }
    // O projeto pode ter sido salvo mesmo que o auxiliar falhe depois. O
    // chamador Save As precisa saber disso para manter o destino correto.
    if (projectSaved)
        *projectSaved = true;
    if (hasSpeedpaint) {
        if (!AtomicFile::replaceFromFile(pendingArchivePath, archivePath, &error)) {
            // O arquivo preparado é uma gravação completa. Não o descarte:
            // ele pode ser a única cópia válida se o auxiliar principal estiver danificado.
            QMessageBox::warning(
                this, tr("Não foi possível atualizar o Speedpaint"),
                tr("O desenho foi salvo, mas a nova gravação não pôde ser confirmada. "
                   "O arquivo temporário foi mantido para uma nova tentativa: %1").arg(error));
            m_recordingSaved = false;
            updateUnsavedIndicator();
            return false;
        }
    } else {
        // Sem gravação atual, remova também qualquer temporário deixado por
        // uma tentativa interrompida. A abertura do projeto usa esse arquivo
        // como alternativa válida quando o auxiliar principal está ausente.
        bool staleArchivesRemoved = true;
        if (QFileInfo::exists(pendingArchivePath))
            staleArchivesRemoved = QFile::remove(pendingArchivePath)
                && staleArchivesRemoved;
        if (QFileInfo::exists(archivePath))
            staleArchivesRemoved = QFile::remove(archivePath)
                && staleArchivesRemoved;
        if (!staleArchivesRemoved) {
            QMessageBox::warning(
                this, tr("Não foi possível atualizar o speedpaint"),
                tr("O desenho foi salvo, mas uma gravação antiga ou temporária "
                   "não pôde ser removida. Feche o programa e remova os arquivos "
                   "auxiliares deste projeto antes de reutilizá-lo."));
            m_recordingSaved = false;
            updateUnsavedIndicator();
            return false;
        }
    }
    m_recordingSaved = true;
    m_doc->undoStack()->setClean();
    // A cópia de recuperação só é necessária enquanto esta versão do projeto
    // ou de seu Speedpaint ainda não foi salva no destino escolhido.
    if (m_autoSave)
        m_autoSave->remove();
    updateUnsavedIndicator();
    statusBar()->showMessage(hasSpeedpaint
        ? tr("Projeto e speedpaint salvos") : tr("Projeto salvo"), 3000);
    return true;
}

bool MainWindow::saveAs()
{
    QString initialPath = m_path;
    if (initialPath.isEmpty() && !m_defaultProjectFolder.isEmpty()) {
        QDir().mkpath(m_defaultProjectFolder);
        initialPath = QDir(m_defaultProjectFolder).filePath(tr("Sem título.aris"));
    }
    QString path = QFileDialog::getSaveFileName(this, tr("Salvar projeto"), initialPath,
                                                tr("Projeto ArisPaint (*.aris)"));
    if (path.isEmpty())
        return false;
    if (!path.endsWith(".aris", Qt::CaseInsensitive))
        path += ".aris";
    const QString previous = m_path;
    m_path = path;
    bool projectSaved = false;
    if (!save(&projectSaved)) {
        if (projectSaved) {
            // O .aris já foi confirmado, ainda que o Speedpaint tenha falhado.
            // Mantenha o vínculo com o destino realmente escrito; restaurar o
            // caminho anterior faria o próximo Salvar atingir outro documento.
            setProjectPath(path);
            setQuickWheelUsageScope(path, true);
        } else {
            m_path = previous;
        }
        return false;
    }
    setProjectPath(path);
    setQuickWheelUsageScope(path, true);
    return true;
}

void MainWindow::exportAs()
{
    QString filter;
    const QFileInfo currentProject(m_path);
    const QString baseName = m_path.isEmpty()
        ? tr("Exportação") : currentProject.completeBaseName();
    const QString initialDirectory = !m_path.isEmpty()
        ? currentProject.absolutePath() : m_defaultProjectFolder;
    const QString initialPath = initialDirectory.isEmpty()
        ? QString() : QDir(initialDirectory).filePath(baseName + QStringLiteral(".png"));
    QString path = QFileDialog::getSaveFileName(
        this, tr("Exportar imagem"), initialPath,
        tr("PNG (*.png);;PSD com camadas (*.psd);;SVG vetorial (*.svg);;JPEG (*.jpg);;BMP (*.bmp)"),
        &filter);
    if (path.isEmpty())
        return;
    if (QFileInfo(path).suffix().isEmpty())
        path += filter.startsWith("JPEG") ? ".jpg" : filter.startsWith("BMP") ? ".bmp"
            : filter.startsWith("PSD") ? ".psd" : filter.startsWith("SVG") ? ".svg" : ".png";
    QString error;
    if (QFileInfo(path).suffix().compare(QStringLiteral("svg"), Qt::CaseInsensitive) == 0) {
        QStringList notes;
        if (!SvgExport::save(*m_doc, path, &error, &notes)) {
            QMessageBox::warning(this, tr("Não foi possível exportar"), error);
            return;
        }
        statusBar()->showMessage(tr("SVG exportado"), 3000);
        if (!notes.isEmpty()) {
            QMessageBox::information(this, tr("SVG exportado com limitações"),
                                     tr("O SVG contém apenas o conteúdo vetorial:\n\n%1")
                                         .arg(notes.join(QLatin1Char('\n'))));
        }
        return;
    }
    if (!FileIO::exportImage(*m_doc, path, &error))
        QMessageBox::warning(this, tr("Não foi possível exportar"), error);
    else
        statusBar()->showMessage(tr("Imagem exportada"), 3000);
}

void MainWindow::setProjectPath(const QString &path)
{
    m_path = path;
    const QString name = path.isEmpty() ? tr("Sem título") : QFileInfo(path).fileName();
    setWindowTitle(name + QStringLiteral("[*] — ArisPaint"));
    updateUnsavedIndicator();
}

void MainWindow::updateUnsavedIndicator()
{
    const bool modified = !m_doc->undoStack()->isClean() || !m_recordingSaved;
    setWindowModified(modified);
    updateTitle();
}

void MainWindow::updateTitle()
{
    const QString name = m_path.isEmpty() ? tr("Sem título") : QFileInfo(m_path).fileName();
    const QString page = m_doc->pageCount() > 1
        ? tr(" — página %1/%2").arg(m_doc->currentPage() + 1).arg(m_doc->pageCount()) : QString();
    const bool modified = !m_doc->undoStack()->isClean() || !m_recordingSaved;
    m_title->setText(name + page + (modified ? QStringLiteral(" •") : QString()));
}

bool MainWindow::confirmDiscard()
{
    m_canvas->finishInteraction();
    const bool documentIsClean = m_doc->undoStack()->isClean();
    const bool hasUnsavedSpeedpaint = !m_recordingSaved;
    if (documentIsClean && !hasUnsavedSpeedpaint)
        return true;

    const QString prompt = hasUnsavedSpeedpaint
        ? tr("Deseja salvar o desenho e o speedpaint antes de continuar?")
        : tr("Deseja salvar o desenho antes de continuar?");
    QMessageBox box(QMessageBox::Question, tr("Alterações não salvas"),
                    prompt, QMessageBox::NoButton, this);
    QPushButton *saveButton = box.addButton(tr("Salvar"), QMessageBox::AcceptRole);
    QPushButton *discard = box.addButton(tr("Descartar"), QMessageBox::DestructiveRole);
    box.addButton(tr("Cancelar"), QMessageBox::RejectRole);
    box.exec();
    if (box.clickedButton() == saveButton)
        return save();
    return box.clickedButton() == discard;
}

void MainWindow::buildRecordingMenu(QMenu *root)
{
    m_captureTimer.setSingleShot(false);
    // Captura intermediária mais frequente para preservar movimentos rápidos.
    // O ProcessRecorder continua aplicando seu limite adaptativo de memória.
    m_captureTimer.setInterval(125);
    connect(&m_captureTimer, &QTimer::timeout, this, [this] {
        if (!m_recordAction || !m_recordAction->isChecked()) {
            m_captureTimer.stop();
            return;
        }

        captureFrame();
        // Enquanto o gesto estiver ativo, captura a evolução do traço.
        // Quando o usuário soltar, guarda o último estado e encerra o timer.
        if (!m_canvas->busy()) {
            m_captureTimer.stop();
            finishCaptureSegment();
            scheduleRecoverySave();
        }
    });
    connect(m_canvas, &Canvas::pressed, this, [this] {
        if (m_recordAction && m_recordAction->isChecked()
            && !m_captureTimer.isActive()) {
            m_captureSegmentTimer.start();
            m_captureTimer.start();
        }
    });
    connect(m_doc->undoStack(), &QUndoStack::indexChanged, this, [this] {
        if (!m_recordAction || !m_recordAction->isChecked())
            return;
        captureFrame(true); // preserva o estado final da operação sem esperar o próximo pulso
        captureProjectSnapshot(); // estado editável após a operação concluída
        if (!m_canvas->busy()) {
            m_captureTimer.stop();
            finishCaptureSegment();
        }
        // O salvamento ocorre após um curto intervalo, nunca a cada amostra.
        scheduleRecoverySave();
    });
    // Outro desenho: pausa, mas preserva o que já foi gravado.
    connect(m_doc, &Document::replaced, this, [this] {
        m_captureTimer.stop();
        finishCaptureSegment();
        if (m_recordAction->isChecked()) {
            m_recordAction->setChecked(false);
            statusBar()->showMessage(tr("Gravação pausada porque outro desenho foi aberto."), 5000);
        }
    });

    QMenu *menu = root->addMenu(tr("Speedpaint"));
    m_recordAction = menu->addAction(tr("Gravar speedpaint"));
    m_recordAction->setObjectName(QStringLiteral("recordProcessAction"));
    m_recordAction->setIcon(Icons::icon(Icons::Id::Record));
    m_recordAction->setCheckable(true);
    m_recordAction->setToolTip(
        tr("A gravação começa automaticamente em novos desenhos; use para pausar ou retomar."));
    connect(m_recordAction, &QAction::toggled, this, &MainWindow::setRecording);

    m_viewSpeedpaintAction = menu->addAction(tr("Assistir speedpaint…"));
    m_viewSpeedpaintAction->setObjectName(QStringLiteral("viewSpeedpaintAction"));
    m_viewSpeedpaintAction->setToolTip(
        tr("Reproduzir a gravação do processo deste projeto."));
    connect(m_viewSpeedpaintAction, &QAction::triggered,
            this, &MainWindow::viewSpeedpaint);
    refreshRecordingActions();

    QAction *save = menu->addAction(tr("Exportar vídeo…"));
    save->setObjectName(QStringLiteral("exportRecordingAction"));
    connect(save, &QAction::triggered, this, [this] {
        m_canvas->finishInteraction();
        exportRecording();
    });
    QAction *discard = menu->addAction(tr("Descartar gravação"));
    discard->setObjectName(QStringLiteral("discardRecordingAction"));
    connect(discard, &QAction::triggered, this, [this] { discardRecording(); });
}

void MainWindow::setRecording(bool on)
{
    if (on) {
        finishCaptureSegment();
        m_recordingActiveElapsedMs = qMax(m_recordingActiveElapsedMs,
                                           m_recorder.durationMs());
        // Inicia a linha do tempo e guarda o primeiro estado editável do projeto.
        if (m_recorder.frameCount() == 0) {
            captureFrame();
            captureProjectSnapshot(true);
        }
        statusBar()->showMessage(tr("Gravando speedpaint automaticamente."), 4000);
    } else {
        m_canvas->finishInteraction();
        if (m_captureTimer.isActive())
            m_captureTimer.stop();
        captureFrame(true);
        finishCaptureSegment();
        scheduleRecoverySave();
    }
}

qint64 MainWindow::recordingTimelineMs() const
{
    return m_recordingActiveElapsedMs
        + (m_captureSegmentTimer.isValid() ? m_captureSegmentTimer.elapsed() : 0);
}

void MainWindow::finishCaptureSegment()
{
    if (!m_captureSegmentTimer.isValid())
        return;
    m_recordingActiveElapsedMs += m_captureSegmentTimer.elapsed();
    m_captureSegmentTimer.invalidate();
}

void MainWindow::captureFrame(bool preserveFrame)
{
    const int before = m_recorder.frameCount();
    m_recorder.addFrame(m_canvas->speedpaintFrame(), recordingTimelineMs(), preserveFrame);
    // Só o quadro inicial não é um processo que valha a pena proteger.
    if (m_recorder.frameCount() != before && m_recorder.frameCount() > 1) {
        m_recordingSaved = false;
        if (m_autoSave)
            m_autoSave->markRecordingChanged();
        updateUnsavedIndicator();
    }
    refreshRecordingActions();
}

void MainWindow::captureProjectSnapshot(bool initial)
{
    if (!m_recordAction || !m_recordAction->isChecked() || m_recorder.frameCount() == 0)
        return;

    // Evita serializar documentos gigantes a cada operação. A captura visual
    // continua funcionando mesmo quando o histórico editável excede este limite.
    const QSize size = m_doc->size();
    const quint64 pixels = quint64(qMax(0, size.width()))
        * quint64(qMax(0, size.height()));
    const quint64 estimatedRasterBytes = pixels
        * quint64(qMax(1, m_doc->layerCount()))
        * quint64(qMax(1, m_doc->pageCount())) * 4ULL;
    constexpr quint64 MaxSnapshotEstimate = 96ULL * 1024ULL * 1024ULL;
    if (estimatedRasterBytes > MaxSnapshotEstimate) {
        if (!m_projectSnapshotLimitWarned) {
            statusBar()->showMessage(
                tr("A gravação visual continua ativa, mas este projeto é grande demais "
                   "para guardar etapas editáveis no Speedpaint."), 7000);
            m_projectSnapshotLimitWarned = true;
        }
        return;
    }

    QString error;
    const QByteArray snapshot = FileIO::projectData(*m_doc, true, &error);
    if (snapshot.isEmpty()
        || !m_recorder.addProjectSnapshot(snapshot, recordingTimelineMs())) {
        if (!m_projectSnapshotLimitWarned) {
            statusBar()->showMessage(
                error.isEmpty()
                    ? tr("O espaço reservado para etapas editáveis do Speedpaint foi atingido.")
                    : tr("Não foi possível guardar esta etapa editável: %1").arg(error),
                7000);
            m_projectSnapshotLimitWarned = true;
        }
        return;
    }

    m_projectSnapshotLimitWarned = false;
    if (!initial) {
        m_recordingSaved = false;
        if (m_autoSave)
            m_autoSave->markRecordingChanged();
        updateUnsavedIndicator();
    }
}

void MainWindow::refreshRecordingActions()
{
    if (m_viewSpeedpaintAction)
        m_viewSpeedpaintAction->setEnabled(m_recorder.frameCount() > 1);
}

void MainWindow::viewSpeedpaint()
{
    m_canvas->finishInteraction();
    if (m_recorder.frameCount() < 2) {
        QMessageBox::information(this, tr("Speedpaint"),
            tr("Este projeto ainda não tem uma gravação suficiente. Ative "
               "\"Gravar speedpaint\" e faça seu desenho."));
        return;
    }

    if (m_captureTimer.isActive()) {
        m_captureTimer.stop();
        captureFrame(true);
        finishCaptureSegment();
    }
    SpeedpaintDialog dialog(m_recorder, this);
    connect(&dialog, &SpeedpaintDialog::timelineMarkersChanged, this, [this] {
        m_recordingSaved = false;
        updateUnsavedIndicator();
        scheduleRecoverySave();
    });
    dialog.exec();
}

void MainWindow::exportRecording()
{
    m_canvas->finishInteraction();
    if (m_captureTimer.isActive()) {
        m_captureTimer.stop();
        captureFrame(true);
        finishCaptureSegment();
    }
    if (m_recorder.frameCount() < 2) {
        QMessageBox::information(this, tr("Speedpaint"),
                                 tr("Ainda não há speedpaint. Ative a gravação e desenhe."));
        return;
    }

    VideoExportDialog settings(m_recorder, this);
    if (settings.exec() != QDialog::Accepted)
        return;
    const VideoExportOptions exportOptions = settings.options();

    const bool hasFfmpeg = ProcessRecorder::supportsH264Export();
    const QString defaultExtension = hasFfmpeg
        ? QStringLiteral("mp4") : QStringLiteral("avi");
    const QFileInfo currentProject(m_path);
    const QString directory = !m_path.isEmpty()
        ? currentProject.absolutePath() : m_defaultProjectFolder;
    const QString suggestedName = QStringLiteral("Speedpaint.") + defaultExtension;
    const QString initialPath = directory.isEmpty()
        ? suggestedName : QDir(directory).filePath(suggestedName);
    QStringList filters;
    if (hasFfmpeg) {
        filters << tr("Vídeo MP4 (H.264) (*.mp4)")
                << tr("Vídeo MOV (H.264) (*.mov)");
    }
    filters << tr("Vídeo AVI (Motion JPEG) (*.avi)");
    QString selectedFilter = hasFfmpeg ? filters.first() : filters.last();
    QString path = QFileDialog::getSaveFileName(
        this, tr("Exportar speedpaint"), initialPath,
        filters.join(QStringLiteral(";;")), &selectedFilter);
    if (path.isEmpty())
        return;

    if (QFileInfo(path).suffix().isEmpty()) {
        if (selectedFilter.contains(QStringLiteral("*.mp4")))
            path += QStringLiteral(".mp4");
        else if (selectedFilter.contains(QStringLiteral("*.mov")))
            path += QStringLiteral(".mov");
        else
            path += QStringLiteral(".avi");
    }

    QString error;
    QProgressDialog exportProgress(
        tr("Preparando os quadros e codificando o vídeo…"),
        tr("Cancelar"), 0, 100, this);
    exportProgress.setWindowTitle(tr("Exportando speedpaint"));
    exportProgress.setWindowModality(Qt::WindowModal);
    exportProgress.setMinimumDuration(0);
    exportProgress.setAutoClose(false);
    exportProgress.setAutoReset(false);
    exportProgress.setValue(0);
    const bool exported = m_recorder.saveVideo(
        path, exportOptions, &error, [&exportProgress](int value) {
            exportProgress.setValue(value);
            return !exportProgress.wasCanceled();
        });
    const bool cancelled = exportProgress.wasCanceled();
    exportProgress.close();
    if (!exported) {
        if (cancelled)
            statusBar()->showMessage(tr("Exportação cancelada."), 4000);
        else
            QMessageBox::warning(this, tr("Falha ao exportar"), error);
        return;
    }
    // Exportar um vídeo cria uma cópia independente; não grava o arquivo
    // auxiliar .speedpaint do projeto. A gravação continua pendente até save().
    updateUnsavedIndicator();
    statusBar()->showMessage(
        tr("Speedpaint exportado em %1.").arg(QFileInfo(path).suffix().toUpper()), 4000);
}

void MainWindow::discardRecording()
{
    m_canvas->finishInteraction();
    m_captureTimer.stop();
    finishCaptureSegment();
    m_recorder.clear();
    m_recordingActiveElapsedMs = 0;
    bool archiveRemoved = true;
    if (!m_path.isEmpty()) {
        const QString archivePath = m_path + QStringLiteral(".speedpaint");
        const QString pendingArchivePath = archivePath + QStringLiteral(".pending");
        if (QFileInfo::exists(archivePath))
            archiveRemoved = QFile::remove(archivePath) && archiveRemoved;
        if (QFileInfo::exists(pendingArchivePath))
            archiveRemoved = QFile::remove(pendingArchivePath) && archiveRemoved;
    }
    m_recordingSaved = archiveRemoved;
    refreshRecordingActions();
    if (m_recordAction->isChecked())
        captureFrame();

    // A cópia de recuperação pode conter o Speedpaint antigo. Atualize-a agora,
    // não apenas no próximo tick do temporizador: uma queda imediata não deve
    // restaurar uma gravação que o usuário acabou de descartar.
    bool recoveryUpdated = true;
    QString recoveryError;
    if (m_autoSave) {
        m_autoSave->markRecordingChanged();
        recoveryUpdated = m_autoSave->saveNow(&recoveryError);
    }

    updateUnsavedIndicator();
    if (!archiveRemoved) {
        statusBar()->showMessage(
            tr("A gravação em disco não pôde ser removida."), 5000);
    } else if (!recoveryUpdated) {
        statusBar()->showMessage(
            tr("A gravação foi descartada deste projeto, mas a cópia de recuperação "
               "não foi atualizada: %1. Uma cópia antiga pode reaparecer após uma "
               "interrupção inesperada.").arg(recoveryError), 8000);
    } else {
        statusBar()->showMessage(tr("Gravação descartada."), 4000);
    }
}

void MainWindow::scheduleRecoverySave()
{
    // Salvar o arquivo .speedpaint completo a cada pulso de 125 ms seria caro.
    // Um debounce curto protege a última operação sem gravar durante o desenho.
    if (m_autoSave)
        m_recoverySaveTimer.start(1500);
}

void MainWindow::startAutoSave(const QString &folder, int intervalMs)
{
    if (m_autoSave)
        return;
    m_recoveryFolder = folder;
    m_autoSave = new AutoSave(m_doc, folder, this, &m_recorder);
    m_recoverySaveTimer.setSingleShot(true);
    connect(&m_recoverySaveTimer, &QTimer::timeout, this, [this] {
        if (!m_autoSave)
            return;
        if (m_canvas->busy()) {
            m_recoverySaveTimer.start(500);
            return;
        }
        QString error;
        if (!m_autoSave->saveNow(&error) && !error.isEmpty())
            statusBar()->showMessage(
                tr("Falha na cópia de recuperação: %1").arg(error), 5000);
    });
    auto *timer = new QTimer(this);
    timer->setInterval(intervalMs);
    connect(timer, &QTimer::timeout, this, [this] {
        if (m_canvas->busy())
            return; // tenta de novo no próximo intervalo
        QString error;
        if (!m_autoSave->saveNow(&error) && !error.isEmpty())
            statusBar()->showMessage(tr("Falha na cópia de recuperação: %1").arg(error), 5000);
    });
    timer->start();
}

void MainWindow::offerRecovery()
{
    if (!m_autoSave || !m_doc->undoStack()->isClean())
        return;
    const QStringList files = AutoSave::orphans(m_recoveryFolder);
    if (files.isEmpty())
        return;
    const QString path = files.first();
    const QString when = QLocale().toString(QFileInfo(path).lastModified(), QLocale::ShortFormat);
    QMessageBox box(QMessageBox::Question, tr("Recuperar desenho"),
                    tr("Há um desenho não salvo de %1. Deseja recuperá-lo?").arg(when),
                    QMessageBox::NoButton, this);
    QPushButton *restore = box.addButton(tr("Recuperar"), QMessageBox::AcceptRole);
    QPushButton *discard = box.addButton(tr("Descartar"), QMessageBox::DestructiveRole);
    box.addButton(tr("Depois"), QMessageBox::RejectRole);
    box.exec();
    if (box.clickedButton() == restore)
        recover(path);
    else if (box.clickedButton() == discard)
        AutoSave::discard(path);
}

bool MainWindow::recover(const QString &recoveryPath)
{
    Document candidate;
    QString error;
    if (!FileIO::loadProject(candidate, recoveryPath, &error)) {
        QMessageBox::warning(this, tr("Não foi possível recuperar"), error);
        return false;
    }

    // Carrega o histórico em um gravador temporário: um auxiliar corrompido
    // não deve impedir a recuperação do desenho nem destruir o gravador atual.
    ProcessRecorder recoveredRecorder;
    QString recordingError;
    const QString recoveryArchive = recoveryPath + QStringLiteral(".speedpaint");
    const QString pendingRecoveryArchive = recoveryArchive + QStringLiteral(".pending");
    const bool hasRecoveryArchive = QFileInfo::exists(recoveryArchive)
        || QFileInfo::exists(pendingRecoveryArchive);
    const QFileInfo recoveryArchiveInfo(recoveryArchive);
    const QFileInfo pendingRecoveryInfo(pendingRecoveryArchive);
    bool recoveredSpeedpaint = recoveryArchiveInfo.exists()
        && recoveredRecorder.loadArchive(recoveryArchive, &recordingError);
    bool ignoredInvalidNewerPending = false;
    const bool ambiguousPendingTimestamp = pendingRecoveryInfo.exists()
        && recoveredSpeedpaint
        && pendingRecoveryInfo.lastModified() == recoveryArchiveInfo.lastModified();

    // Uma diferença de horário só escolhe o temporário quando ele é claramente
    // mais novo. Em caso de empate, mantenha o arquivo original: não há base
    // confiável para descartar um possível histórico mais recente.
    const bool pendingRecoveryIsNewer = pendingRecoveryInfo.exists()
        && (!recoveredSpeedpaint
            || pendingRecoveryInfo.lastModified() > recoveryArchiveInfo.lastModified());
    if (pendingRecoveryIsNewer) {
        QString pendingError;
        if (recoveredRecorder.loadArchive(pendingRecoveryArchive, &pendingError)) {
            recoveredSpeedpaint = true;
            recordingError.clear();
        } else if (!recoveredSpeedpaint) {
            if (recordingError.isEmpty()) {
                recordingError = pendingError;
            } else {
                recordingError = tr("Arquivo principal: %1; cópia temporária: %2")
                    .arg(recordingError, pendingError);
            }
        } else {
            // Preserve o histórico principal válido, mas informe que a cópia
            // temporária mais recente não pôde ser aproveitada.
            ignoredInvalidNewerPending = true;
        }
    }

    m_captureTimer.stop();
    finishCaptureSegment();
    if (m_recordAction)
        m_recordAction->setChecked(false);
    m_recorder = recoveredSpeedpaint ? recoveredRecorder : ProcessRecorder();
    m_recordingActiveElapsedMs = m_recorder.durationMs();
    m_recordingSaved = m_recorder.frameCount() <= 1;
    m_doc->adopt(candidate);
    m_canvas->clearSelection();
    setProjectPath(QString());
    setQuickWheelUsageScope(QString(), false);
    refreshRecordingActions();
    m_doc->undoStack()->resetClean(); // continua sendo um desenho não salvo
    updateUnsavedIndicator();
    m_canvas->fitToWindow();
    if (m_recordAction)
        m_recordAction->setChecked(true);

    // Transfere o par desenho + Speedpaint para a cópia desta sessão. A cópia
    // antiga só é descartada depois que o novo par foi gravado por completo.
    bool transferred = false;
    if (m_autoSave) {
        m_autoSave->markRecoveryChanged();
        if (m_recorder.frameCount() > 1)
            m_autoSave->markRecordingChanged();
        transferred = m_autoSave->saveNow();
    }
    // Quando os horários empatam, a cópia antiga continua sendo a única
    // evidência dos dois candidatos. Preserve projeto, arquivo principal e
    // temporário para inspeção; uma transferência bem-sucedida não resolve a
    // ambiguidade entre os dois históricos.
    if (transferred && !ambiguousPendingTimestamp)
        AutoSave::discard(recoveryPath);

    if (hasRecoveryArchive && !recoveredSpeedpaint) {
        statusBar()->showMessage(
            tr("Desenho recuperado, mas o Speedpaint não pôde ser restaurado: %1")
                .arg(recordingError), 8000);
    } else if (!transferred) {
        QString message = tr("Desenho recuperado. A cópia original foi mantida porque a nova cópia "
                             "de recuperação não pôde ser confirmada.");
        if (ignoredInvalidNewerPending)
            message += tr(" A cópia temporária inválida foi ignorada; o Speedpaint principal foi recuperado.");
        statusBar()->showMessage(message, 8000);
    } else if (ignoredInvalidNewerPending) {
        statusBar()->showMessage(
            tr("Desenho e Speedpaint recuperados. A cópia temporária inválida foi ignorada; "
               "o Speedpaint principal foi preservado."),
            8000);
    } else if (ambiguousPendingTimestamp) {
        statusBar()->showMessage(
            tr("Desenho e Speedpaint principal recuperados. O temporário com a mesma data "
               "foi mantido para verificação: %1").arg(pendingRecoveryArchive),
            9000);
    } else {
        statusBar()->showMessage(
            recoveredSpeedpaint
                ? tr("Desenho e Speedpaint recuperados. Salve o projeto para mantê-los.")
                : tr("Desenho recuperado. Salve-o para não perdê-lo."),
            6000);
    }
    return true;
}

void MainWindow::closeEvent(QCloseEvent *e)
{
    m_canvas->finishInteraction();
    if (m_captureTimer.isActive()) {
        m_captureTimer.stop();
        captureFrame(true);
        finishCaptureSegment();
    }
    if (confirmDiscard()) {
        if (m_autoSave)
            m_autoSave->remove(); // fechamento normal: nada a recuperar
        m_settings.setValue(QStringLiteral("ui/windowGeometry"), saveGeometry());
        m_settings.setValue(QStringLiteral("ui/windowState"), saveState(2));
        e->accept();
    }
    else
        e->ignore();
}
