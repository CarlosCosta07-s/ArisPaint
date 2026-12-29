#pragma once

#include <QDialog>
#include <QColor>
#include <QImage>
#include <QPointF>
#include <QString>
#include <QStringList>
#include <QVector>

class Canvas;
class QCheckBox;
class QLabel;
class QPushButton;
class QSlider;
class QComboBox;
class QDialog;
class QDoubleSpinBox;
class QLineEdit;
class QListWidget;
class QWidget;

class ReferencePanel final : public QDialog
{
    Q_OBJECT
public:
    ReferencePanel(Canvas *canvas, QWidget *parent = nullptr,
                   const QString &libraryDirectory = QString());

    bool addReferenceImage(const QImage &image, const QString &name = QString(),
                           QString *error = nullptr);
    bool removeCurrentReference();
    int referenceCount() const { return m_references.size(); }
    int libraryCount() const;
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
    struct LibraryEntry {
        QString id;
        QString name;
        QString sha256;
        QString category = QStringLiteral("Geral");
        int width = 0;
        int height = 0;
    };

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
    void rotateCurrentReference(qreal degrees);
    void saveCurrentReferenceToLibrary();
    void showLibraryManager();
    void refreshLibraryManager();
    void updateLibraryCategory();
    void updateLibrarySelectionActions();
    void applyLibraryCategoryToSelection();
    void createLibraryCategory();
    void renameLibraryCategory();
    void deleteLibraryCategory();
    void loadLibraryCategories();
    void refreshLibraryCategoryControls();
    void updateLibraryCategoryActions();
    void renameSelectedLibraryReference();
    void loadSelectedLibraryReference();
    void deleteSelectedLibraryReference();
    QVector<LibraryEntry> readLibraryIndex(QString *error = nullptr) const;
    bool writeLibraryIndex(const QVector<LibraryEntry> &entries,
                           QString *error = nullptr) const;
    bool loadLibraryReference(const QString &id, QString *error = nullptr);
    bool deleteLibraryReference(const QString &id, QString *error = nullptr);
    QString libraryImagePath(const QString &id) const;
    void updatePreview();
    void setPickedColor(const QColor &color);
    void updateTransformControls();
    QColor colorAt(const QPoint &labelPoint) const;

    Canvas *m_canvas = nullptr;
    QLabel *m_thumb = nullptr;
    QLabel *m_hint = nullptr;
    QLabel *m_colorSwatch = nullptr;
    QLabel *m_colorHex = nullptr;
    QLabel *m_colorRgb = nullptr;
    QLabel *m_referenceCounter = nullptr;
    QCheckBox *m_visible = nullptr;
    QSlider *m_opacity = nullptr;
    QSlider *m_scale = nullptr;
    QDoubleSpinBox *m_positionX = nullptr;
    QDoubleSpinBox *m_positionY = nullptr;
    QDoubleSpinBox *m_scaleNumeric = nullptr;
    QDoubleSpinBox *m_rotationAngle = nullptr;
    QPushButton *m_copyHexButton = nullptr;
    QPushButton *m_copyRgbButton = nullptr;
    QColor m_lastPickedColor;
    QLabel *m_opacityValue = nullptr;
    QLabel *m_scaleValue = nullptr;
    QWidget *m_controls = nullptr;
    QPushButton *m_previous = nullptr;
    QPushButton *m_next = nullptr;
    QPushButton *m_modeButton = nullptr;
    QPushButton *m_resetButton = nullptr;
    QPushButton *m_saveLibraryButton = nullptr;
    QPushButton *m_libraryButton = nullptr;
    QDialog *m_libraryDialog = nullptr;
    QLineEdit *m_librarySearch = nullptr;
    QComboBox *m_libraryCategoryFilter = nullptr;
    QComboBox *m_librarySort = nullptr;
    QComboBox *m_libraryCategoryEditor = nullptr;
    QComboBox *m_libraryCategoryManagement = nullptr;
    QPushButton *m_libraryCategoryAddButton = nullptr;
    QPushButton *m_libraryCategoryApplyButton = nullptr;
    QPushButton *m_libraryCategoryRenameButton = nullptr;
    QPushButton *m_libraryCategoryDeleteButton = nullptr;
    QListWidget *m_libraryList = nullptr;
    QListWidget *m_referenceList = nullptr;
    QPushButton *m_libraryLoadButton = nullptr;
    QPushButton *m_libraryRenameButton = nullptr;
    QPushButton *m_libraryDeleteButton = nullptr;
    QString m_libraryDirectory;
    QStringList m_libraryCategories;
    QVector<ReferenceEntry> m_references;
    QImage m_displayImage;
    int m_activeReference = -1;
    bool m_canvasMode = false;
    bool m_applyingReference = false;
};
