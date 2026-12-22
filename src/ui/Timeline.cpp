#include "ui/Timeline.h"

#include "core/Animation.h"
#include "core/Document.h"
#include "core/AnimationExport.h"
#include "core/Gif.h"
#include "core/ProcessRecorder.h"
#include "ui/Canvas.h"

#include <QApplication>
#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QPushButton>
#include <QSlider>
#include <QListWidget>
#include <QDataStream>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QIODevice>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPainter>
#include <QMouseEvent>
#include <QSizePolicy>
#include <QFontMetrics>
#include <functional>
#include <utility>
#include <memory>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QToolButton>
#include <QVBoxLayout>


namespace {

class AudioClipTimeline final : public QWidget {
public:
    using TrackCallback = std::function<void(int)>;

    AudioClipTimeline(QVector<AudioTrack> *tracks, int durationMs, QWidget *parent = nullptr)
        : QWidget(parent), m_tracks(tracks), m_durationMs(qMax(1000, durationMs))
    {
        setObjectName(QStringLiteral("audioClipTimeline"));
        setMouseTracking(true);
        setToolTip(tr("Arraste o centro de um clipe para movê-lo ou suas bordas para recortá-lo."));
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        refreshLayout();
    }

    void setCallbacks(TrackCallback selected, TrackCallback changed)
    {
        m_selected = std::move(selected);
        m_changed = std::move(changed);
    }

    void setSelectedRow(int row)
    {
        m_selectedRow = row;
        update();
    }

    void refreshLayout()
    {
        const int rows = qMax(1, m_tracks ? m_tracks->size() : 0);
        setFixedHeight(RulerHeight + rows * LaneHeight + 8);
        updateGeometry();
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const QColor base = palette().color(QPalette::Base);
        const QColor text = palette().color(QPalette::Text);
        painter.fillRect(rect(), base);

        const int step = m_durationMs > 60000 ? 10000
                       : m_durationMs > 20000 ? 5000
                       : m_durationMs > 8000 ? 2000 : 1000;

        painter.setPen(QPen(palette().color(QPalette::Mid), 1));
        for (int tick = 0; tick <= m_durationMs; tick += step) {
            const int x = xForMs(tick);
            painter.drawLine(x, RulerHeight - 3, x, height() - 5);
            const QString label = QStringLiteral("%1s")
                .arg(QString::number(tick / 1000.0, 'f', tick % 1000 ? 1 : 0));
            painter.setPen(text);
            painter.drawText(QRect(x + 3, 2, 54, RulerHeight - 4),
                             Qt::AlignLeft | Qt::AlignVCenter, label);
            painter.setPen(QPen(palette().color(QPalette::Mid), 1));
        }
        const int count = m_tracks ? m_tracks->size() : 0;
        for (int row = 0; row < qMax(1, count); ++row) {
            const int y = RulerHeight + row * LaneHeight;
            const QRect lane(0, y, width(), LaneHeight);
            painter.fillRect(lane, row % 2 == 0
                ? palette().color(QPalette::AlternateBase) : base);
            painter.setPen(palette().color(QPalette::Mid));
            painter.drawLine(0, y + LaneHeight - 1, width(), y + LaneHeight - 1);

            if (row >= count) {
                painter.setPen(text);
                painter.drawText(QRect(8, y, width() - 16, LaneHeight),
                                 Qt::AlignVCenter | Qt::AlignLeft,
                                 tr("Adicione uma faixa de áudio para começar."));
                continue;
            }

            const AudioTrack &track = m_tracks->at(row);
            painter.setPen(text);
            const QString fileName = QFileInfo(track.path).fileName();
            const QString rowLabel = QFontMetrics(painter.font()).elidedText(
                tr("%1 · %2").arg(row + 1).arg(fileName),
                Qt::ElideRight, LabelWidth - 12);
            painter.drawText(QRect(8, y, LabelWidth - 16, LaneHeight),
                             Qt::AlignVCenter | Qt::AlignLeft, rowLabel);

            const QRectF clip = clipRect(row);
            if (clip.isEmpty())
                continue;

            const QColor color = track.muted ? QColor(105, 110, 122)
                : QColor::fromHsv((row * 47 + 190) % 360, 145, 205);
            painter.setPen(Qt::NoPen);
            painter.setBrush(color);
            painter.drawRoundedRect(clip, 5, 5);

            const int sourceLength = qMax(1, sourceEndMs(track) - track.trimStartMs);
            if (track.fadeInMs > 0) {
                const qreal fadeWidth = clip.width()
                    * qMin(track.fadeInMs, sourceLength) / qreal(sourceLength);
                painter.fillRect(QRectF(clip.left(), clip.top(), fadeWidth, clip.height()),
                                 QColor(255, 255, 255, 54));
            }
            if (track.fadeOutMs > 0) {
                const qreal fadeWidth = clip.width()
                    * qMin(track.fadeOutMs, sourceLength) / qreal(sourceLength);
                painter.fillRect(QRectF(clip.right() - fadeWidth, clip.top(),
                                        fadeWidth, clip.height()),
                                 QColor(0, 0, 0, 48));
            }

            if (clip.width() > 44) {
                painter.setPen(QColor(255, 255, 255, 235));
                painter.drawText(clip.adjusted(7, 0, -7, 0),
                                 Qt::AlignVCenter | Qt::AlignLeft,
                                 track.muted ? tr("MUDO") : tr("%1%").arg(track.volume));
            }
            painter.setPen(QPen(color.lighter(155), 1));
            painter.setBrush(Qt::NoBrush);
            painter.drawRoundedRect(clip, 5, 5);

            painter.setPen(Qt::NoPen);
            painter.setBrush(color.lighter(175));
            painter.drawRoundedRect(QRectF(clip.left() - 2, clip.top() + 3, 4,
                                           clip.height() - 6), 2, 2);
            painter.drawRoundedRect(QRectF(clip.right() - 2, clip.top() + 3, 4,
                                           clip.height() - 6), 2, 2);

            if (row == m_selectedRow) {
                painter.setPen(QPen(palette().color(QPalette::Highlight), 2));
                painter.setBrush(Qt::NoBrush);
                painter.drawRoundedRect(clip.adjusted(-2, -2, 2, 2), 6, 6);
            }
        }
    }

    void mousePressEvent(QMouseEvent *event) override
    {
        if (event->button() != Qt::LeftButton || !m_tracks) {
            QWidget::mousePressEvent(event);
            return;
        }

        const int row = (event->pos().y() - RulerHeight) / LaneHeight;
        if (row < 0 || row >= m_tracks->size()) {
            QWidget::mousePressEvent(event);
            return;
        }

        m_selectedRow = row;
        if (m_selected)
            m_selected(row);

        const QRectF clip = clipRect(row);
        if (!clip.contains(event->pos())) {
            update();
            return;
        }

        m_dragRow = row;
        m_dragOrigin = event->pos();
        m_originalTrack = m_tracks->at(row);
        m_originalSourceEnd = sourceEndMs(m_originalTrack);
        const qreal leftDistance = qAbs(event->pos().x() - clip.left());
        const qreal rightDistance = qAbs(event->pos().x() - clip.right());
        if (leftDistance <= HandleHitWidth)
            m_dragMode = DragMode::TrimStart;
        else if (rightDistance <= HandleHitWidth)
            m_dragMode = DragMode::TrimEnd;
        else
            m_dragMode = DragMode::Move;
        setCursor(m_dragMode == DragMode::Move ? Qt::ClosedHandCursor
                                                : Qt::SizeHorCursor);
        update();
    }

    void mouseMoveEvent(QMouseEvent *event) override
    {
        if (m_dragMode != DragMode::None && m_tracks
            && m_dragRow >= 0 && m_dragRow < m_tracks->size()) {
            const int deltaMs = qRound((event->pos().x() - m_dragOrigin.x())
                                       * (m_durationMs / qreal(plotWidth())));
            AudioTrack updated = m_originalTrack;
            if (m_dragMode == DragMode::Move) {
                updated.offsetMs = qBound(0, m_originalTrack.offsetMs + deltaMs, 3600000);
            } else if (m_dragMode == DragMode::TrimStart) {
                updated.offsetMs = qBound(0, m_originalTrack.offsetMs + deltaMs, 3600000);
                const int appliedDelta = updated.offsetMs - m_originalTrack.offsetMs;
                updated.trimStartMs = qBound(0, m_originalTrack.trimStartMs + appliedDelta,
                                             3599999);
                updated.trimEndMs = qBound(updated.trimStartMs + 1,
                                           m_originalSourceEnd, 3600000);
            } else {
                updated.trimEndMs = qBound(updated.trimStartMs + 1,
                                           m_originalSourceEnd + deltaMs, 3600000);
            }
            (*m_tracks)[m_dragRow] = updated;
            if (m_changed)
                m_changed(m_dragRow);
            update();
            event->accept();
            return;
        }

        bool overHandle = false;
        if (m_tracks) {
            const int row = (event->pos().y() - RulerHeight) / LaneHeight;
            if (row >= 0 && row < m_tracks->size()) {
                const QRectF clip = clipRect(row);
                if (clip.contains(event->pos())) {
                    overHandle = qAbs(event->pos().x() - clip.left()) <= HandleHitWidth
                              || qAbs(event->pos().x() - clip.right()) <= HandleHitWidth;
                    setCursor(overHandle ? Qt::SizeHorCursor : Qt::OpenHandCursor);
                    return;
                }
            }
        }
        unsetCursor();
        QWidget::mouseMoveEvent(event);
    }

    void mouseReleaseEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton) {
            m_dragMode = DragMode::None;
            m_dragRow = -1;
            unsetCursor();
            event->accept();
            return;
        }
        QWidget::mouseReleaseEvent(event);
    }

private:
    enum class DragMode { None, Move, TrimStart, TrimEnd };
    static constexpr int RulerHeight = 24;
    static constexpr int LaneHeight = 30;
    static constexpr int LabelWidth = 124;
    static constexpr int HandleHitWidth = 8;

    int plotLeft() const { return LabelWidth; }
    int plotWidth() const { return qMax(1, width() - LabelWidth - 12); }

    int xForMs(int ms) const
    {
        return plotLeft() + qRound(qBound(0, ms, m_durationMs)
                                   * (plotWidth() / qreal(m_durationMs)));
    }

    int sourceEndMs(const AudioTrack &track) const
    {
        if (track.trimEndMs > track.trimStartMs)
            return track.trimEndMs;
        return qMin(3600000, track.trimStartMs + qMax(1, m_durationMs - track.offsetMs));
    }

    QRectF clipRect(int row) const
    {
        if (!m_tracks || row < 0 || row >= m_tracks->size())
            return {};
        const AudioTrack &track = m_tracks->at(row);
        const int start = qBound(0, track.offsetMs, m_durationMs);
        const int length = qMax(0, sourceEndMs(track) - track.trimStartMs);
        const int end = int(qBound<qint64>(qint64(start),
            qint64(track.offsetMs) + qint64(length), qint64(m_durationMs)));
        if (end <= start)
            return {};
        const qreal x1 = xForMs(start);
        const qreal x2 = xForMs(end);
        return QRectF(x1, RulerHeight + row * LaneHeight + 5,
                      qMax(0.0, x2 - x1), LaneHeight - 10);
    }

    QVector<AudioTrack> *m_tracks = nullptr;
    int m_durationMs = 1000;
    int m_selectedRow = -1;
    int m_dragRow = -1;
    QPoint m_dragOrigin;
    AudioTrack m_originalTrack;
    int m_originalSourceEnd = 0;
    DragMode m_dragMode = DragMode::None;
    TrackCallback m_selected;
    TrackCallback m_changed;
};

} // namespace

Timeline::Timeline(Document *doc, Canvas *canvas, QWidget *parent)
    : QFrame(parent), m_doc(doc), m_canvas(canvas)
{
    setObjectName(QStringLiteral("timeline"));
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(12, 6, 12, 6);
    layout->setSpacing(4);
    auto *bar = new QHBoxLayout;
    bar->setSpacing(4);
    auto button = [&](const QString &text, const QString &name, const QString &tip) {
        auto *b = new QToolButton;
        b->setText(text);
        b->setObjectName(name);
        b->setToolTip(tip);
        b->setFocusPolicy(Qt::NoFocus);
        b->setMinimumHeight(30);
        bar->addWidget(b);
        return b;
    };
    m_playButton = button(tr("Reproduzir"), QStringLiteral("playButton"), tr("Reproduzir ou parar"));
    connect(m_playButton, &QToolButton::clicked, this, [this] { setPlaying(!playing()); });
    connect(button(tr("+ Quadro"), QStringLiteral("addFrameButton"), tr("Novo quadro vazio")),
            &QToolButton::clicked, this, &Timeline::addFrame);
    connect(button(tr("Duplicar"), QStringLiteral("duplicateFrameButton"), tr("Duplicar quadro")),
            &QToolButton::clicked, this, &Timeline::duplicateFrame);
    connect(button(tr("Excluir"), QStringLiteral("removeFrameButton"), tr("Excluir quadro")),
            &QToolButton::clicked, this, &Timeline::removeFrame);
    connect(button(QStringLiteral("←"), QStringLiteral("frameLeftButton"), tr("Mover para antes")),
            &QToolButton::clicked, this, [this] { moveFrame(-1); });
    connect(button(QStringLiteral("→"), QStringLiteral("frameRightButton"), tr("Mover para depois")),
            &QToolButton::clicked, this, [this] { moveFrame(1); });
    connect(button(tr("Prévia"), QStringLiteral("previewAnimationButton"),
                   tr("Assistir a animação em uma janela maior")),
            &QToolButton::clicked, this, &Timeline::previewAnimation);
    bar->addStretch();
    m_info = new QLabel;
    m_info->setObjectName(QStringLiteral("animationInfo"));
    bar->addWidget(m_info);
    bar->addWidget(new QLabel(tr("Quadros/s")));
    m_fps = new QSpinBox;
    m_fps->setObjectName(QStringLiteral("fpsSpin"));
    m_fps->setRange(1, 30);
    bar->addWidget(m_fps);
    bar->addWidget(new QLabel(tr("Reprodução")));
    m_playbackMode = new QComboBox;
    m_playbackMode->setObjectName(QStringLiteral("playbackModeCombo"));
    m_playbackMode->addItem(tr("Repetir"), 0);
    m_playbackMode->addItem(tr("Ida e volta"), 1);
    m_playbackMode->addItem(tr("Uma vez"), 2);
    m_playbackMode->setToolTip(
        tr("Escolhe entre repetir a sequência, percorrê-la nos dois sentidos ou pará-la no final."));
    bar->addWidget(m_playbackMode);
    connect(button(tr("Exportar…"), QStringLiteral("exportAnimationButton"),
                   tr("GIF, vídeo MP4/WebM/AVI ou sequência de imagens")),
            &QToolButton::clicked, this, &Timeline::exportAnimation);
    layout->addLayout(bar);

    auto *options = new QHBoxLayout;
    options->setSpacing(6);
    auto spin = [&](const QString &label, const QString &name, int min, int max,
                    const QString &tip) {
        options->addWidget(new QLabel(label));
        auto *s = new QSpinBox;
        s->setObjectName(name);
        s->setRange(min, max);
        s->setToolTip(tip);
        options->addWidget(s);
        return s;
    };
    m_hold = spin(tr("Duração do quadro"), QStringLiteral("frameHoldSpin"), 1,
                  AnimationSettings::MaxHold,
                  tr("Por quantos tempos (1/FPS) este quadro fica na tela."));
    m_hold->setSuffix(tr(" tempo(s)"));
    options->addSpacing(12);
    m_onion = new QCheckBox(tr("Papel de seda"));
    m_onion->setObjectName(QStringLiteral("onionCheck"));
    m_onion->setToolTip(
        tr("Mostra os quadros vizinhos com cores e opacidades configuráveis."));
    m_onion->setChecked(true);
    options->addWidget(m_onion);
    m_onionBefore = spin(tr("Antes"), QStringLiteral("onionBeforeSpin"), 0,
                         AnimationSettings::MaxOnion, tr("Quantos quadros anteriores aparecem."));
    m_onionAfter = spin(tr("Depois"), QStringLiteral("onionAfterSpin"), 0,
                        AnimationSettings::MaxOnion, tr("Quantos quadros seguintes aparecem."));
    m_onionAppearanceButton = new QToolButton;
    m_onionAppearanceButton->setObjectName(QStringLiteral("onionAppearanceButton"));
    m_onionAppearanceButton->setText(tr("Aparência…"));
    m_onionAppearanceButton->setToolTip(
        tr("Configurar cores e opacidade dos quadros anteriores e seguintes."));
    m_onionAppearanceButton->setMinimumHeight(30);
    options->addWidget(m_onionAppearanceButton);
    connect(m_onionAppearanceButton, &QToolButton::clicked,
            this, &Timeline::editOnionAppearance);
    options->addSpacing(12);
    m_background = new QCheckBox(tr("Fundo fixo"));
    m_background->setObjectName(QStringLiteral("fixedBackgroundCheck"));
    m_background->setToolTip(tr("A camada ou pasta de baixo aparece em todos os quadros."));
    options->addWidget(m_background);
    options->addStretch();
    m_audioButton = new QToolButton;
    m_audioButton->setObjectName(QStringLiteral("audioTracksButton"));
    m_audioButton->setText(tr("Áudio…"));
    m_audioButton->setToolTip(tr("Faixas de áudio incluídas nos vídeos exportados"));
    m_audioButton->setFocusPolicy(Qt::NoFocus);
    m_audioButton->setMinimumHeight(30);
    connect(m_audioButton, &QToolButton::clicked, this, &Timeline::editAudio);
    options->addWidget(m_audioButton);
    layout->addLayout(options);

    m_list = new QListWidget;
    m_list->setObjectName(QStringLiteral("frameList"));
    m_list->setViewMode(QListView::IconMode);
    m_list->setFlow(QListView::LeftToRight);
    m_list->setWrapping(false);
    m_list->setMovement(QListView::Static);
    m_list->setIconSize(QSize(80, 56));
    m_list->setFixedHeight(96);
    m_list->setFocusPolicy(Qt::NoFocus);
    layout->addWidget(m_list);

    connect(m_list, &QListWidget::currentRowChanged, this, [this](int row) {
        if (!m_updating && row >= 0)
            selectFrame(row);
    });
    connect(m_fps, &QSpinBox::valueChanged, this, [this](int fps) {
        AnimationSettings s = m_doc->animation();
        s.fps = fps;
        m_doc->setAnimation(s);
    });
    connect(m_background, &QCheckBox::toggled, this, [this](bool on) {
        AnimationSettings s = m_doc->animation();
        s.background = on;
        m_doc->setAnimation(s);
    });
    connect(m_onion, &QCheckBox::toggled, this, [this](bool enabled) {
        AnimationSettings s = m_doc->animation();
        s.onionEnabled = enabled;
        m_doc->setAnimation(s);
    });
    connect(m_playbackMode, qOverload<int>(&QComboBox::currentIndexChanged),
            this, [this](int mode) {
        AnimationSettings s = m_doc->animation();
        s.loop = mode != 2;
        s.pingPong = mode == 1;
        m_doc->setAnimation(s);
    });
    connect(m_onionBefore, &QSpinBox::valueChanged, this, [this](int n) {
        AnimationSettings s = m_doc->animation();
        s.onionBefore = n;
        m_doc->setAnimation(s);
    });
    connect(m_onionAfter, &QSpinBox::valueChanged, this, [this](int n) {
        AnimationSettings s = m_doc->animation();
        s.onionAfter = n;
        m_doc->setAnimation(s);
    });
    connect(m_hold, &QSpinBox::valueChanged, this, [this](int hold) {
        const auto units = Animation::units(m_doc->layers());
        const int unit = Animation::unitOf(units, m_doc->activeIndex());
        if (unit >= Animation::firstFrame(*m_doc))
            m_doc->setLayerFrameHold(units.at(unit).last, hold);
    });

    m_refresh.setSingleShot(true);
    m_refresh.setInterval(150);
    connect(&m_refresh, &QTimer::timeout, this, &Timeline::rebuild);
    m_play.setParent(this);
    m_play.setObjectName(QStringLiteral("animationPlaybackTimer"));
    m_play.setTimerType(Qt::PreciseTimer);
    connect(&m_play, &QTimer::timeout, this, [this] {
        if (m_playback.isEmpty() || m_playMap.isEmpty())
            return;

        const int fps = qBound(1, m_doc->animation().fps, 30);
        const qint64 elapsedTicks = (m_playClock.elapsed() * fps) / 1000;
        const qint64 targetPosition = qint64(m_playStartPosition) + elapsedTicks;
        const int count = m_playMap.size();

        if (!m_doc->animation().loop && targetPosition >= count) {
            setPlaying(false);
            return;
        }

        m_position = int(targetPosition % count);
        const int frame = m_playMap.at(m_position);
        m_canvas->setPlaybackImage(m_playback.at(frame));
        const QSignalBlocker block(m_list);
        m_list->setCurrentRow(frame);
    });
    auto changed = [this] {
        setPlaying(false);
        sync();
        m_refresh.start();
    };
    connect(m_doc, &Document::layersChanged, this, changed);
    connect(m_doc, &Document::animationChanged, this, changed);
    connect(m_doc, &Document::replaced, this, [this, changed] {
        m_thumbnails.clear();
        changed();
    });
    connect(m_doc, &Document::pixelsChanged, this, [this] {
        if (m_doc->animation().enabled)
            m_refresh.start();
    });
    connect(m_canvas, &Canvas::pressed, this, [this] { setPlaying(false); });
    hide();
}

int Timeline::frameCount() const
{
    return Animation::units(m_doc->layers()).size() - Animation::firstFrame(*m_doc);
}

int Timeline::currentFrame() const
{
    const int unit = Animation::unitOf(Animation::units(m_doc->layers()), m_doc->activeIndex());
    return unit - Animation::firstFrame(*m_doc);
}

void Timeline::selectFrame(int frame)
{
    const auto units = Animation::units(m_doc->layers());
    const int unit = frame + Animation::firstFrame(*m_doc);
    if (frame >= 0 && unit < units.size())
        m_doc->setActiveIndex(units.at(unit).last);
}

void Timeline::sync()
{
    const AnimationSettings settings = m_doc->animation();
    setVisible(settings.enabled);
    if (!settings.enabled) {
        m_canvas->setFrameView({}, QImage());
        return;
    }
    {
        const QSignalBlocker a(m_fps), b(m_background), c(m_playbackMode),
            d(m_onion), e(m_onionBefore), f(m_onionAfter), g(m_hold);
        m_fps->setValue(settings.fps);
        m_background->setChecked(settings.background);
        m_onion->setChecked(settings.onionEnabled);
        m_playbackMode->setCurrentIndex(
            settings.pingPong ? 1 : (settings.loop ? 0 : 2));
        m_onionBefore->setValue(settings.onionBefore);
        m_onionAfter->setValue(settings.onionAfter);
        m_hold->setValue(frameHold());
        m_hold->setEnabled(currentFrame() >= 0);
        m_audioButton->setText(settings.audio.isEmpty()
            ? tr("Áudio…") : tr("Áudio (%1)…").arg(settings.audio.size()));
        const int ms = Animation::durationMs(Animation::holds(*m_doc), settings.fps);
        m_info->setText(tr("%1 quadros · %2 s").arg(frameCount())
                            .arg(QString::number(ms / 1000.0, 'f', 1)));
    }
    const auto units = Animation::units(m_doc->layers());
    const int unit = Animation::unitOf(units, m_doc->activeIndex());
    // O papel de seda antigo sai já; o novo chega com as miniaturas.
    m_canvas->setFrameView(Animation::shownLayers(*m_doc, unit, true), QImage());
}

void Timeline::rebuild()
{
    if (!m_doc->animation().enabled)
        return;
    const auto units = Animation::units(m_doc->layers());
    const int first = Animation::firstFrame(*m_doc);
    const int current = currentFrame();

    m_updating = true;
    QHash<QByteArray, QImage> used;
    while (m_list->count() > units.size() - first)
        delete m_list->takeItem(m_list->count() - 1);
    for (int unit = first; unit < units.size(); ++unit) {
        const QVector<bool> shown = Animation::shownLayers(*m_doc, unit, true);
        QByteArray key;
        QDataStream out(&key, QIODevice::WriteOnly);
        for (int i = 0; i < m_doc->layerCount(); ++i) {
            if (!shown.at(i))
                continue;
            const Layer &l = m_doc->layer(i);
            out << l.image.cacheKey() << l.mask.cacheKey() << l.maskEnabled << l.visible
                << double(l.opacity) << qint32(l.blend) << l.clipping
                << l.adjustments.enabled << qint32(l.adjustments.brightness)
                << qint32(l.adjustments.contrast) << qint32(l.adjustments.hue)
                << qint32(l.adjustments.saturation)
                << qint32(l.adjustments.shadowsCyanRed)
                << qint32(l.adjustments.shadowsMagentaGreen)
                << qint32(l.adjustments.shadowsYellowBlue)
                << qint32(l.adjustments.midtonesCyanRed)
                << qint32(l.adjustments.midtonesMagentaGreen)
                << qint32(l.adjustments.midtonesYellowBlue)
                << qint32(l.adjustments.highlightsCyanRed)
                << qint32(l.adjustments.highlightsMagentaGreen)
                << qint32(l.adjustments.highlightsYellowBlue)
                << l.adjustments.preserveLuminosity << l.adjustmentLayer
                << l.effects.shadowEnabled << l.effects.shadowColor
                << qint32(l.effects.shadowOffsetX) << qint32(l.effects.shadowOffsetY)
                << qint32(l.effects.shadowBlur) << qint32(l.effects.shadowOpacity)
                << l.effects.outlineEnabled << l.effects.outlineColor
                << qint32(l.effects.outlineSize)
                << l.effects.glowEnabled << l.effects.glowColor
                << qint32(l.effects.glowSize) << qint32(l.effects.glowOpacity)
                << l.effects.toneEnabled << l.effects.toneSpacing << l.effects.toneAngle
                << l.effects.tintEnabled << l.effects.tintColor
                << l.adjustments.levelsBlack << l.adjustments.levelsWhite
                << l.adjustments.levelsGamma << l.adjustments.posterize
                << l.adjustments.gradientStrength << l.adjustments.gradientFrom
                << l.adjustments.gradientTo;
        }
        for (const LayerGroup &g : m_doc->groups())
            out << g.id << g.visible << double(g.opacity);
        QImage thumb = m_thumbnails.value(key);
        if (thumb.isNull()) {
            QImage page(m_doc->size(), QImage::Format_ARGB32_Premultiplied);
            page.fill(Qt::white);
            QPainter(&page).drawImage(0, 0, Animation::render(*m_doc, shown));
            thumb = page.scaled(160, 112, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        }
        used.insert(key, thumb);
        const int row = unit - first;
        if (row >= m_list->count())
            new QListWidgetItem(m_list);
        const QPixmap pixmap = QPixmap::fromImage(thumb);
        QIcon icon(pixmap);
        icon.addPixmap(pixmap, QIcon::Selected); // a seleção não tinge a miniatura
        m_list->item(row)->setIcon(icon);
        m_list->item(row)->setText(QString::number(row + 1));
    }
    m_thumbnails = used;
    m_list->setCurrentRow(current);
    if (current >= 0)
        m_list->scrollToItem(m_list->item(current));
    m_updating = false;

    QImage onion;
    if (m_onion->isChecked() && current >= 0) {
        onion = Document::blankImage(m_doc->size());
        QPainter p(&onion);
        auto ghost = [&](int frame, const QColor &tint, qreal opacity) {
            if (frame < 0 || frame >= units.size() - first)
                return;
            QImage art = Animation::render(
                *m_doc, Animation::shownLayers(*m_doc, frame + first, false));
            QPainter colorize(&art);
            colorize.setCompositionMode(QPainter::CompositionMode_SourceIn);
            colorize.fillRect(art.rect(), tint);
            colorize.end();
            p.setOpacity(opacity);
            p.drawImage(0, 0, art);
        };
        const AnimationSettings &s = m_doc->animation();
        // Quanto mais longe o quadro, mais apagado ele aparece.
        for (int n = s.onionBefore; n >= 1; --n)
            ghost(current - n, s.onionBeforeColor,
                  (s.onionBeforeOpacity / 100.0) / n);
        for (int n = s.onionAfter; n >= 1; --n)
            ghost(current + n, s.onionAfterColor,
                  (s.onionAfterOpacity / 100.0) / n);
    }
    const int unit = Animation::unitOf(units, m_doc->activeIndex());
    m_canvas->setFrameView(Animation::shownLayers(*m_doc, unit, true), onion);
}

void Timeline::addFrame()
{
    const auto units = Animation::units(m_doc->layers());
    const int unit = Animation::unitOf(units, m_doc->activeIndex());
    if (unit < 0 || !m_doc->insertBlankLayer(units.at(unit).last + 1,
                                             tr("Quadro %1").arg(currentFrame() + 2)))
        QMessageBox::information(this, tr("Animação"),
                                 tr("Não há espaço para mais um quadro (limite de camadas ou de memória)."));
}

void Timeline::duplicateFrame()
{
    const auto units = Animation::units(m_doc->layers());
    const int unit = Animation::unitOf(units, m_doc->activeIndex());
    if (unit < 0 || !m_doc->duplicateRange(units.at(unit).first, units.at(unit).last))
        QMessageBox::information(this, tr("Animação"),
                                 tr("Não há espaço para mais um quadro (limite de camadas ou de memória)."));
}

void Timeline::removeFrame()
{
    const auto units = Animation::units(m_doc->layers());
    const int unit = Animation::unitOf(units, m_doc->activeIndex());
    if (unit >= Animation::firstFrame(*m_doc) && frameCount() > 1)
        m_doc->removeRange(units.at(unit).first, units.at(unit).last);
}

void Timeline::moveFrame(int delta)
{
    const auto units = Animation::units(m_doc->layers());
    const int unit = Animation::unitOf(units, m_doc->activeIndex());
    const int other = unit + delta;
    const int first = Animation::firstFrame(*m_doc);
    if (unit < first || other < first || other >= units.size())
        return;
    const auto &low = units.at(qMin(unit, other));
    const auto &high = units.at(qMax(unit, other));
    m_doc->swapRanges(low.first, low.last, high.last);
}

void Timeline::setPlaying(bool on)
{
    if (on == playing())
        return;
    if (!on) {
        m_play.stop();
        m_playClock.invalidate();
        m_playback.clear();
        m_playButton->setText(tr("Reproduzir"));
        m_canvas->setPlaybackImage(QImage());
        const QSignalBlocker block(m_list);
        m_list->setCurrentRow(currentFrame());
        return;
    }
    m_canvas->finishInteraction();
    if (frameCount() < 2)
        return;
    QApplication::setOverrideCursor(Qt::WaitCursor);
    m_playback = Animation::frames(*m_doc);
    m_playMap = Animation::playbackMap(
        Animation::holds(*m_doc), m_doc->animation().pingPong);
    QApplication::restoreOverrideCursor();
    m_position = qMax(0, m_playMap.indexOf(qMax(0, currentFrame())));
    m_playStartPosition = m_position;
    m_playClock.start();
    m_canvas->setPlaybackImage(m_playback.value(m_playMap.value(m_position)));
    m_playButton->setText(tr("Parar"));
    // O relógio monotônico posiciona os quadros; o temporizador apenas acorda
    // com frequência suficiente para atualizar a tela sem acumular atraso.
    m_play.start(qMax(1, qRound(500.0 / m_doc->animation().fps)));
}

int Timeline::frameHold() const
{
    const auto units = Animation::units(m_doc->layers());
    const int unit = Animation::unitOf(units, m_doc->activeIndex());
    return unit < 0 ? 1 : qBound(1, m_doc->layer(units.at(unit).last).frameHold,
                                 AnimationSettings::MaxHold);
}

void Timeline::exportAnimation()
{
    setPlaying(false);
    m_canvas->finishInteraction();
    QString filter;
    QString path = QFileDialog::getSaveFileName(
        this, tr("Exportar animação"), QString(),
        tr("GIF animado (*.gif);;Vídeo MP4 (*.mp4);;Vídeo WebM (*.webm);;Vídeo AVI (*.avi);;Sequência de imagens PNG (*.png)"),
        &filter);
    if (path.isEmpty())
        return;
    bool known = false;
    AnimationExport::Format format =
        AnimationExport::formatForSuffix(QFileInfo(path).suffix(), &known);
    if (!known) {
        const QString suffix = filter.contains(QStringLiteral("*.mp4")) ? QStringLiteral("mp4")
            : filter.contains(QStringLiteral("*.webm")) ? QStringLiteral("webm")
            : filter.contains(QStringLiteral("*.avi")) ? QStringLiteral("avi")
            : filter.contains(QStringLiteral("*.png")) ? QStringLiteral("png")
                                                       : QStringLiteral("gif");
        path += QLatin1Char('.') + suffix;
        format = AnimationExport::formatForSuffix(suffix);
    }
    QApplication::setOverrideCursor(Qt::WaitCursor);
    const QVector<QImage> frames =
        Animation::expand(Animation::frames(*m_doc), Animation::holds(*m_doc));
    QString error;
    const AnimationSettings settings = m_doc->animation();
    const bool ok = AnimationExport::save(frames, settings.fps, settings.audio,
                                          format, path, &error, settings.masterVolume);
    QApplication::restoreOverrideCursor();
    if (!ok)
        QMessageBox::warning(this, tr("Não foi possível exportar"), error);
}

void Timeline::previewAnimation()
{
    setPlaying(false);
    m_canvas->finishInteraction();
    if (frameCount() < 1)
        return;
    QApplication::setOverrideCursor(Qt::WaitCursor);
    const QVector<QImage> frames = Animation::frames(*m_doc);
    const QVector<int> map = Animation::playbackMap(
        Animation::holds(*m_doc), m_doc->animation().pingPong);
    QApplication::restoreOverrideCursor();
    const int fps = qBound(1, m_doc->animation().fps, 30);
    const bool loop = m_doc->animation().loop;

    auto *dialog = new QDialog(this);
    dialog->setObjectName(QStringLiteral("animationPreview"));
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle(tr("Prévia da animação"));
    auto *box = new QVBoxLayout(dialog);
    auto *view = new QLabel;
    view->setObjectName(QStringLiteral("previewView"));
    view->setAlignment(Qt::AlignCenter);
    view->setMinimumSize(480, 320);
    box->addWidget(view, 1);
    auto *row = new QHBoxLayout;
    auto *toggle = new QPushButton(tr("Pausar"));
    toggle->setObjectName(QStringLiteral("previewPlayButton"));
    auto *slider = new QSlider(Qt::Horizontal);
    slider->setObjectName(QStringLiteral("previewSlider"));
    slider->setRange(0, int(map.size()) - 1);
    auto *label = new QLabel;
    row->addWidget(toggle);
    row->addWidget(slider, 1);
    row->addWidget(label);
    box->addLayout(row);

    auto *timer = new QTimer(dialog);
    timer->setObjectName(QStringLiteral("animationPreviewTimer"));
    timer->setTimerType(Qt::PreciseTimer);
    timer->setInterval(qMax(1, qRound(500.0 / fps)));
    auto show = [=](int tick) {
        const int safeTick = qBound(0, tick, map.size() - 1);
        const int frame = map.value(safeTick);
        const QSize target = view->size() - QSize(4, 4);
        const QPixmap pixmap = QPixmap::fromImage(
            frames.value(frame).scaled(target.expandedTo(QSize(1, 1)), Qt::KeepAspectRatio,
                                       Qt::SmoothTransformation));
        QPixmap page(pixmap.size());
        page.fill(Qt::white);
        QPainter(&page).drawPixmap(0, 0, pixmap);
        view->setPixmap(page);
        label->setText(tr("Quadro %1/%2").arg(frame + 1).arg(frames.size()));
        const QSignalBlocker block(slider);
        slider->setValue(safeTick);
    };
    auto tick = std::make_shared<int>(0);
    auto baseTick = std::make_shared<int>(0);
    auto clock = std::make_shared<QElapsedTimer>();
    clock->start();

    connect(timer, &QTimer::timeout, dialog, [=] {
        const qint64 elapsedTicks = (clock->elapsed() * fps) / 1000;
        const qint64 targetPosition = qint64(*baseTick) + elapsedTicks;
        if (!loop && targetPosition >= map.size()) {
            *tick = map.size() - 1;
            show(*tick);
            timer->stop();
            toggle->setText(tr("Reproduzir"));
            return;
        }
        *tick = int(targetPosition % map.size());
        show(*tick);
    });
    connect(slider, &QSlider::valueChanged, dialog, [=](int value) {
        *tick = value;
        *baseTick = value;
        clock->restart();
        show(value);
    });
    connect(toggle, &QPushButton::clicked, dialog, [=] {
        if (timer->isActive()) {
            timer->stop();
            toggle->setText(tr("Reproduzir"));
        } else {
            if (*tick + 1 >= map.size())
                *tick = 0;
            *baseTick = *tick;
            clock->restart();
            show(*tick);
            timer->start();
            toggle->setText(tr("Pausar"));
        }
    });
    dialog->resize(720, 520);
    dialog->show();
    show(0);
    timer->start();
}

void Timeline::editOnionAppearance()
{
    AnimationSettings settings = m_doc->animation();
    QDialog dialog(this);
    dialog.setObjectName(QStringLiteral("onionAppearanceDialog"));
    dialog.setWindowTitle(tr("Aparência do papel de seda"));

    auto *layout = new QVBoxLayout(&dialog);
    auto *form = new QFormLayout;
    auto colorButton = [&](const QString &name, const QString &title, QColor *color) {
        auto *button = new QPushButton(&dialog);
        button->setObjectName(name);
        button->setAccessibleName(title);
        auto update = [button, color] {
            const QColor foreground = color->lightness() > 145
                ? QColor(20, 20, 24) : QColor(255, 255, 255);
            button->setText(color->name(QColor::HexRgb));
            button->setStyleSheet(
                QStringLiteral("QPushButton { background-color: %1; color: %2; "
                               "border: 1px solid palette(mid); padding: 5px 12px; }")
                    .arg(color->name(QColor::HexRgb), foreground.name()));
        };
        update();
        connect(button, &QPushButton::clicked, &dialog, [&, color, title, update] {
            const QColor selected = QColorDialog::getColor(*color, &dialog, title);
            if (selected.isValid()) {
                *color = selected;
                update();
            }
        });
        return button;
    };

    form->addRow(tr("Cor dos quadros anteriores:"),
                 colorButton(QStringLiteral("onionBeforeColorButton"),
                             tr("Cor dos quadros anteriores"), &settings.onionBeforeColor));
    form->addRow(tr("Cor dos quadros seguintes:"),
                 colorButton(QStringLiteral("onionAfterColorButton"),
                             tr("Cor dos quadros seguintes"), &settings.onionAfterColor));

    auto opacity = [&](const QString &name, int value) {
        auto *spin = new QSpinBox(&dialog);
        spin->setObjectName(name);
        spin->setRange(0, 100);
        spin->setSuffix(QStringLiteral(" %"));
        spin->setValue(value);
        return spin;
    };
    auto *beforeOpacity = opacity(QStringLiteral("onionBeforeOpacitySpin"),
                                  settings.onionBeforeOpacity);
    auto *afterOpacity = opacity(QStringLiteral("onionAfterOpacitySpin"),
                                 settings.onionAfterOpacity);
    form->addRow(tr("Opacidade dos quadros anteriores:"), beforeOpacity);
    form->addRow(tr("Opacidade dos quadros seguintes:"), afterOpacity);
    layout->addLayout(form);

    auto *hint = new QLabel(
        tr("A opacidade diminui conforme o quadro fica mais distante do atual."));
    hint->setWordWrap(true);
    layout->addWidget(hint);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Ok)->setText(tr("Aplicar"));
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(buttons);

    if (dialog.exec() == QDialog::Accepted) {
        settings.onionBeforeOpacity = beforeOpacity->value();
        settings.onionAfterOpacity = afterOpacity->value();
        m_doc->setAnimation(settings);
    }
}

void Timeline::editAudio()
{
    AnimationSettings settings = m_doc->animation();
    QDialog dialog(this);
    dialog.setObjectName(QStringLiteral("audioTracksDialog"));
    dialog.setWindowTitle(tr("Faixas de áudio"));
    auto *box = new QVBoxLayout(&dialog);
    auto *hint = new QLabel(tr("As faixas são mixadas nos vídeos MP4 e WebM (FFmpeg necessário). "
                               "Cada faixa pode ser recortada, deslocada, ter volume e fades próprios. "
                               "O arquivo original permanece no disco; o projeto guarda seu caminho."));
    hint->setWordWrap(true);
    box->addWidget(hint);
    auto *list = new QListWidget;
    list->setObjectName(QStringLiteral("audioTrackList"));
    box->addWidget(list);
    auto *mixForm = new QHBoxLayout;
    mixForm->addWidget(new QLabel(tr("Volume geral")));
    auto *masterVolume = new QSpinBox;
    masterVolume->setObjectName(QStringLiteral("audioMasterVolumeSpin"));
    masterVolume->setRange(0, 200);
    masterVolume->setSuffix(QStringLiteral(" %"));
    masterVolume->setValue(settings.masterVolume);
    masterVolume->setToolTip(tr("Ajusta o volume de todas as faixas na exportação."));
    mixForm->addWidget(masterVolume);
    mixForm->addStretch();
    auto *trackMute = new QCheckBox(tr("Silenciar faixa selecionada"));
    trackMute->setObjectName(QStringLiteral("audioTrackMuteCheck"));
    mixForm->addWidget(trackMute);
    box->addLayout(mixForm);
    const int timelineDuration = Animation::durationMs(
        Animation::holds(*m_doc), settings.fps);
    auto *clipTimeline = new AudioClipTimeline(
        &settings.audio, timelineDuration, &dialog);
    box->addWidget(clipTimeline);
    auto *form = new QHBoxLayout;
    auto *offset = new QSpinBox;
    offset->setObjectName(QStringLiteral("audioOffsetSpin"));
    offset->setRange(0, 3600000);
    offset->setSingleStep(100);
    offset->setSuffix(tr(" ms"));
    auto *volume = new QSpinBox;
    volume->setObjectName(QStringLiteral("audioVolumeSpin"));
    volume->setRange(0, 200);
    volume->setSuffix(QStringLiteral(" %"));
    form->addWidget(new QLabel(tr("Início")));
    form->addWidget(offset);
    form->addWidget(new QLabel(tr("Volume")));
    form->addWidget(volume);
    form->addStretch();
    auto *add = new QPushButton(tr("Adicionar…"));
    add->setObjectName(QStringLiteral("audioAddButton"));
    auto *remove = new QPushButton(tr("Remover"));
    remove->setObjectName(QStringLiteral("audioRemoveButton"));
    auto *duplicate = new QPushButton(tr("Duplicar clipe"));
    duplicate->setObjectName(QStringLiteral("audioDuplicateButton"));
    duplicate->setToolTip(tr("Cria uma cópia do clipe selecionado com os mesmos ajustes."));
    auto *reselect = new QPushButton(tr("Substituir arquivo…"));
    reselect->setObjectName(QStringLiteral("audioReselectButton"));
    reselect->setToolTip(tr("Troca o arquivo de origem e preserva os ajustes do clipe."));
    auto *moveUp = new QPushButton(tr("↑"));
    moveUp->setObjectName(QStringLiteral("audioMoveUpButton"));
    moveUp->setAccessibleName(tr("Mover faixa para cima"));
    auto *moveDown = new QPushButton(tr("↓"));
    moveDown->setObjectName(QStringLiteral("audioMoveDownButton"));
    moveDown->setAccessibleName(tr("Mover faixa para baixo"));
    form->addWidget(add);
    form->addWidget(remove);
    form->addWidget(duplicate);
    form->addWidget(reselect);
    form->addWidget(moveUp);
    form->addWidget(moveDown);
    box->addLayout(form);

    auto *trimForm = new QHBoxLayout;
    auto makeTrimSpin = [&](const QString &name, const QString &tip) {
        auto *spin = new QSpinBox;
        spin->setObjectName(name);
        spin->setRange(0, 3600000);
        spin->setSingleStep(100);
        spin->setSuffix(tr(" ms"));
        spin->setToolTip(tip);
        trimForm->addWidget(spin);
        return spin;
    };
    trimForm->addWidget(new QLabel(tr("Corte inicial")));
    auto *trimStart = makeTrimSpin(QStringLiteral("audioTrimStartSpin"),
                                   tr("Ponto inicial no arquivo de áudio."));
    trimForm->addWidget(new QLabel(tr("Final do trecho")));
    auto *trimEnd = makeTrimSpin(QStringLiteral("audioTrimEndSpin"),
                                 tr("Ponto final no arquivo de áudio; zero usa o fim do arquivo."));
    trimForm->addStretch();
    box->addLayout(trimForm);

    auto *fadeForm = new QHBoxLayout;
    auto makeFadeSpin = [&](const QString &name, const QString &tip) {
        auto *spin = new QSpinBox;
        spin->setObjectName(name);
        spin->setRange(0, 60000);
        spin->setSingleStep(50);
        spin->setSuffix(tr(" ms"));
        spin->setToolTip(tip);
        fadeForm->addWidget(spin);
        return spin;
    };
    fadeForm->addWidget(new QLabel(tr("Fade-in")));
    auto *fadeIn = makeFadeSpin(QStringLiteral("audioFadeInSpin"),
                                tr("Duração da transição de entrada da faixa."));
    fadeForm->addWidget(new QLabel(tr("Fade-out")));
    auto *fadeOut = makeFadeSpin(QStringLiteral("audioFadeOutSpin"),
                                 tr("Duração da transição de saída no final do vídeo."));
    fadeForm->addStretch();
    box->addLayout(fadeForm);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    box->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

    bool filling = false;
    auto trackLabel = [&](int index) {
        const AudioTrack &track = settings.audio.at(index);
        const QString end = track.trimEndMs > 0
            ? QString::number(track.trimEndMs) : tr("fim");
        return tr("%1. %2%3 · Linha %4 ms · Origem %5–%6 ms")
            .arg(index + 1)
            .arg(QFileInfo(track.path).fileName())
            .arg(track.muted ? tr(" [mudo]") : QString())
            .arg(track.offsetMs)
            .arg(track.trimStartMs)
            .arg(end);
    };
    auto updateTrackLabel = [&](int row) {
        if (row >= 0 && row < list->count())
            list->item(row)->setText(trackLabel(row));
    };
    auto syncEditors = [&](int row) {
        if (row < 0 || row >= settings.audio.size())
            return;
        filling = true;
        const AudioTrack &track = settings.audio.at(row);
        offset->setValue(track.offsetMs);
        volume->setValue(track.volume);
        fadeIn->setValue(qMin(track.fadeInMs, 60000));
        fadeOut->setValue(qMin(track.fadeOutMs, 60000));
        trimStart->setValue(track.trimStartMs);
        trimEnd->setValue(track.trimEndMs);
        trackMute->setChecked(track.muted);
        trackMute->setEnabled(true);
        moveUp->setEnabled(row > 0);
        moveDown->setEnabled(row + 1 < settings.audio.size());
        filling = false;
    };
    clipTimeline->setCallbacks(
        [&](int row) {
            list->setCurrentRow(row);
            syncEditors(row);
        },
        [&](int row) {
            updateTrackLabel(row);
            syncEditors(row);
        });
    auto refresh = [&] {
        filling = true;
        const int row = list->currentRow();
        list->clear();
        for (int i = 0; i < settings.audio.size(); ++i)
            list->addItem(trackLabel(i));
        const int nextRow = settings.audio.isEmpty()
            ? -1 : qBound(0, row, int(settings.audio.size()) - 1);
        list->setCurrentRow(nextRow);
        clipTimeline->setSelectedRow(nextRow);
        clipTimeline->refreshLayout();
        const bool has = list->currentRow() >= 0;
        offset->setEnabled(has);
        volume->setEnabled(has);
        fadeIn->setEnabled(has);
        fadeOut->setEnabled(has);
        trimStart->setEnabled(has);
        trimEnd->setEnabled(has);
        trackMute->setEnabled(has);
        remove->setEnabled(has);
        moveUp->setEnabled(has && list->currentRow() > 0);
        moveDown->setEnabled(has && list->currentRow() + 1 < settings.audio.size());
        add->setEnabled(settings.audio.size() < AnimationSettings::MaxAudioTracks);
        duplicate->setEnabled(has && settings.audio.size() < AnimationSettings::MaxAudioTracks);
        reselect->setEnabled(has);
        if (has) {
            const AudioTrack &track = settings.audio.at(list->currentRow());
            offset->setValue(track.offsetMs);
            volume->setValue(track.volume);
            fadeIn->setValue(qMin(track.fadeInMs, 60000));
            fadeOut->setValue(qMin(track.fadeOutMs, 60000));
            trimStart->setValue(track.trimStartMs);
            trimEnd->setValue(track.trimEndMs);
            trackMute->setChecked(track.muted);
        }
        filling = false;
    };
    connect(masterVolume, qOverload<int>(&QSpinBox::valueChanged), &dialog, [&](int value) {
        settings.masterVolume = value;
    });
    connect(trackMute, &QCheckBox::toggled, &dialog, [&](bool muted) {
        const int row = list->currentRow();
        if (filling || row < 0 || row >= settings.audio.size())
            return;
        settings.audio[row].muted = muted;
        updateTrackLabel(row);
        clipTimeline->update();
    });
    connect(list, &QListWidget::currentRowChanged, &dialog, [&](int row) {
        if (filling || row < 0)
            return;
        clipTimeline->setSelectedRow(row);
        syncEditors(row);
    });
    connect(offset, &QSpinBox::valueChanged, &dialog, [&](int v) {
        if (!filling && list->currentRow() >= 0) {
            const int row = list->currentRow();
            settings.audio[row].offsetMs = v;
            updateTrackLabel(row);
            clipTimeline->update();
        }
    });
    connect(volume, &QSpinBox::valueChanged, &dialog, [&](int v) {
        if (!filling && list->currentRow() >= 0)
            settings.audio[list->currentRow()].volume = v;
        clipTimeline->update();
    });
    connect(fadeIn, &QSpinBox::valueChanged, &dialog, [&](int v) {
        if (!filling && list->currentRow() >= 0)
            settings.audio[list->currentRow()].fadeInMs = v;
        clipTimeline->update();
    });
    connect(fadeOut, &QSpinBox::valueChanged, &dialog, [&](int v) {
        if (!filling && list->currentRow() >= 0)
            settings.audio[list->currentRow()].fadeOutMs = v;
        clipTimeline->update();
    });
    connect(trimStart, &QSpinBox::valueChanged, &dialog, [&](int v) {
        if (!filling && list->currentRow() >= 0) {
            AudioTrack &track = settings.audio[list->currentRow()];
            track.trimStartMs = v;
            if (track.trimEndMs > 0 && track.trimEndMs <= v) {
                track.trimEndMs = 0;
                const QSignalBlocker blocker(trimEnd);
                trimEnd->setValue(0);
            }
            updateTrackLabel(list->currentRow());
            clipTimeline->update();
        }
    });
    connect(trimEnd, &QSpinBox::valueChanged, &dialog, [&](int v) {
        if (!filling && list->currentRow() >= 0) {
            AudioTrack &track = settings.audio[list->currentRow()];
            track.trimEndMs = v > 0 && v <= track.trimStartMs ? 0 : v;
            if (track.trimEndMs != v) {
                const QSignalBlocker blocker(trimEnd);
                trimEnd->setValue(track.trimEndMs);
            }
            updateTrackLabel(list->currentRow());
            clipTimeline->update();
        }
    });
    connect(duplicate, &QPushButton::clicked, &dialog, [&] {
        const int row = list->currentRow();
        if (row < 0 || row >= settings.audio.size()
            || settings.audio.size() >= AnimationSettings::MaxAudioTracks)
            return;
        const AudioTrack copy = settings.audio.at(row);
        settings.audio.insert(row + 1, copy);
        refresh();
        list->setCurrentRow(row + 1);
    });
    connect(reselect, &QPushButton::clicked, &dialog, [&] {
        const int row = list->currentRow();
        if (row < 0 || row >= settings.audio.size())
            return;
        const QString currentPath = settings.audio.at(row).path;
        const QString path = QFileDialog::getOpenFileName(
            &dialog, tr("Substituir arquivo de áudio"),
            QFileInfo(currentPath).absolutePath(),
            tr("Áudio (*.mp3 *.wav *.ogg *.flac *.m4a *.aac);;Todos os arquivos (*)"));
        if (path.isEmpty())
            return;
        // Only the source changes; timing, trims, volume, mute and fades stay intact.
        settings.audio[row].path = path;
        updateTrackLabel(row);
        clipTimeline->update();
    });
    auto moveTrack = [&](int delta) {
        const int row = list->currentRow();
        const int target = row + delta;
        if (row < 0 || target < 0 || target >= settings.audio.size())
            return;
        settings.audio.move(row, target);
        refresh();
        list->setCurrentRow(target);
    };
    connect(moveUp, &QPushButton::clicked, &dialog, [&] { moveTrack(-1); });
    connect(moveDown, &QPushButton::clicked, &dialog, [&] { moveTrack(1); });
    connect(add, &QPushButton::clicked, &dialog, [&] {
        const QString path = QFileDialog::getOpenFileName(
            &dialog, tr("Adicionar faixa de áudio"), QString(),
            tr("Áudio (*.mp3 *.wav *.ogg *.flac *.m4a *.aac);;Todos os arquivos (*)"));
        if (path.isEmpty())
            return;
        AudioTrack t;
        t.path = path;
        settings.audio.append(t);
        refresh();
        list->setCurrentRow(settings.audio.size() - 1);
    });
    connect(remove, &QPushButton::clicked, &dialog, [&] {
        if (list->currentRow() >= 0) {
            settings.audio.removeAt(list->currentRow());
            refresh();
        }
    });
    refresh();
    if (dialog.exec() == QDialog::Accepted)
        m_doc->setAnimation(settings);
}
