#include "ui/Timeline.h"

#include "core/Animation.h"
#include "core/Document.h"
#include "core/AnimationExport.h"
#include "core/Gif.h"
#include "core/ProcessRecorder.h"
#include "ui/Canvas.h"

#include <algorithm>
#include <QPair>

#include <QAbstractItemView>
#include <QApplication>
#include <QAudioOutput>
#include <QMediaPlayer>
#include <QUrl>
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
#include <QProcess>
#include <QPointer>
#include <QScrollBar>
#include <QWheelEvent>
#include <QScrollArea>
#include <QSlider>
#include <QSet>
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
#include <limits>


namespace {

class AnimationPreviewLabel final : public QLabel
{
public:
    explicit AnimationPreviewLabel(QWidget *parent = nullptr) : QLabel(parent)
    {
        setAlignment(Qt::AlignCenter);
        setMinimumSize(480, 320);
    }

    void setFrame(const QImage &frame, bool playbackRendering)
    {
        m_frame = frame;
        m_playbackRendering = playbackRendering;
        setProperty("previewPlaybackRendering", m_playbackRendering);
        update();
    }

protected:
    void paintEvent(QPaintEvent *event) override
    {
        QLabel::paintEvent(event);
        if (m_frame.isNull())
            return;

        QPainter painter(this);
        painter.setRenderHint(QPainter::SmoothPixmapTransform, !m_playbackRendering);
        const QRectF available = QRectF(rect()).adjusted(4.0, 4.0, -4.0, -4.0);
        if (available.isEmpty())
            return;

        QSizeF targetSize(m_frame.size());
        targetSize.scale(available.size(), Qt::KeepAspectRatio);
        const QRectF target(
            available.center().x() - targetSize.width() / 2.0,
            available.center().y() - targetSize.height() / 2.0,
            targetSize.width(), targetSize.height());
        // Mantém o fundo branco da janela antiga sob pixels transparentes.
        painter.fillRect(target, Qt::white);
        painter.drawImage(target, m_frame);
    }

private:
    QImage m_frame;
    bool m_playbackRendering = false;
};

// Leitura mínima de metadados RIFF/WAVE: a duração não depende de um codec
// instalado, o que também permite mostrar o tamanho de WAV PCM não decodificável.
int wavDurationMs(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return 0;

    QDataStream stream(&file);
    stream.setByteOrder(QDataStream::LittleEndian);
    char riff[4] = {};
    char wave[4] = {};
    quint32 riffSize = 0;
    if (stream.readRawData(riff, 4) != 4 || QByteArray(riff, 4) != "RIFF")
        return 0;
    stream >> riffSize;
    if (stream.readRawData(wave, 4) != 4 || QByteArray(wave, 4) != "WAVE"
        || riffSize < 4)
        return 0;

    const qint64 riffEnd = qint64(riffSize) + 8;
    if (riffEnd > file.size())
        return 0;

    quint32 byteRate = 0;
    quint64 dataBytes = 0;
    while (file.pos() + 8 <= riffEnd) {
        char chunkId[4] = {};
        quint32 chunkSize = 0;
        if (stream.readRawData(chunkId, 4) != 4)
            return 0;
        stream >> chunkSize;
        if (stream.status() != QDataStream::Ok)
            return 0;

        const qint64 chunkStart = file.pos();
        const qint64 chunkEnd = chunkStart + qint64(chunkSize);
        if (chunkEnd < chunkStart || chunkEnd > riffEnd)
            return 0;

        if (QByteArray(chunkId, 4) == "fmt " && chunkSize >= 16) {
            const QByteArray format = file.read(16);
            if (format.size() != 16)
                return 0;
            QDataStream fmt(format);
            fmt.setByteOrder(QDataStream::LittleEndian);
            quint16 encoding = 0;
            quint16 channels = 0;
            quint32 sampleRate = 0;
            fmt >> encoding >> channels >> sampleRate >> byteRate;
            // Aceita WAV PCM e formatos WAVE que declarem byte rate válido.
            if (encoding == 0 || channels == 0 || sampleRate == 0)
                byteRate = 0;
        } else if (QByteArray(chunkId, 4) == "data") {
            if (dataBytes > std::numeric_limits<quint64>::max() - chunkSize)
                return 0;
            dataBytes += chunkSize;
        }

        const qint64 nextChunk = chunkEnd + (chunkSize & 1U);
        if (nextChunk > riffEnd || !file.seek(nextChunk))
            return 0;
    }

    if (byteRate == 0 || dataBytes == 0)
        return 0;
    const quint64 maximumBytes = quint64(byteRate) * 3600U;
    if (dataBytes >= maximumBytes)
        return 3600000;
    const quint64 duration = (dataBytes * 1000U + byteRate / 2U) / byteRate;
    return int(qBound<quint64>(quint64(1), duration, quint64(3600000)));
}

class PreviewAudioController final : public QObject {
public:
    PreviewAudioController(const QVector<AudioTrack> &clips, int masterVolume,
                           QObject *parent = nullptr)
        : QObject(parent), m_masterVolume(qBound(0, masterVolume, 200))
    {
        m_entries.reserve(clips.size());
        for (const AudioTrack &clip : clips) {
            Entry entry;
            entry.clip = clip;
            m_entries.append(entry);
        }
    }

    bool hasClips() const { return !m_entries.isEmpty(); }

    void setEnabled(bool enabled)
    {
        if (m_enabled == enabled)
            return;
        m_enabled = enabled;
        if (!m_enabled)
            pauseAll();
        else if (m_playing)
            sync(m_lastTimelineMs, true);
    }

    void sync(int timelineMs, bool playing, bool forceSeek = false)
    {
        timelineMs = qMax(0, timelineMs);
        const bool rewound = forceSeek || (m_lastTimelineMs >= 0
            && timelineMs < m_lastTimelineMs);
        if (rewound) {
            for (Entry &entry : m_entries) {
                entry.finished = false;
                entry.started = false;
                if (entry.player)
                    entry.player->pause();
            }
        }

        m_lastTimelineMs = timelineMs;
        m_playing = playing;
        if (!m_enabled || !playing) {
            pauseAll();
            return;
        }

        for (int i = 0; i < m_entries.size(); ++i) {
            Entry &entry = m_entries[i];
            const AudioTrack &clip = entry.clip;
            if (clip.path.isEmpty() || clip.muted || clip.trackMuted
                || clip.volume <= 0 || clip.trackVolume <= 0 || m_masterVolume <= 0) {
                pauseEntry(entry);
                continue;
            }

            const int elapsedMs = timelineMs - clip.offsetMs;
            if (elapsedMs < -PreloadLeadMs)
                continue;

            ensurePlayer(i);
            if (!entry.player || entry.failed)
                continue;
            if (elapsedMs < 0) {
                pauseEntry(entry);
                continue;
            }
            if (!entry.ready || entry.finished)
                continue;

            const qint64 mediaDuration = entry.player->duration();
            qint64 sourceEnd = clip.trimEndMs > clip.trimStartMs
                ? clip.trimEndMs : mediaDuration;
            if (mediaDuration > 0 && sourceEnd > 0)
                sourceEnd = qMin(sourceEnd, mediaDuration);
            const qint64 sourcePosition = qint64(clip.trimStartMs) + elapsedMs;
            if (sourceEnd > 0 && sourcePosition >= sourceEnd) {
                pauseEntry(entry);
                entry.finished = true;
                continue;
            }

            qreal gain = qreal(clip.volume) * clip.trackVolume * m_masterVolume
                / 1000000.0;
            if (clip.fadeInMs > 0)
                gain *= qBound<qreal>(0.0, elapsedMs / qreal(clip.fadeInMs), 1.0);
            if (clip.fadeOutMs > 0 && sourceEnd > 0) {
                const qint64 remainingMs = sourceEnd - sourcePosition;
                gain *= qBound<qreal>(0.0, remainingMs / qreal(clip.fadeOutMs), 1.0);
            }
            // QAudioOutput usa ganho normalizado; a prévia limita o ganho a 100%.
            entry.output->setVolume(float(qBound<qreal>(0.0, gain, 1.0)));

            // O estado EndOfMedia é reiniciado ao reposicionar o player em um loop
            // ou em uma busca manual. A flag "finished" controla o fim do clipe.
            const bool alreadyPlaying =
                entry.player->playbackState() == QMediaPlayer::PlayingState;
            if (!entry.started || !alreadyPlaying) {
                if (entry.player->isSeekable())
                    entry.player->setPosition(sourcePosition);
                entry.player->play();
                entry.started = true;
            } else if (entry.player->isSeekable()
                       && qAbs(entry.player->position() - sourcePosition) > 120) {
                entry.player->setPosition(sourcePosition);
            }
        }
    }

private:
    struct Entry {
        AudioTrack clip;
        QMediaPlayer *player = nullptr;
        QAudioOutput *output = nullptr;
        bool ready = false;
        bool started = false;
        bool failed = false;
        bool finished = false;
    };

    static constexpr int PreloadLeadMs = 1800;

    void ensurePlayer(int index)
    {
        Entry &entry = m_entries[index];
        if (entry.player || entry.failed)
            return;
        const QFileInfo source(entry.clip.path);
        if (!source.exists() || !source.isFile()) {
            entry.failed = true;
            return;
        }

        auto *player = new QMediaPlayer(this);
        auto *output = new QAudioOutput(this);
        output->setVolume(0.0f);
        player->setAudioOutput(output);
        entry.player = player;
        entry.output = output;

        connect(player, &QMediaPlayer::mediaStatusChanged, this,
                [this, index](QMediaPlayer::MediaStatus status) {
            Entry &loaded = m_entries[index];
            if (status == QMediaPlayer::LoadedMedia && !loaded.ready) {
                loaded.ready = true;
                if (m_enabled && m_playing)
                    sync(m_lastTimelineMs, true);
            } else if (status == QMediaPlayer::InvalidMedia) {
                loaded.failed = true;
                pauseEntry(loaded);
            } else if (status == QMediaPlayer::EndOfMedia) {
                loaded.finished = true;
                loaded.started = false;
            }
        });
        connect(player, &QMediaPlayer::errorOccurred, this,
                [this, index](QMediaPlayer::Error, const QString &) {
            Entry &failed = m_entries[index];
            failed.failed = true;
            pauseEntry(failed);
        });
        player->setSource(QUrl::fromLocalFile(source.absoluteFilePath()));
    }

    void pauseEntry(Entry &entry)
    {
        if (entry.player
            && entry.player->playbackState() == QMediaPlayer::PlayingState)
            entry.player->pause();
        entry.started = false;
    }

    void pauseAll()
    {
        for (Entry &entry : m_entries)
            pauseEntry(entry);
    }

    QVector<Entry> m_entries;
    int m_masterVolume = 100;
    int m_lastTimelineMs = -1;
    bool m_enabled = true;
    bool m_playing = false;
};

class AudioClipTimeline final : public QWidget {
public:
    using SelectionCallback = std::function<void(quint32, int)>;
    using ChangeCallback = std::function<void(quint32, int)>;
    using ViewCallback = std::function<void(int, int)>;
    using PlayheadCallback = std::function<void(int)>;

    AudioClipTimeline(QVector<AudioTrack> *clips, int durationMs,
                      int playheadMs, QWidget *parent = nullptr)
        : QWidget(parent), m_clips(clips), m_durationMs(qMax(1000, durationMs)),
          m_visibleDurationMs(qMax(1000, durationMs)),
          m_playheadMs(qBound(0, playheadMs, qMax(1000, durationMs)))
    {
        setObjectName(QStringLiteral("audioClipTimeline"));
        setMouseTracking(true);
        setToolTip(tr("Arraste clipes para movê-los, as bordas para recortar e os controles internos "
                      "para criar ou ajustar os fades. Ctrl + roda do mouse ajusta o zoom. "
                      "Formas de onda reais requerem FFmpeg."));
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        refreshLayout();
    }

    ~AudioClipTimeline() override
    {
        m_waveformQueue.clear();
        QProcess *process = m_waveformProcess;
        m_waveformProcess = nullptr;
        if (!process)
            return;

        disconnect(process, nullptr, this, nullptr);
        if (process->state() != QProcess::NotRunning) {
            process->terminate();
            if (!process->waitForFinished(250)) {
                process->kill();
                process->waitForFinished(1000);
            }
        }
        delete process;
    }

    using DurationCallback = std::function<void(const QString &, int)>;

    void setCallbacks(SelectionCallback selected, ChangeCallback changed,
                      ViewCallback viewChanged, PlayheadCallback playheadChanged)
    {
        m_selected = std::move(selected);
        m_changed = std::move(changed);
        m_viewChanged = std::move(viewChanged);
        m_playheadChanged = std::move(playheadChanged);
    }

    void setDurationCallback(DurationCallback callback)
    {
        m_durationChanged = std::move(callback);
    }

    int detectedDurationMs(const QString &path) const
    {
        return m_sourceDurations.value(path, 0);
    }

    void setSelection(quint32 trackId, int clipIndex)
    {
        m_selectedTrackId = trackId;
        m_selectedClipIndex = clipIndex;
        update();
    }

    void setPlayheadMs(int value)
    {
        m_playheadMs = qBound(0, value, m_durationMs);
        update();
    }

    int zoomPercent() const { return m_zoomPercent; }
    int scrollStartMs() const { return m_scrollStartMs; }
    int visibleDurationMs() const { return m_visibleDurationMs; }
    int maxScrollStartMs() const { return qMax(0, m_durationMs - m_visibleDurationMs); }

    void setSnapEnabled(bool enabled)
    {
        m_snapEnabled = enabled;
        update();
    }

    void setLaneHeight(int height)
    {
        m_laneHeight = qBound(22, height, 64);
        refreshLayout();
    }

    void setZoomPercent(int percent)
    {
        const int bounded = qBound(100, percent, 1000);
        if (bounded == m_zoomPercent)
            return;
        const int anchor = m_scrollStartMs + m_visibleDurationMs / 2;
        m_zoomPercent = bounded;
        m_visibleDurationMs = qMax(100,
            qMin(m_durationMs, int(qint64(m_durationMs) * 100 / m_zoomPercent)));
        m_scrollStartMs = qBound(0, anchor - m_visibleDurationMs / 2, maxScrollStartMs());
        update();
        if (m_viewChanged)
            m_viewChanged(m_zoomPercent, m_scrollStartMs);
    }

    void setScrollStartMs(int value)
    {
        m_scrollStartMs = qBound(0, value, maxScrollStartMs());
        update();
    }

    void refreshLayout()
    {
        const int rows = trackIds().size();
        setFixedHeight(RulerHeight + qMax(1, rows) * m_laneHeight + 8);
        if (m_clips) {
            for (const AudioTrack &clip : *m_clips)
                requestWaveform(clip.path);
        }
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
        const int left = plotLeft();
        const int plot = plotWidth();
        painter.fillRect(rect(), base);

        const int step = m_visibleDurationMs > 60000 ? 10000
                       : m_visibleDurationMs > 20000 ? 5000
                       : m_visibleDurationMs > 8000 ? 2000
                       : m_visibleDurationMs > 2500 ? 500 : 100;
        const int firstTick = (m_scrollStartMs / step) * step;
        painter.setPen(QPen(palette().color(QPalette::Mid), 1));
        for (int tick = firstTick; tick <= m_scrollStartMs + m_visibleDurationMs; tick += step) {
            const int x = xForMs(tick);
            painter.drawLine(x, RulerHeight - 2, x, height() - 4);
            painter.setPen(text);
            const QString label = QStringLiteral("%1s")
                .arg(QString::number(tick / 1000.0, 'f', tick % 1000 ? 1 : 0));
            painter.drawText(QRect(x + 3, 1, 55, RulerHeight - 3),
                             Qt::AlignLeft | Qt::AlignVCenter, label);
            painter.setPen(QPen(palette().color(QPalette::Mid), 1));
        }

        painter.setPen(QPen(palette().color(QPalette::Highlight), 1, Qt::DashLine));
        const int playheadX = xForMs(m_playheadMs);
        painter.drawLine(playheadX, 0, playheadX, height());

        const QVector<quint32> ids = trackIds();
        for (int row = 0; row < qMax(1, ids.size()); ++row) {
            const int y = RulerHeight + row * m_laneHeight;
            const QRect lane(0, y, width(), m_laneHeight);
            painter.fillRect(lane, row % 2 == 0
                ? palette().color(QPalette::AlternateBase) : base);
            painter.setPen(palette().color(QPalette::Mid));
            painter.drawLine(0, y + m_laneHeight - 1, width(), y + m_laneHeight - 1);

            if (row >= ids.size()) {
                painter.setPen(text);
                painter.drawText(QRect(8, y, width() - 16, m_laneHeight),
                                 Qt::AlignVCenter | Qt::AlignLeft,
                                 tr("Adicione uma faixa para inserir clipes de áudio."));
                continue;
            }

            const quint32 trackId = ids.at(row);
            int clipNumber = 0;
            for (int index = 0; m_clips && index < m_clips->size(); ++index) {
                const AudioTrack &clip = m_clips->at(index);
                if (clip.trackId != trackId)
                    continue;
                ++clipNumber;
                const QRectF bounds = clipRect(index);
                if (bounds.isEmpty() || bounds.right() < left || bounds.left() > width() - 8)
                    continue;

                const QColor color = (clip.muted || clip.trackMuted)
                    ? QColor(100, 106, 120)
                    : QColor::fromHsv((row * 47 + clipNumber * 19 + 190) % 360, 150, 205);
                painter.setPen(Qt::NoPen);
                painter.setBrush(color);
                painter.drawRoundedRect(bounds, 5, 5);

                const QImage waveform = m_waveforms.value(clip.path);
                if (!waveform.isNull() && bounds.width() > 16) {
                    painter.save();
                    painter.setOpacity(0.48);
                    painter.drawImage(bounds.adjusted(5, 4, -5, -4), waveform, waveform.rect());
                    painter.restore();
                }

                const int sourceLength = qMax(1, sourceEndMs(clip) - clip.trimStartMs);
                const bool canCreateFade = bounds.width() >= FadeHandleMinClipWidth;
                if (clip.fadeInMs > 0) {
                    const qreal fadeWidth = bounds.width()
                        * qMin(clip.fadeInMs, sourceLength) / qreal(sourceLength);
                    painter.fillRect(QRectF(bounds.left(), bounds.top(), fadeWidth, bounds.height()),
                                     QColor(255, 255, 255, 52));
                }
                if (clip.fadeInMs > 0 || canCreateFade) {
                    const qreal handleX = fadeInHandleX(bounds, clip);
                    const QColor handleColor(255, 255, 255,
                                             clip.fadeInMs > 0 ? 220 : 135);
                    painter.setPen(QPen(handleColor, 2,
                                        clip.fadeInMs > 0 ? Qt::DashLine : Qt::DotLine));
                    painter.drawLine(QPointF(handleX, bounds.top() + 2),
                                     QPointF(handleX, bounds.bottom() - 2));
                }
                if (clip.fadeOutMs > 0) {
                    const qreal fadeWidth = bounds.width()
                        * qMin(clip.fadeOutMs, sourceLength) / qreal(sourceLength);
                    painter.fillRect(QRectF(bounds.right() - fadeWidth, bounds.top(),
                                            fadeWidth, bounds.height()),
                                     QColor(0, 0, 0, 48));
                }
                if (clip.fadeOutMs > 0 || canCreateFade) {
                    const qreal handleX = fadeOutHandleX(bounds, clip);
                    const QColor handleColor(255, 255, 255,
                                             clip.fadeOutMs > 0 ? 220 : 135);
                    painter.setPen(QPen(handleColor, 2,
                                        clip.fadeOutMs > 0 ? Qt::DashLine : Qt::DotLine));
                    painter.drawLine(QPointF(handleX, bounds.top() + 2),
                                     QPointF(handleX, bounds.bottom() - 2));
                }

                painter.setPen(QColor(255, 255, 255, 235));
                if (bounds.width() > 54) {
                    const QString volumeText = clip.muted ? tr("MUDO")
                        : tr("%1%").arg(clip.volume);
                    painter.drawText(bounds.adjusted(7, 0, -7, 0),
                                     Qt::AlignVCenter | Qt::AlignLeft, volumeText);
                }
                painter.setPen(QPen(color.lighter(155), 1));
                painter.setBrush(Qt::NoBrush);
                painter.drawRoundedRect(bounds, 5, 5);
                painter.setPen(Qt::NoPen);
                painter.setBrush(color.lighter(175));
                painter.drawRoundedRect(QRectF(bounds.left() - 2, bounds.top() + 3, 4,
                                               bounds.height() - 6), 2, 2);
                painter.drawRoundedRect(QRectF(bounds.right() - 2, bounds.top() + 3, 4,
                                               bounds.height() - 6), 2, 2);

                if (index == m_selectedClipIndex) {
                    painter.setPen(QPen(palette().color(QPalette::Highlight), 2));
                    painter.setBrush(Qt::NoBrush);
                    painter.drawRoundedRect(bounds.adjusted(-2, -2, 2, 2), 6, 6);
                }
            }

            if (trackId == m_selectedTrackId) {
                painter.setPen(QPen(palette().color(QPalette::Highlight), 2));
                painter.setBrush(Qt::NoBrush);
                painter.drawRect(QRect(left - 2, y + 2, plot + 3, m_laneHeight - 4));
            }
        }
    }

    void mousePressEvent(QMouseEvent *event) override
    {
        if (event->button() != Qt::LeftButton) {
            QWidget::mousePressEvent(event);
            return;
        }
        if (event->pos().y() < RulerHeight) {
            m_dragMode = DragMode::Playhead;
            updatePlayheadFromX(event->pos().x());
            event->accept();
            return;
        }

        const int row = (event->pos().y() - RulerHeight) / m_laneHeight;
        const QVector<quint32> ids = trackIds();
        if (row < 0 || row >= ids.size()) {
            QWidget::mousePressEvent(event);
            return;
        }
        const quint32 trackId = ids.at(row);
        int hit = -1;
        for (int i = m_clips ? m_clips->size() - 1 : -1; i >= 0; --i) {
            if (m_clips->at(i).trackId == trackId && clipRect(i).contains(event->pos())) {
                hit = i;
                break;
            }
        }
        m_selectedTrackId = trackId;
        m_selectedClipIndex = hit;
        if (m_selected)
            m_selected(trackId, hit);
        if (hit < 0) {
            m_dragMode = DragMode::None;
            update();
            return;
        }

        m_dragClipIndex = hit;
        m_dragOrigin = event->pos();
        m_originalClip = m_clips->at(hit);
        m_originalTimelineEnd = timelineEndMs(m_originalClip);
        const QRectF bounds = clipRect(hit);
        const AudioTrack &clip = m_clips->at(hit);
        const qreal fadeInX = fadeInHandleX(bounds, clip);
        const qreal fadeOutX = fadeOutHandleX(bounds, clip);
        if (qAbs(event->pos().x() - fadeInX) <= HandleHitWidth)
            m_dragMode = DragMode::FadeIn;
        else if (qAbs(event->pos().x() - fadeOutX) <= HandleHitWidth)
            m_dragMode = DragMode::FadeOut;
        else if (qAbs(event->pos().x() - bounds.left()) <= HandleHitWidth)
            m_dragMode = DragMode::TrimStart;
        else if (qAbs(event->pos().x() - bounds.right()) <= HandleHitWidth)
            m_dragMode = DragMode::TrimEnd;
        else
            m_dragMode = DragMode::Move;
        setCursor(m_dragMode == DragMode::Move ? Qt::ClosedHandCursor : Qt::SizeHorCursor);
        update();
    }

    void mouseMoveEvent(QMouseEvent *event) override
    {
        if (m_dragMode == DragMode::Playhead) {
            updatePlayheadFromX(event->pos().x());
            event->accept();
            return;
        }
        if (m_dragMode != DragMode::None && m_clips
            && m_dragClipIndex >= 0 && m_dragClipIndex < m_clips->size()) {
            const int deltaMs = qRound((event->pos().x() - m_dragOrigin.x())
                                       * (m_visibleDurationMs / qreal(plotWidth())));
            AudioTrack updated = m_originalClip;
            if (m_dragMode == DragMode::Move) {
                updated.offsetMs = qBound(0, m_originalClip.offsetMs + deltaMs, 3600000);
                const int length = qMax(1, m_originalTimelineEnd - m_originalClip.offsetMs);
                updated.offsetMs = snappedStart(updated.offsetMs, length, m_dragClipIndex,
                                                updated.trackId);
            } else if (m_dragMode == DragMode::FadeIn) {
                const int sourceLength = qMax(1,
                    sourceEndMs(m_originalClip) - m_originalClip.trimStartMs);
                if (m_originalClip.fadeInMs == 0) {
                    const QRectF bounds = clipRect(m_dragClipIndex);
                    const qreal pixels = qBound<qreal>(0.0,
                        event->pos().x() - bounds.left(), qMax<qreal>(0.0, bounds.width()));
                    updated.fadeInMs = qBound(0, qRound(pixels * sourceLength
                        / qMax<qreal>(1.0, bounds.width())), sourceLength);
                } else {
                    updated.fadeInMs = qBound(0, m_originalClip.fadeInMs + deltaMs,
                                              sourceLength);
                }
            } else if (m_dragMode == DragMode::FadeOut) {
                const int sourceLength = qMax(1,
                    sourceEndMs(m_originalClip) - m_originalClip.trimStartMs);
                if (m_originalClip.fadeOutMs == 0) {
                    const QRectF bounds = clipRect(m_dragClipIndex);
                    const qreal pixels = qBound<qreal>(0.0,
                        bounds.right() - event->pos().x(), qMax<qreal>(0.0, bounds.width()));
                    updated.fadeOutMs = qBound(0, qRound(pixels * sourceLength
                        / qMax<qreal>(1.0, bounds.width())), sourceLength);
                } else {
                    updated.fadeOutMs = qBound(0, m_originalClip.fadeOutMs - deltaMs,
                                               sourceLength);
                }
            } else if (m_dragMode == DragMode::TrimStart) {
                const int proposed = qBound(0, m_originalClip.offsetMs + deltaMs, 3600000);
                int start = snapPoint(proposed, m_dragClipIndex, m_originalClip.trackId);
                start = qMin(start, m_originalTimelineEnd - 1);
                const int appliedDelta = start - m_originalClip.offsetMs;
                updated.offsetMs = start;
                updated.trimStartMs = qBound(0, m_originalClip.trimStartMs + appliedDelta,
                                             3599999);
                if (updated.trimEndMs > 0 && updated.trimEndMs <= updated.trimStartMs)
                    updated.trimEndMs = updated.trimStartMs + 1;
            } else {
                int end = qBound(m_originalClip.offsetMs + 1,
                                 m_originalTimelineEnd + deltaMs, 3600000);
                end = snapPoint(end, m_dragClipIndex, m_originalClip.trackId);
                const int sourceEnd = m_originalClip.trimStartMs
                    + qMax(1, end - m_originalClip.offsetMs);
                updated.trimEndMs = qBound(updated.trimStartMs + 1, sourceEnd, 3600000);
            }
            (*m_clips)[m_dragClipIndex] = updated;
            if (m_changed)
                m_changed(updated.trackId, m_dragClipIndex);
            requestWaveform(updated.path);
            update();
            event->accept();
            return;
        }

        if (m_clips) {
            const int row = (event->pos().y() - RulerHeight) / m_laneHeight;
            const QVector<quint32> ids = trackIds();
            if (row >= 0 && row < ids.size()) {
                for (int i = m_clips->size() - 1; i >= 0; --i) {
                    if (m_clips->at(i).trackId != ids.at(row))
                        continue;
                    const QRectF bounds = clipRect(i);
                    if (bounds.contains(event->pos())) {
                        const AudioTrack &clip = m_clips->at(i);
                        const qreal fadeInX = fadeInHandleX(bounds, clip);
                        const qreal fadeOutX = fadeOutHandleX(bounds, clip);
                        const bool handle =
                            qAbs(event->pos().x() - bounds.left()) <= HandleHitWidth
                            || qAbs(event->pos().x() - bounds.right()) <= HandleHitWidth
                            || qAbs(event->pos().x() - fadeInX) <= HandleHitWidth
                            || qAbs(event->pos().x() - fadeOutX) <= HandleHitWidth;
                        setCursor(handle ? Qt::SizeHorCursor : Qt::OpenHandCursor);
                        return;
                    }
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
            m_dragClipIndex = -1;
            unsetCursor();
            event->accept();
            return;
        }
        QWidget::mouseReleaseEvent(event);
    }

    void wheelEvent(QWheelEvent *event) override
    {
        if (event->modifiers().testFlag(Qt::ControlModifier)) {
            const int anchor = msForX(qRound(event->position().x()));
            const int factor = event->angleDelta().y() > 0 ? 125 : 80;
            const int nextZoom = qBound(100, m_zoomPercent * factor / 100, 1000);
            if (nextZoom != m_zoomPercent) {
                m_zoomPercent = nextZoom;
                m_visibleDurationMs = qMax(100,
                    qMin(m_durationMs, int(qint64(m_durationMs) * 100 / m_zoomPercent)));
                const int fraction = qBound(0, qRound(event->position().x()) - plotLeft(),
                                            plotWidth());
                m_scrollStartMs = qBound(0,
                    anchor - int(qint64(fraction) * m_visibleDurationMs / plotWidth()),
                    maxScrollStartMs());
                update();
                if (m_viewChanged)
                    m_viewChanged(m_zoomPercent, m_scrollStartMs);
            }
            event->accept();
            return;
        }
        QWidget::wheelEvent(event);
    }

private:
    enum class DragMode { None, Move, TrimStart, TrimEnd, FadeIn, FadeOut, Playhead };
    static constexpr int RulerHeight = 28;
    static constexpr int LabelWidth = 134;
    static constexpr int HandleHitWidth = 8;
    static constexpr int FadeHandleMinClipWidth = 32;
    static constexpr int FadeHandleInset = 12;

    int plotLeft() const { return LabelWidth; }
    int plotWidth() const { return qMax(1, width() - LabelWidth - 12); }

    QVector<quint32> trackIds() const
    {
        QVector<quint32> ids;
        if (!m_clips)
            return ids;
        for (const AudioTrack &clip : *m_clips)
            if (!ids.contains(clip.trackId))
                ids.append(clip.trackId);
        return ids;
    }

    int trackRow(quint32 id) const { return trackIds().indexOf(id); }

    int xForMs(int ms) const
    {
        return plotLeft() + qRound((ms - m_scrollStartMs)
                                   * (plotWidth() / qreal(m_visibleDurationMs)));
    }

    int msForX(int x) const
    {
        return m_scrollStartMs + qRound((x - plotLeft())
            * (m_visibleDurationMs / qreal(plotWidth())));
    }

    int sourceEndMs(const AudioTrack &clip) const
    {
        const int detectedDuration = m_sourceDurations.value(clip.path, 0);
        if (clip.trimEndMs > clip.trimStartMs)
            return detectedDuration > 0
                ? qMin(clip.trimEndMs, detectedDuration) : clip.trimEndMs;
        if (detectedDuration > 0)
            return qMax(clip.trimStartMs + 1, qMin(detectedDuration, 3600000));
        return qMin(3600000, clip.trimStartMs + qMax(1, m_durationMs - clip.offsetMs));
    }

    int timelineEndMs(const AudioTrack &clip) const
    {
        return qMin(3600000, clip.offsetMs
            + qMax(1, sourceEndMs(clip) - clip.trimStartMs));
    }

    QRectF clipRect(int index) const
    {
        if (!m_clips || index < 0 || index >= m_clips->size())
            return {};
        const AudioTrack &clip = m_clips->at(index);
        const int row = trackRow(clip.trackId);
        if (row < 0)
            return {};
        const qreal x1 = xForMs(clip.offsetMs);
        const qreal x2 = xForMs(timelineEndMs(clip));
        return QRectF(x1, RulerHeight + row * m_laneHeight + 5,
                      qMax(0.0, x2 - x1), m_laneHeight - 10);
    }

    qreal fadeInHandleX(const QRectF &bounds, const AudioTrack &clip) const
    {
        if (clip.fadeInMs <= 0) {
            if (bounds.width() < FadeHandleMinClipWidth)
                return bounds.left() - HandleHitWidth - 1;
            return bounds.left() + qMin<qreal>(FadeHandleInset, bounds.width() * 0.3);
        }
        const int sourceLength = qMax(1, sourceEndMs(clip) - clip.trimStartMs);
        return bounds.left() + bounds.width()
            * qMin(clip.fadeInMs, sourceLength) / qreal(sourceLength);
    }

    qreal fadeOutHandleX(const QRectF &bounds, const AudioTrack &clip) const
    {
        if (clip.fadeOutMs <= 0) {
            if (bounds.width() < FadeHandleMinClipWidth)
                return bounds.right() + HandleHitWidth + 1;
            return bounds.right() - qMin<qreal>(FadeHandleInset, bounds.width() * 0.3);
        }
        const int sourceLength = qMax(1, sourceEndMs(clip) - clip.trimStartMs);
        return bounds.right() - bounds.width()
            * qMin(clip.fadeOutMs, sourceLength) / qreal(sourceLength);
    }

    int snapPoint(int proposed, int clipIndex, quint32 trackId) const
    {
        if (!m_snapEnabled || !m_clips)
            return proposed;
        const int tolerance = qMax(25, m_visibleDurationMs * 9 / plotWidth());
        int best = proposed;
        int bestDistance = tolerance + 1;
        auto consider = [&](int point) {
            const int distance = qAbs(point - proposed);
            if (distance < bestDistance) {
                bestDistance = distance;
                best = point;
            }
        };
        consider(m_playheadMs);
        for (int i = 0; i < m_clips->size(); ++i) {
            if (i == clipIndex || m_clips->at(i).trackId != trackId)
                continue;
            consider(m_clips->at(i).offsetMs);
            consider(timelineEndMs(m_clips->at(i)));
        }
        return bestDistance <= tolerance ? best : proposed;
    }

    int snappedStart(int proposedStart, int duration, int clipIndex, quint32 trackId) const
    {
        if (!m_snapEnabled || !m_clips)
            return proposedStart;
        const int tolerance = qMax(25, m_visibleDurationMs * 9 / plotWidth());
        int bestStart = proposedStart;
        int bestDistance = tolerance + 1;
        auto consider = [&](int target) {
            const int distance = qAbs(target - proposedStart);
            if (distance < bestDistance) {
                bestDistance = distance;
                bestStart = target;
            }
        };
        consider(m_playheadMs);
        consider(m_playheadMs - duration);
        for (int i = 0; i < m_clips->size(); ++i) {
            if (i == clipIndex || m_clips->at(i).trackId != trackId)
                continue;
            const int otherStart = m_clips->at(i).offsetMs;
            const int otherEnd = timelineEndMs(m_clips->at(i));
            consider(otherStart);
            consider(otherEnd);
            consider(otherStart - duration);
            consider(otherEnd - duration);
        }
        return bestDistance <= tolerance ? qBound(0, bestStart, 3600000)
                                         : proposedStart;
    }

    void updatePlayheadFromX(int x)
    {
        m_playheadMs = qBound(0, msForX(x), m_durationMs);
        if (m_playheadChanged)
            m_playheadChanged(m_playheadMs);
        update();
    }

    void requestWaveform(const QString &path)
    {
        if (path.isEmpty())
            return;
        requestDuration(path);
        if (m_waveformRequested.contains(path))
            return;
        m_waveformRequested.insert(path);
        if (ProcessRecorder::ffmpegExecutable().isEmpty())
            return;
        m_waveformQueue.append(path);
        startNextWaveform();
    }

    void requestDuration(const QString &path)
    {
        if (m_durationAttempts.contains(path))
            return;
        m_durationAttempts.insert(path);

        const QFileInfo source(path);
        if (!source.exists() || !source.isFile()) {
            m_sourceDurations.insert(path, -1);
            if (m_durationChanged)
                m_durationChanged(path, -1);
            return;
        }

        const int waveDuration = wavDurationMs(path);
        if (waveDuration > 0) {
            m_sourceDurations.insert(path, waveDuration);
            if (m_durationChanged)
                m_durationChanged(path, waveDuration);
            return;
        }

        auto *player = new QMediaPlayer(this);
        m_durationProbes.insert(path, player);
        connect(player, &QMediaPlayer::durationChanged, this,
                [this, player, path](qint64 duration) {
            if (duration <= 0 || !m_durationProbes.contains(path)
                || m_durationProbes.value(path) != player)
                return;
            finishDurationProbe(player, path,
                                int(qBound<qint64>(qint64(1), duration, qint64(3600000))));
        });
        connect(player, &QMediaPlayer::mediaStatusChanged, this,
                [this, player, path](QMediaPlayer::MediaStatus status) {
            if (!m_durationProbes.contains(path)
                || m_durationProbes.value(path) != player)
                return;
            if (status == QMediaPlayer::LoadedMedia && player->duration() > 0) {
                finishDurationProbe(player, path,
                    int(qBound<qint64>(qint64(1), player->duration(), qint64(3600000))));
            } else if (status == QMediaPlayer::InvalidMedia) {
                finishDurationProbe(player, path, -1);
            }
        });
        connect(player, &QMediaPlayer::errorOccurred, this,
                [this, player, path](QMediaPlayer::Error, const QString &) {
            if (m_durationProbes.contains(path)
                && m_durationProbes.value(path) == player)
                finishDurationProbe(player, path, -1);
        });
        player->setSource(QUrl::fromLocalFile(source.absoluteFilePath()));
    }

    void finishDurationProbe(QMediaPlayer *player, const QString &path, int durationMs)
    {
        if (!m_durationProbes.contains(path)
            || m_durationProbes.value(path) != player)
            return;
        m_durationProbes.remove(path);
        m_sourceDurations.insert(path, durationMs > 0 ? durationMs : -1);
        player->deleteLater();
        update();
        if (m_durationChanged)
            m_durationChanged(path, durationMs);
    }

    void startNextWaveform()
    {
        if (m_waveformProcess || m_waveformQueue.isEmpty())
            return;
        const QString ffmpeg = ProcessRecorder::ffmpegExecutable();
        if (ffmpeg.isEmpty())
            return;
        const QString path = m_waveformQueue.takeFirst();
        auto *process = new QProcess(this);
        m_waveformProcess = process;
        connect(process, &QProcess::finished, this,
                [this, process, path](int, QProcess::ExitStatus) {
            finishWaveform(process, path);
        });
        connect(process, &QProcess::errorOccurred, this,
                [this, process, path](QProcess::ProcessError) {
            finishWaveform(process, path);
        });
        process->setProgram(ffmpeg);
        process->setArguments({
            QStringLiteral("-hide_banner"), QStringLiteral("-loglevel"),
            QStringLiteral("error"), QStringLiteral("-i"), path,
            QStringLiteral("-filter_complex"),
            QStringLiteral("showwavespic=s=1400x48:colors=0xFFFFFF"),
            QStringLiteral("-frames:v"), QStringLiteral("1"),
            QStringLiteral("-f"), QStringLiteral("image2pipe"),
            QStringLiteral("-vcodec"), QStringLiteral("png"),
            QStringLiteral("pipe:1")
        });
        process->setProcessChannelMode(QProcess::SeparateChannels);
        process->start();
    }

    void finishWaveform(QProcess *process, const QString &path)
    {
        if (m_waveformProcess != process)
            return;
        QImage image;
        image.loadFromData(process->readAllStandardOutput(), "PNG");
        if (!image.isNull())
            m_waveforms.insert(path, image);
        m_waveformProcess = nullptr;
        process->deleteLater();
        update();
        startNextWaveform();
    }

    QVector<AudioTrack> *m_clips = nullptr;
    int m_durationMs = 1000;
    int m_visibleDurationMs = 1000;
    int m_scrollStartMs = 0;
    int m_zoomPercent = 100;
    int m_playheadMs = 0;
    int m_laneHeight = 34;
    bool m_snapEnabled = true;
    quint32 m_selectedTrackId = 0;
    int m_selectedClipIndex = -1;
    int m_dragClipIndex = -1;
    QPoint m_dragOrigin;
    AudioTrack m_originalClip;
    int m_originalTimelineEnd = 0;
    DragMode m_dragMode = DragMode::None;
    SelectionCallback m_selected;
    ChangeCallback m_changed;
    ViewCallback m_viewChanged;
    PlayheadCallback m_playheadChanged;
    DurationCallback m_durationChanged;
    QHash<QString, QImage> m_waveforms;
    QSet<QString> m_waveformRequested;
    QSet<QString> m_durationAttempts;
    QHash<QString, int> m_sourceDurations;
    QHash<QString, QPointer<QMediaPlayer>> m_durationProbes;
    QStringList m_waveformQueue;
    QProcess *m_waveformProcess = nullptr;
};
} // namespace

Timeline::Timeline(Document *doc, Canvas *canvas, QWidget *parent)
    : QFrame(parent), m_doc(doc), m_canvas(canvas)
{
    // O relógio monotônico define o quadro; o timer preciso apenas agenda a pintura.
    m_play.setTimerType(Qt::PreciseTimer);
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
    connect(button(QStringLiteral("←"), QStringLiteral("frameLeftButton"),
                   tr("Mover os quadros selecionados para antes")),
            &QToolButton::clicked, this, [this] { moveSelectedFrames(-1); });
    connect(button(QStringLiteral("→"), QStringLiteral("frameRightButton"),
                   tr("Mover os quadros selecionados para depois")),
            &QToolButton::clicked, this, [this] { moveSelectedFrames(1); });
    connect(button(tr("Prévia"), QStringLiteral("previewAnimationButton"),
                   tr("Assistir a animação em uma janela maior")),
            &QToolButton::clicked, this, &Timeline::previewAnimation);
    bar->addStretch();
    m_info = new QLabel;
    m_info->setObjectName(QStringLiteral("animationInfo"));
    bar->addWidget(m_info);
    connect(button(tr("Exportar…"), QStringLiteral("exportAnimationButton"),
                   tr("GIF, vídeo MP4/WebM/AVI ou sequência de imagens")),
            &QToolButton::clicked, this, &Timeline::exportAnimation);
    layout->addLayout(bar);

    // Ajustes de tempo e navegação ficam separados dos comandos de edição de quadros.
    auto *playbackOptionsRow = new QFrame(this);
    playbackOptionsRow->setObjectName(QStringLiteral("animationPlaybackOptionsRow"));
    auto *playbackOptions = new QHBoxLayout(playbackOptionsRow);
    playbackOptions->setContentsMargins(10, 3, 10, 3);
    playbackOptions->setSpacing(8);
    playbackOptions->addWidget(new QLabel(tr("Quadros por segundo")));
    m_fps = new QSpinBox;
    m_fps->setObjectName(QStringLiteral("fpsSpin"));
    m_fps->setRange(1, 30);
    m_fps->setToolTip(tr("Define quantos quadros são exibidos por segundo."));
    playbackOptions->addWidget(m_fps);
    playbackOptions->addSpacing(10);
    playbackOptions->addWidget(new QLabel(tr("Repetição")));
    m_playbackMode = new QComboBox;
    m_playbackMode->setObjectName(QStringLiteral("playbackModeCombo"));
    m_playbackMode->addItem(tr("Repetir"), 0);
    m_playbackMode->addItem(tr("Ida e volta"), 1);
    m_playbackMode->addItem(tr("Uma vez"), 2);
    m_playbackMode->setToolTip(
        tr("Escolhe entre repetir a sequência, percorrê-la nos dois sentidos ou pará-la no final."));
    playbackOptions->addWidget(m_playbackMode);
    playbackOptions->addSpacing(10);
    playbackOptions->addWidget(new QLabel(tr("Ir para quadro")));
    m_frameNumber = new QSpinBox;
    m_frameNumber->setObjectName(QStringLiteral("frameNumberSpin"));
    m_frameNumber->setRange(1, 1);
    m_frameNumber->setKeyboardTracking(false);
    m_frameNumber->setMaximumWidth(92);
    m_frameNumber->setToolTip(
        tr("Digite o número do quadro e pressione Enter para navegar diretamente até ele."));
    playbackOptions->addWidget(m_frameNumber);
    playbackOptions->addStretch();
    connect(m_frameNumber, qOverload<int>(&QSpinBox::valueChanged),
            this, [this](int frame) { selectFrame(frame - 1); });
    layout->addWidget(playbackOptionsRow);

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
    m_hold->setToolTip(
        tr("Por quantos tempos (1/FPS) cada quadro selecionado permanece na tela. "
           "Selecione vários quadros com Ctrl ou Shift para alterar suas durações juntos."));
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
    m_list->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_list->setToolTip(
        tr("Selecione quadros com Ctrl ou Shift. Os botões de seta movem a seleção em bloco "
           "e a duração pode ser alterada em lote."));
    m_list->setIconSize(QSize(80, 56));
    m_list->setFixedHeight(96);
    m_list->setFocusPolicy(Qt::NoFocus);
    layout->addWidget(m_list);

    connect(m_list, &QListWidget::currentRowChanged, this, [this](int row) {
        if (!m_updating && row >= 0)
            selectFrame(row);
    });
    connect(m_list, &QListWidget::itemSelectionChanged,
            this, &Timeline::refreshInfo);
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
        const int firstFrame = Animation::firstFrame(*m_doc);
        QSet<int> selectedRows;
        for (QListWidgetItem *item : m_list->selectedItems())
            selectedRows.insert(m_list->row(item));

        if (selectedRows.isEmpty() && currentFrame() >= 0)
            selectedRows.insert(currentFrame());

        QVector<int> targetLayers;
        for (int row : selectedRows) {
            const int unit = row + firstFrame;
            if (row >= 0 && unit >= firstFrame && unit < units.size())
                targetLayers.append(units.at(unit).last);
        }
        std::sort(targetLayers.begin(), targetLayers.end());
        targetLayers.erase(std::unique(targetLayers.begin(), targetLayers.end()),
                           targetLayers.end());

        if (targetLayers.isEmpty())
            return;
        if (targetLayers.size() == 1) {
            m_doc->setLayerFrameHold(targetLayers.first(), hold);
            return;
        }

        m_doc->beginUndoMacro(
            tr("Alterar duração de %1 quadros").arg(targetLayers.size()));
        for (int layer : targetLayers)
            m_doc->setLayerFrameHold(layer, hold);
        m_doc->endUndoMacro();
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
        const QSignalBlocker numberBlock(m_frameNumber);
        m_frameNumber->setValue(frame + 1);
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

void Timeline::syncFrameNumber()
{
    const int count = frameCount();
    const int current = currentFrame();
    const QSignalBlocker blocker(m_frameNumber);
    m_frameNumber->setRange(1, qMax(1, count));
    m_frameNumber->setSuffix(tr(" / %1").arg(count));
    m_frameNumber->setValue(current >= 0 ? current + 1 : 1);
    m_frameNumber->setEnabled(count > 0 && current >= 0);
}

void Timeline::refreshInfo()
{
    syncFrameNumber();
    const AnimationSettings settings = m_doc->animation();
    const int duration = Animation::durationMs(Animation::holds(*m_doc), settings.fps);
    const int selectedCount = m_list ? m_list->selectedItems().size() : 0;
    const QString base = tr("%1 quadros · %2 s")
        .arg(frameCount())
        .arg(QString::number(duration / 1000.0, 'f', 1));
    m_info->setText(selectedCount > 1
        ? tr("%1 · %2 selecionados").arg(base).arg(selectedCount)
        : base);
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
        refreshInfo();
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
    const QVector<int> frameDurations = Animation::holds(*m_doc);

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
        const int hold = frameDurations.value(row, 1);
        m_list->item(row)->setText(
            QStringLiteral("%1 · %2t").arg(row + 1).arg(hold));
        m_list->item(row)->setToolTip(
            tr("Quadro %1\\nDuração: %2 tempo(s) · %3 ms")
                .arg(row + 1).arg(hold)
                .arg(qRound(hold * 1000.0 / qMax(1, m_doc->animation().fps))));
    }
    m_thumbnails = used;
    m_list->setCurrentRow(current);
    if (current >= 0)
        m_list->scrollToItem(m_list->item(current));
    m_updating = false;
    refreshInfo();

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

void Timeline::moveSelectedFrames(int delta)
{
    if (delta != -1 && delta != 1)
        return;

    QSet<int> selectedRows;
    for (QListWidgetItem *item : m_list->selectedItems())
        selectedRows.insert(m_list->row(item));
    if (selectedRows.isEmpty() && currentFrame() >= 0)
        selectedRows.insert(currentFrame());
    if (selectedRows.isEmpty())
        return;

    QVector<int> rows;
    rows.reserve(selectedRows.size());
    for (int row : selectedRows)
        rows.append(row);
    std::sort(rows.begin(), rows.end());
    if (rows.first() + delta < 0 || rows.last() + delta >= frameCount())
        return; // O lote inteiro respeita os limites; nunca move só parte da seleção.

    QVector<QPair<int, int>> blocks;
    int blockStart = rows.first();
    int blockEnd = blockStart;
    for (int i = 1; i < rows.size(); ++i) {
        if (rows.at(i) == blockEnd + 1) {
            blockEnd = rows.at(i);
            continue;
        }
        blocks.append(qMakePair(blockStart, blockEnd));
        blockStart = blockEnd = rows.at(i);
    }
    blocks.append(qMakePair(blockStart, blockEnd));

    const QVector<Animation::Unit> units = Animation::units(m_doc->layers());
    const int first = Animation::firstFrame(*m_doc);
    m_doc->beginUndoMacro(tr("Mover %1 quadros").arg(rows.size()));

    if (delta > 0) {
        // Primeiro os blocos mais altos: assim os índices dos blocos abaixo não mudam.
        for (int i = blocks.size() - 1; i >= 0; --i) {
            const int firstUnit = first + blocks.at(i).first;
            const int lastUnit = first + blocks.at(i).second;
            const int nextUnit = lastUnit + 1;
            m_doc->swapRanges(units.at(firstUnit).first,
                              units.at(lastUnit).last,
                              units.at(nextUnit).last);
        }
    } else {
        // Primeiro os blocos mais baixos, preservando os índices dos blocos seguintes.
        for (const QPair<int, int> &block : blocks) {
            const int previousUnit = first + block.first - 1;
            const int lastUnit = first + block.second;
            m_doc->swapRanges(units.at(previousUnit).first,
                              units.at(previousUnit).last,
                              units.at(lastUnit).last);
        }
    }
    m_doc->endUndoMacro();

    // Atualiza as miniaturas imediatamente e restaura toda a seleção deslocada.
    m_refresh.stop();
    rebuild();
    m_list->clearSelection();
    for (int row : rows) {
        const int movedRow = row + delta;
        if (movedRow >= 0 && movedRow < m_list->count())
            m_list->item(movedRow)->setSelected(true);
    }
    refreshInfo();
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
        const QSignalBlocker numberBlock(m_frameNumber);
        m_frameNumber->setValue(qMax(1, currentFrame() + 1));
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
    const AnimationSettings audioSettings = m_doc->animation();
    const int fps = qBound(1, audioSettings.fps, 30);
    const bool loop = audioSettings.loop;

    auto *dialog = new QDialog(this);
    auto *audio = new PreviewAudioController(audioSettings.audio,
                                              audioSettings.masterVolume, dialog);
    dialog->setObjectName(QStringLiteral("animationPreview"));
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle(tr("Prévia da animação"));
    auto *box = new QVBoxLayout(dialog);
    auto *view = new AnimationPreviewLabel(dialog);
    view->setObjectName(QStringLiteral("previewView"));
    box->addWidget(view, 1);
    auto *row = new QHBoxLayout;
    auto *toggle = new QPushButton(tr("Pausar"));
    toggle->setObjectName(QStringLiteral("previewPlayButton"));
    auto *slider = new QSlider(Qt::Horizontal);
    slider->setObjectName(QStringLiteral("previewSlider"));
    slider->setRange(0, int(map.size()) - 1);
    auto *audioCheck = new QCheckBox(tr("Áudio"), dialog);
    audioCheck->setObjectName(QStringLiteral("previewAudioCheck"));
    audioCheck->setChecked(audio->hasClips());
    audioCheck->setEnabled(audio->hasClips());
    audioCheck->setToolTip(tr("Reproduz as faixas configuradas e acompanha a posição da prévia."));
    auto *label = new QLabel;
    row->addWidget(toggle);
    row->addWidget(audioCheck);
    row->addWidget(slider, 1);
    row->addWidget(label);
    box->addLayout(row);

    auto *timer = new QTimer(dialog);
    timer->setObjectName(QStringLiteral("animationPreviewTimer"));
    timer->setTimerType(Qt::PreciseTimer);
    timer->setInterval(qMax(1, qRound(500.0 / fps)));
    auto show = [=](int tick, bool playbackRendering) {
        const int safeTick = qBound(0, tick, map.size() - 1);
        const int frame = map.value(safeTick);
        view->setFrame(frames.value(frame), playbackRendering);
        label->setText(tr("Quadro %1/%2").arg(frame + 1).arg(frames.size()));
        const QSignalBlocker block(slider);
        slider->setValue(safeTick);
    };
    auto tick = std::make_shared<int>(0);
    auto baseTick = std::make_shared<int>(0);
    auto clock = std::make_shared<QElapsedTimer>();
    clock->start();

    connect(audioCheck, &QCheckBox::toggled, dialog, [=](bool enabled) {
        audio->setEnabled(enabled);
        audio->sync((*tick * 1000) / fps, timer->isActive(), true);
    });

    connect(timer, &QTimer::timeout, dialog, [=] {
        const qint64 elapsedTicks = (clock->elapsed() * fps) / 1000;
        const qint64 targetPosition = qint64(*baseTick) + elapsedTicks;
        if (!loop && targetPosition >= map.size()) {
            *tick = map.size() - 1;
            show(*tick, true);
            timer->stop();
            audio->sync((*tick * 1000) / fps, false);
            toggle->setText(tr("Reproduzir"));
            show(*tick, false);
            return;
        }
        *tick = int(targetPosition % map.size());
        show(*tick, true);
        audio->sync((*tick * 1000) / fps, true);
    });
    connect(slider, &QSlider::valueChanged, dialog, [=](int value) {
        *tick = value;
        *baseTick = value;
        clock->restart();
        show(value, false);
        audio->sync((value * 1000) / fps, timer->isActive(), true);
    });
    connect(toggle, &QPushButton::clicked, dialog, [=] {
        if (timer->isActive()) {
            timer->stop();
            audio->sync((*tick * 1000) / fps, false);
            toggle->setText(tr("Reproduzir"));
            show(*tick, false); // ao pausar, prioriza a qualidade da imagem
        } else {
            if (*tick + 1 >= map.size())
                *tick = 0;
            *baseTick = *tick;
            clock->restart();
            audio->sync((*tick * 1000) / fps, true, true);
            timer->start();
            show(*tick, true);
            toggle->setText(tr("Pausar"));
        }
    });
    dialog->resize(720, 520);
    dialog->show();
    show(0, false);
    audio->sync(0, true);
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
    dialog.setWindowTitle(tr("Faixas e clipes de áudio"));
    dialog.resize(1100, 760);
    dialog.setMinimumSize(820, 600);

    auto trackIds = [&] {
        QVector<quint32> ids;
        for (const AudioTrack &clip : settings.audio)
            if (!ids.contains(clip.trackId))
                ids.append(clip.trackId);
        return ids;
    };
    auto clipsForTrack = [&](quint32 id) {
        QVector<int> indices;
        for (int i = 0; i < settings.audio.size(); ++i)
            if (settings.audio.at(i).trackId == id)
                indices.append(i);
        return indices;
    };
    auto firstClipForTrack = [&](quint32 id) {
        const QVector<int> indices = clipsForTrack(id);
        return indices.isEmpty() ? -1 : indices.first();
    };
    auto nextTrackId = [&] {
        quint32 next = 1;
        for (const AudioTrack &clip : settings.audio)
            next = qMax(next, clip.trackId + 1);
        return next;
    };
    const int timelineDuration = qMax(1000,
        Animation::durationMs(Animation::holds(*m_doc), settings.fps));
    const QVector<int> holds = Animation::holds(*m_doc);
    int playheadTicks = 0;
    const int initialFrame = qMax(0, currentFrame());
    for (int i = 0; i < qMin(initialFrame, holds.size()); ++i)
        playheadTicks += holds.at(i);
    int playheadMs = int(qint64(playheadTicks) * 1000 / qMax(1, settings.fps));

    auto *box = new QVBoxLayout(&dialog);
    auto *hint = new QLabel(
        tr("Cada faixa pode conter vários clipes. O volume e o mute da faixa afetam todos "
           "os seus clipes; volume, recorte e fades também podem ser ajustados por clipe. "
           "As formas de onda reais são extraídas pelo FFmpeg quando disponível."));
    hint->setWordWrap(true);
    box->addWidget(hint);

    auto *trackList = new QListWidget;
    trackList->setObjectName(QStringLiteral("audioTrackList"));
    trackList->setMinimumHeight(72);
    trackList->setMaximumHeight(128);
    box->addWidget(trackList);

    auto *masterForm = new QHBoxLayout;
    masterForm->addWidget(new QLabel(tr("Volume geral")));
    auto *masterVolume = new QSpinBox;
    masterVolume->setObjectName(QStringLiteral("audioMasterVolumeSpin"));
    masterVolume->setRange(0, 200);
    masterVolume->setSuffix(QStringLiteral(" %"));
    masterVolume->setValue(settings.masterVolume);
    masterVolume->setToolTip(tr("Ajusta o volume de todas as faixas durante a exportação."));
    masterForm->addWidget(masterVolume);
    masterForm->addSpacing(18);
    auto *snap = new QCheckBox(tr("Encaixe magnético"));
    snap->setObjectName(QStringLiteral("audioSnapCheck"));
    snap->setToolTip(tr("Alinha clipes ao cursor e às extremidades de outros clipes da mesma faixa."));
    snap->setChecked(settings.snapClips);
    masterForm->addWidget(snap);
    masterForm->addStretch();
    box->addLayout(masterForm);

    auto *clipTimeline = new AudioClipTimeline(
        &settings.audio, timelineDuration, playheadMs, &dialog);
    clipTimeline->setMinimumWidth(650);
    auto *timelineArea = new QScrollArea;
    timelineArea->setObjectName(QStringLiteral("audioTimelineScrollArea"));
    timelineArea->setWidgetResizable(true);
    timelineArea->setFrameShape(QFrame::NoFrame);
    timelineArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    timelineArea->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    timelineArea->setMinimumHeight(150);
    timelineArea->setMaximumHeight(410);
    timelineArea->setWidget(clipTimeline);
    box->addWidget(timelineArea, 1);

    auto *viewForm = new QHBoxLayout;
    viewForm->addWidget(new QLabel(tr("Zoom")));
    auto *zoom = new QSlider(Qt::Horizontal);
    zoom->setObjectName(QStringLiteral("audioTimelineZoomSlider"));
    zoom->setRange(100, 1000);
    zoom->setValue(100);
    zoom->setMinimumWidth(180);
    zoom->setToolTip(tr("Amplia ou reduz a escala de tempo. Ctrl + roda do mouse também ajusta o zoom."));
    viewForm->addWidget(zoom, 1);
    auto *zoomValue = new QLabel(QStringLiteral("100%"));
    zoomValue->setObjectName(QStringLiteral("audioTimelineZoomValue"));
    viewForm->addWidget(zoomValue);
    viewForm->addSpacing(12);
    viewForm->addWidget(new QLabel(tr("Altura das faixas")));
    auto *laneHeight = new QSpinBox;
    laneHeight->setObjectName(QStringLiteral("audioLaneHeightSpin"));
    laneHeight->setRange(22, 64);
    laneHeight->setValue(34);
    laneHeight->setSuffix(tr(" px"));
    viewForm->addWidget(laneHeight);
    box->addLayout(viewForm);

    auto *timelineScroll = new QScrollBar(Qt::Horizontal);
    timelineScroll->setObjectName(QStringLiteral("audioTimelineHorizontalScroll"));
    timelineScroll->setRange(0, 0);
    box->addWidget(timelineScroll);

    auto *durationInfo = new QLabel(
        tr("Selecione um clipe para consultar a duração do arquivo."));
    durationInfo->setObjectName(QStringLiteral("audioClipDurationLabel"));
    durationInfo->setWordWrap(true);
    box->addWidget(durationInfo);

    auto *trackVolumeForm = new QHBoxLayout;
    trackVolumeForm->addWidget(new QLabel(tr("Volume da faixa")));
    auto *trackVolume = new QSpinBox;
    trackVolume->setObjectName(QStringLiteral("audioTrackVolumeSpin"));
    trackVolume->setRange(0, 200);
    trackVolume->setSuffix(QStringLiteral(" %"));
    trackVolumeForm->addWidget(trackVolume);
    auto *trackMute = new QCheckBox(tr("Silenciar faixa"));
    trackMute->setObjectName(QStringLiteral("audioTrackMuteCheck"));
    trackVolumeForm->addWidget(trackMute);
    trackVolumeForm->addSpacing(18);
    trackVolumeForm->addWidget(new QLabel(tr("Volume do clipe")));
    auto *clipVolume = new QSpinBox;
    clipVolume->setObjectName(QStringLiteral("audioVolumeSpin"));
    clipVolume->setRange(0, 200);
    clipVolume->setSuffix(QStringLiteral(" %"));
    trackVolumeForm->addWidget(clipVolume);
    auto *clipMute = new QCheckBox(tr("Silenciar clipe"));
    clipMute->setObjectName(QStringLiteral("audioClipMuteCheck"));
    trackVolumeForm->addWidget(clipMute);
    trackVolumeForm->addStretch();
    box->addLayout(trackVolumeForm);

    auto *positionForm = new QHBoxLayout;
    auto makeSpin = [&](const QString &name, int maximum, int step, const QString &tip) {
        auto *spin = new QSpinBox;
        spin->setObjectName(name);
        spin->setRange(0, maximum);
        spin->setSingleStep(step);
        spin->setSuffix(tr(" ms"));
        spin->setToolTip(tip);
        positionForm->addWidget(spin);
        return spin;
    };
    positionForm->addWidget(new QLabel(tr("Início na linha do tempo")));
    auto *offset = makeSpin(QStringLiteral("audioOffsetSpin"), 3600000, 100,
                            tr("Posição inicial deste clipe na animação."));
    positionForm->addWidget(new QLabel(tr("Corte inicial")));
    auto *trimStart = makeSpin(QStringLiteral("audioTrimStartSpin"), 3600000, 100,
                               tr("Ponto inicial no arquivo de origem."));
    positionForm->addWidget(new QLabel(tr("Corte final")));
    auto *trimEnd = makeSpin(QStringLiteral("audioTrimEndSpin"), 3600000, 100,
                             tr("Ponto final no arquivo de origem; zero utiliza o fim."));
    positionForm->addStretch();
    box->addLayout(positionForm);

    auto *fadeForm = new QHBoxLayout;
    fadeForm->addWidget(new QLabel(tr("Fade-in")));
    auto *fadeIn = new QSpinBox;
    fadeIn->setObjectName(QStringLiteral("audioFadeInSpin"));
    fadeIn->setRange(0, 60000);
    fadeIn->setSingleStep(50);
    fadeIn->setSuffix(tr(" ms"));
    fadeForm->addWidget(fadeIn);
    fadeForm->addWidget(new QLabel(tr("Fade-out")));
    auto *fadeOut = new QSpinBox;
    fadeOut->setObjectName(QStringLiteral("audioFadeOutSpin"));
    fadeOut->setRange(0, 60000);
    fadeOut->setSingleStep(50);
    fadeOut->setSuffix(tr(" ms"));
    fadeForm->addWidget(fadeOut);
    fadeForm->addStretch();
    box->addLayout(fadeForm);

    auto *buttons = new QHBoxLayout;
    auto *newTrack = new QPushButton(tr("Nova faixa…"));
    newTrack->setObjectName(QStringLiteral("audioNewTrackButton"));
    auto *addClipButton = new QPushButton(tr("Adicionar clipe…"));
    addClipButton->setObjectName(QStringLiteral("audioAddButton"));
    auto *remove = new QPushButton(tr("Remover clipe/faixa"));
    remove->setObjectName(QStringLiteral("audioRemoveButton"));
    auto *duplicate = new QPushButton(tr("Duplicar clipe"));
    duplicate->setObjectName(QStringLiteral("audioDuplicateButton"));
    auto *reselect = new QPushButton(tr("Substituir arquivo…"));
    reselect->setObjectName(QStringLiteral("audioReselectButton"));
    auto *moveUp = new QPushButton(tr("↑"));
    moveUp->setObjectName(QStringLiteral("audioMoveUpButton"));
    moveUp->setAccessibleName(tr("Mover faixa para cima"));
    auto *moveDown = new QPushButton(tr("↓"));
    moveDown->setObjectName(QStringLiteral("audioMoveDownButton"));
    moveDown->setAccessibleName(tr("Mover faixa para baixo"));
    buttons->addWidget(newTrack);
    buttons->addWidget(addClipButton);
    buttons->addWidget(remove);
    buttons->addWidget(duplicate);
    buttons->addWidget(reselect);
    buttons->addStretch();
    buttons->addWidget(moveUp);
    buttons->addWidget(moveDown);
    box->addLayout(buttons);

    auto *dialogButtons = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    box->addWidget(dialogButtons);
    connect(dialogButtons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(dialogButtons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

    quint32 selectedTrackId = trackIds().value(0, 0);
    int selectedClipIndex = selectedTrackId ? firstClipForTrack(selectedTrackId) : -1;
    bool filling = false;
    bool scrubbingPlayhead = false;

    auto trackLabel = [&](int row, quint32 id) {
        const QVector<int> indices = clipsForTrack(id);
        const QString firstName = indices.isEmpty()
            ? tr("Sem clipes") : QFileInfo(settings.audio.at(indices.first()).path).fileName();
        const bool muted = !indices.isEmpty() && settings.audio.at(indices.first()).trackMuted;
        return tr("Faixa %1 · %2 clipe(s)%3 · %4")
            .arg(row + 1).arg(indices.size())
            .arg(muted ? tr(" · MUDO") : QString())
            .arg(firstName);
    };
    auto updateTrackLabel = [&](quint32 id) {
        const QVector<quint32> ids = trackIds();
        const int row = ids.indexOf(id);
        if (row >= 0 && row < trackList->count())
            trackList->item(row)->setText(trackLabel(row, id));
    };
    auto updateDurationInfo = [&] {
        if (selectedClipIndex < 0 || selectedClipIndex >= settings.audio.size()) {
            durationInfo->setText(tr("Selecione um clipe para consultar a duração do arquivo."));
            return;
        }
        const AudioTrack &clip = settings.audio.at(selectedClipIndex);
        const int duration = clipTimeline->detectedDurationMs(clip.path);
        if (duration > 0) {
            const int usableStart = qBound(0, clip.trimStartMs, duration);
            const int sourceEnd = clip.trimEndMs > usableStart
                ? qMin(clip.trimEndMs, duration) : duration;
            const int selectedLength = qMax(0, sourceEnd - usableStart);
            durationInfo->setText(
                tr("Duração do arquivo: %1 s · trecho usado: %2 s")
                    .arg(duration / 1000.0, 0, 'f', 2)
                    .arg(selectedLength / 1000.0, 0, 'f', 2));
        } else if (duration < 0) {
            durationInfo->setText(
                tr("Não foi possível detectar a duração. Verifique se o arquivo existe e se o formato é compatível."));
        } else {
            durationInfo->setText(tr("Detectando a duração do arquivo…"));
        }
    };
    auto syncEditors = [&] {
        const QVector<int> indices = clipsForTrack(selectedTrackId);
        const bool hasTrack = !indices.isEmpty();
        if (!hasTrack) {
            selectedTrackId = 0;
            selectedClipIndex = -1;
        } else if (selectedClipIndex < 0 || selectedClipIndex >= settings.audio.size()
                   || settings.audio.at(selectedClipIndex).trackId != selectedTrackId) {
            selectedClipIndex = indices.first();
        }

        filling = true;
        trackVolume->setEnabled(hasTrack);
        trackMute->setEnabled(hasTrack);
        if (hasTrack) {
            const AudioTrack &track = settings.audio.at(indices.first());
            trackVolume->setValue(track.trackVolume);
            trackMute->setChecked(track.trackMuted);
        } else {
            trackVolume->setValue(100);
            trackMute->setChecked(false);
        }

        const bool hasClip = selectedClipIndex >= 0;
        const QVector<QWidget *> clipControls{
            offset, trimStart, trimEnd, clipVolume, clipMute, fadeIn, fadeOut
        };
        for (QWidget *control : clipControls)
            control->setEnabled(hasClip);
        duplicate->setEnabled(hasClip
            && settings.audio.size() < AnimationSettings::MaxAudioClips);
        reselect->setEnabled(hasClip);
        remove->setEnabled(hasTrack);
        moveUp->setEnabled(hasTrack && trackIds().indexOf(selectedTrackId) > 0);
        moveDown->setEnabled(hasTrack
            && trackIds().indexOf(selectedTrackId) + 1 < trackIds().size());
        addClipButton->setEnabled(hasTrack
            && settings.audio.size() < AnimationSettings::MaxAudioClips);
        newTrack->setEnabled(trackIds().size() < AnimationSettings::MaxAudioTracks
            && settings.audio.size() < AnimationSettings::MaxAudioClips);
        if (hasClip) {
            const AudioTrack &clip = settings.audio.at(selectedClipIndex);
            offset->setValue(clip.offsetMs);
            trimStart->setValue(clip.trimStartMs);
            trimEnd->setValue(clip.trimEndMs);
            clipVolume->setValue(clip.volume);
            clipMute->setChecked(clip.muted);
            fadeIn->setValue(qMin(clip.fadeInMs, 60000));
            fadeOut->setValue(qMin(clip.fadeOutMs, 60000));
        } else {
            offset->setValue(0);
            trimStart->setValue(0);
            trimEnd->setValue(0);
            clipVolume->setValue(100);
            clipMute->setChecked(false);
            fadeIn->setValue(0);
            fadeOut->setValue(0);
        }
        filling = false;
        updateDurationInfo();
    };

    auto updateViewControls = [&] {
        const QSignalBlocker blockZoom(zoom);
        const QSignalBlocker blockScroll(timelineScroll);
        zoom->setValue(clipTimeline->zoomPercent());
        zoomValue->setText(tr("%1%").arg(zoom->value()));
        timelineScroll->setRange(0, clipTimeline->maxScrollStartMs());
        timelineScroll->setPageStep(clipTimeline->visibleDurationMs());
        timelineScroll->setValue(clipTimeline->scrollStartMs());
    };

    auto refreshTracks = [&] {
        const QVector<quint32> ids = trackIds();
        if (!ids.contains(selectedTrackId))
            selectedTrackId = ids.value(0, 0);
        const int selectedRow = ids.indexOf(selectedTrackId);
        filling = true;
        trackList->clear();
        for (int row = 0; row < ids.size(); ++row)
            trackList->addItem(trackLabel(row, ids.at(row)));
        trackList->setCurrentRow(selectedRow);
        filling = false;

        if (selectedTrackId)
            selectedClipIndex = selectedClipIndex >= 0
                && selectedClipIndex < settings.audio.size()
                && settings.audio.at(selectedClipIndex).trackId == selectedTrackId
                    ? selectedClipIndex : firstClipForTrack(selectedTrackId);
        else
            selectedClipIndex = -1;

        clipTimeline->setSelection(selectedTrackId, selectedClipIndex);
        clipTimeline->refreshLayout();
        syncEditors();
        updateViewControls();
    };

    auto updatePlayheadFromDocument = [&] {
        if (scrubbingPlayhead)
            return;
        const QVector<int> currentHolds = Animation::holds(*m_doc);
        int ticks = 0;
        const int frame = qMax(0, currentFrame());
        for (int i = 0; i < qMin(frame, currentHolds.size()); ++i)
            ticks += currentHolds.at(i);
        playheadMs = int(qint64(ticks) * 1000 / qMax(1, m_doc->animation().fps));
        clipTimeline->setPlayheadMs(playheadMs);
    };

    clipTimeline->setSnapEnabled(settings.snapClips);
    clipTimeline->setDurationCallback([&](const QString &path, int) {
        if (selectedClipIndex >= 0 && selectedClipIndex < settings.audio.size()
            && settings.audio.at(selectedClipIndex).path == path)
            updateDurationInfo();
    });
    clipTimeline->setCallbacks(
        [&](quint32 id, int clipIndex) {
            selectedTrackId = id;
            selectedClipIndex = clipIndex;
            const int row = trackIds().indexOf(id);
            if (row >= 0 && trackList->currentRow() != row) {
                const QSignalBlocker blocker(trackList);
                trackList->setCurrentRow(row);
            }
            syncEditors();
        },
        [&](quint32 id, int clipIndex) {
            selectedTrackId = id;
            selectedClipIndex = clipIndex;
            updateTrackLabel(id);
            syncEditors();
        },
        [&](int zoomValueNow, int scrollStartNow) {
            const QSignalBlocker blockZoom(zoom);
            const QSignalBlocker blockScroll(timelineScroll);
            zoom->setValue(zoomValueNow);
            zoomValue->setText(tr("%1%").arg(zoomValueNow));
            timelineScroll->setRange(0, clipTimeline->maxScrollStartMs());
            timelineScroll->setPageStep(clipTimeline->visibleDurationMs());
            timelineScroll->setValue(scrollStartNow);
        },
        [&](int value) {
            playheadMs = value;
            const QVector<int> currentHolds = Animation::holds(*m_doc);
            const int ticks = int(qint64(value) * qMax(1, m_doc->animation().fps) / 1000);
            int frame = 0;
            int elapsed = ticks;
            while (frame + 1 < currentHolds.size() && elapsed >= currentHolds.at(frame)) {
                elapsed -= currentHolds.at(frame);
                ++frame;
            }
            if (!currentHolds.isEmpty()) {
                scrubbingPlayhead = true;
                selectFrame(frame);
                scrubbingPlayhead = false;
            }
        });

    connect(trackList, &QListWidget::currentRowChanged, &dialog, [&](int row) {
        if (filling || row < 0)
            return;
        const QVector<quint32> ids = trackIds();
        if (row >= ids.size())
            return;
        selectedTrackId = ids.at(row);
        selectedClipIndex = firstClipForTrack(selectedTrackId);
        clipTimeline->setSelection(selectedTrackId, selectedClipIndex);
        syncEditors();
    });
    connect(masterVolume, qOverload<int>(&QSpinBox::valueChanged), &dialog,
            [&](int value) { settings.masterVolume = value; });
    connect(snap, &QCheckBox::toggled, &dialog, [&](bool enabled) {
        settings.snapClips = enabled;
        clipTimeline->setSnapEnabled(enabled);
    });
    connect(trackVolume, qOverload<int>(&QSpinBox::valueChanged), &dialog, [&](int value) {
        if (filling || !selectedTrackId)
            return;
        for (AudioTrack &clip : settings.audio)
            if (clip.trackId == selectedTrackId)
                clip.trackVolume = value;
        updateTrackLabel(selectedTrackId);
        clipTimeline->update();
    });
    connect(trackMute, &QCheckBox::toggled, &dialog, [&](bool muted) {
        if (filling || !selectedTrackId)
            return;
        for (AudioTrack &clip : settings.audio)
            if (clip.trackId == selectedTrackId)
                clip.trackMuted = muted;
        updateTrackLabel(selectedTrackId);
        clipTimeline->update();
    });
    connect(clipVolume, qOverload<int>(&QSpinBox::valueChanged), &dialog, [&](int value) {
        if (!filling && selectedClipIndex >= 0 && selectedClipIndex < settings.audio.size()) {
            settings.audio[selectedClipIndex].volume = value;
            clipTimeline->update();
        }
    });
    connect(clipMute, &QCheckBox::toggled, &dialog, [&](bool muted) {
        if (!filling && selectedClipIndex >= 0 && selectedClipIndex < settings.audio.size()) {
            settings.audio[selectedClipIndex].muted = muted;
            clipTimeline->update();
        }
    });
    connect(offset, qOverload<int>(&QSpinBox::valueChanged), &dialog, [&](int value) {
        if (!filling && selectedClipIndex >= 0 && selectedClipIndex < settings.audio.size()) {
            settings.audio[selectedClipIndex].offsetMs = value;
            clipTimeline->update();
        }
    });
    connect(trimStart, qOverload<int>(&QSpinBox::valueChanged), &dialog, [&](int value) {
        if (filling || selectedClipIndex < 0 || selectedClipIndex >= settings.audio.size())
            return;
        AudioTrack &clip = settings.audio[selectedClipIndex];
        clip.trimStartMs = value;
        if (clip.trimEndMs > 0 && clip.trimEndMs <= value)
            clip.trimEndMs = 0;
        const QSignalBlocker blocker(trimEnd);
        trimEnd->setValue(clip.trimEndMs);
        clipTimeline->update();
        updateDurationInfo();
    });
    connect(trimEnd, qOverload<int>(&QSpinBox::valueChanged), &dialog, [&](int value) {
        if (filling || selectedClipIndex < 0 || selectedClipIndex >= settings.audio.size())
            return;
        AudioTrack &clip = settings.audio[selectedClipIndex];
        clip.trimEndMs = value > 0 && value <= clip.trimStartMs ? 0 : value;
        const QSignalBlocker blocker(trimEnd);
        trimEnd->setValue(clip.trimEndMs);
        clipTimeline->update();
        updateDurationInfo();
    });
    connect(fadeIn, qOverload<int>(&QSpinBox::valueChanged), &dialog, [&](int value) {
        if (!filling && selectedClipIndex >= 0 && selectedClipIndex < settings.audio.size()) {
            settings.audio[selectedClipIndex].fadeInMs = value;
            clipTimeline->update();
        }
    });
    connect(fadeOut, qOverload<int>(&QSpinBox::valueChanged), &dialog, [&](int value) {
        if (!filling && selectedClipIndex >= 0 && selectedClipIndex < settings.audio.size()) {
            settings.audio[selectedClipIndex].fadeOutMs = value;
            clipTimeline->update();
        }
    });

    auto chooseAudioPath = [&](const QString &title, const QString &directory) {
        return QFileDialog::getOpenFileName(
            &dialog, title, directory,
            tr("Áudio (*.mp3 *.wav *.ogg *.flac *.m4a *.aac *.opus *.wma);;Todos os arquivos (*)"));
    };
    auto addClipToTimeline = [&](bool forceNewTrack) {
        if (settings.audio.size() >= AnimationSettings::MaxAudioClips) {
            QMessageBox::information(&dialog, tr("Limite de clipes"),
                                     tr("O projeto atingiu o limite de clipes de áudio."));
            return;
        }
        const QString path = chooseAudioPath(
            forceNewTrack ? tr("Adicionar faixa de áudio") : tr("Adicionar clipe de áudio"),
            QString());
        if (path.isEmpty())
            return;

        quint32 id = forceNewTrack ? 0 : selectedTrackId;
        int inheritedVolume = 100;
        bool inheritedMute = false;
        if (id) {
            const int first = firstClipForTrack(id);
            if (first >= 0) {
                inheritedVolume = settings.audio.at(first).trackVolume;
                inheritedMute = settings.audio.at(first).trackMuted;
                for (int index : clipsForTrack(id)) {
                    const AudioTrack &existing = settings.audio.at(index);
                    const int end = existing.trimEndMs > existing.trimStartMs
                        ? existing.offsetMs + existing.trimEndMs - existing.trimStartMs
                        : timelineDuration;
                    if (playheadMs >= existing.offsetMs && playheadMs < end) {
                        id = 0;
                        break;
                    }
                }
            }
        }
        if (id == 0)
            id = nextTrackId();
        if (!trackIds().contains(id) && trackIds().size() >= AnimationSettings::MaxAudioTracks) {
            QMessageBox::information(&dialog, tr("Limite de faixas"),
                                     tr("O projeto atingiu o limite de faixas de áudio."));
            return;
        }
        AudioTrack clip;
        clip.path = path;
        clip.offsetMs = playheadMs;
        clip.trackId = id;
        clip.trackVolume = inheritedVolume;
        clip.trackMuted = inheritedMute;
        settings.audio.append(clip);
        selectedTrackId = id;
        selectedClipIndex = settings.audio.size() - 1;
        refreshTracks();
    };

    connect(newTrack, &QPushButton::clicked, &dialog, [&] { addClipToTimeline(true); });
    connect(addClipButton, &QPushButton::clicked, &dialog, [&] { addClipToTimeline(false); });

    connect(duplicate, &QPushButton::clicked, &dialog, [&] {
        if (selectedClipIndex < 0 || selectedClipIndex >= settings.audio.size()
            || settings.audio.size() >= AnimationSettings::MaxAudioClips)
            return;
        settings.audio.append(settings.audio.at(selectedClipIndex));
        selectedClipIndex = settings.audio.size() - 1;
        refreshTracks();
    });
    connect(reselect, &QPushButton::clicked, &dialog, [&] {
        if (selectedClipIndex < 0 || selectedClipIndex >= settings.audio.size())
            return;
        const QString path = chooseAudioPath(
            tr("Substituir arquivo de áudio"),
            QFileInfo(settings.audio.at(selectedClipIndex).path).absolutePath());
        if (path.isEmpty())
            return;
        settings.audio[selectedClipIndex].path = path;
        clipTimeline->refreshLayout();
        updateTrackLabel(selectedTrackId);
        updateDurationInfo();
    });
    connect(remove, &QPushButton::clicked, &dialog, [&] {
        if (!selectedTrackId)
            return;
        if (selectedClipIndex >= 0 && selectedClipIndex < settings.audio.size()) {
            settings.audio.removeAt(selectedClipIndex);
        } else {
            for (int i = settings.audio.size() - 1; i >= 0; --i)
                if (settings.audio.at(i).trackId == selectedTrackId)
                    settings.audio.removeAt(i);
        }
        const QVector<int> remaining = clipsForTrack(selectedTrackId);
        selectedClipIndex = remaining.isEmpty() ? -1 : remaining.first();
        if (remaining.isEmpty())
            selectedTrackId = trackIds().value(0, 0);
        if (selectedTrackId && selectedClipIndex < 0)
            selectedClipIndex = firstClipForTrack(selectedTrackId);
        refreshTracks();
    });

    auto moveTrack = [&](int delta) {
        QVector<quint32> ids = trackIds();
        const int row = ids.indexOf(selectedTrackId);
        const int target = row + delta;
        if (row < 0 || target < 0 || target >= ids.size())
            return;
        AudioTrack selectedClipCopy;
        const bool hadClip = selectedClipIndex >= 0 && selectedClipIndex < settings.audio.size();
        if (hadClip)
            selectedClipCopy = settings.audio.at(selectedClipIndex);
        ids.move(row, target);
        QVector<AudioTrack> reordered;
        reordered.reserve(settings.audio.size());
        for (quint32 id : ids)
            for (const AudioTrack &clip : settings.audio)
                if (clip.trackId == id)
                    reordered.append(clip);
        settings.audio = reordered;
        selectedClipIndex = -1;
        if (hadClip) {
            for (int i = 0; i < settings.audio.size(); ++i)
                if (settings.audio.at(i) == selectedClipCopy) {
                    selectedClipIndex = i;
                    break;
                }
        }
        refreshTracks();
    };
    connect(moveUp, &QPushButton::clicked, &dialog, [&] { moveTrack(-1); });
    connect(moveDown, &QPushButton::clicked, &dialog, [&] { moveTrack(1); });

    connect(zoom, &QSlider::valueChanged, &dialog, [&](int value) {
        clipTimeline->setZoomPercent(value);
        zoomValue->setText(tr("%1%").arg(value));
        updateViewControls();
    });
    connect(timelineScroll, &QScrollBar::valueChanged, &dialog, [&](int value) {
        clipTimeline->setScrollStartMs(value);
    });
    connect(laneHeight, qOverload<int>(&QSpinBox::valueChanged), &dialog,
            [&](int value) { clipTimeline->setLaneHeight(value); });

    connect(m_doc, &Document::layersChanged, &dialog, [&] {
        updatePlayheadFromDocument();
    });
    connect(m_doc, &Document::animationChanged, &dialog, [&] {
        updatePlayheadFromDocument();
    });

    refreshTracks();
    if (dialog.exec() == QDialog::Accepted)
        m_doc->setAnimation(settings);
}
