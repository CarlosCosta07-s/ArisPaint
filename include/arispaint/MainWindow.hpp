#pragma once

#include <QColor>
#include <QMainWindow>
#include <QString>
#include <QUndoStack>

class QAction;
class QActionGroup;
class QCloseEvent;
class QImage;
class QListWidget;
class QListWidgetItem;
class QPushButton;
class QSlider;

namespace arispaint {

class CanvasWidget;

class MainWindow final : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);

protected:
    void closeEvent(QCloseEvent* event) override;

private slots:
    void chooseBrushColor();
    void refreshLayers();
    void handleLayerItemChanged(QListWidgetItem* item);
    void handleStrokeCommitted(const QImage& before, const QImage& after, int layerIndex);

private:
    void createActions();
    void createToolBar();
    void createLayersDock();
    void updateColorButton();
    void markModified();
    void updateWindowTitle();

    void newDocument();
    void openDocument();
    bool saveDocument();
    bool saveDocumentAs();
    bool writeProject(const QString& path);
    bool readProject(const QString& path);
    void openImage();
    void exportPng();
    bool confirmDiscardChanges();

    CanvasWidget* canvas_ = nullptr;
    QListWidget* layersList_ = nullptr;
    QPushButton* colorButton_ = nullptr;
    QSlider* brushSizeSlider_ = nullptr;
    QSlider* opacitySlider_ = nullptr;
    QActionGroup* toolActionGroup_ = nullptr;
    QAction* brushAction_ = nullptr;
    QAction* eraserAction_ = nullptr;
    QColor brushColor_ = QColor(32, 32, 32);

    QUndoStack undoStack_;
    QString currentFile_;
    bool modified_ = false;
};

} // namespace arispaint
