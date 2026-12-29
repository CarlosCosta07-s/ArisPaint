#include "ui/SpeedpaintDialog.h"

#include "core/ProcessRecorder.h"
#include "core/FileIO.h"
#include "core/Document.h"
#include "ui/VideoExportDialog.h"

#include "core/Gif.h"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QColorDialog>
#include <QDir>
#include <QDialogButtonBox>
#include <QDesktopServices>
#include <QComboBox>
#include <QHBoxLayout>
#include <QImage>
#include <QFrame>
#include <QInputDialog>
#include <QLineEdit>
#include <QMap>
#include <QGuiApplication>
#include <QMouseEvent>
#include <QScreen>
#include <QLabel>
#include <QFileDialog>
#include <QFileInfo>
#include <QMenu>
#include <QMessageBox>
#include <QSaveFile>
#include <QShortcut>
#include <QKeySequence>
#include <QKeySequenceEdit>
#include <QPixmap>
#include <QPainter>
#include <QPolygonF>
#include <QColor>
#include <QPair>
#include <QCache>
#include <QPaintEvent>
#include <QStyle>
#include <QStyleOptionSlider>
#include <QPushButton>
#include <QResizeEvent>
#include <QProgressDialog>
#include <QSlider>
#include <QSpinBox>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QStringList>
#include <QSet>
#include <QTimer>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>
#include <algorithm>
#include <limits>
#include <utility>

namespace {

bool isValidChapterShortcut(const QKeySequence &sequence)
{
    if (sequence.isEmpty() || sequence.count() != 1)
        return false;

    const Qt::KeyboardModifiers modifiers =
        sequence[0].keyboardModifiers();
    if (!modifiers.testFlag(Qt::ControlModifier)
        && !modifiers.testFlag(Qt::AltModifier)) {
        return false;
    }

    const QKeySequence reserved[] = {
        QKeySequence(Qt::Key_Space),
        QKeySequence(Qt::Key_Left),
        QKeySequence(Qt::Key_Right),
        QKeySequence(Qt::Key_Home),
        QKeySequence(Qt::Key_End),
        QKeySequence(Qt::CTRL | Qt::Key_Left),
        QKeySequence(Qt::CTRL | Qt::Key_Right),
        QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_Left),
        QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_Right)
    };
    for (const QKeySequence &shortcut : reserved) {
        if (sequence == shortcut)
            return false;
    }
    return true;
}

QString formatSpeedpaintTime(qint64 timestampMs)
{
    timestampMs = qMax<qint64>(0, timestampMs);
    const qint64 hours = timestampMs / 3600000;
    const qint64 minutes = (timestampMs / 60000) % 60;
    const qint64 seconds = (timestampMs / 1000) % 60;
    const qint64 milliseconds = timestampMs % 1000;
    if (hours > 0) {
        return QStringLiteral("%1:%2:%3.%4")
            .arg(hours, 2, 10, QLatin1Char('0'))
            .arg(minutes, 2, 10, QLatin1Char('0'))
            .arg(seconds, 2, 10, QLatin1Char('0'))
            .arg(milliseconds, 3, 10, QLatin1Char('0'));
    }
    return QStringLiteral("%1:%2.%3")
        .arg(minutes, 2, 10, QLatin1Char('0'))
        .arg(seconds, 2, 10, QLatin1Char('0'))
        .arg(milliseconds, 3, 10, QLatin1Char('0'));
}

qint64 playbackTimeAfter(qint64 startMs, qint64 elapsedMs, int speedPercent)
{
    if (elapsedMs <= 0 || speedPercent <= 0)
        return startMs;

    constexpr qint64 Scale = 100;
    const qint64 whole = elapsedMs / Scale;
    const qint64 remainder = elapsedMs % Scale;
    const qint64 maximum = std::numeric_limits<qint64>::max();

    if (whole > maximum / speedPercent)
        return maximum;
    const qint64 scaledWhole = whole * speedPercent;
    const qint64 scaledRemainder = (remainder * speedPercent) / Scale;
    if (scaledWhole > maximum - scaledRemainder)
        return maximum;
    const qint64 delta = scaledWhole + scaledRemainder;
    if (startMs > maximum - delta)
        return maximum;
    return startMs + delta;
}

class SnapshotTimelineSlider final : public QSlider
{
public:
    explicit SnapshotTimelineSlider(const ProcessRecorder &recorder, QWidget *parent = nullptr)
        : QSlider(Qt::Horizontal, parent), m_recorder(recorder)
    {
        setMinimumHeight(24);
        setMouseTracking(true);
        setAccessibleName(tr("Linha do tempo do speedpaint"));
        setToolTip(tr("Passe o cursor para pré-visualizar um quadro. Os marcadores indicam "
                      "pontos com estados editáveis salvos."));

        m_previewPopup = new QFrame(this, Qt::ToolTip | Qt::FramelessWindowHint);
        m_previewPopup->setObjectName(QStringLiteral("speedpaintTimelinePreview"));
        m_previewPopup->setAttribute(Qt::WA_ShowWithoutActivating);
        m_previewPopup->setAttribute(Qt::WA_TransparentForMouseEvents);
        m_previewPopup->setFixedWidth(196);
        auto *previewLayout = new QVBoxLayout(m_previewPopup);
        previewLayout->setContentsMargins(7, 7, 7, 7);
        previewLayout->setSpacing(4);

        m_previewImage = new QLabel(m_previewPopup);
        m_previewImage->setObjectName(QStringLiteral("speedpaintTimelineThumbnail"));
        m_previewImage->setFixedSize(180, 108);
        m_previewImage->setAlignment(Qt::AlignCenter);
        previewLayout->addWidget(m_previewImage);

        m_previewTime = new QLabel(m_previewPopup);
        m_previewTime->setObjectName(QStringLiteral("speedpaintTimelinePreviewTime"));
        m_previewTime->setAlignment(Qt::AlignCenter);
        previewLayout->addWidget(m_previewTime);

        m_previewPopup->hide();
    }

    void setTimelineMarkers(const QVector<ProcessTimelineMarker> &markers)
    {
        m_timelineMarkers.clear();
        QVariantList frameIndices;
        QVariantList markerColors;
        frameIndices.reserve(markers.size());
        markerColors.reserve(markers.size());
        for (const ProcessTimelineMarker &marker : markers) {
            const int frameIndex = m_recorder.frameIndexAtTime(marker.timestampMs);
            if (frameIndex < 0)
                continue;
            m_timelineMarkers.append(qMakePair(frameIndex, marker));
            frameIndices.append(frameIndex);
            markerColors.append(marker.colorRgba);
        }
        setProperty("timelineMarkerFrameIndices", frameIndices);
        setProperty("timelineMarkerColorValues", markerColors);
        updateTimelineMarkerProperties();
        update();
    }

    void setCollapsedGroups(const QSet<QString> &groups)
    {
        m_collapsedGroups = groups;
        updateTimelineMarkerProperties();
        update();
    }

    void setSnapshotFrames(const QVector<int> &frameIndices)
    {
        m_snapshotFrames = frameIndices;
        QVariantList values;
        values.reserve(frameIndices.size());
        for (int frameIndex : frameIndices)
            values.append(frameIndex);
        setProperty("snapshotFrameIndices", values);
        update();
    }

protected:
    void mouseMoveEvent(QMouseEvent *event) override
    {
        if (event->buttons() & Qt::LeftButton) {
            hidePreview();
        } else {
            updatePreviewAt(event->position().toPoint());
        }
        QSlider::mouseMoveEvent(event);
    }

    void mousePressEvent(QMouseEvent *event) override
    {
        hidePreview();
        QSlider::mousePressEvent(event);
    }

    void leaveEvent(QEvent *event) override
    {
        hidePreview();
        QSlider::leaveEvent(event);
    }

    void paintEvent(QPaintEvent *event) override
    {
        QSlider::paintEvent(event);
        if (maximum() <= minimum()
            || (m_snapshotFrames.isEmpty() && m_timelineMarkers.isEmpty()))
            return;

        QStyleOptionSlider option;
        initStyleOption(&option);
        const QRect groove = style()->subControlRect(
            QStyle::CC_Slider, &option, QStyle::SC_SliderGroove, this);
        const QRect handle = style()->subControlRect(
            QStyle::CC_Slider, &option, QStyle::SC_SliderHandle, this);
        const int firstPosition = groove.left() + handle.width() / 2;
        const int lastPosition = groove.right() - handle.width() / 2 + 1;
        const int span = lastPosition - firstPosition;
        if (span <= 0)
            return;

        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);
        QPen outline(palette().color(QPalette::Window));
        outline.setWidth(1);
        painter.setPen(outline);
        painter.setBrush(palette().color(QPalette::Highlight));
        const int markerY = height() - 4;
        for (int frameIndex : m_snapshotFrames) {
            if (frameIndex < minimum() || frameIndex > maximum())
                continue;
            const int x = firstPosition + QStyle::sliderPositionFromValue(
                minimum(), maximum(), frameIndex, span, option.upsideDown);
            painter.drawEllipse(QPointF(x, markerY), 2.5, 2.5);
        }

        QMap<QString, int> collapsedGroupCounts;
        for (const auto &marker : std::as_const(m_timelineMarkers)) {
            if (!marker.second.group.isEmpty()
                && m_collapsedGroups.contains(marker.second.group))
                ++collapsedGroupCounts[marker.second.group];
        }

        QSet<QString> representedGroups;
        for (const auto &marker : std::as_const(m_timelineMarkers)) {
            const int frameIndex = marker.first;
            if (frameIndex < minimum() || frameIndex > maximum())
                continue;

            const QString &group = marker.second.group;
            const bool collapsed = !group.isEmpty() && m_collapsedGroups.contains(group);
            if (collapsed) {
                if (representedGroups.contains(group))
                    continue;
                representedGroups.insert(group);
            }

            const int x = firstPosition + QStyle::sliderPositionFromValue(
                minimum(), maximum(), frameIndex, span, option.upsideDown);
            const QColor color = QColor::fromRgba(marker.second.colorRgba);
            painter.setPen(QPen(palette().color(QPalette::Window), 1));
            painter.setBrush(color);

            if (collapsed) {
                QPolygonF diamond;
                diamond << QPointF(x, markerY - 9)
                        << QPointF(x + 6, markerY - 3)
                        << QPointF(x, markerY + 3)
                        << QPointF(x - 6, markerY - 3);
                painter.drawPolygon(diamond);

                const QRectF countBadge(qBound(0, x + 5, width() - 20),
                                        markerY - 19, 18, 14);
                painter.setPen(QPen(color.darker(145), 1));
                painter.setBrush(color);
                painter.drawRoundedRect(countBadge, 4, 4);
                painter.setPen(palette().color(QPalette::HighlightedText));
                painter.drawText(countBadge, Qt::AlignCenter,
                                 QString::number(collapsedGroupCounts.value(group)));
            } else {
                QPolygonF diamond;
                diamond << QPointF(x, markerY - 7)
                        << QPointF(x + 4, markerY - 3)
                        << QPointF(x, markerY + 1)
                        << QPointF(x - 4, markerY - 3);
                painter.drawPolygon(diamond);
            }
        }
    }

private:
    void updateTimelineMarkerProperties()
    {
        QVariantList collapsedGroups;
        for (const QString &group : std::as_const(m_collapsedGroups))
            collapsedGroups.append(group);
        setProperty("timelineCollapsedGroups", collapsedGroups);

        QVariantList visibleFrames;
        QSet<QString> representedGroups;
        for (const auto &marker : std::as_const(m_timelineMarkers)) {
            const QString &group = marker.second.group;
            if (!group.isEmpty() && m_collapsedGroups.contains(group)) {
                if (representedGroups.contains(group))
                    continue;
                representedGroups.insert(group);
            }
            visibleFrames.append(marker.first);
        }
        setProperty("timelineVisibleMarkerFrameIndices", visibleFrames);
    }

    void updatePreviewAt(const QPoint &point)
    {
        QStyleOptionSlider option;
        initStyleOption(&option);
        const QRect groove = style()->subControlRect(
            QStyle::CC_Slider, &option, QStyle::SC_SliderGroove, this);
        const QRect handle = style()->subControlRect(
            QStyle::CC_Slider, &option, QStyle::SC_SliderHandle, this);
        const int firstPosition = groove.left() + handle.width() / 2;
        const int lastPosition = groove.right() - handle.width() / 2 + 1;
        const int span = lastPosition - firstPosition;
        if (span <= 0 || point.x() < firstPosition || point.x() > lastPosition) {
            hidePreview();
            return;
        }

        const int frameIndex = QStyle::sliderValueFromPosition(
            minimum(), maximum(), point.x() - firstPosition, span, option.upsideDown);
        if (frameIndex == m_lastPreviewIndex && m_previewPopup->isVisible())
            return;

        QPixmap *thumbnail = m_previewCache.object(frameIndex);
        if (thumbnail) {
            ++m_previewCacheHits;
            setProperty("thumbnailCacheHits", m_previewCacheHits);
        } else {
            const QImage frame = m_recorder.frameAt(frameIndex);
            if (frame.isNull()) {
                hidePreview();
                return;
            }
            auto *scaled = new QPixmap(QPixmap::fromImage(frame).scaled(
                m_previewImage->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
            m_previewCache.insert(frameIndex, scaled);
            thumbnail = m_previewCache.object(frameIndex);
            setProperty("thumbnailCacheEntries", m_previewCache.size());
        }

        m_lastPreviewIndex = frameIndex;
        setProperty("hoveredFrameIndex", frameIndex);
        m_previewImage->setProperty("frameIndex", frameIndex);
        m_previewImage->setPixmap(*thumbnail);
        const qint64 timestamp = qMax<qint64>(0, m_recorder.timestampAt(frameIndex));
        QString previewText = tr("Quadro %1  ·  %2")
            .arg(frameIndex + 1)
            .arg(formatSpeedpaintTime(timestamp));
        QString chapterLabel;
        QString chapterShortcut;
        for (const auto &marker : std::as_const(m_timelineMarkers)) {
            if (marker.first == frameIndex) {
                chapterLabel = marker.second.label;
                const QKeySequence sequence = QKeySequence::fromString(
                    marker.second.shortcut, QKeySequence::PortableText);
                chapterShortcut = sequence.toString(QKeySequence::NativeText);
                break;
            }
        }
        if (!chapterLabel.isEmpty())
            previewText += QStringLiteral("\n") + chapterLabel;
        if (!chapterShortcut.isEmpty()) {
            previewText += QStringLiteral("\n")
                + tr("Atalho: %1").arg(chapterShortcut);
        }
        m_previewTime->setText(previewText);
        m_previewTime->setToolTip(chapterShortcut.isEmpty()
            ? chapterLabel
            : tr("%1\nAtalho: %2").arg(chapterLabel, chapterShortcut));
        setProperty("hoveredChapterLabel", chapterLabel);
        setProperty("hoveredChapterShortcut", chapterShortcut);

        m_previewPopup->adjustSize();
        const QPoint globalAnchor = mapToGlobal(QPoint(point.x(), 0));
        QScreen *screen = QGuiApplication::screenAt(globalAnchor);
        if (!screen)
            screen = QGuiApplication::primaryScreen();
        int popupX = globalAnchor.x() - m_previewPopup->width() / 2;
        int popupY = globalAnchor.y() - m_previewPopup->height() - 10;
        if (screen) {
            const QRect available = screen->availableGeometry();
            popupX = qBound(available.left(),
                            popupX,
                            qMax(available.left(), available.right() - m_previewPopup->width() + 1));
            if (popupY < available.top())
                popupY = mapToGlobal(QPoint(point.x(), height() + 8)).y();
            popupY = qMin(popupY,
                          available.bottom() - m_previewPopup->height() + 1);
        }
        m_previewPopup->move(popupX, popupY);
        m_previewPopup->show();
    }

    void hidePreview()
    {
        if (m_previewPopup)
            m_previewPopup->hide();
        m_lastPreviewIndex = -1;
        setProperty("hoveredFrameIndex", -1);
        setProperty("hoveredChapterLabel", QString());
        setProperty("hoveredChapterShortcut", QString());
    }

    const ProcessRecorder &m_recorder;
    QFrame *m_previewPopup = nullptr;
    QLabel *m_previewImage = nullptr;
    QLabel *m_previewTime = nullptr;
    QVector<int> m_snapshotFrames;
    QVector<QPair<int, ProcessTimelineMarker>> m_timelineMarkers;
    QSet<QString> m_collapsedGroups;
    QCache<int, QPixmap> m_previewCache{24};
    int m_previewCacheHits = 0;
    int m_lastPreviewIndex = -1;
};

class PreviewLabel final : public QLabel
{
public:
    explicit PreviewLabel(QWidget *parent = nullptr) : QLabel(parent)
    {
        setAlignment(Qt::AlignCenter);
        setMinimumSize(420, 280);
        setObjectName(QStringLiteral("speedpaintPreview"));
    }

    void setFrame(const QImage &image, bool playbackRendering = false)
    {
        m_frame = image;
        m_playbackRendering = playbackRendering;
        setProperty("playbackRendering", m_playbackRendering);
        update();
    }

protected:
    void paintEvent(QPaintEvent *event) override
    {
        // Deixa o estilo pintar o fundo/borda antes de desenhar o frame.
        QLabel::paintEvent(event);
        if (m_frame.isNull())
            return;

        QPainter painter(this);
        painter.setRenderHint(QPainter::SmoothPixmapTransform, !m_playbackRendering);
        const QRectF available = QRectF(rect()).adjusted(8.0, 8.0, -8.0, -8.0);
        if (available.isEmpty())
            return;
        QSizeF targetSize(m_frame.size());
        targetSize.scale(available.size(), Qt::KeepAspectRatio);
        const QRectF target(
            available.center().x() - targetSize.width() / 2.0,
            available.center().y() - targetSize.height() / 2.0,
            targetSize.width(), targetSize.height());
        painter.drawImage(target, m_frame);
    }

private:
    QImage m_frame;
    bool m_playbackRendering = false;
};

} // namespace

SpeedpaintDialog::SpeedpaintDialog(ProcessRecorder &recorder, QWidget *parent)
    : QDialog(parent), m_recorder(recorder)
{
    setObjectName(QStringLiteral("speedpaintDialog"));
    setWindowTitle(tr("Speedpaint — ArisPaint"));
    setMinimumSize(620, 440);
    resize(920, 680);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(18, 18, 18, 16);
    root->setSpacing(12);

    auto *heading = new QLabel(tr("Reprodução do processo"), this);
    heading->setObjectName(QStringLiteral("speedpaintHeading"));
    auto *description = new QLabel(
        tr("Revise a gravação contínua do processo de desenho. Esta linha do tempo é "
           "independente da animação quadro a quadro."),
        this);
    description->setObjectName(QStringLiteral("speedpaintDescription"));

    auto *preview = new PreviewLabel(this);
    m_preview = preview;
    preview->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    auto *timeline = new SnapshotTimelineSlider(m_recorder, this);
    timeline->setObjectName(QStringLiteral("speedpaintTimeline"));
    timeline->setRange(0, qMax(0, m_recorder.frameCount() - 1));
    timeline->setSnapshotFrames(m_recorder.projectSnapshotFrameIndices());
    m_timeline = timeline;
    m_timeline->setSingleStep(1);
    m_timelineWindowSize = qMax(1, m_recorder.frameCount());

    m_timelineGroupsContainer = new QWidget(this);
    m_timelineGroupsContainer->setObjectName(QStringLiteral("speedpaintTimelineGroups"));
    m_timelineGroupsContainer->setVisible(false);
    m_timelineGroupsLayout = new QHBoxLayout(m_timelineGroupsContainer);
    m_timelineGroupsLayout->setContentsMargins(0, 0, 0, 0);
    m_timelineGroupsLayout->setSpacing(6);

    m_timelineZoom = new QComboBox(this);
    m_timelineZoom->setObjectName(QStringLiteral("speedpaintTimelineZoom"));
    m_timelineZoom->addItem(tr("100%"), 100);
    m_timelineZoom->addItem(tr("50%"), 50);
    m_timelineZoom->addItem(tr("25%"), 25);
    m_timelineZoom->addItem(tr("10%"), 10);
    m_timelineZoom->addItem(tr("5%"), 5);
    m_timelineZoom->setToolTip(tr("Aproximar ou afastar a linha do tempo."));
    m_timelineZoom->setCurrentIndex(0);

    m_timelineScroll = new QScrollBar(Qt::Horizontal, this);
    m_timelineScroll->setObjectName(QStringLiteral("speedpaintTimelineScroll"));
    m_timelineScroll->setToolTip(tr("Deslocar a janela visível da linha do tempo."));
    m_timelineScroll->setVisible(false);
    connect(m_timelineZoom, qOverload<int>(&QComboBox::currentIndexChanged),
            this, [this] { updateTimelineZoom(); });
    connect(m_timelineScroll, &QScrollBar::valueChanged, this, [this](int firstFrame) {
        if (isPlaying())
            togglePlayback();
        updateTimelineViewport(firstFrame);
    });
    updateTimelineViewport(0);

    connect(m_timeline, &QSlider::valueChanged, this, [this](int index) {
        if (!m_syncingTimeline)
            m_exactTimelineTimestampMs = -1;
        if (m_timer && m_timer->isActive() && !m_syncingTimeline) {
            m_timer->stop();
            m_loopResetPending = false;
            m_playButton->setText(tr("Reproduzir"));
        }
        showFrame(index);
        if (m_frameNumber && m_frameNumber->value() != index + 1) {
            const QSignalBlocker frameNumberBlocker(m_frameNumber);
            m_frameNumber->setValue(index + 1);
        }
        updateArtworkStateAvailability();
    });
    connect(m_timeline, &QSlider::sliderPressed, this, [this] {
        m_exactTimelineTimestampMs = -1;
        if (m_timer && m_timer->isActive()) {
            m_timer->stop();
            m_loopResetPending = false;
            m_playButton->setText(tr("Reproduzir"));
        }
    });

    auto *controls = new QHBoxLayout;
    m_playButton = new QPushButton(tr("Reproduzir"), this);
    m_playButton->setObjectName(QStringLiteral("speedpaintPlayButton"));
    m_playButton->setToolTip(tr("Reproduzir ou pausar (Espaço)."));
    m_playButton->setEnabled(m_recorder.frameCount() > 1);
    connect(m_playButton, &QPushButton::clicked,
            this, &SpeedpaintDialog::togglePlayback);

    m_restartButton = new QPushButton(tr("Voltar ao início"), this);
    m_restartButton->setObjectName(QStringLiteral("speedpaintRestartButton"));
    m_restartButton->setToolTip(tr("Voltar ao primeiro quadro (Home)."));
    connect(m_restartButton, &QPushButton::clicked, this, [this] {
        if (m_timer)
            m_timer->stop();
        setTimelineFrame(0, true);
    });

    m_previousFrameButton = new QPushButton(tr("◀ Quadro"), this);
    m_previousFrameButton->setObjectName(QStringLiteral("speedpaintPreviousFrameButton"));
    m_previousFrameButton->setToolTip(tr("Ir para o quadro anterior (←)."));
    connect(m_previousFrameButton, &QPushButton::clicked, this,
            [this] { stepFrame(-1); });

    m_nextFrameButton = new QPushButton(tr("Quadro ▶"), this);
    m_nextFrameButton->setObjectName(QStringLiteral("speedpaintNextFrameButton"));
    m_nextFrameButton->setToolTip(tr("Ir para o próximo quadro (→)."));
    connect(m_nextFrameButton, &QPushButton::clicked, this,
            [this] { stepFrame(1); });

    m_frameNumber = new QSpinBox(this);
    m_frameNumber->setObjectName(QStringLiteral("speedpaintFrameNumber"));
    m_frameNumber->setRange(1, qMax(1, m_recorder.frameCount()));
    m_frameNumber->setValue(1);
    m_frameNumber->setPrefix(tr("Quadro "));
    m_frameNumber->setKeyboardTracking(false);
    m_frameNumber->setAccelerated(true);
    m_frameNumber->setMinimumWidth(112);
    m_frameNumber->setMaximumWidth(132);
    m_frameNumber->setToolTip(
        tr("Digite o número do quadro para ir diretamente a qualquer ponto da gravação."));
    connect(m_frameNumber, qOverload<int>(&QSpinBox::valueChanged),
            this, [this](int oneBasedIndex) {
        setTimelineFrame(oneBasedIndex - 1, true);
    });

    m_previousSnapshotButton = new QPushButton(tr("◀ Etapa"), this);
    m_previousSnapshotButton->setObjectName(
        QStringLiteral("speedpaintPreviousSnapshotButton"));
    m_previousSnapshotButton->setToolTip(
        tr("Ir ao estado editável preservado anterior (Ctrl+←)."));
    connect(m_previousSnapshotButton, &QPushButton::clicked,
            this, [this] { stepSnapshot(-1); });

    m_nextSnapshotButton = new QPushButton(tr("Etapa ▶"), this);
    m_nextSnapshotButton->setObjectName(
        QStringLiteral("speedpaintNextSnapshotButton"));
    m_nextSnapshotButton->setToolTip(
        tr("Ir ao próximo estado editável preservado (Ctrl+→)."));
    connect(m_nextSnapshotButton, &QPushButton::clicked,
            this, [this] { stepSnapshot(1); });

    m_saveArtworkAction = new QAction(tr("Salvar arte neste ponto…"), this);
    m_saveArtworkAction->setObjectName(QStringLiteral("speedpaintSaveArtworkAction"));
    m_saveArtworkAction->setToolTip(
        tr("Salvar uma cópia editável usando o último estado preservado até o instante selecionado."));
    connect(m_saveArtworkAction, &QAction::triggered,
            this, &SpeedpaintDialog::chooseSaveArtworkAtCurrentPoint);

    auto *saveFrameAction = new QAction(tr("Salvar quadro PNG…"), this);
    saveFrameAction->setObjectName(QStringLiteral("speedpaintSaveFrameAction"));
    saveFrameAction->setToolTip(tr("Salvar como PNG a etapa atualmente selecionada."));
    connect(saveFrameAction, &QAction::triggered,
            this, &SpeedpaintDialog::chooseSaveFrame);

    auto *moreMenu = new QMenu(this);
    moreMenu->addAction(m_saveArtworkAction);
    moreMenu->addAction(saveFrameAction);
    auto *moreButton = new QToolButton(this);
    moreButton->setObjectName(QStringLiteral("speedpaintMoreActionsButton"));
    moreButton->setText(QStringLiteral("⋯"));
    moreButton->setToolTip(tr("Mais ações para o ponto selecionado."));
    moreButton->setPopupMode(QToolButton::InstantPopup);
    moreButton->setMenu(moreMenu);
    connect(moreButton, &QToolButton::pressed, this, [this] {
        if (isPlaying())
            togglePlayback();
    });

    m_chaptersButton = new QToolButton(this);
    m_chaptersButton->setObjectName(QStringLiteral("speedpaintChaptersButton"));
    m_chaptersButton->setText(tr("Capítulos"));
    m_chaptersButton->setToolTip(
        tr("Adicionar, renomear, remover e navegar pelos capítulos desta gravação."));
    m_chaptersButton->setToolButtonStyle(Qt::ToolButtonTextOnly);
    m_chaptersButton->setPopupMode(QToolButton::InstantPopup);
    m_chaptersButton->setMenu(new QMenu(m_chaptersButton));
    m_chaptersButton->menu()->setObjectName(QStringLiteral("speedpaintChaptersMenu"));
    connect(m_chaptersButton->menu(), &QMenu::aboutToShow,
            this, &SpeedpaintDialog::refreshTimelineMarkers);

    m_previousChapterButton = new QPushButton(tr("◀ Cap."), this);
    m_previousChapterButton->setObjectName(
        QStringLiteral("speedpaintPreviousChapterButton"));
    m_previousChapterButton->setToolTip(
        tr("Ir para o capítulo anterior da gravação (Ctrl+Alt+←)."));
    connect(m_previousChapterButton, &QPushButton::clicked, this,
            [this] { stepTimelineChapter(-1); });

    m_nextChapterButton = new QPushButton(tr("Cap. ▶"), this);
    m_nextChapterButton->setObjectName(
        QStringLiteral("speedpaintNextChapterButton"));
    m_nextChapterButton->setToolTip(
        tr("Ir para o próximo capítulo da gravação (Ctrl+Alt+→)."));
    connect(m_nextChapterButton, &QPushButton::clicked, this,
            [this] { stepTimelineChapter(1); });

    m_position = new QLabel(this);
    m_position->setObjectName(QStringLiteral("speedpaintFramePosition"));
    m_position->setMinimumWidth(0);
    m_position->setAlignment(Qt::AlignCenter);

    m_speed = new QComboBox(this);
    m_speed->setObjectName(QStringLiteral("speedpaintSpeedCombo"));
    m_speed->addItem(tr("0,5×"), 50);
    m_speed->addItem(tr("1×"), 100);
    m_speed->addItem(tr("2×"), 200);
    m_speed->addItem(tr("4×"), 400);
    m_speed->addItem(tr("8×"), 800);
    m_speed->addItem(tr("16×"), 1600);
    m_speed->addItem(tr("32×"), 3200);
    m_speed->addItem(tr("64×"), 6400);
    m_speed->setCurrentIndex(2);
    connect(m_speed, qOverload<int>(&QComboBox::currentIndexChanged),
            this, &SpeedpaintDialog::updatePlaybackInterval);

    m_loop = new QCheckBox(tr("Repetir"), this);
    m_loop->setObjectName(QStringLiteral("speedpaintLoopCheck"));
    m_loop->setToolTip(tr("Recomeçar automaticamente quando o speedpaint chegar ao fim."));
    m_loop->setChecked(false);

    controls->addWidget(m_playButton);
    controls->addWidget(m_previousFrameButton);
    controls->addWidget(m_nextFrameButton);
    controls->addWidget(m_restartButton);
    controls->addWidget(m_frameNumber);
    controls->addWidget(moreButton);
    controls->addStretch();

    auto *playbackOptionsRow = new QWidget(this);
    playbackOptionsRow->setObjectName(QStringLiteral("speedpaintPlaybackOptions"));
    auto *playbackOptions = new QHBoxLayout(playbackOptionsRow);
    playbackOptions->setContentsMargins(10, 4, 10, 4);
    playbackOptions->setSpacing(8);
    playbackOptions->addWidget(new QLabel(tr("Velocidade"), playbackOptionsRow));
    playbackOptions->addWidget(m_speed);
    playbackOptions->addWidget(m_loop);
    playbackOptions->addStretch();

    auto *timelineNavigation = new QHBoxLayout;
    timelineNavigation->addWidget(new QLabel(tr("Zoom"), this));
    timelineNavigation->addWidget(m_timelineZoom);
    timelineNavigation->addWidget(m_previousSnapshotButton);
    timelineNavigation->addWidget(m_nextSnapshotButton);
    timelineNavigation->addWidget(m_chaptersButton);
    timelineNavigation->addWidget(m_previousChapterButton);
    timelineNavigation->addWidget(m_nextChapterButton);
    timelineNavigation->addWidget(m_timelineScroll, 1);
    auto *exportControls = new QHBoxLayout;
    auto *exportVideoButton = new QPushButton(tr("Exportar vídeo…"), this);
    exportVideoButton->setObjectName(QStringLiteral("speedpaintExportVideoButton"));
    exportVideoButton->setEnabled(m_recorder.frameCount() > 1);
    connect(exportVideoButton, &QPushButton::clicked,
            this, &SpeedpaintDialog::exportVideo);
    auto *exportGifButton = new QPushButton(tr("Exportar GIF…"), this);
    exportGifButton->setObjectName(QStringLiteral("speedpaintExportGifButton"));
    exportGifButton->setToolTip(tr("GIF curto e leve do processo inteiro, ideal para compartilhar."));
    exportGifButton->setEnabled(m_recorder.frameCount() > 1);
    connect(exportGifButton, &QPushButton::clicked, this, &SpeedpaintDialog::exportGif);
    auto *exportProcessButton = new QPushButton(tr("Exportar processo…"), this);
    exportProcessButton->setObjectName(QStringLiteral("speedpaintExportProcessButton"));
    exportProcessButton->setEnabled(m_recorder.frameCount() > 0);
    connect(exportProcessButton, &QPushButton::clicked,
            this, &SpeedpaintDialog::exportProcessArchive);
    exportControls->addWidget(exportVideoButton);
    exportControls->addWidget(exportGifButton);
    exportControls->addWidget(exportProcessButton);
    exportControls->addStretch();

    root->addWidget(heading);
    root->addWidget(description);
    root->addWidget(preview, 1);
    root->addWidget(m_timelineGroupsContainer);
    root->addWidget(m_timeline);
    root->addWidget(m_position);
    root->addLayout(timelineNavigation);
    root->addLayout(controls);
    root->addWidget(playbackOptionsRow);
    root->addLayout(exportControls);


    m_timer = new QTimer(this);
    // Mantém a navegação temporal estável; o relógio monotônico continua sendo a fonte do tempo.
    m_timer->setTimerType(Qt::PreciseTimer);
    connect(m_timer, &QTimer::timeout, this, &SpeedpaintDialog::advanceFrame);

    auto *playShortcut = new QShortcut(QKeySequence(Qt::Key_Space), this);
    playShortcut->setObjectName(QStringLiteral("speedpaintPlayShortcut"));
    playShortcut->setContext(Qt::WindowShortcut);
    connect(playShortcut, &QShortcut::activated,
            this, &SpeedpaintDialog::togglePlayback);

    auto stopAndSelect = [this](int index) {
        if (m_timer && m_timer->isActive())
            m_timer->stop();
        if (m_playButton)
            m_playButton->setText(tr("Reproduzir"));
        setTimelineFrame(index);
        updateFrameNavigationButtons();
    };
    auto *previousShortcut = new QShortcut(QKeySequence(Qt::Key_Left), this);
    previousShortcut->setObjectName(QStringLiteral("speedpaintPreviousFrameShortcut"));
    previousShortcut->setContext(Qt::WindowShortcut);
    connect(previousShortcut, &QShortcut::activated, this, [this, stopAndSelect] {
        stopAndSelect(currentFrameIndex() - 1);
    });
    auto *nextShortcut = new QShortcut(QKeySequence(Qt::Key_Right), this);
    nextShortcut->setObjectName(QStringLiteral("speedpaintNextFrameShortcut"));
    nextShortcut->setContext(Qt::WindowShortcut);
    connect(nextShortcut, &QShortcut::activated, this, [this, stopAndSelect] {
        stopAndSelect(currentFrameIndex() + 1);
    });
    auto *homeShortcut = new QShortcut(QKeySequence(Qt::Key_Home), this);
    homeShortcut->setObjectName(QStringLiteral("speedpaintHomeShortcut"));
    homeShortcut->setContext(Qt::WindowShortcut);
    connect(homeShortcut, &QShortcut::activated, this, [stopAndSelect] {
        stopAndSelect(0);
    });
    auto *endShortcut = new QShortcut(QKeySequence(Qt::Key_End), this);
    endShortcut->setObjectName(QStringLiteral("speedpaintEndShortcut"));
    endShortcut->setContext(Qt::WindowShortcut);
    connect(endShortcut, &QShortcut::activated, this, [this, stopAndSelect] {
        stopAndSelect(m_recorder.frameCount() - 1);
    });
    auto *previousSnapshotShortcut = new QShortcut(
        QKeySequence(Qt::CTRL | Qt::Key_Left), this);
    previousSnapshotShortcut->setObjectName(
        QStringLiteral("speedpaintPreviousSnapshotShortcut"));
    previousSnapshotShortcut->setContext(Qt::WindowShortcut);
    connect(previousSnapshotShortcut, &QShortcut::activated,
            this, [this] { stepSnapshot(-1); });
    auto *nextSnapshotShortcut = new QShortcut(
        QKeySequence(Qt::CTRL | Qt::Key_Right), this);
    nextSnapshotShortcut->setObjectName(
        QStringLiteral("speedpaintNextSnapshotShortcut"));
    nextSnapshotShortcut->setContext(Qt::WindowShortcut);
    connect(nextSnapshotShortcut, &QShortcut::activated,
            this, [this] { stepSnapshot(1); });

    auto *previousChapterShortcut = new QShortcut(
        QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_Left), this);
    previousChapterShortcut->setObjectName(
        QStringLiteral("speedpaintPreviousChapterShortcut"));
    previousChapterShortcut->setContext(Qt::WindowShortcut);
    connect(previousChapterShortcut, &QShortcut::activated,
            this, [this] { stepTimelineChapter(-1); });

    auto *nextChapterShortcut = new QShortcut(
        QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_Right), this);
    nextChapterShortcut->setObjectName(
        QStringLiteral("speedpaintNextChapterShortcut"));
    nextChapterShortcut->setContext(Qt::WindowShortcut);
    connect(nextChapterShortcut, &QShortcut::activated,
            this, [this] { stepTimelineChapter(1); });

    refreshTimelineMarkers();
    updatePlaybackInterval();
    showFrame(0);
    updateArtworkStateAvailability();
}

int SpeedpaintDialog::currentFrameIndex() const
{
    return m_timeline ? m_timeline->value() : 0;
}

bool SpeedpaintDialog::isPlaying() const
{
    return m_timer && m_timer->isActive();
}

bool SpeedpaintDialog::saveCurrentArtworkState(const QString &path, QString *error) const
{
    return saveCurrentArtworkStateAtFrame(currentFrameIndex(), path, error);
}

bool SpeedpaintDialog::saveCurrentArtworkStateAtFrame(
    int frameIndex, const QString &path, QString *error) const
{
    const qint64 timestamp = m_recorder.timestampAt(frameIndex);
    const QByteArray snapshot = timestamp >= 0
        ? m_recorder.projectSnapshotAtTime(timestamp) : QByteArray{};
    if (snapshot.isEmpty()) {
        if (error)
            *error = tr("Não existe um estado editável salvo para este ponto da reprodução.");
        return false;
    }

    Document document;
    if (!FileIO::loadData(document, snapshot, error))
        return false;
    return FileIO::saveProject(document, path, error);
}

void SpeedpaintDialog::updateArtworkStateAvailability()
{
    if (!m_saveArtworkAction || !m_timeline)
        return;
    const qint64 timestamp = m_recorder.timestampAt(currentFrameIndex());
    m_saveArtworkAction->setEnabled(
        timestamp >= 0 && m_recorder.hasProjectSnapshotAtTime(timestamp));
}

void SpeedpaintDialog::chooseSaveArtworkAtCurrentPoint()
{
    const int selectedFrame = currentFrameIndex();
    if (isPlaying())
        togglePlayback();

    const QString suggestedName = QStringLiteral("Speedpaint-etapa-%1.aris")
        .arg(selectedFrame + 1, 4, 10, QLatin1Char('0'));
    QString path = QFileDialog::getSaveFileName(
        this, tr("Salvar arte neste ponto"), suggestedName,
        tr("Projeto ArisPaint (*.aris)"));
    if (path.isEmpty())
        return;
    if (QFileInfo(path).suffix().isEmpty())
        path += QStringLiteral(".aris");

    QString error;
    if (!saveCurrentArtworkStateAtFrame(selectedFrame, path, &error)) {
        QMessageBox::warning(this, tr("Não foi possível salvar a etapa"), error);
        return;
    }
    QMessageBox::information(
        this, tr("Etapa salva"),
        tr("Uma cópia editável da arte foi salva em %1.")
            .arg(QFileInfo(path).fileName()));
}

bool SpeedpaintDialog::saveCurrentFrame(const QString &path, QString *error) const
{
    return saveCurrentFrameAtIndex(currentFrameIndex(), path, error);
}

bool SpeedpaintDialog::saveCurrentFrameAtIndex(
    int frameIndex, const QString &path, QString *error) const
{
    const QImage frame = m_recorder.frameAt(frameIndex);
    if (frame.isNull()) {
        if (error)
            *error = tr("O quadro selecionado não está disponível.");
        return false;
    }

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        if (error)
            *error = file.errorString();
        return false;
    }
    if (!frame.save(&file, "PNG")) {
        file.cancelWriting();
        if (error)
            *error = tr("Não foi possível codificar o quadro como PNG.");
        return false;
    }
    if (!file.commit()) {
        if (error)
            *error = file.errorString();
        return false;
    }
    return true;
}

void SpeedpaintDialog::chooseSaveFrame()
{
    const int selectedFrame = currentFrameIndex();
    if (isPlaying())
        togglePlayback();

    const QString suggestedName = QStringLiteral("Speedpaint-quadro-%1.png")
        .arg(selectedFrame + 1, 4, 10, QLatin1Char('0'));
    QString path = QFileDialog::getSaveFileName(
        this, tr("Salvar quadro do speedpaint"), suggestedName,
        tr("Imagem PNG (*.png)"));
    if (path.isEmpty())
        return;
    if (QFileInfo(path).suffix().isEmpty())
        path += QStringLiteral(".png");

    QString error;
    if (!saveCurrentFrameAtIndex(selectedFrame, path, &error)) {
        QMessageBox::warning(this, tr("Não foi possível salvar o quadro"), error);
        return;
    }
    QMessageBox::information(this, tr("Quadro salvo"),
                             tr("A imagem foi salva em %1.")
                                 .arg(QFileInfo(path).fileName()));
}

void SpeedpaintDialog::showFrame(int index)
{
    if (!m_preview)
        return;
    const QImage frame = m_recorder.frameAt(index);
    if (auto *preview = dynamic_cast<PreviewLabel *>(m_preview))
        preview->setFrame(frame, isPlaying());
    const qint64 timestamp = qMax<qint64>(0,
        m_exactTimelineTimestampMs >= 0
            ? m_exactTimelineTimestampMs : m_recorder.timestampAt(index));
    updatePosition(index, timestamp);
    updateFrameNavigationButtons();
}

void SpeedpaintDialog::updatePosition(int index, qint64 timestampMs)
{
    if (!m_position)
        return;
    const qint64 timestamp = qMax<qint64>(0, timestampMs);
    const qint64 totalDuration = qMax<qint64>(0, m_recorder.durationMs());
    const QString timeText = formatSpeedpaintTime(timestamp);
    const QString totalTimeText = formatSpeedpaintTime(totalDuration);
    m_position->setText(tr("%1 / %2  ·  %3 / %4")
        .arg(index + 1)
        .arg(m_recorder.frameCount())
        .arg(timeText)
        .arg(totalTimeText));
    m_position->setToolTip(tr("Tempo ativo da sessão: %1 de %2")
        .arg(timeText)
        .arg(totalTimeText));
}

void SpeedpaintDialog::stepFrame(int delta)
{
    if (!m_timeline)
        return;
    setTimelineFrame(currentFrameIndex() + delta, true);
}

void SpeedpaintDialog::updateFrameNavigationButtons()
{
    const int index = currentFrameIndex();
    const int lastIndex = m_recorder.frameCount() - 1;
    if (m_previousFrameButton)
        m_previousFrameButton->setEnabled(index > 0);
    if (m_nextFrameButton)
        m_nextFrameButton->setEnabled(index < lastIndex);

    const QVector<int> snapshotFrames = m_recorder.projectSnapshotFrameIndices();
    const bool hasPreviousSnapshot = std::any_of(
        snapshotFrames.cbegin(), snapshotFrames.cend(),
        [index](int frameIndex) { return frameIndex < index; });
    const bool hasNextSnapshot = std::any_of(
        snapshotFrames.cbegin(), snapshotFrames.cend(),
        [index](int frameIndex) { return frameIndex > index; });
    if (m_previousSnapshotButton)
        m_previousSnapshotButton->setEnabled(hasPreviousSnapshot);
    if (m_nextSnapshotButton)
        m_nextSnapshotButton->setEnabled(hasNextSnapshot);

    const qint64 currentTimestamp = m_exactTimelineTimestampMs >= 0
        ? m_exactTimelineTimestampMs
        : (m_recorder.frameCount() > 0 ? m_recorder.timestampAt(index) : -1);
    const QVector<ProcessTimelineMarker> markers = m_recorder.timelineMarkers();
    const bool hasPreviousChapter = currentTimestamp >= 0 && std::any_of(
        markers.cbegin(), markers.cend(),
        [currentTimestamp](const ProcessTimelineMarker &marker) {
            return marker.timestampMs < currentTimestamp;
        });
    const bool hasNextChapter = currentTimestamp >= 0 && std::any_of(
        markers.cbegin(), markers.cend(),
        [currentTimestamp](const ProcessTimelineMarker &marker) {
            return marker.timestampMs > currentTimestamp;
        });
    if (m_previousChapterButton)
        m_previousChapterButton->setEnabled(hasPreviousChapter);
    if (m_nextChapterButton)
        m_nextChapterButton->setEnabled(hasNextChapter);
}

void SpeedpaintDialog::stepTimelineChapter(int direction)
{
    if (direction == 0)
        return;

    const QVector<ProcessTimelineMarker> markers = m_recorder.timelineMarkers();
    const qint64 currentTimestamp = m_exactTimelineTimestampMs >= 0
        ? m_exactTimelineTimestampMs
        : m_recorder.timestampAt(currentFrameIndex());
    qint64 targetTimestamp = -1;

    if (direction < 0) {
        for (auto it = markers.crbegin(); it != markers.crend(); ++it) {
            if (it->timestampMs < currentTimestamp) {
                targetTimestamp = it->timestampMs;
                break;
            }
        }
    } else {
        for (const ProcessTimelineMarker &marker : markers) {
            if (marker.timestampMs > currentTimestamp) {
                targetTimestamp = marker.timestampMs;
                break;
            }
        }
    }

    if (targetTimestamp >= 0)
        seekTimelineChapter(targetTimestamp);
}

void SpeedpaintDialog::exportGif()
{
    if (m_recorder.frameCount() < 2)
        return;
    if (isPlaying())
        togglePlayback();
    const QString path = QFileDialog::getSaveFileName(
        this, tr("Exportar GIF do speedpaint"), QStringLiteral("speedpaint.gif"),
        tr("GIF animado (*.gif)"));
    if (path.isEmpty())
        return;
    // No máximo 120 quadros, amostrados pelo tempo ativo e em até 640 px de largura.
    // Os 10 FPS preservam o formato de timelapse, sem favorecer trechos densos da captura.
    constexpr int MaxFrames = 120;
    const QVector<int> frameIndices = m_recorder.frameIndicesForTimeRange(MaxFrames);
    QVector<QImage> frames;
    frames.reserve(frameIndices.size());
    QApplication::setOverrideCursor(Qt::WaitCursor);
    for (const int frameIndex : frameIndices) {
        QImage frame = m_recorder.frameAt(frameIndex);
        if (frame.width() > 640)
            frame = frame.scaledToWidth(640, Qt::SmoothTransformation);
        frames.append(frame.convertToFormat(QImage::Format_ARGB32_Premultiplied));
    }
    QString error;
    const bool ok = Gif::save(frames, 10, path, &error);
    QApplication::restoreOverrideCursor();
    if (!ok)
        QMessageBox::warning(this, tr("Não foi possível exportar o GIF"), error);
    else
        QMessageBox::information(this, tr("GIF exportado"), tr("O GIF foi salvo em %1.")
                                     .arg(QDir::toNativeSeparators(path)));
}

void SpeedpaintDialog::updatePlaybackInterval()
{
    if (!m_speed || !m_timer)
        return;

    const int requestedSpeed = qMax(50, m_speed->currentData().toInt());
    if (m_timer->isActive() && m_playbackClock.isValid()) {
        // Trocar a velocidade ancora o relógio no ponto atual, sem retroceder
        // nem avançar o desenho de forma abrupta.
        const qint64 elapsed = m_playbackClock.elapsed();
        const qint64 currentTime = playbackTimeAfter(
            m_playbackStartMs, elapsed, m_playbackSpeedPercent);
        const qint64 firstTime = qMax<qint64>(0, m_recorder.timestampAt(0));
        const qint64 lastTime = qMax<qint64>(firstTime,
            m_recorder.timestampAt(m_recorder.frameCount() - 1));
        m_playbackStartMs = qBound(firstTime, currentTime, lastTime);
        m_playbackClock.restart();
    }
    m_playbackSpeedPercent = requestedSpeed;
    // O timer apenas consulta o relógio; os quadros mudam conforme seus tempos reais.
    m_timer->setInterval(16);
}

void SpeedpaintDialog::togglePlayback()
{
    if (!m_timer || m_recorder.frameCount() < 2)
        return;
    if (m_timer->isActive()) {
        m_timer->stop();
        m_loopResetPending = false;
        m_playButton->setText(tr("Reproduzir"));
        showFrame(currentFrameIndex()); // volta à escala suave quando pausa
        return;
    }

    if (currentFrameIndex() >= m_recorder.frameCount() - 1)
        m_timeline->setValue(0);
    m_loopResetPending = false;
    m_playbackStartMs = m_exactTimelineTimestampMs >= 0
        ? m_exactTimelineTimestampMs
        : qMax<qint64>(0, m_recorder.timestampAt(currentFrameIndex()));
    m_playbackSpeedPercent = m_speed ? qMax(50, m_speed->currentData().toInt()) : 100;
    m_playbackClock.start();
    m_playButton->setText(tr("Pausar"));
    m_timer->start();
    showFrame(currentFrameIndex()); // escala rápida apenas durante a reprodução
}

void SpeedpaintDialog::setTimelineFrame(int index, bool stopPlayback)
{
    if (!m_timeline || m_recorder.frameCount() <= 0)
        return;
    m_exactTimelineTimestampMs = -1;
    if (stopPlayback && isPlaying())
        togglePlayback();
    index = qBound(0, index, m_recorder.frameCount() - 1);
    if (index < m_timeline->minimum() || index > m_timeline->maximum()) {
        const int firstFrame = qMax(0, index - m_timelineWindowSize / 2);
        updateTimelineViewport(firstFrame);
    }
    m_syncingTimeline = true;
    m_timeline->setValue(index);
    m_syncingTimeline = false;
    if (m_frameNumber && m_frameNumber->value() != index + 1) {
        const QSignalBlocker frameNumberBlocker(m_frameNumber);
        m_frameNumber->setValue(index + 1);
    }
    showFrame(index);
    updateArtworkStateAvailability();
    updateFrameNavigationButtons();
}

void SpeedpaintDialog::updateTimelineZoom()
{
    if (!m_timelineZoom || m_recorder.frameCount() <= 0)
        return;
    const int totalFrames = m_recorder.frameCount();
    const int zoomPercent = qBound(1, m_timelineZoom->currentData().toInt(), 100);
    const int minimumVisibleFrames = qMin(2, totalFrames);
    const int visibleFrames = qBound(minimumVisibleFrames,
        (totalFrames * zoomPercent + 99) / 100, totalFrames);
    m_timelineWindowSize = visibleFrames;
    const int firstFrame = qMax(0, currentFrameIndex() - visibleFrames / 2);
    updateTimelineViewport(firstFrame);
}

void SpeedpaintDialog::updateTimelineViewport(int firstFrame)
{
    if (!m_timeline || !m_timelineScroll || m_recorder.frameCount() <= 0)
        return;
    const int totalFrames = m_recorder.frameCount();
    const int visibleFrames = qBound(qMin(2, totalFrames),
                                      m_timelineWindowSize, totalFrames);
    const int maxFirstFrame = qMax(0, totalFrames - visibleFrames);
    const int first = qBound(0, firstFrame, maxFirstFrame);
    const int last = qMin(totalFrames - 1, first + visibleFrames - 1);
    const int previousSelection = currentFrameIndex();
    const int selectedFrame = qBound(first, previousSelection, last);

    {
        const QSignalBlocker sliderBlocker(m_timeline);
        const QSignalBlocker scrollBlocker(m_timelineScroll);
        m_timelineScroll->setRange(0, maxFirstFrame);
        m_timelineScroll->setPageStep(visibleFrames);
        m_timelineScroll->setSingleStep(qMax(1, visibleFrames / 20));
        m_timelineScroll->setValue(first);
        m_timeline->setRange(first, last);
        m_timeline->setPageStep(qMax(1, visibleFrames / 100));
        m_timeline->setValue(selectedFrame);
    }
    m_timelineScroll->setVisible(visibleFrames < totalFrames);
    if (m_frameNumber && m_frameNumber->value() != selectedFrame + 1) {
        const QSignalBlocker frameNumberBlocker(m_frameNumber);
        m_frameNumber->setValue(selectedFrame + 1);
    }
    if (selectedFrame != previousSelection) {
        // Deslocar a janela visível pode mudar o quadro selecionado sem emitir
        // valueChanged; nesse caso, abandona o timestamp exato do capítulo anterior.
        m_exactTimelineTimestampMs = -1;
        showFrame(selectedFrame);
        updateArtworkStateAvailability();
    }
    updateFrameNavigationButtons();
}

void SpeedpaintDialog::stepSnapshot(int direction)
{
    if (direction == 0)
        return;
    const QVector<int> snapshotFrames = m_recorder.projectSnapshotFrameIndices();
    const int current = currentFrameIndex();
    int target = -1;
    if (direction < 0) {
        for (auto it = snapshotFrames.crbegin(); it != snapshotFrames.crend(); ++it) {
            if (*it < current) {
                target = *it;
                break;
            }
        }
    } else {
        for (int frameIndex : snapshotFrames) {
            if (frameIndex > current) {
                target = frameIndex;
                break;
            }
        }
    }
    if (target >= 0)
        setTimelineFrame(target, true);
}

void SpeedpaintDialog::refreshTimelineMarkers()
{
    for (QShortcut *shortcut : std::as_const(m_chapterShortcuts))
        delete shortcut;
    m_chapterShortcuts.clear();

    const QVector<ProcessTimelineMarker> markers = m_recorder.timelineMarkers();
    if (auto *timeline = dynamic_cast<SnapshotTimelineSlider *>(m_timeline))
        timeline->setTimelineMarkers(markers);
    updateFrameNavigationButtons();

    QMap<QString, int> groupCounts;
    for (const ProcessTimelineMarker &marker : markers) {
        if (!marker.group.isEmpty())
            ++groupCounts[marker.group];
    }

    for (auto it = m_collapsedTimelineGroups.begin();
         it != m_collapsedTimelineGroups.end();) {
        if (!groupCounts.contains(*it))
            it = m_collapsedTimelineGroups.erase(it);
        else
            ++it;
    }

    if (auto *timeline = dynamic_cast<SnapshotTimelineSlider *>(m_timeline))
        timeline->setCollapsedGroups(m_collapsedTimelineGroups);

    if (m_timelineGroupsLayout) {
        while (QLayoutItem *item = m_timelineGroupsLayout->takeAt(0)) {
            if (QWidget *widget = item->widget())
                widget->deleteLater();
            delete item;
        }

        for (auto it = groupCounts.cbegin(); it != groupCounts.cend(); ++it) {
            const QString group = it.key();
            const int chapterCount = it.value();
            auto *toggle = new QToolButton(m_timelineGroupsContainer);
            toggle->setObjectName(QStringLiteral("speedpaintTimelineGroupToggle"));
            toggle->setProperty("timelineGroupName", group);
            toggle->setToolButtonStyle(Qt::ToolButtonTextOnly);
            toggle->setAutoRaise(true);
            toggle->setCheckable(true);
            toggle->setChecked(m_collapsedTimelineGroups.contains(group));

            auto updateToggleText = [toggle, group, chapterCount](bool collapsed) {
                toggle->setText(QStringLiteral("%1 %2 (%3)")
                    .arg(collapsed ? QStringLiteral("▸") : QStringLiteral("▾"),
                         group)
                    .arg(chapterCount));
                const QString action = collapsed
                    ? tr("Expandir") : tr("Recolher");
                toggle->setToolTip(
                    tr("%1 o grupo %2 na linha do tempo. Os capítulos continuam "
                       "acessíveis no menu Capítulos.").arg(action, group));
                toggle->setAccessibleName(tr("%1 grupo %2").arg(action, group));
            };
            updateToggleText(toggle->isChecked());
            connect(toggle, &QToolButton::toggled, this,
                    [this, group, updateToggleText](bool collapsed) {
                setTimelineGroupCollapsed(group, collapsed);
                updateToggleText(collapsed);
            });
            m_timelineGroupsLayout->addWidget(toggle);
        }
        m_timelineGroupsLayout->addStretch();
        m_timelineGroupsContainer->setVisible(!groupCounts.isEmpty());
    }

    if (!m_chaptersButton || !m_chaptersButton->menu())
        return;

    QMenu *menu = m_chaptersButton->menu();
    menu->clear();

    QAction *addAction = menu->addAction(tr("Adicionar capítulo neste ponto…"));
    addAction->setObjectName(QStringLiteral("speedpaintAddChapterAction"));
    connect(addAction, &QAction::triggered,
            this, &SpeedpaintDialog::addTimelineChapter);

    if (markers.isEmpty()) {
        QAction *emptyAction = menu->addAction(tr("Nenhum capítulo salvo"));
        emptyAction->setEnabled(false);
        return;
    }

    menu->addSeparator();
    QMap<QString, QMenu *> groupMenus;
    for (const ProcessTimelineMarker &marker : markers) {
        if (!groupMenus.contains(marker.group)) {
            const QString groupLabel = marker.group.isEmpty()
                ? tr("Sem grupo") : marker.group;
            QMenu *groupMenu = menu->addMenu(groupLabel);
            groupMenu->setObjectName(QStringLiteral("speedpaintChapterGroupMenu_%1")
                .arg(marker.group.isEmpty() ? QStringLiteral("default") : marker.group));
            groupMenus.insert(marker.group, groupMenu);
        }
    }

    for (auto it = groupMenus.cbegin(); it != groupMenus.cend(); ++it) {
        if (it.key().isEmpty())
            continue;
        QMenu *groupMenu = it.value();
        QAction *renameGroupAction = groupMenu->addAction(tr("Renomear grupo…"));
        renameGroupAction->setObjectName(QStringLiteral("speedpaintRenameChapterGroupAction"));
        connect(renameGroupAction, &QAction::triggered, this,
                [this, group = it.key()] { renameTimelineGroup(group); });

        QAction *ungroupAction = groupMenu->addAction(tr("Desagrupar capítulos"));
        ungroupAction->setObjectName(QStringLiteral("speedpaintUngroupChapterGroupAction"));
        connect(ungroupAction, &QAction::triggered, this,
                [this, group = it.key()] { ungroupTimelineGroup(group); });
        groupMenu->addSeparator();
    }

    for (const ProcessTimelineMarker &marker : markers) {
        QMenu *groupMenu = groupMenus.value(marker.group);
        const QString title = QStringLiteral("%1  ·  %2")
            .arg(marker.label, formatSpeedpaintTime(marker.timestampMs));
        QMenu *chapterMenu = groupMenu->addMenu(title);
        chapterMenu->setObjectName(
            QStringLiteral("speedpaintChapterMenu_%1").arg(marker.timestampMs));

        QAction *goToAction = chapterMenu->addAction(tr("Ir para capítulo"));
        goToAction->setObjectName(QStringLiteral("speedpaintGoToChapterAction"));
        connect(goToAction, &QAction::triggered, this,
                [this, timestamp = marker.timestampMs] {
            seekTimelineChapter(timestamp);
        });

        QAction *shortcutAction = chapterMenu->addAction(
            marker.shortcut.isEmpty()
                ? tr("Definir atalho…")
                : tr("Alterar atalho (%1)…").arg(
                    QKeySequence::fromString(
                        marker.shortcut, QKeySequence::PortableText)
                        .toString(QKeySequence::NativeText)));
        shortcutAction->setObjectName(
            QStringLiteral("speedpaintSetChapterShortcutAction"));
        connect(shortcutAction, &QAction::triggered, this,
                [this, timestamp = marker.timestampMs] {
            setTimelineChapterShortcut(timestamp);
        });

        const QKeySequence assignedShortcut = QKeySequence::fromString(
            marker.shortcut, QKeySequence::PortableText);
        if (isValidChapterShortcut(assignedShortcut)
            && assignedShortcut.toString(QKeySequence::PortableText) == marker.shortcut) {
            bool alreadyUsed = false;
            for (QShortcut *existing : std::as_const(m_chapterShortcuts)) {
                if (existing->key() == assignedShortcut) {
                    alreadyUsed = true;
                    break;
                }
            }
            if (!alreadyUsed) {
                auto *chapterShortcut = new QShortcut(assignedShortcut, this);
                chapterShortcut->setObjectName(
                    QStringLiteral("speedpaintChapterShortcut_%1")
                        .arg(marker.timestampMs));
                chapterShortcut->setContext(Qt::WindowShortcut);
                chapterShortcut->setAutoRepeat(false);
                connect(chapterShortcut, &QShortcut::activated, this,
                        [this, timestamp = marker.timestampMs] {
                    seekTimelineChapter(timestamp);
                });
                m_chapterShortcuts.append(chapterShortcut);
            }
        }

        QAction *renameAction = chapterMenu->addAction(tr("Renomear…"));
        renameAction->setObjectName(QStringLiteral("speedpaintRenameChapterAction"));
        connect(renameAction, &QAction::triggered, this,
                [this, timestamp = marker.timestampMs] {
            renameTimelineChapter(timestamp);
        });

        QAction *moveGroupAction = chapterMenu->addAction(tr("Mover para grupo…"));
        moveGroupAction->setObjectName(QStringLiteral("speedpaintMoveChapterToGroupAction"));
        connect(moveGroupAction, &QAction::triggered, this,
                [this, timestamp = marker.timestampMs] {
            moveTimelineChapterToGroup(timestamp);
        });

        QAction *colorAction = chapterMenu->addAction(tr("Cor do marcador…"));
        colorAction->setObjectName(QStringLiteral("speedpaintChapterColorAction"));
        connect(colorAction, &QAction::triggered, this,
                [this, timestamp = marker.timestampMs] {
            chooseTimelineChapterColor(timestamp);
        });

        QAction *removeAction = chapterMenu->addAction(tr("Remover capítulo"));
        removeAction->setObjectName(QStringLiteral("speedpaintRemoveChapterAction"));
        connect(removeAction, &QAction::triggered, this,
                [this, timestamp = marker.timestampMs] {
            removeTimelineChapter(timestamp);
        });
    }

}

void SpeedpaintDialog::setTimelineGroupCollapsed(const QString &group, bool collapsed)
{
    if (group.isEmpty())
        return;

    if (collapsed)
        m_collapsedTimelineGroups.insert(group);
    else
        m_collapsedTimelineGroups.remove(group);

    if (auto *timeline = dynamic_cast<SnapshotTimelineSlider *>(m_timeline))
        timeline->setCollapsedGroups(m_collapsedTimelineGroups);
}

void SpeedpaintDialog::setTimelineChapterShortcut(qint64 timestampMs)
{
    const QVector<ProcessTimelineMarker> markers = m_recorder.timelineMarkers();
    const auto it = std::find_if(markers.cbegin(), markers.cend(),
        [timestampMs](const ProcessTimelineMarker &marker) {
            return marker.timestampMs == timestampMs;
        });
    if (it == markers.cend())
        return;

    QDialog dialog(this);
    dialog.setObjectName(QStringLiteral("speedpaintChapterShortcutDialog"));
    dialog.setWindowTitle(tr("Atalho do capítulo"));
    dialog.setModal(true);

    auto *layout = new QVBoxLayout(&dialog);
    auto *description = new QLabel(
        tr("Pressione uma combinação com Ctrl ou Alt. Teclas simples são "
           "reservadas para edição de texto e navegação."), &dialog);
    description->setWordWrap(true);
    layout->addWidget(description);

    auto *editor = new QKeySequenceEdit(&dialog);
    editor->setObjectName(QStringLiteral("speedpaintChapterShortcutEditor"));
    editor->setKeySequence(QKeySequence::fromString(
        it->shortcut, QKeySequence::PortableText));
    layout->addWidget(editor);

    auto *buttons = new QDialogButtonBox(
        QDialogButtonBox::Save | QDialogButtonBox::Cancel, &dialog);
    buttons->button(QDialogButtonBox::Save)->setText(tr("Salvar"));
    buttons->button(QDialogButtonBox::Cancel)->setText(tr("Cancelar"));
    QPushButton *clearButton = buttons->addButton(
        tr("Remover atalho"), QDialogButtonBox::ResetRole);
    connect(clearButton, &QPushButton::clicked, editor, &QKeySequenceEdit::clear);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(buttons);

    if (dialog.exec() != QDialog::Accepted)
        return;

    const QKeySequence sequence = editor->keySequence();
    if (!sequence.isEmpty() && !isValidChapterShortcut(sequence)) {
        QMessageBox::warning(
            this, tr("Atalho inválido"),
            tr("Use apenas uma combinação de teclas com Ctrl ou Alt. "
               "Os atalhos de reprodução e navegação já estão reservados."));
        return;
    }

    const QString portableShortcut =
        sequence.toString(QKeySequence::PortableText);
    if (!portableShortcut.isEmpty()) {
        for (QShortcut *existing : findChildren<QShortcut *>()) {
            if (existing->objectName().startsWith(
                    QStringLiteral("speedpaintChapterShortcut_")))
                continue;
            if (existing->key() == sequence) {
                QMessageBox::warning(
                    this, tr("Atalho em uso"),
                    tr("Essa combinação já está atribuída a um comando desta janela."));
                return;
            }
        }
    }

    if (!m_recorder.setTimelineMarkerShortcut(timestampMs, portableShortcut)) {
        QMessageBox::warning(
            this, tr("Atalho em uso"),
            tr("Essa combinação já pertence a outro capítulo ou não é válida."));
        return;
    }

    refreshTimelineMarkers();
    emit timelineMarkersChanged();
}

void SpeedpaintDialog::addTimelineChapter()
{
    if (isPlaying())
        togglePlayback();

    const qint64 timestamp = m_recorder.timestampAt(currentFrameIndex());
    if (timestamp < 0)
        return;

    bool accepted = false;
    const QString suggested = tr("Capítulo %1")
        .arg(m_recorder.timelineMarkers().size() + 1);
    const QString label = QInputDialog::getText(
        this, tr("Adicionar capítulo"), tr("Nome do capítulo:"),
        QLineEdit::Normal, suggested, &accepted).trimmed();
    if (!accepted)
        return;

    if (!m_recorder.addTimelineMarker(timestamp, label)) {
        QMessageBox::warning(
            this, tr("Não foi possível adicionar o capítulo"),
            tr("Escolha um nome de até 64 caracteres e um ponto da gravação que ainda não tenha capítulo."));
        return;
    }

    refreshTimelineMarkers();
    emit timelineMarkersChanged();
}

void SpeedpaintDialog::renameTimelineChapter(qint64 timestampMs)
{
    if (isPlaying())
        togglePlayback();

    const QVector<ProcessTimelineMarker> markers = m_recorder.timelineMarkers();
    const auto it = std::find_if(markers.cbegin(), markers.cend(),
        [timestampMs](const ProcessTimelineMarker &marker) {
            return marker.timestampMs == timestampMs;
        });
    if (it == markers.cend())
        return;

    bool accepted = false;
    const QString label = QInputDialog::getText(
        this, tr("Renomear capítulo"), tr("Nome do capítulo:"),
        QLineEdit::Normal, it->label, &accepted).trimmed();
    if (!accepted)
        return;

    if (!m_recorder.renameTimelineMarker(timestampMs, label)) {
        QMessageBox::warning(
            this, tr("Não foi possível renomear o capítulo"),
            tr("O nome deve conter entre 1 e 64 caracteres."));
        return;
    }

    refreshTimelineMarkers();
    emit timelineMarkersChanged();
}

void SpeedpaintDialog::moveTimelineChapterToGroup(qint64 timestampMs)
{
    const QVector<ProcessTimelineMarker> markers = m_recorder.timelineMarkers();
    const auto it = std::find_if(markers.cbegin(), markers.cend(),
        [timestampMs](const ProcessTimelineMarker &marker) {
            return marker.timestampMs == timestampMs;
        });
    if (it == markers.cend())
        return;

    bool accepted = false;
    const QString group = QInputDialog::getText(
        this, tr("Organizar capítulo em grupo"),
        tr("Nome do grupo (deixe vazio para remover do grupo):"),
        QLineEdit::Normal, it->group, &accepted);
    if (!accepted)
        return;

    if (!m_recorder.setTimelineMarkerGroup(timestampMs, group)) {
        QMessageBox::warning(
            this, tr("Não foi possível mover o capítulo"),
            tr("O nome do grupo deve ter até 48 caracteres imprimíveis."));
        return;
    }

    refreshTimelineMarkers();
    emit timelineMarkersChanged();
}

void SpeedpaintDialog::renameTimelineGroup(const QString &group)
{
    bool accepted = false;
    const QString newGroup = QInputDialog::getText(
        this, tr("Renomear grupo"), tr("Novo nome do grupo:"),
        QLineEdit::Normal, group, &accepted);
    if (!accepted)
        return;

    if (!m_recorder.renameTimelineGroup(group, newGroup)) {
        QMessageBox::warning(
            this, tr("Não foi possível renomear o grupo"),
            tr("O nome deve ter de 1 a 48 caracteres. Ele também não pode coincidir com outro grupo."));
        return;
    }

    refreshTimelineMarkers();
    emit timelineMarkersChanged();
}

void SpeedpaintDialog::ungroupTimelineGroup(const QString &group)
{
    if (QMessageBox::question(
            this, tr("Desagrupar capítulos"),
            tr("Os capítulos do grupo '%1' continuarão na gravação, mas ficarão sem grupo. Continuar?")
                .arg(group))
        != QMessageBox::Yes) {
        return;
    }
    if (!m_recorder.ungroupTimelineGroup(group))
        return;

    refreshTimelineMarkers();
    emit timelineMarkersChanged();
}

void SpeedpaintDialog::chooseTimelineChapterColor(qint64 timestampMs)
{
    const QVector<ProcessTimelineMarker> markers = m_recorder.timelineMarkers();
    const auto it = std::find_if(markers.cbegin(), markers.cend(),
        [timestampMs](const ProcessTimelineMarker &marker) {
            return marker.timestampMs == timestampMs;
        });
    if (it == markers.cend())
        return;

    const QColor initial = QColor::fromRgba(it->colorRgba);
    const QColor selected = QColorDialog::getColor(
        initial, this, tr("Cor do capítulo"));
    if (!selected.isValid())
        return;

    if (!m_recorder.setTimelineMarkerColor(timestampMs, selected.rgba()))
        return;

    refreshTimelineMarkers();
    emit timelineMarkersChanged();
}

void SpeedpaintDialog::removeTimelineChapter(qint64 timestampMs)
{
    if (QMessageBox::question(
            this, tr("Remover capítulo"),
            tr("Deseja remover este capítulo da linha do tempo?"))
        != QMessageBox::Yes) {
        return;
    }
    if (!m_recorder.removeTimelineMarker(timestampMs))
        return;

    refreshTimelineMarkers();
    emit timelineMarkersChanged();
}

void SpeedpaintDialog::seekTimelineChapter(qint64 timestampMs)
{
    const int frameIndex = m_recorder.frameIndexAtTime(timestampMs);
    if (frameIndex >= 0) {
        setTimelineFrame(frameIndex, true);
        m_exactTimelineTimestampMs = timestampMs;
        showFrame(frameIndex);
        updateFrameNavigationButtons();
    }
}

void SpeedpaintDialog::advanceFrame()
{
    if (!m_timer || !m_timer->isActive() || !m_playbackClock.isValid())
        return;
    if (m_loopResetPending) {
        // Mantém o último quadro visível por um instante antes de reiniciar.
        if (m_playbackClock.elapsed() < 100)
            return;
        setTimelineFrame(0);
        m_playbackStartMs = qMax<qint64>(0, m_recorder.timestampAt(0));
        m_playbackClock.restart();
        m_loopResetPending = false;
        return;
    }
    const qint64 targetTime = playbackTimeAfter(
        m_playbackStartMs, m_playbackClock.elapsed(), m_playbackSpeedPercent);
    const qint64 endTime = qMax<qint64>(0,
        m_recorder.timestampAt(m_recorder.frameCount() - 1));
    if (targetTime >= endTime) {
        if (m_loop && m_loop->isChecked()) {
            setTimelineFrame(m_recorder.frameCount() - 1);
            m_playbackClock.restart();
            m_loopResetPending = true;
            return;
        }
        setTimelineFrame(m_recorder.frameCount() - 1);
        m_timer->stop();
        m_playButton->setText(tr("Reproduzir"));
        showFrame(currentFrameIndex()); // último quadro fica nítido ao terminar
        return;
    }
    const int targetFrameIndex = m_recorder.frameIndexAtTime(targetTime);
    if (targetFrameIndex != currentFrameIndex())
        setTimelineFrame(targetFrameIndex);

    // O relógio avança mesmo quando a próxima captura ainda pertence ao mesmo
    // intervalo visual. Atualiza texto e navegação sem decodificar o JPEG de novo.
    m_exactTimelineTimestampMs = targetTime;
    updatePosition(targetFrameIndex, targetTime);
    updateFrameNavigationButtons();
}


void SpeedpaintDialog::exportProcessArchive()
{
    QString path = QFileDialog::getSaveFileName(
        this, tr("Exportar processo do Speedpaint"),
        QStringLiteral("Speedpaint.speedpaint"),
        tr("Arquivo de processo ArisPaint (*.speedpaint)"));
    if (path.isEmpty())
        return;
    if (QFileInfo(path).suffix().compare(
            QStringLiteral("speedpaint"), Qt::CaseInsensitive) != 0) {
        path += QStringLiteral(".speedpaint");
    }

    QString error;
    if (!m_recorder.saveArchive(path, &error)) {
        QMessageBox::warning(this, tr("Não foi possível exportar o processo"), error);
        return;
    }

    QMessageBox message(QMessageBox::Information, tr("Processo exportado"),
        tr("O arquivo de processo foi salvo em %1. Ele contém a gravação visual "
           "e os estados editáveis que foram preservados.")
            .arg(QFileInfo(path).fileName()),
        QMessageBox::NoButton, this);
    QPushButton *openFolder = message.addButton(
        tr("Abrir pasta para compartilhar"), QMessageBox::ActionRole);
    message.addButton(QMessageBox::Close);
    message.exec();
    if (message.clickedButton() == openFolder)
        QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(path).absolutePath()));
}

void SpeedpaintDialog::exportVideo()
{
    if (m_recorder.frameCount() < 2)
        return;
    VideoExportDialog settings(m_recorder, this);
    if (settings.exec() != QDialog::Accepted)
        return;
    const VideoExportOptions exportOptions = settings.options();

    const bool hasFfmpeg = ProcessRecorder::supportsH264Export();
    const QString defaultExtension = hasFfmpeg
        ? QStringLiteral("mp4") : QStringLiteral("avi");
    QStringList filters;
    if (hasFfmpeg) {
        filters << tr("Vídeo MP4 (H.264) (*.mp4)")
                << tr("Vídeo MOV (H.264) (*.mov)");
    }
    filters << tr("Vídeo AVI (Motion JPEG) (*.avi)");
    QString selectedFilter = hasFfmpeg ? filters.first() : filters.last();
    QString path = QFileDialog::getSaveFileName(
        this, tr("Exportar vídeo do Speedpaint"),
        QStringLiteral("Speedpaint.") + defaultExtension,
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
    QProgressDialog progress(
        tr("Preparando os quadros e codificando o vídeo…"),
        tr("Cancelar"), 0, 100, this);
    progress.setWindowTitle(tr("Exportando Speedpaint"));
    progress.setWindowModality(Qt::WindowModal);
    progress.setMinimumDuration(0);
    progress.setAutoClose(false);
    progress.setAutoReset(false);
    const bool exported = m_recorder.saveVideo(
        path, exportOptions, &error, [&progress](int value) {
            progress.setValue(value);
            return !progress.wasCanceled();
        });
    const bool cancelled = progress.wasCanceled();
    progress.close();
    if (!exported) {
        if (cancelled)
            QMessageBox::information(this, tr("Exportação cancelada"),
                                     tr("O vídeo não foi concluído."));
        else
            QMessageBox::warning(this, tr("Falha ao exportar vídeo"), error);
        return;
    }

    QMessageBox message(QMessageBox::Information, tr("Vídeo exportado"),
        tr("O vídeo foi salvo em %1 e já pode ser compartilhado.")
            .arg(QFileInfo(path).fileName()),
        QMessageBox::NoButton, this);
    QPushButton *openFolder = message.addButton(
        tr("Abrir pasta para compartilhar"), QMessageBox::ActionRole);
    message.addButton(QMessageBox::Close);
    message.exec();
    if (message.clickedButton() == openFolder)
        QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(path).absolutePath()));
}
