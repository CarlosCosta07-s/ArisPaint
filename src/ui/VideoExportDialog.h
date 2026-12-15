#pragma once

#include "core/ProcessRecorder.h"

#include <QDialog>

class QComboBox;
class QLabel;
class QLineEdit;
class QSpinBox;

class VideoExportDialog final : public QDialog
{
    Q_OBJECT
public:
    explicit VideoExportDialog(QWidget *parent = nullptr);
    VideoExportDialog(const ProcessRecorder &recorder, QWidget *parent = nullptr);

    VideoExportOptions options() const;

private:
    VideoExportDialog(const ProcessRecorder *recorder, QWidget *parent);
    void updateSummary();
    void updatePreview();
    QSpinBox *m_duration = nullptr;
    QComboBox *m_fps = nullptr;
    QComboBox *m_resolution = nullptr;
    QComboBox *m_quality = nullptr;
    QLabel *m_summary = nullptr;
    QComboBox *m_previewStage = nullptr;
    QLabel *m_previewImage = nullptr;
    QLabel *m_previewPosition = nullptr;
    QVector<QImage> m_previewFrames;
    QVector<int> m_previewFrameIndices;
    int m_recordingFrameCount = 0;
    QLineEdit *m_audioPath = nullptr;
    QSpinBox *m_audioVolume = nullptr;
    QString m_audioFilePath;
};
