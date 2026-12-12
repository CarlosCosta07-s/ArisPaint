#include "arispaint/MainWindow.hpp"
#include "arispaint/CanvasWidget.hpp"

#include <QAction>
#include <QActionGroup>
#include <QBuffer>
#include <QCloseEvent>
#include <QColorDialog>
#include <QDockWidget>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QImage>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QListWidget>
#include <QListWidgetItem>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSlider>
#include <QStatusBar>
#include <QToolBar>
#include <QUndoCommand>
#include <QVBoxLayout>
#include <QWidget>

#include <algorithm>
#include <cmath>
#include <utility>

namespace arispaint {
namespace {

class StrokeCommand final : public QUndoCommand {
public:
    StrokeCommand(CanvasWidget* canvas, int layerIndex,
                  const QImage& before, const QImage& after)
        : canvas_(canvas), layerIndex_(layerIndex), before_(before), after_(after)
    {
        setText(QObject::tr("Traço"));
    }

    void undo() override { canvas_->setLayerImage(layerIndex_, before_); }
    void redo() override { canvas_->setLayerImage(layerIndex_, after_); }

private:
    CanvasWidget* canvas_;
    int layerIndex_;
    QImage before_;
    QImage after_;
};

QString projectFilter()
{
    return QObject::tr("Projeto ArisPaint (*.arispaint)");
}

} // namespace

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent), undoStack_(this)
{
    setMinimumSize(960, 640);
    resize(1440, 900);

    canvas_ = new CanvasWidget(this);
    setCentralWidget(canvas_);

    createActions();
    createToolBar();
    createLayersDock();

    connect(canvas_, &CanvasWidget::layersChanged, this, [this]() {
        refreshLayers();
        markModified();
    });
    connect(canvas_, &CanvasWidget::strokeCommitted,
            this, &MainWindow::handleStrokeCommitted);

    refreshLayers();
    updateColorButton();
    updateWindowTitle();
    statusBar()->showMessage(tr("Pronto — desenhe na tela ou use o botão direito para mover."));
}

void MainWindow::createActions()
{
    QMenu* fileMenu = menuBar()->addMenu(tr("&Arquivo"));

    QAction* newAction = fileMenu->addAction(tr("Novo documento"));
    newAction->setShortcut(QKeySequence::New);
    connect(newAction, &QAction::triggered, this, &MainWindow::newDocument);

    QAction* openAction = fileMenu->addAction(tr("Abrir projeto..."));
    openAction->setShortcut(QKeySequence::Open);
    connect(openAction, &QAction::triggered, this, &MainWindow::openDocument);

    QAction* importAction = fileMenu->addAction(tr("Importar imagem..."));
    connect(importAction, &QAction::triggered, this, &MainWindow::openImage);

    fileMenu->addSeparator();

    QAction* saveAction = fileMenu->addAction(tr("Salvar projeto"));
    saveAction->setShortcut(QKeySequence::Save);
    connect(saveAction, &QAction::triggered, this, [this]() { saveDocument(); });

    QAction* saveAsAction = fileMenu->addAction(tr("Salvar projeto como..."));
    saveAsAction->setShortcut(QKeySequence::SaveAs);
    connect(saveAsAction, &QAction::triggered, this, [this]() { saveDocumentAs(); });

    QAction* exportAction = fileMenu->addAction(tr("Exportar PNG..."));
    connect(exportAction, &QAction::triggered, this, &MainWindow::exportPng);

    fileMenu->addSeparator();
    QAction* quitAction = fileMenu->addAction(tr("Sair"));
    quitAction->setShortcut(QKeySequence::Quit);
    connect(quitAction, &QAction::triggered, this, &QWidget::close);

    QMenu* editMenu = menuBar()->addMenu(tr("&Editar"));
    QAction* undoAction = undoStack_.createUndoAction(this, tr("Desfazer"));
    undoAction->setShortcut(QKeySequence::Undo);
    editMenu->addAction(undoAction);

    QAction* redoAction = undoStack_.createRedoAction(this, tr("Refazer"));
    redoAction->setShortcut(QKeySequence::Redo);
    editMenu->addAction(redoAction);
}

void MainWindow::createToolBar()
{
    QToolBar* toolBar = addToolBar(tr("Ferramentas"));
    toolBar->setMovable(false);
    toolBar->setFloatable(false);

    toolActionGroup_ = new QActionGroup(this);
    toolActionGroup_->setExclusive(true);

    brushAction_ = toolBar->addAction(tr("Pincel"));
    brushAction_->setCheckable(true);
    brushAction_->setChecked(true);
    toolActionGroup_->addAction(brushAction_);
    connect(brushAction_, &QAction::triggered, this, [this]() {
        canvas_->setTool(CanvasWidget::Tool::Brush);
        statusBar()->showMessage(tr("Ferramenta Pincel selecionada."));
    });

    eraserAction_ = toolBar->addAction(tr("Borracha"));
    eraserAction_->setCheckable(true);
    toolActionGroup_->addAction(eraserAction_);
    connect(eraserAction_, &QAction::triggered, this, [this]() {
        canvas_->setTool(CanvasWidget::Tool::Eraser);
        statusBar()->showMessage(tr("Ferramenta Borracha selecionada."));
    });

    toolBar->addSeparator();
    colorButton_ = new QPushButton(tr("Cor"), toolBar);
    colorButton_->setToolTip(tr("Escolher cor do pincel"));
    connect(colorButton_, &QPushButton::clicked, this, &MainWindow::chooseBrushColor);
    toolBar->addWidget(colorButton_);

    toolBar->addSeparator();
    toolBar->addWidget(new QLabel(tr("Tamanho"), toolBar));
    brushSizeSlider_ = new QSlider(Qt::Horizontal, toolBar);
    brushSizeSlider_->setRange(1, 120);
    brushSizeSlider_->setValue(8);
    brushSizeSlider_->setFixedWidth(130);
    brushSizeSlider_->setToolTip(tr("Tamanho do pincel"));
    connect(brushSizeSlider_, &QSlider::valueChanged,
            canvas_, &CanvasWidget::setBrushSize);
    toolBar->addWidget(brushSizeSlider_);

    toolBar->addWidget(new QLabel(tr("Opacidade"), toolBar));
    opacitySlider_ = new QSlider(Qt::Horizontal, toolBar);
    opacitySlider_->setRange(1, 100);
    opacitySlider_->setValue(100);
    opacitySlider_->setFixedWidth(110);
    opacitySlider_->setToolTip(tr("Opacidade da ferramenta"));
    connect(opacitySlider_, &QSlider::valueChanged, this, [this](int value) {
        canvas_->setBrushOpacity(static_cast<qreal>(value) / 100.0);
    });
    toolBar->addWidget(opacitySlider_);
}

void MainWindow::createLayersDock()
{
    auto* dock = new QDockWidget(tr("Camadas"), this);
    dock->setObjectName(QStringLiteral("LayersDock"));
    dock->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);

    auto* panel = new QWidget(dock);
    auto* layout = new QVBoxLayout(panel);
    layout->setContentsMargins(8, 8, 8, 8);

    layersList_ = new QListWidget(panel);
    layersList_->setSelectionMode(QAbstractItemView::SingleSelection);
    layout->addWidget(layersList_);

    auto* buttonsRow = new QWidget(panel);
    auto* buttonsLayout = new QHBoxLayout(buttonsRow);
    buttonsLayout->setContentsMargins(0, 0, 0, 0);

    auto* addButton = new QPushButton(tr("+ Camada"), buttonsRow);
    auto* removeButton = new QPushButton(tr("− Remover"), buttonsRow);
    buttonsLayout->addWidget(addButton);
    buttonsLayout->addWidget(removeButton);
    layout->addWidget(buttonsRow);

    connect(addButton, &QPushButton::clicked, this, [this]() {
        undoStack_.clear();
        canvas_->addLayer();
        statusBar()->showMessage(tr("Nova camada criada."));
    });
    connect(removeButton, &QPushButton::clicked, this, [this]() {
        if (canvas_->layers().size() <= 1) {
            statusBar()->showMessage(tr("O documento precisa manter ao menos uma camada."));
            return;
        }
        undoStack_.clear();
        canvas_->removeActiveLayer();
        statusBar()->showMessage(tr("Camada removida."));
    });

    connect(layersList_, &QListWidget::currentRowChanged,
            this, [this](int row) {
        const int count = static_cast<int>(canvas_->layers().size());
        const int index = count - 1 - row;
        if (row >= 0) {
            canvas_->setActiveLayer(index);
        }
    });
    connect(layersList_, &QListWidget::itemChanged,
            this, &MainWindow::handleLayerItemChanged);

    dock->setWidget(panel);
    addDockWidget(Qt::RightDockWidgetArea, dock);
}

void MainWindow::chooseBrushColor()
{
    const QColor chosen = QColorDialog::getColor(
        brushColor_, this, tr("Cor do pincel"), QColorDialog::ShowAlphaChannel);
    if (!chosen.isValid()) {
        return;
    }

    brushColor_ = chosen;
    canvas_->setBrushColor(chosen);
    updateColorButton();
}

void MainWindow::updateColorButton()
{
    if (colorButton_ == nullptr) {
        return;
    }

    const QString textColor = brushColor_.lightness() > 140
        ? QStringLiteral("#111111") : QStringLiteral("#ffffff");
    colorButton_->setStyleSheet(
        QStringLiteral("QPushButton { background-color: %1; color: %2; padding: 5px 12px; }")
            .arg(brushColor_.name(QColor::HexArgb), textColor));
}

void MainWindow::refreshLayers()
{
    if (layersList_ == nullptr || canvas_ == nullptr) {
        return;
    }

    const QSignalBlocker blocker(layersList_);
    layersList_->clear();

    const QVector<PaintLayer>& layers = canvas_->layers();
    const int count = static_cast<int>(layers.size());
    for (int index = count - 1; index >= 0; --index) {
        const PaintLayer& layer = layers[index];
        auto* item = new QListWidgetItem(layer.name, layersList_);
        item->setFlags(item->flags() | Qt::ItemIsUserCheckable | Qt::ItemIsSelectable);
        item->setCheckState(layer.visible ? Qt::Checked : Qt::Unchecked);
        item->setData(Qt::UserRole, index);
    }

    const int selectedRow = count - 1 - canvas_->activeLayerIndex();
    layersList_->setCurrentRow(selectedRow);
}

void MainWindow::handleLayerItemChanged(QListWidgetItem* item)
{
    if (item != nullptr) {
        const int layerIndex = item->data(Qt::UserRole).toInt();
        canvas_->setLayerVisible(layerIndex, item->checkState() == Qt::Checked);
    }
}

void MainWindow::handleStrokeCommitted(const QImage& before,
                                       const QImage& after,
                                       int layerIndex)
{
    undoStack_.push(new StrokeCommand(canvas_, layerIndex, before, after));
    markModified();
}

void MainWindow::markModified()
{
    modified_ = true;
    updateWindowTitle();
}

void MainWindow::updateWindowTitle()
{
    QString title = tr("ArisPaint");
    title += currentFile_.isEmpty()
        ? tr(" — Sem título")
        : QStringLiteral(" — ") + QFileInfo(currentFile_).fileName();
    if (modified_) {
        title += QStringLiteral(" *");
    }
    setWindowTitle(title);
}

void MainWindow::newDocument()
{
    bool accepted = false;
    const int width = QInputDialog::getInt(this, tr("Novo documento"),
                                           tr("Largura em pixels:"),
                                           1920, 1, 8192, 1, &accepted);
    if (!accepted) {
        return;
    }

    const int height = QInputDialog::getInt(this, tr("Novo documento"),
                                            tr("Altura em pixels:"),
                                            1080, 1, 8192, 1, &accepted);
    if (!accepted) {
        return;
    }

    if (static_cast<qint64>(width) * static_cast<qint64>(height) > 33554432) {
        QMessageBox::warning(this, tr("Documento muito grande"),
                             tr("O limite inicial é de 32 milhões de pixels."));
        return;
    }
    if (!confirmDiscardChanges()) {
        return;
    }

    undoStack_.clear();
    canvas_->newDocument(QSize(width, height));
    currentFile_.clear();
    modified_ = false;
    updateWindowTitle();
}

void MainWindow::openDocument()
{
    const QString path = QFileDialog::getOpenFileName(
        this, tr("Abrir projeto"), QString(), projectFilter());
    if (path.isEmpty() || !confirmDiscardChanges()) {
        return;
    }
    readProject(path);
}

bool MainWindow::saveDocument()
{
    return currentFile_.isEmpty() ? saveDocumentAs() : writeProject(currentFile_);
}

bool MainWindow::saveDocumentAs()
{
    QString path = QFileDialog::getSaveFileName(
        this, tr("Salvar projeto"), QStringLiteral("desenho.arispaint"),
        projectFilter());
    if (path.isEmpty()) {
        return false;
    }
    if (!path.endsWith(QStringLiteral(".arispaint"), Qt::CaseInsensitive)) {
        path += QStringLiteral(".arispaint");
    }
    return writeProject(path);
}

bool MainWindow::writeProject(const QString& path)
{
    const QVector<PaintLayer>& layers = canvas_->layers();
    if (layers.isEmpty()) {
        return false;
    }

    QJsonObject root;
    root.insert(QStringLiteral("format"), QStringLiteral("ArisPaint"));
    root.insert(QStringLiteral("version"), 1);
    root.insert(QStringLiteral("width"), layers.first().image.width());
    root.insert(QStringLiteral("height"), layers.first().image.height());
    root.insert(QStringLiteral("activeLayer"), canvas_->activeLayerIndex());

    QJsonArray layerArray;
    for (const PaintLayer& layer : layers) {
        QByteArray pngBytes;
        QBuffer buffer(&pngBytes);
        if (!buffer.open(QIODevice::WriteOnly) || !layer.image.save(&buffer, "PNG")) {
            QMessageBox::critical(this, tr("Erro ao salvar"),
                                  tr("Não foi possível codificar uma das camadas."));
            return false;
        }

        QJsonObject layerObject;
        layerObject.insert(QStringLiteral("name"), layer.name);
        layerObject.insert(QStringLiteral("visible"), layer.visible);
        layerObject.insert(QStringLiteral("opacity"), layer.opacity);
        layerObject.insert(QStringLiteral("imagePngBase64"),
                           QString::fromLatin1(pngBytes.toBase64()));
        layerArray.append(layerObject);
    }
    root.insert(QStringLiteral("layers"), layerArray);

    const QByteArray json = QJsonDocument(root).toJson(QJsonDocument::Indented);
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(json) != json.size()) {
        QMessageBox::critical(this, tr("Erro ao salvar"),
                              tr("Não foi possível gravar o arquivo do projeto."));
        return false;
    }

    currentFile_ = path;
    modified_ = false;
    undoStack_.clear();
    updateWindowTitle();
    statusBar()->showMessage(tr("Projeto salvo: %1").arg(path), 4000);
    return true;
}

bool MainWindow::readProject(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        QMessageBox::critical(this, tr("Erro ao abrir"),
                              tr("Não foi possível abrir o arquivo selecionado."));
        return false;
    }

    const QJsonDocument document = QJsonDocument::fromJson(file.readAll());
    if (!document.isObject()) {
        QMessageBox::critical(this, tr("Projeto inválido"),
                              tr("O arquivo não contém um projeto ArisPaint válido."));
        return false;
    }

    const QJsonObject root = document.object();
    if (root.value(QStringLiteral("format")).toString() != QStringLiteral("ArisPaint")
        || root.value(QStringLiteral("version")).toInt() != 1) {
        QMessageBox::warning(this, tr("Formato não suportado"),
                             tr("A versão deste projeto não é compatível com esta versão do ArisPaint."));
        return false;
    }

    const int width = root.value(QStringLiteral("width")).toInt();
    const int height = root.value(QStringLiteral("height")).toInt();
    const QJsonArray layerArray = root.value(QStringLiteral("layers")).toArray();

    if (width < 1 || height < 1 || width > 16384 || height > 16384
        || layerArray.isEmpty() || layerArray.size() > 64) {
        QMessageBox::warning(this, tr("Projeto inválido"),
                             tr("As dimensões ou a quantidade de camadas são inválidas."));
        return false;
    }

    const quint64 pixelCount = static_cast<quint64>(width) * static_cast<quint64>(height);
    const quint64 estimatedBytes = pixelCount * 4ULL
        * static_cast<quint64>(layerArray.size());
    if (estimatedBytes > 512ULL * 1024ULL * 1024ULL) {
        QMessageBox::warning(this, tr("Projeto muito grande"),
                             tr("O projeto excede o limite de memória de segurança de 512 MiB."));
        return false;
    }

    QVector<PaintLayer> layers;
    layers.reserve(layerArray.size());

    for (const QJsonValue& value : layerArray) {
        if (!value.isObject()) {
            QMessageBox::warning(this, tr("Projeto inválido"),
                                 tr("Uma das camadas possui dados inválidos."));
            return false;
        }

        const QJsonObject layerObject = value.toObject();
        const QByteArray encoded = layerObject.value(QStringLiteral("imagePngBase64"))
                                       .toString().toLatin1();
        const QByteArray pngBytes = QByteArray::fromBase64(encoded);

        QImage image;
        if (!image.loadFromData(pngBytes, "PNG") || image.size() != QSize(width, height)) {
            QMessageBox::warning(this, tr("Projeto inválido"),
                                 tr("Não foi possível ler uma das imagens de camada."));
            return false;
        }

        PaintLayer layer;
        layer.name = layerObject.value(QStringLiteral("name")).toString(tr("Camada"));
        layer.visible = layerObject.value(QStringLiteral("visible")).toBool(true);
        const double opacity = layerObject.value(QStringLiteral("opacity")).toDouble(1.0);
        layer.opacity = std::isfinite(opacity) ? std::clamp(opacity, 0.0, 1.0) : 1.0;
        layer.image = image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
        layers.push_back(std::move(layer));
    }

    const int activeLayer = root.value(QStringLiteral("activeLayer")).toInt(0);
    undoStack_.clear();
    canvas_->setLayers(layers, activeLayer);
    currentFile_ = path;
    modified_ = false;
    updateWindowTitle();
    statusBar()->showMessage(tr("Projeto aberto: %1").arg(path), 4000);
    return true;
}

void MainWindow::openImage()
{
    const QString path = QFileDialog::getOpenFileName(
        this, tr("Importar imagem"), QString(),
        tr("Imagens (*.png *.jpg *.jpeg *.bmp *.webp)"));
    if (path.isEmpty()) {
        return;
    }

    QImage image;
    if (!image.load(path)) {
        QMessageBox::critical(this, tr("Erro ao importar"),
                              tr("Não foi possível abrir a imagem selecionada."));
        return;
    }

    const quint64 pixels = static_cast<quint64>(image.width())
        * static_cast<quint64>(image.height());
    if (pixels > 33554432ULL) {
        QMessageBox::warning(this, tr("Imagem muito grande"),
                             tr("O limite inicial para importação é de 32 milhões de pixels."));
        return;
    }
    if (!confirmDiscardChanges()) {
        return;
    }

    undoStack_.clear();
    canvas_->loadImage(image);
    currentFile_.clear();
    modified_ = false;
    updateWindowTitle();
    statusBar()->showMessage(
        tr("Imagem importada. Salve como projeto para preservar as camadas."), 5000);
}

void MainWindow::exportPng()
{
    QString path = QFileDialog::getSaveFileName(
        this, tr("Exportar imagem"), QStringLiteral("ilustracao.png"),
        tr("Imagem PNG (*.png)"));
    if (path.isEmpty()) {
        return;
    }
    if (!path.endsWith(QStringLiteral(".png"), Qt::CaseInsensitive)) {
        path += QStringLiteral(".png");
    }

    if (!canvas_->compositeImage().save(path, "PNG")) {
        QMessageBox::critical(this, tr("Erro ao exportar"),
                              tr("Não foi possível exportar o PNG."));
        return;
    }
    statusBar()->showMessage(tr("Imagem exportada: %1").arg(path), 4000);
}

bool MainWindow::confirmDiscardChanges()
{
    if (!modified_) {
        return true;
    }

    const QMessageBox::StandardButton answer = QMessageBox::warning(
        this, tr("Alterações não salvas"),
        tr("O documento possui alterações não salvas. Deseja salvar antes de continuar?"),
        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel,
        QMessageBox::Save);

    if (answer == QMessageBox::Save) {
        return saveDocument();
    }
    return answer == QMessageBox::Discard;
}

void MainWindow::closeEvent(QCloseEvent* event)
{
    if (confirmDiscardChanges()) {
        event->accept();
    } else {
        event->ignore();
    }
}

} // namespace arispaint
