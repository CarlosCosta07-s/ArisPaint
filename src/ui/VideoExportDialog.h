#pragma once

#include "core/ProcessRecorder.h"

#include <QDialog>

class QComboBox;
class QSpinBox;

class VideoExportDialog final : public QDialog
{
    Q_OBJECT
public:
    explicit VideoExportDialog(QWidget *parent = nullptr);

    VideoExportOptions options() const;

private:
    QSpinBox *m_duration = nullptr;
    QComboBox *m_fps = nullptr;
    QComboBox *m_resolution = nullptr;
    QComboBox *m_quality = nullptr;
};
