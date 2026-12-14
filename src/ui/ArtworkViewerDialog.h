#pragma once

#include <QDateTime>
#include <QDialog>
#include <QImage>
#include <QString>

class QLabel;
class QPushButton;

class ArtworkViewerDialog final : public QDialog
{
public:
    enum class Action {
        None,
        Edit,
        PlaySpeedpaint,
        ExportSpeedpaint
    };

    ArtworkViewerDialog(const QString &title, const QImage &artwork,
                        const QSize &canvasSize, const QDateTime &modified,
                        bool hasSpeedpaint, QWidget *parent = nullptr);

    Action requestedAction() const { return m_action; }

private:
    Action m_action = Action::None;
};
