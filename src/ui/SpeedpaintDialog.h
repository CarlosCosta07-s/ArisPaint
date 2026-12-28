#pragma once

#include <QDialog>
#include <QElapsedTimer>
#include <QSet>
#include <QVector>

class QAction;
class QCheckBox;
class QComboBox;
class QLabel;
class QPushButton;
class QSlider;
class QHBoxLayout;
class QWidget;
class QSpinBox;
class QScrollBar;
class QTimer;
class QShortcut;
class QToolButton;
class ProcessRecorder;

class SpeedpaintDialog final : public QDialog
{
    Q_OBJECT
public:
    explicit SpeedpaintDialog(ProcessRecorder &recorder, QWidget *parent = nullptr);

    int currentFrameIndex() const;
    bool isPlaying() const;
    bool saveCurrentFrame(const QString &path, QString *error = nullptr) const;
    bool saveCurrentArtworkState(const QString &path, QString *error = nullptr) const;

signals:
    void timelineMarkersChanged();

private:
    void showFrame(int index);
    void updatePosition(int index, qint64 timestampMs);
    void updateArtworkStateAvailability();
    void stepFrame(int delta);
    void updateFrameNavigationButtons();
    void stepTimelineChapter(int direction);
    void updatePlaybackInterval();
    void togglePlayback();
    void exportProcessArchive();
    void exportVideo();
    void exportGif();
    void advanceFrame();
    void setTimelineFrame(int index, bool stopPlayback = false);
    void updateTimelineViewport(int firstFrame);
    void updateTimelineZoom();
    void stepSnapshot(int direction);
    void refreshTimelineMarkers();
    void setTimelineChapterShortcut(qint64 timestampMs);
    void setTimelineGroupCollapsed(const QString &group, bool collapsed);
    void addTimelineChapter();
    void renameTimelineChapter(qint64 timestampMs);
    void moveTimelineChapterToGroup(qint64 timestampMs);
    void renameTimelineGroup(const QString &group);
    void ungroupTimelineGroup(const QString &group);
    void chooseTimelineChapterColor(qint64 timestampMs);
    void removeTimelineChapter(qint64 timestampMs);
    void seekTimelineChapter(qint64 timestampMs);
    void chooseSaveArtworkAtCurrentPoint();
    void chooseSaveFrame();
    bool saveCurrentArtworkStateAtFrame(int frameIndex, const QString &path,
                                        QString *error = nullptr) const;
    bool saveCurrentFrameAtIndex(int frameIndex, const QString &path,
                                 QString *error = nullptr) const;

    ProcessRecorder &m_recorder;
    QLabel *m_preview = nullptr;
    QLabel *m_position = nullptr;
    QSlider *m_timeline = nullptr;
    QSpinBox *m_frameNumber = nullptr;
    QComboBox *m_timelineZoom = nullptr;
    QScrollBar *m_timelineScroll = nullptr;
    QWidget *m_timelineGroupsContainer = nullptr;
    QHBoxLayout *m_timelineGroupsLayout = nullptr;
    QSet<QString> m_collapsedTimelineGroups;
    QVector<QShortcut *> m_chapterShortcuts;
    QPushButton *m_previousSnapshotButton = nullptr;
    QPushButton *m_nextSnapshotButton = nullptr;
    int m_timelineWindowSize = 1;
    QPushButton *m_playButton = nullptr;
    QPushButton *m_restartButton = nullptr;
    QPushButton *m_previousFrameButton = nullptr;
    QPushButton *m_nextFrameButton = nullptr;
    QAction *m_saveArtworkAction = nullptr;
    QToolButton *m_chaptersButton = nullptr;
    QPushButton *m_previousChapterButton = nullptr;
    QPushButton *m_nextChapterButton = nullptr;
    QComboBox *m_speed = nullptr;
    QCheckBox *m_loop = nullptr;
    QTimer *m_timer = nullptr;
    QElapsedTimer m_playbackClock;
    // Cursor temporal exato, inclusive entre quadros amostrados e capítulos.
    qint64 m_exactTimelineTimestampMs = -1;
    qint64 m_playbackStartMs = 0;
    int m_playbackSpeedPercent = 200;
    bool m_loopResetPending = false;
    bool m_syncingTimeline = false;
};
