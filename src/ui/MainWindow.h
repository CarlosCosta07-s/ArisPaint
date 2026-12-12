#pragma once

#include "core/Document.h"
#include "ui/Canvas.h"

#include <QMainWindow>

class ColorPicker;
class QPushButton;
class QSlider;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    void openPath(const QString &path);
    Document *document() { return &m_doc; }
    Canvas *canvas() { return m_canvas; }

protected:
    void closeEvent(QCloseEvent *) override;

private:
    void buildMenus();
    void buildTools();
    void buildPanels();
    void newDocument();
    void open();
    bool save();
    bool saveAs();
    void exportAs();
    bool confirmDiscard();
    void setProjectPath(const QString &path);
    void setColor(const QColor &color);
    void swapColors();

    Document m_doc;
    Canvas *m_canvas;
    ColorPicker *m_picker = nullptr;
    QPushButton *m_swatch = nullptr;
    QSlider *m_size = nullptr;
    QColor m_secondary = Qt::white;
    QString m_path; // vazio = ainda não salvo como .aris
};
