#pragma once

#include <QDialog>
#include <QImage>
#include <QPointF>
#include <QString>
#include <QVector>

class Canvas;
class QCheckBox;
class QLabel;
class QPushButton;
class QSlider;
class QWidget;

class ReferencePanel final : public QDialog
{
    Q_OBJECT
public:
    ReferencePanel(Canvas *canvas, QWidget *parent = nullptr);

    bool addReferenceImage(const QImage &image, const QString &name = QString(),
                           QString *error = nullptr);
    bool removeCurrentReference();
    int referenceCount() const { return m_references.size(); }
    int currentReferenceIndex() const { return m_activeReference; }
    bool isCanvasMode() const { return m_canvasMode; }
    void refresh();

signals:
    void openRequested();
    void pasteRequested();
    void removeRequested();
    void colorPicked(const QColor &color);
    void referenceStateChanged(bool hasReference, bool visible);

protected:
    void showEvent(QShowEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    struct ReferenceEntry {
        QString name;
        QImage originalImage;
        QImage image;
        QPointF position;
        qreal opacity = 0.5;
        qreal scale = 1.0;
        bool visible = true;
    };

    void adoptCurrentReference();
    void captureCurrentReference();
    bool applyReference(int index);
    void selectReference(int index);
    void resetCurrentReference();
    void updatePreview();
    QColor colorAt(const QPoint &labelPoint) const;

    Canvas *m_canvas = nullptr;
    QLabel *m_thumb = nullptr;
    QLabel *m_hint = nullptr;
    QLabel *m_referenceCounter = nullptr;
    QCheckBox *m_visible = nullptr;
    QSlider *m_opacity = nullptr;
    QSlider *m_scale = nullptr;
    QLabel *m_opacityValue = nullptr;
    QLabel *m_scaleValue = nullptr;
    QWidget *m_controls = nullptr;
    QPushButton *m_previous = nullptr;
    QPushButton *m_next = nullptr;
    QPushButton *m_modeButton = nullptr;
    QPushButton *m_resetButton = nullptr;
    QVector<ReferenceEntry> m_references;
    QImage m_displayImage;
    int m_activeReference = -1;
    bool m_canvasMode = false;
};
