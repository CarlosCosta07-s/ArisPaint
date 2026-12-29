#include "ui/ReferencePanel.h"

#include "ui/Canvas.h"

#include <algorithm>

#include <QCheckBox>
#include <QComboBox>
#include <QApplication>
#include <QClipboard>
#include <QDoubleSpinBox>
#include <QCryptographicHash>
#include <QBuffer>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGridLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QImageReader>
#include <QInputDialog>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTransform>
#include <QUuid>
#include <QSet>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPixmap>
#include <QIcon>
#include <QAbstractItemView>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSlider>
#include <QSizePolicy>
#include <QVBoxLayout>

namespace {
constexpr int MaxReferenceImages = 8;
constexpr quint64 MaxReferencePixels = 32ULL * 1024ULL * 1024ULL;
constexpr int MaxLibraryImages = 64;
constexpr quint64 MaxLibraryPixels = 64ULL * 1024ULL * 1024ULL;
constexpr qint64 MaxLibraryIndexBytes = 1024LL * 1024LL;
constexpr qint64 MaxLibraryImageBytes = 96LL * 1024LL * 1024LL;
const QStringList LibraryCategories = {
    QStringLiteral("Geral"), QStringLiteral("Personagens"),
    QStringLiteral("Cenários"), QStringLiteral("Poses"),
    QStringLiteral("Texturas")
};
constexpr int MaxLibraryCategories = 32;
constexpr int MaxLibraryCategoryNameLength = 40;

bool isValidLibraryCategoryName(const QString &name)
{
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty() || trimmed.size() > MaxLibraryCategoryNameLength
        || trimmed.compare(QStringLiteral("Todas"), Qt::CaseInsensitive) == 0)
        return false;
    for (const QChar ch : trimmed) {
        if (ch.isNull() || ch.category() == QChar::Other_Control
            || ch.category() == QChar::Other_Format)
            return false;
    }
    return true;
}

QPushButton *makeButton(const QString &text, const QString &name, const QString &tip)
{
    auto *button = new QPushButton(text);
    button->setObjectName(name);
    button->setToolTip(tip);
    button->setFocusPolicy(Qt::NoFocus);
    button->setMinimumHeight(30);
    return button;
}
}

ReferencePanel::ReferencePanel(
    Canvas *canvas, QWidget *parent, const QString &libraryDirectory)
    : QDialog(parent, Qt::Tool), m_canvas(canvas)
{
    setObjectName(QStringLiteral("referencePanel"));
    setWindowTitle(tr("Imagens de referência"));
    setModal(false);
    setMinimumSize(360, 560);

    if (!libraryDirectory.trimmed().isEmpty()) {
        m_libraryDirectory = QDir(libraryDirectory).absolutePath();
    } else {
        QString appData = QStandardPaths::writableLocation(
            QStandardPaths::AppDataLocation);
        if (appData.isEmpty())
            appData = QDir::home().filePath(QStringLiteral(".arispaint"));
        m_libraryDirectory = QDir(appData).filePath(
            QStringLiteral("reference-library"));
    }
    loadLibraryCategories();

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(12, 12, 12, 12);
    root->setSpacing(10);

    m_thumb = new QLabel;
    m_thumb->setObjectName(QStringLiteral("referenceThumbnail"));
    m_thumb->setAlignment(Qt::AlignCenter);
    m_thumb->setMinimumSize(276, 200);
    m_thumb->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    m_thumb->setCursor(Qt::CrossCursor);
    m_thumb->installEventFilter(this);
    root->addWidget(m_thumb, 1);

    m_hint = new QLabel;
    m_hint->setObjectName(QStringLiteral("referenceHint"));
    m_hint->setWordWrap(true);
    m_hint->setAlignment(Qt::AlignCenter);
    root->addWidget(m_hint);

    // A última amostra permanece visível enquanto o usuário trabalha nas referências.
    auto *pickedColorRow = new QHBoxLayout;
    m_colorSwatch = new QLabel;
    m_colorSwatch->setObjectName(QStringLiteral("referencePickedColorSwatch"));
    m_colorSwatch->setFixedSize(30, 30);
    m_colorSwatch->setAlignment(Qt::AlignCenter);
    m_colorSwatch->setToolTip(tr("Amostra da última cor capturada"));
    auto *colorInfo = new QVBoxLayout;
    colorInfo->setContentsMargins(0, 0, 0, 0);
    colorInfo->setSpacing(2);
    m_colorHex = new QLabel;
    m_colorHex->setObjectName(QStringLiteral("referencePickedColorHex"));
    m_colorHex->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_colorRgb = new QLabel;
    m_colorRgb->setObjectName(QStringLiteral("referencePickedColorRgb"));
    m_colorRgb->setTextInteractionFlags(Qt::TextSelectableByMouse);
    colorInfo->addWidget(m_colorHex);
    colorInfo->addWidget(m_colorRgb);
    m_copyHexButton = makeButton(
        tr("HEX"), QStringLiteral("referenceCopyColorButton"),
        tr("Copiar o código hexadecimal da última cor capturada"));
    m_copyRgbButton = makeButton(
        tr("RGB"), QStringLiteral("referenceCopyRgbButton"),
        tr("Copiar os valores RGB da última cor capturada"));
    pickedColorRow->addWidget(m_colorSwatch);
    pickedColorRow->addLayout(colorInfo, 1);
    pickedColorRow->addWidget(m_copyHexButton);
    pickedColorRow->addWidget(m_copyRgbButton);
    root->addLayout(pickedColorRow);
    connect(m_copyHexButton, &QPushButton::clicked, this, [this] {
        if (m_lastPickedColor.isValid())
            QApplication::clipboard()->setText(m_lastPickedColor.name(QColor::HexRgb));
    });
    connect(m_copyRgbButton, &QPushButton::clicked, this, [this] {
        if (m_lastPickedColor.isValid()) {
            QApplication::clipboard()->setText(QStringLiteral("%1, %2, %3")
                .arg(m_lastPickedColor.red())
                .arg(m_lastPickedColor.green())
                .arg(m_lastPickedColor.blue()));
        }
    });
    setPickedColor(QColor());

    auto *sources = new QHBoxLayout;
    auto *open = makeButton(tr("Abrir…"), QStringLiteral("referenceOpenButton"),
                            tr("Adicionar uma imagem de referência do computador"));
    auto *paste = makeButton(tr("Colar"), QStringLiteral("referencePasteButton"),
                             tr("Adicionar a imagem da área de transferência"));
    auto *remove = makeButton(tr("Remover"), QStringLiteral("referenceRemoveButton"),
                              tr("Remover somente a referência selecionada"));
    sources->addWidget(open);
    sources->addWidget(paste);
    sources->addWidget(remove);
    root->addLayout(sources);
    connect(open, &QPushButton::clicked, this, &ReferencePanel::openRequested);
    connect(paste, &QPushButton::clicked, this, &ReferencePanel::pasteRequested);
    connect(remove, &QPushButton::clicked, this, &ReferencePanel::removeRequested);

    auto *libraryRow = new QHBoxLayout;
    m_saveLibraryButton = makeButton(
        tr("Salvar na biblioteca"), QStringLiteral("referenceSaveLibraryButton"),
        tr("Guardar uma cópia reutilizável desta referência entre sessões"));
    m_libraryButton = makeButton(
        tr("Biblioteca"), QStringLiteral("referenceLibraryButton"),
        tr("Abrir referências salvas neste computador"));
    libraryRow->addWidget(m_saveLibraryButton, 1);
    libraryRow->addWidget(m_libraryButton);
    root->addLayout(libraryRow);
    connect(m_saveLibraryButton, &QPushButton::clicked,
            this, &ReferencePanel::saveCurrentReferenceToLibrary);
    connect(m_libraryButton, &QPushButton::clicked,
            this, &ReferencePanel::showLibraryManager);

    auto *navigation = new QHBoxLayout;
    m_previous = makeButton(QStringLiteral("◀"), QStringLiteral("referencePreviousButton"),
                            tr("Mostrar a imagem de referência anterior"));
    m_next = makeButton(QStringLiteral("▶"), QStringLiteral("referenceNextButton"),
                        tr("Mostrar a próxima imagem de referência"));
    m_referenceCounter = new QLabel;
    m_referenceCounter->setObjectName(QStringLiteral("referenceCounter"));
    m_referenceCounter->setAlignment(Qt::AlignCenter);
    m_referenceCounter->setMinimumWidth(110);
    navigation->addWidget(m_previous);
    navigation->addWidget(m_referenceCounter, 1);
    navigation->addWidget(m_next);
    root->addLayout(navigation);
    connect(m_previous, &QPushButton::clicked, this,
            [this] { selectReference(m_activeReference - 1); });
    connect(m_next, &QPushButton::clicked, this,
            [this] { selectReference(m_activeReference + 1); });

    // Faixa visual para acessar qualquer referência aberta sem percorrer
    // sequencialmente os botões anterior/próxima.
    m_referenceList = new QListWidget;
    m_referenceList->setObjectName(QStringLiteral("referenceThumbnailStrip"));
    m_referenceList->setAccessibleName(tr("Referências abertas"));
    m_referenceList->setToolTip(
        tr("Selecione uma miniatura para alternar diretamente para aquela referência."));
    m_referenceList->setViewMode(QListView::IconMode);
    m_referenceList->setFlow(QListView::LeftToRight);
    m_referenceList->setWrapping(false);
    m_referenceList->setMovement(QListView::Static);
    m_referenceList->setResizeMode(QListView::Adjust);
    m_referenceList->setSelectionMode(QAbstractItemView::SingleSelection);
    m_referenceList->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    m_referenceList->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_referenceList->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_referenceList->setIconSize(QSize(58, 42));
    m_referenceList->setGridSize(QSize(84, 76));
    m_referenceList->setSpacing(3);
    m_referenceList->setMinimumHeight(82);
    m_referenceList->setMaximumHeight(88);
    root->addWidget(m_referenceList);
    connect(m_referenceList, &QListWidget::currentRowChanged,
            this, [this](int row) {
        if (row >= 0)
            selectReference(row);
    });

    auto *modeRow = new QHBoxLayout;
    m_modeButton = makeButton(tr("Ver tela"), QStringLiteral("referenceModeButton"),
                              tr("Alternar entre a referência e uma prévia da tela inteira"));
    m_resetButton = makeButton(tr("Restaurar posição"), QStringLiteral("referenceResetButton"),
                               tr("Restaurar escala, orientação e posição da referência selecionada"));
    modeRow->addWidget(m_modeButton);
    modeRow->addWidget(m_resetButton);
    root->addLayout(modeRow);
    connect(m_modeButton, &QPushButton::clicked, this, [this] {
        m_canvasMode = !m_canvasMode;
        refresh();
    });
    connect(m_resetButton, &QPushButton::clicked,
            this, &ReferencePanel::resetCurrentReference);

    m_controls = new QWidget;
    auto *grid = new QGridLayout(m_controls);
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setHorizontalSpacing(8);
    grid->setVerticalSpacing(8);
    m_visible = new QCheckBox(tr("Mostrar na tela"));
    m_visible->setObjectName(QStringLiteral("referenceVisibleCheck"));
    grid->addWidget(m_visible, 0, 0, 1, 3);

    auto slider = [&](int row, const QString &label, const QString &name,
                      int min, int max, QLabel **value) {
        grid->addWidget(new QLabel(label), row, 0);
        auto *control = new QSlider(Qt::Horizontal);
        control->setObjectName(name);
        control->setRange(min, max);
        grid->addWidget(control, row, 1);
        *value = new QLabel;
        (*value)->setMinimumWidth(40);
        (*value)->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        grid->addWidget(*value, row, 2);
        return control;
    };
    m_opacity = slider(1, tr("Opacidade"), QStringLiteral("referenceOpacitySlider"),
                       0, 100, &m_opacityValue);
    m_scale = slider(2, tr("Tamanho"), QStringLiteral("referenceScaleSlider"),
                     5, 800, &m_scaleValue);

    auto *tools = new QHBoxLayout;
    auto *move = makeButton(tr("Mover"), QStringLiteral("referenceMoveButton"),
                            tr("Ativar a ferramenta para arrastar a referência na tela (K)"));
    auto *center = makeButton(tr("Centralizar"), QStringLiteral("referenceCenterButton"),
                              tr("Centralizar a referência na tela"));
    auto *flip = makeButton(tr("Espelhar H"), QStringLiteral("referenceFlipButton"),
                            tr("Inverter a imagem na horizontal"));
    auto *flipVertical = makeButton(
        tr("Espelhar V"), QStringLiteral("referenceFlipVerticalButton"),
        tr("Inverter a imagem na vertical"));
    tools->addWidget(move);
    tools->addWidget(center);
    tools->addWidget(flip);
    tools->addWidget(flipVertical);
    grid->addLayout(tools, 3, 0, 1, 3);

    auto *rotationTools = new QHBoxLayout;
    auto *rotateLeft = makeButton(
        tr("Girar −90°"), QStringLiteral("referenceRotateLeftButton"),
        tr("Girar a referência 90 graus no sentido anti-horário"));
    auto *rotateRight = makeButton(
        tr("Girar +90°"), QStringLiteral("referenceRotateRightButton"),
        tr("Girar a referência 90 graus no sentido horário"));
    rotationTools->addWidget(rotateLeft);
    rotationTools->addWidget(rotateRight);
    grid->addLayout(rotationTools, 4, 0, 1, 3);

    auto *positionRow = new QHBoxLayout;
    positionRow->addWidget(new QLabel(tr("X:")));
    m_positionX = new QDoubleSpinBox;
    m_positionX->setObjectName(QStringLiteral("referencePositionXSpin"));
    m_positionX->setRange(-1000000.0, 1000000.0);
    m_positionX->setDecimals(1);
    m_positionX->setSingleStep(1.0);
    m_positionX->setSuffix(tr(" px"));
    m_positionX->setKeyboardTracking(false);
    m_positionX->setToolTip(tr("Coordenada horizontal do canto superior esquerdo da referência"));
    positionRow->addWidget(m_positionX, 1);
    positionRow->addWidget(new QLabel(tr("Y:")));
    m_positionY = new QDoubleSpinBox;
    m_positionY->setObjectName(QStringLiteral("referencePositionYSpin"));
    m_positionY->setRange(-1000000.0, 1000000.0);
    m_positionY->setDecimals(1);
    m_positionY->setSingleStep(1.0);
    m_positionY->setSuffix(tr(" px"));
    m_positionY->setKeyboardTracking(false);
    m_positionY->setToolTip(tr("Coordenada vertical do canto superior esquerdo da referência"));
    positionRow->addWidget(m_positionY, 1);
    grid->addLayout(positionRow, 5, 0, 1, 3);

    auto *numericScaleRow = new QHBoxLayout;
    numericScaleRow->addWidget(new QLabel(tr("Escala precisa")));
    m_scaleNumeric = new QDoubleSpinBox;
    m_scaleNumeric->setObjectName(QStringLiteral("referenceScaleSpin"));
    m_scaleNumeric->setRange(5.0, 800.0);
    m_scaleNumeric->setDecimals(1);
    m_scaleNumeric->setSingleStep(5.0);
    m_scaleNumeric->setSuffix(QStringLiteral("%"));
    m_scaleNumeric->setKeyboardTracking(false);
    m_scaleNumeric->setToolTip(tr("Escala da referência, de 5% a 800%"));
    numericScaleRow->addWidget(m_scaleNumeric, 1);
    grid->addLayout(numericScaleRow, 6, 0, 1, 3);

    auto *freeRotationRow = new QHBoxLayout;
    freeRotationRow->addWidget(new QLabel(tr("Rotação livre")));
    m_rotationAngle = new QDoubleSpinBox;
    m_rotationAngle->setObjectName(QStringLiteral("referenceRotationAngleSpin"));
    m_rotationAngle->setRange(-180.0, 180.0);
    m_rotationAngle->setDecimals(1);
    m_rotationAngle->setSingleStep(5.0);
    m_rotationAngle->setSuffix(QStringLiteral("°"));
    m_rotationAngle->setKeyboardTracking(false);
    m_rotationAngle->setToolTip(tr("Ângulo de rotação da referência, de −180° a 180°"));
    freeRotationRow->addWidget(m_rotationAngle, 1);
    auto *applyRotation = makeButton(
        tr("Aplicar"), QStringLiteral("referenceRotateAngleButton"),
        tr("Girar a referência pelo ângulo informado, preservando seu centro"));
    freeRotationRow->addWidget(applyRotation);
    grid->addLayout(freeRotationRow, 7, 0, 1, 3);

    connect(applyRotation, &QPushButton::clicked, this,
            [this] { rotateCurrentReference(m_rotationAngle->value()); });

    connect(rotateLeft, &QPushButton::clicked, this,
            [this] { rotateCurrentReference(-90); });
    connect(rotateRight, &QPushButton::clicked, this,
            [this] { rotateCurrentReference(90); });
    connect(m_canvas, &Canvas::referenceTransformChanged,
            this, &ReferencePanel::updateTransformControls);
    connect(m_canvas, &Canvas::referencePropertiesChanged, this, [this] {
        if (!m_applyingReference)
            captureCurrentReference();
    });
    connect(m_canvas, &Canvas::referenceOpacityChanged, this, [this] {
        const int value = qRound(m_canvas->referenceOpacity() * 100.0);
        if (m_opacity) {
            const QSignalBlocker blocker(m_opacity);
            m_opacity->setValue(value);
        }
        if (m_opacityValue)
            m_opacityValue->setText(QStringLiteral("%1%").arg(value));
        if (!m_applyingReference)
            captureCurrentReference();
    });
    connect(m_positionX, qOverload<double>(&QDoubleSpinBox::valueChanged),
            this, [this](double value) {
        m_canvas->setReferencePosition(QPointF(value, m_positionY->value()));
        captureCurrentReference();
    });
    connect(m_positionY, qOverload<double>(&QDoubleSpinBox::valueChanged),
            this, [this](double value) {
        m_canvas->setReferencePosition(QPointF(m_positionX->value(), value));
        captureCurrentReference();
    });
    connect(m_scaleNumeric, qOverload<double>(&QDoubleSpinBox::valueChanged),
            this, [this](double value) {
        m_canvas->setReferenceScale(value / 100.0);
        captureCurrentReference();
    });
    root->addWidget(m_controls);

    connect(m_visible, &QCheckBox::toggled, this, [this](bool on) {
        m_canvas->setReferenceVisible(on);
        captureCurrentReference();
        emit referenceStateChanged(m_canvas->hasReferenceImage(),
                                   m_canvas->referenceVisible());
    });
    connect(m_opacity, &QSlider::valueChanged, this, [this](int value) {
        m_canvas->setReferenceOpacity(value / 100.0);
        m_opacityValue->setText(QStringLiteral("%1%").arg(value));
        captureCurrentReference();
    });
    connect(m_scale, &QSlider::valueChanged, this, [this](int value) {
        m_canvas->setReferenceScale(value / 100.0);
        m_scaleValue->setText(QStringLiteral("%1%").arg(value));
        captureCurrentReference();
    });
    connect(move, &QPushButton::clicked, this,
            [this] { m_canvas->setTool(Canvas::Tool::Reference); });
    connect(center, &QPushButton::clicked, this, [this] {
        m_canvas->centerReferenceImage();
        captureCurrentReference();
    });
    connect(flip, &QPushButton::clicked, this, [this] {
        m_canvas->flipReferenceImage();
        captureCurrentReference();
        updatePreview();
    });
    connect(flipVertical, &QPushButton::clicked, this, [this] {
        m_canvas->flipReferenceImageVertically();
        captureCurrentReference();
        updatePreview();
    });

    if (m_canvas->document()) {
        const auto updateCanvasPreview = [this] {
            if (m_canvasMode && isVisible())
                updatePreview();
        };
        connect(m_canvas->document(), &Document::pixelsChanged, this,
                [updateCanvasPreview](const QRect &) { updateCanvasPreview(); });
        connect(m_canvas->document(), &Document::layersChanged, this,
                updateCanvasPreview);
        connect(m_canvas->document(), &Document::replaced, this,
                updateCanvasPreview);
        connect(m_canvas->document(), &Document::pagesChanged, this,
                updateCanvasPreview);
    }

    refresh();
}

bool ReferencePanel::addReferenceImage(
    const QImage &image, const QString &name, QString *error)
{
    if (image.isNull()) {
        if (error)
            *error = tr("A imagem selecionada está vazia ou não pôde ser lida.");
        return false;
    }

    adoptCurrentReference();
    captureCurrentReference();

    if (m_references.size() >= MaxReferenceImages) {
        if (error)
            *error = tr("O painel aceita até %1 imagens de referência por vez.")
                         .arg(MaxReferenceImages);
        return false;
    }

    quint64 totalPixels = static_cast<quint64>(image.width())
        * static_cast<quint64>(image.height());
    for (const ReferenceEntry &entry : m_references) {
        totalPixels += static_cast<quint64>(entry.image.width())
            * static_cast<quint64>(entry.image.height());
    }
    if (totalPixels > MaxReferencePixels) {
        if (error)
            *error = tr("O conjunto de referências excede o limite de memória. "
                        "Remova uma imagem ou use versões menores.");
        return false;
    }

    if (!m_canvas->setReferenceImage(image)) {
        if (error)
            *error = tr("A imagem deve ter no máximo 4096 × 4096 pixels e 16 milhões "
                        "de pixels no total.");
        return false;
    }

    ReferenceEntry entry;
    entry.name = name.trimmed();
    if (entry.name.isEmpty())
        entry.name = tr("Referência %1").arg(m_references.size() + 1);
    entry.originalImage = image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    entry.image = m_canvas->referenceImage();
    entry.position = m_canvas->referencePosition();
    entry.opacity = m_canvas->referenceOpacity();
    entry.scale = m_canvas->referenceScale();
    entry.visible = m_canvas->referenceVisible();
    m_references.append(entry);
    m_activeReference = m_references.size() - 1;
    m_canvasMode = false;
    refresh();
    return true;
}

bool ReferencePanel::removeCurrentReference()
{
    adoptCurrentReference();
    if (m_activeReference < 0 || m_activeReference >= m_references.size()) {
        if (m_canvas->hasReferenceImage())
            m_canvas->clearReferenceImage();
        refresh();
        return false;
    }

    captureCurrentReference();
    m_references.removeAt(m_activeReference);
    if (m_references.isEmpty()) {
        m_activeReference = -1;
        m_canvas->clearReferenceImage();
        m_canvasMode = false;
    } else {
        m_activeReference = qMin(m_activeReference, m_references.size() - 1);
        applyReference(m_activeReference);
    }
    refresh();
    return true;
}

void ReferencePanel::adoptCurrentReference()
{
    if (m_activeReference >= 0 || !m_references.isEmpty()
        || !m_canvas->hasReferenceImage()) {
        return;
    }

    ReferenceEntry entry;
    entry.name = tr("Referência atual");
    entry.originalImage = m_canvas->referenceImage();
    entry.image = entry.originalImage;
    entry.position = m_canvas->referencePosition();
    entry.opacity = m_canvas->referenceOpacity();
    entry.scale = m_canvas->referenceScale();
    entry.visible = m_canvas->referenceVisible();
    m_references.append(entry);
    m_activeReference = 0;
}

void ReferencePanel::captureCurrentReference()
{
    if (m_activeReference < 0 || m_activeReference >= m_references.size()
        || !m_canvas->hasReferenceImage()) {
        return;
    }

    ReferenceEntry &entry = m_references[m_activeReference];
    entry.image = m_canvas->referenceImage();
    entry.position = m_canvas->referencePosition();
    entry.opacity = m_canvas->referenceOpacity();
    entry.scale = m_canvas->referenceScale();
    entry.visible = m_canvas->referenceVisible();
}

bool ReferencePanel::applyReference(int index)
{
    if (index < 0 || index >= m_references.size())
        return false;

    const ReferenceEntry &entry = m_references.at(index);
    m_applyingReference = true;
    const bool loaded = m_canvas->setReferenceImage(entry.image);
    if (loaded) {
        m_canvas->setReferenceOpacity(entry.opacity);
        m_canvas->setReferenceScale(entry.scale);
        m_canvas->setReferencePosition(entry.position);
        m_canvas->setReferenceVisible(entry.visible);
    }
    m_applyingReference = false;
    return loaded;
}

void ReferencePanel::selectReference(int index)
{
    if (index < 0 || index >= m_references.size())
        return;

    if (index == m_activeReference) {
        if (m_canvasMode) {
            m_canvasMode = false;
            refresh();
        }
        return;
    }

    captureCurrentReference();
    if (!applyReference(index))
        return;
    m_activeReference = index;
    m_canvasMode = false;
    refresh();
}

void ReferencePanel::resetCurrentReference()
{
    if (m_activeReference < 0 || m_activeReference >= m_references.size())
        return;

    const qreal opacity = m_canvas->referenceOpacity();
    const bool visible = m_canvas->referenceVisible();
    const QImage original = m_references.at(m_activeReference).originalImage;
    if (!m_canvas->setReferenceImage(original))
        return;
    m_canvas->setReferenceScale(1.0);
    m_canvas->setReferenceOpacity(opacity);
    m_canvas->setReferenceVisible(visible);
    m_canvas->centerReferenceImage();
    captureCurrentReference();
    refresh();
}

void ReferencePanel::rotateCurrentReference(qreal degrees)
{
    if (m_activeReference < 0 || m_activeReference >= m_references.size()
        || degrees < -360.0 || degrees > 360.0 || qFuzzyIsNull(degrees)
        || !m_canvas->hasReferenceImage()) {
        return;
    }

    const QRectF previousBounds = m_canvas->referenceBounds();
    const QPointF previousCenter = previousBounds.center();
    const qreal previousScale = m_canvas->referenceScale();
    const qreal previousOpacity = m_canvas->referenceOpacity();
    const bool previousVisibility = m_canvas->referenceVisible();

    QTransform rotation;
    rotation.rotate(degrees);
    const QImage rotated = m_canvas->referenceImage().transformed(
        rotation, Qt::SmoothTransformation);
    if (rotated.isNull()) {
        m_hint->setText(tr("Não foi possível girar a imagem de referência."));
        return;
    }

    if (!m_canvas->setReferenceImage(rotated)) {
        m_hint->setText(tr("A imagem girada excede os limites permitidos."));
        return;
    }

    m_canvas->setReferenceScale(previousScale);
    m_canvas->setReferenceOpacity(previousOpacity);
    m_canvas->setReferenceVisible(previousVisibility);
    const QSizeF scaledSize(rotated.width() * previousScale,
                            rotated.height() * previousScale);
    m_canvas->setReferencePosition(previousCenter
        - QPointF(scaledSize.width() / 2.0, scaledSize.height() / 2.0));

    captureCurrentReference();
    refresh();
}

void ReferencePanel::refresh()
{
    adoptCurrentReference();
    captureCurrentReference();

    const bool has = m_canvas->hasReferenceImage()
        && m_activeReference >= 0 && m_activeReference < m_references.size();
    m_saveLibraryButton->setEnabled(has && !m_canvasMode);
    m_libraryButton->setText(tr("Biblioteca (%1)").arg(libraryCount()));
    m_saveLibraryButton->setToolTip(has
        ? tr("Salvar a referência selecionada na biblioteca deste computador")
        : tr("Adicione uma referência para poder salvá-la na biblioteca"));
    m_controls->setEnabled(has && !m_canvasMode);
    if (auto *remove = findChild<QPushButton *>(QStringLiteral("referenceRemoveButton")))
        remove->setEnabled(has);
    m_previous->setEnabled(m_activeReference > 0);
    m_next->setEnabled(m_activeReference >= 0
                       && m_activeReference + 1 < m_references.size());

    {
        const QSignalBlocker referenceListBlocker(m_referenceList);
        m_referenceList->clear();
        for (int i = 0; i < m_references.size(); ++i) {
            const ReferenceEntry &reference = m_references.at(i);
            const QImage thumbnail = reference.image.scaled(
                QSize(58, 42), Qt::KeepAspectRatio, Qt::SmoothTransformation);
            auto *item = new QListWidgetItem(
                thumbnail.isNull() ? QIcon() : QIcon(QPixmap::fromImage(thumbnail)),
                reference.name, m_referenceList);
            item->setTextAlignment(Qt::AlignHCenter);
            item->setData(Qt::UserRole, i);
            item->setToolTip(tr("%1\n%2 × %3 pixels")
                .arg(reference.name)
                .arg(reference.image.width())
                .arg(reference.image.height()));
        }
        m_referenceList->setCurrentRow(
            m_activeReference >= 0 && m_activeReference < m_references.size()
                ? m_activeReference : -1);
        m_referenceList->setEnabled(!m_references.isEmpty());
    }

    m_modeButton->setEnabled(has);
    m_resetButton->setEnabled(has && !m_canvasMode);
    m_modeButton->setText(m_canvasMode ? tr("Ver referência") : tr("Ver tela"));

    {
        const QSignalBlocker visibleBlocker(m_visible);
        const QSignalBlocker opacityBlocker(m_opacity);
        m_visible->setChecked(has && m_canvas->referenceVisible());
        m_opacity->setValue(qRound(m_canvas->referenceOpacity() * 100));
        m_opacityValue->setText(QStringLiteral("%1%").arg(m_opacity->value()));
    }
    updateTransformControls();

    if (has) {
        const QString name = m_references.at(m_activeReference).name;
        m_referenceCounter->setText(tr("%1 / %2 · %3")
            .arg(m_activeReference + 1)
            .arg(m_references.size())
            .arg(name));
    } else {
        m_referenceCounter->setText(tr("Nenhuma referência"));
    }
    updatePreview();
    emit referenceStateChanged(has, has && m_canvas->referenceVisible());
}

void ReferencePanel::updatePreview()
{
    m_displayImage = m_canvasMode
        ? m_canvas->artworkPreview() : m_canvas->referenceImage();

    m_thumb->setProperty("referencePreviewSource",
                         m_canvasMode ? QStringLiteral("canvas")
                                      : QStringLiteral("reference"));
    setProperty("referenceCanvasMode", m_canvasMode);

    if (m_displayImage.isNull()) {
        m_thumb->setPixmap(QPixmap());
        m_thumb->setText(m_canvasMode
            ? tr("A tela ainda não possui uma imagem para pré-visualizar.")
            : tr("Nenhuma referência.\nAbra ou cole uma imagem."));
        m_hint->setText(QString());
        return;
    }

    m_thumb->setText(QString());
    m_thumb->setPixmap(QPixmap::fromImage(m_displayImage.scaled(
        m_thumb->size() - QSize(4, 4), Qt::KeepAspectRatio, Qt::SmoothTransformation)));
    m_hint->setText(m_canvasMode
        ? tr("Prévia da tela inteira. Clique na imagem para capturar uma cor.")
        : tr("Passe para outra referência pelos botões ou clique na imagem para capturar uma cor."));
}

int ReferencePanel::libraryCount() const
{
    return readLibraryIndex().size();
}

QString ReferencePanel::libraryImagePath(const QString &id) const
{
    static const QRegularExpression uuidPattern(
        QStringLiteral("^[0-9a-fA-F]{8}-[0-9a-fA-F]{4}-[1-5][0-9a-fA-F]{3}-"
                       "[89aAbB][0-9a-fA-F]{3}-[0-9a-fA-F]{12}$"));
    if (!uuidPattern.match(id).hasMatch() || QUuid::fromString(id).isNull())
        return QString();
    return QDir(m_libraryDirectory).filePath(id + QStringLiteral(".png"));
}

QVector<ReferencePanel::LibraryEntry> ReferencePanel::readLibraryIndex(
    QString *error) const
{
    QVector<LibraryEntry> entries;
    const QString indexPath = QDir(m_libraryDirectory).filePath(
        QStringLiteral("library.json"));
    QFile indexFile(indexPath);
    if (!indexFile.exists())
        return entries;
    if (indexFile.size() <= 0 || indexFile.size() > MaxLibraryIndexBytes) {
        if (error)
            *error = tr("O índice da biblioteca de referências está inválido ou excede o limite.");
        return {};
    }
    if (!indexFile.open(QIODevice::ReadOnly)) {
        if (error)
            *error = tr("Não foi possível ler a biblioteca de referências: %1")
                         .arg(indexFile.errorString());
        return {};
    }

    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(
        indexFile.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        if (error)
            *error = tr("O índice da biblioteca não contém dados JSON válidos.");
        return {};
    }

    const QJsonObject root = document.object();
    const int indexVersion = root.value(QStringLiteral("version")).toInt(-1);
    if (indexVersion < 1 || indexVersion > 3
        || !root.value(QStringLiteral("items")).isArray()
        || (indexVersion >= 3
            && !root.value(QStringLiteral("categories")).isArray())) {
        if (error)
            *error = tr("A versão do índice da biblioteca não é compatível.");
        return {};
    }

    const QJsonArray items = root.value(QStringLiteral("items")).toArray();
    if (items.size() > MaxLibraryImages) {
        if (error)
            *error = tr("A biblioteca ultrapassa a quantidade máxima de imagens.");
        return {};
    }

    QSet<QString> knownIds;
    quint64 totalPixels = 0;
    static const QRegularExpression hashPattern(QStringLiteral("^[0-9a-f]{64}$"));
    for (const QJsonValue &value : items) {
        if (!value.isObject())
            continue;
        const QJsonObject object = value.toObject();
        LibraryEntry entry;
        entry.id = object.value(QStringLiteral("id")).toString();
        entry.name = object.value(QStringLiteral("name")).toString().trimmed();
        entry.sha256 = object.value(QStringLiteral("sha256")).toString();
        entry.category = indexVersion >= 2
            ? object.value(QStringLiteral("category")).toString()
            : QStringLiteral("Geral");
        if (!m_libraryCategories.contains(entry.category))
            entry.category = QStringLiteral("Geral");
        entry.width = object.value(QStringLiteral("width")).toInt(-1);
        entry.height = object.value(QStringLiteral("height")).toInt(-1);

        const QString imagePath = libraryImagePath(entry.id);
        if (imagePath.isEmpty() || knownIds.contains(entry.id)
            || entry.name.isEmpty() || entry.name.size() > 120
            || !hashPattern.match(entry.sha256).hasMatch()
            || entry.width <= 0 || entry.height <= 0
            || entry.width > 4096 || entry.height > 4096) {
            continue;
        }
        const quint64 pixels = static_cast<quint64>(entry.width)
            * static_cast<quint64>(entry.height);
        if (pixels > 16777216ULL || totalPixels + pixels > MaxLibraryPixels)
            continue;

        const QFileInfo imageInfo(imagePath);
        if (!imageInfo.isFile() || imageInfo.size() <= 0
            || imageInfo.size() > MaxLibraryImageBytes) {
            continue;
        }

        knownIds.insert(entry.id);
        totalPixels += pixels;
        entries.append(entry);
    }
    return entries;
}

void ReferencePanel::loadLibraryCategories()
{
    m_libraryCategories = LibraryCategories;
    QFile indexFile(QDir(m_libraryDirectory).filePath(
        QStringLiteral("library.json")));
    if (!indexFile.exists() || indexFile.size() <= 0
        || indexFile.size() > MaxLibraryIndexBytes
        || !indexFile.open(QIODevice::ReadOnly))
        return;

    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(
        indexFile.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject())
        return;

    const QJsonObject root = document.object();
    if (root.value(QStringLiteral("version")).toInt(-1) != 3
        || !root.value(QStringLiteral("categories")).isArray())
        return;

    const QJsonArray categories = root.value(QStringLiteral("categories")).toArray();
    if (categories.size() > MaxLibraryCategories)
        return;

    QStringList loaded = {QStringLiteral("Geral")};
    for (const QJsonValue &value : categories) {
        if (!value.isString())
            continue;
        const QString category = value.toString().trimmed();
        if (!isValidLibraryCategoryName(category)
            || category.compare(QStringLiteral("Geral"), Qt::CaseInsensitive) == 0)
            continue;
        const bool duplicate = std::any_of(loaded.cbegin(), loaded.cend(),
            [&category](const QString &existing) {
                return existing.compare(category, Qt::CaseInsensitive) == 0;
            });
        if (!duplicate && loaded.size() < MaxLibraryCategories)
            loaded.append(category);
    }
    m_libraryCategories = loaded;
}

void ReferencePanel::updateLibraryCategoryActions()
{
    if (!m_libraryCategoryManagement)
        return;
    const QString category = m_libraryCategoryManagement
        ? m_libraryCategoryManagement->currentData().toString() : QString();
    const bool customCategory = !category.isEmpty()
        && category != QStringLiteral("Geral");
    if (m_libraryCategoryRenameButton)
        m_libraryCategoryRenameButton->setEnabled(customCategory);
    if (m_libraryCategoryDeleteButton)
        m_libraryCategoryDeleteButton->setEnabled(customCategory);
}

void ReferencePanel::refreshLibraryCategoryControls()
{
    if (!m_libraryCategoryFilter || !m_libraryCategoryEditor)
        return;

    const QString previousFilter = m_libraryCategoryFilter->currentData().toString();
    const QString previousEditor = m_libraryCategoryEditor->currentData().toString();
    const QString previousManagement = m_libraryCategoryManagement
        ? m_libraryCategoryManagement->currentData().toString() : QString();
    const QSignalBlocker filterBlocker(m_libraryCategoryFilter);
    const QSignalBlocker editorBlocker(m_libraryCategoryEditor);
    const QSignalBlocker managementBlocker(m_libraryCategoryManagement);

    m_libraryCategoryFilter->clear();
    m_libraryCategoryFilter->addItem(tr("Todas"), QString());
    for (const QString &category : m_libraryCategories)
        m_libraryCategoryFilter->addItem(category, category);

    m_libraryCategoryEditor->clear();
    for (const QString &category : m_libraryCategories)
        m_libraryCategoryEditor->addItem(category, category);
    if (m_libraryCategoryManagement) {
        m_libraryCategoryManagement->clear();
        for (const QString &category : m_libraryCategories)
            m_libraryCategoryManagement->addItem(category, category);
    }

    const int filterIndex = m_libraryCategoryFilter->findData(previousFilter);
    m_libraryCategoryFilter->setCurrentIndex(filterIndex >= 0 ? filterIndex : 0);
    const int editorIndex = m_libraryCategoryEditor->findData(previousEditor);
    const int generalIndex = m_libraryCategoryEditor->findData(QStringLiteral("Geral"));
    m_libraryCategoryEditor->setCurrentIndex(
        editorIndex >= 0 ? editorIndex : qMax(0, generalIndex));
    if (m_libraryCategoryManagement) {
        const int managementIndex =
            m_libraryCategoryManagement->findData(previousManagement);
        m_libraryCategoryManagement->setCurrentIndex(
            managementIndex >= 0 ? managementIndex
                                 : qMax(0, m_libraryCategoryManagement->findData(
                                       QStringLiteral("Geral"))));
    }
    updateLibraryCategoryActions();
}

bool ReferencePanel::writeLibraryIndex(
    const QVector<LibraryEntry> &entries, QString *error) const
{
    if (entries.size() > MaxLibraryImages) {
        if (error)
            *error = tr("A biblioteca aceita até %1 imagens.").arg(MaxLibraryImages);
        return false;
    }
    QSet<QString> normalizedCategories;
    bool hasGeneralCategory = false;
    for (const QString &category : m_libraryCategories) {
        const QString normalized = category.toCaseFolded();
        if (!isValidLibraryCategoryName(category)
            || normalizedCategories.contains(normalized)) {
            if (error)
                *error = tr("A lista de categorias da biblioteca está inválida.");
            return false;
        }
        normalizedCategories.insert(normalized);
        hasGeneralCategory = hasGeneralCategory
            || category == QStringLiteral("Geral");
    }
    if (m_libraryCategories.isEmpty()
        || m_libraryCategories.size() > MaxLibraryCategories
        || !hasGeneralCategory) {
        if (error)
            *error = tr("A lista de categorias da biblioteca está inválida.");
        return false;
    }

    QJsonArray items;
    for (const LibraryEntry &entry : entries) {
        QJsonObject object;
        object.insert(QStringLiteral("id"), entry.id);
        object.insert(QStringLiteral("name"), entry.name);
        object.insert(QStringLiteral("sha256"), entry.sha256);
        object.insert(QStringLiteral("category"), m_libraryCategories.contains(entry.category)
            ? entry.category : QStringLiteral("Geral"));
        object.insert(QStringLiteral("width"), entry.width);
        object.insert(QStringLiteral("height"), entry.height);
        items.append(object);
    }

    QJsonArray categories;
    for (const QString &category : m_libraryCategories) {
        if (isValidLibraryCategoryName(category))
            categories.append(category);
    }

    QJsonObject root;
    root.insert(QStringLiteral("version"), 3);
    root.insert(QStringLiteral("categories"), categories);
    root.insert(QStringLiteral("items"), items);
    const QByteArray data = QJsonDocument(root).toJson(QJsonDocument::Indented);
    if (data.size() > MaxLibraryIndexBytes) {
        if (error)
            *error = tr("O índice da biblioteca excede o limite permitido.");
        return false;
    }

    if (!QDir().mkpath(m_libraryDirectory)) {
        if (error)
            *error = tr("Não foi possível criar a pasta da biblioteca de referências.");
        return false;
    }
    QSaveFile file(QDir(m_libraryDirectory).filePath(
        QStringLiteral("library.json")));
    if (!file.open(QIODevice::WriteOnly)
        || file.write(data) != data.size() || !file.commit()) {
        if (error)
            *error = tr("Não foi possível salvar o índice da biblioteca: %1")
                         .arg(file.errorString());
        return false;
    }
    return true;
}

void ReferencePanel::saveCurrentReferenceToLibrary()
{
    captureCurrentReference();
    if (m_activeReference < 0 || m_activeReference >= m_references.size()) {
        m_hint->setText(tr("Adicione uma imagem antes de salvá-la na biblioteca."));
        return;
    }

    const ReferenceEntry &reference = m_references.at(m_activeReference);
    if (reference.image.isNull()) {
        m_hint->setText(tr("A referência selecionada não contém uma imagem válida."));
        return;
    }

    QString error;
    QVector<LibraryEntry> entries = readLibraryIndex(&error);
    if (!error.isEmpty()) {
        m_hint->setText(error);
        return;
    }

    const QImage image = reference.image.convertToFormat(QImage::Format_ARGB32);
    QByteArray encoded;
    QBuffer buffer(&encoded);
    if (!buffer.open(QIODevice::WriteOnly) || !image.save(&buffer, "PNG")
        || encoded.isEmpty() || encoded.size() > MaxLibraryImageBytes) {
        m_hint->setText(tr("Não foi possível preparar a imagem para a biblioteca."));
        return;
    }
    const QString hash = QString::fromLatin1(
        QCryptographicHash::hash(encoded, QCryptographicHash::Sha256).toHex());

    for (const LibraryEntry &entry : entries) {
        if (entry.sha256 == hash) {
            m_hint->setText(tr("Esta imagem já está salva na biblioteca como “%1”.")
                                .arg(entry.name));
            return;
        }
    }

    if (entries.size() >= MaxLibraryImages) {
        m_hint->setText(tr("A biblioteca está cheia. Remova uma imagem antes de salvar outra."));
        return;
    }
    quint64 usedPixels = 0;
    for (const LibraryEntry &entry : entries) {
        usedPixels += static_cast<quint64>(entry.width)
            * static_cast<quint64>(entry.height);
    }
    const quint64 newPixels = static_cast<quint64>(image.width())
        * static_cast<quint64>(image.height());
    if (usedPixels + newPixels > MaxLibraryPixels) {
        m_hint->setText(tr("A biblioteca atingiu o limite de pixels. Remova imagens ou use versões menores."));
        return;
    }

    LibraryEntry entry;
    entry.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    entry.name = reference.name.left(120);
    if (entry.name.isEmpty())
        entry.name = tr("Referência salva");
    entry.sha256 = hash;
    entry.category = QStringLiteral("Geral");
    entry.width = image.width();
    entry.height = image.height();

    if (!QDir().mkpath(m_libraryDirectory)) {
        m_hint->setText(tr("Não foi possível criar a pasta da biblioteca."));
        return;
    }
    QSaveFile imageFile(libraryImagePath(entry.id));
    if (!imageFile.open(QIODevice::WriteOnly)
        || imageFile.write(encoded) != encoded.size() || !imageFile.commit()) {
        m_hint->setText(tr("Não foi possível gravar a imagem: %1")
                            .arg(imageFile.errorString()));
        return;
    }

    entries.append(entry);
    if (!writeLibraryIndex(entries, &error)) {
        QFile::remove(libraryImagePath(entry.id));
        m_hint->setText(error);
        return;
    }

    m_libraryButton->setText(tr("Biblioteca (%1)").arg(entries.size()));
    m_hint->setText(tr("“%1” foi salva na biblioteca deste computador.")
                        .arg(entry.name));
    refreshLibraryManager();
}

bool ReferencePanel::loadLibraryReference(const QString &id, QString *error)
{
    const QVector<LibraryEntry> entries = readLibraryIndex(error);
    if (error && !error->isEmpty())
        return false;
    const auto it = std::find_if(entries.cbegin(), entries.cend(),
        [&id](const LibraryEntry &entry) { return entry.id == id; });
    if (it == entries.cend()) {
        if (error)
            *error = tr("A imagem selecionada não está mais na biblioteca.");
        return false;
    }

    const QString imagePath = libraryImagePath(it->id);
    QFile file(imagePath);
    if (!file.open(QIODevice::ReadOnly) || file.size() <= 0
        || file.size() > MaxLibraryImageBytes) {
        if (error)
            *error = tr("Não foi possível abrir o arquivo da referência salva.");
        return false;
    }
    const QByteArray encoded = file.readAll();
    const QString hash = QString::fromLatin1(
        QCryptographicHash::hash(encoded, QCryptographicHash::Sha256).toHex());
    if (hash != it->sha256) {
        if (error)
            *error = tr("A referência salva foi alterada ou está corrompida. A imagem não foi carregada.");
        return false;
    }

    QImageReader reader(imagePath);
    reader.setAutoTransform(false);
    const QSize sourceSize = reader.size();
    if (!sourceSize.isValid() || sourceSize.width() != it->width
        || sourceSize.height() != it->height
        || sourceSize.width() > 4096 || sourceSize.height() > 4096
        || static_cast<quint64>(sourceSize.width())
            * static_cast<quint64>(sourceSize.height()) > 16777216ULL) {
        if (error)
            *error = tr("O tamanho real do arquivo não corresponde aos dados da biblioteca.");
        return false;
    }

    const QImage image = reader.read();
    if (image.isNull() || image.width() != it->width
        || image.height() != it->height) {
        if (error)
            *error = tr("Não foi possível decodificar a referência salva.");
        return false;
    }
    return addReferenceImage(image, it->name, error);
}

bool ReferencePanel::deleteLibraryReference(const QString &id, QString *error)
{
    QVector<LibraryEntry> entries = readLibraryIndex(error);
    if (error && !error->isEmpty())
        return false;
    const auto it = std::find_if(entries.begin(), entries.end(),
        [&id](const LibraryEntry &entry) { return entry.id == id; });
    if (it == entries.end()) {
        if (error)
            *error = tr("A imagem selecionada não está mais na biblioteca.");
        return false;
    }

    const QString imagePath = libraryImagePath(it->id);
    entries.erase(it);
    if (!writeLibraryIndex(entries, error))
        return false;
    QFile::remove(imagePath);
    m_libraryButton->setText(tr("Biblioteca (%1)").arg(entries.size()));
    refreshLibraryManager();
    return true;
}

void ReferencePanel::showLibraryManager()
{
    if (!m_libraryDialog) {
        m_libraryDialog = new QDialog(this, Qt::Window);
        m_libraryDialog->setObjectName(QStringLiteral("referenceLibraryDialog"));
        m_libraryDialog->setWindowTitle(tr("Biblioteca de referências"));
        m_libraryDialog->setModal(false);
        m_libraryDialog->resize(640, 500);

        auto *layout = new QVBoxLayout(m_libraryDialog);
        auto *heading = new QLabel(tr("Suas imagens de referência salvas"));
        heading->setObjectName(QStringLiteral("referenceLibraryHeading"));
        layout->addWidget(heading);

        auto *selectionHint = new QLabel(
            tr("Selecione uma ou mais imagens. Use Ctrl ou Shift + clique para escolher várias."),
            m_libraryDialog);
        selectionHint->setObjectName(QStringLiteral("referenceLibrarySelectionHint"));
        selectionHint->setWordWrap(true);
        layout->addWidget(selectionHint);

        m_librarySearch = new QLineEdit(m_libraryDialog);
        m_librarySearch->setObjectName(QStringLiteral("referenceLibrarySearch"));
        m_librarySearch->setPlaceholderText(
            tr("Buscar por nome, categoria ou resolução (ex.: 1920x1080)..."));
        layout->addWidget(m_librarySearch);

        auto *filterRow = new QHBoxLayout;
        filterRow->addWidget(new QLabel(tr("Categoria:")));
        m_libraryCategoryFilter = new QComboBox(m_libraryDialog);
        m_libraryCategoryFilter->setObjectName(
            QStringLiteral("referenceLibraryCategoryFilter"));
        m_libraryCategoryFilter->addItem(tr("Todas"), QString());
        for (const QString &category : m_libraryCategories)
            m_libraryCategoryFilter->addItem(category, category);
        filterRow->addWidget(m_libraryCategoryFilter, 1);
        layout->addLayout(filterRow);

        auto *sortRow = new QHBoxLayout;
        sortRow->addWidget(new QLabel(tr("Ordenar por:")));
        m_librarySort = new QComboBox(m_libraryDialog);
        m_librarySort->setObjectName(QStringLiteral("referenceLibrarySort"));
        m_librarySort->addItem(tr("Nome (A–Z)"), 0);
        m_librarySort->addItem(tr("Nome (Z–A)"), 1);
        m_librarySort->addItem(tr("Maior resolução"), 2);
        m_librarySort->addItem(tr("Menor resolução"), 3);
        sortRow->addWidget(m_librarySort, 1);
        layout->addLayout(sortRow);

        m_libraryList = new QListWidget(m_libraryDialog);
        m_libraryList->setObjectName(QStringLiteral("referenceLibraryList"));
        m_libraryList->setViewMode(QListView::IconMode);
        m_libraryList->setMovement(QListView::Static);
        m_libraryList->setResizeMode(QListView::Adjust);
        m_libraryList->setWrapping(true);
        m_libraryList->setWordWrap(true);
        m_libraryList->setSelectionMode(QAbstractItemView::ExtendedSelection);
        m_libraryList->setIconSize(QSize(112, 78));
        m_libraryList->setGridSize(QSize(156, 126));
        layout->addWidget(m_libraryList, 1);

        auto *categoryRow = new QHBoxLayout;
        categoryRow->addWidget(new QLabel(tr("Organizar em:")));
        m_libraryCategoryEditor = new QComboBox(m_libraryDialog);
        m_libraryCategoryEditor->setObjectName(
            QStringLiteral("referenceLibraryCategoryEditor"));
        for (const QString &category : m_libraryCategories)
            m_libraryCategoryEditor->addItem(category, category);
        categoryRow->addWidget(m_libraryCategoryEditor, 1);
        m_libraryCategoryApplyButton = makeButton(
            tr("Aplicar às selecionadas"),
            QStringLiteral("referenceLibraryApplyCategoryButton"),
            tr("Atribuir a categoria escolhida a todas as imagens selecionadas"));
        categoryRow->addWidget(m_libraryCategoryApplyButton);
        layout->addLayout(categoryRow);

        auto *categoryManagementRow = new QHBoxLayout;
        categoryManagementRow->addWidget(new QLabel(tr("Gerenciar categorias:")));
        m_libraryCategoryManagement = new QComboBox(m_libraryDialog);
        m_libraryCategoryManagement->setObjectName(
            QStringLiteral("referenceLibraryCategoryManagement"));
        for (const QString &category : m_libraryCategories)
            m_libraryCategoryManagement->addItem(category, category);
        categoryManagementRow->addWidget(m_libraryCategoryManagement, 1);
        layout->addLayout(categoryManagementRow);

        auto *categoryActions = new QHBoxLayout;
        m_libraryCategoryAddButton = makeButton(
            tr("Nova categoria"), QStringLiteral("referenceLibraryAddCategoryButton"),
            tr("Criar uma categoria personalizada"));
        m_libraryCategoryRenameButton = makeButton(
            tr("Renomear"), QStringLiteral("referenceLibraryRenameCategoryButton"),
            tr("Renomear a categoria selecionada; Geral é reservada"));
        m_libraryCategoryDeleteButton = makeButton(
            tr("Excluir"), QStringLiteral("referenceLibraryDeleteCategoryButton"),
            tr("Excluir a categoria e mover suas imagens para Geral"));
        categoryActions->addWidget(m_libraryCategoryAddButton);
        categoryActions->addWidget(m_libraryCategoryRenameButton);
        categoryActions->addWidget(m_libraryCategoryDeleteButton);
        layout->addLayout(categoryActions);

        auto *actions = new QHBoxLayout;
        m_libraryLoadButton = makeButton(
            tr("Adicionar ao painel"), QStringLiteral("referenceLibraryLoadButton"),
            tr("Adicionar todas as imagens selecionadas às referências abertas, respeitando os limites do painel"));
        m_libraryRenameButton = makeButton(
            tr("Renomear"), QStringLiteral("referenceLibraryRenameButton"),
            tr("Alterar o nome da referência selecionada"));
        m_libraryDeleteButton = makeButton(
            tr("Excluir"), QStringLiteral("referenceLibraryDeleteButton"),
            tr("Excluir definitivamente a imagem salva da biblioteca"));
        auto *closeButton = makeButton(
            tr("Fechar"), QStringLiteral("referenceLibraryCloseButton"),
            tr("Fechar a biblioteca"));
        actions->addWidget(m_libraryLoadButton);
        actions->addWidget(m_libraryRenameButton);
        actions->addWidget(m_libraryDeleteButton);
        actions->addStretch(1);
        actions->addWidget(closeButton);
        layout->addLayout(actions);

        connect(closeButton, &QPushButton::clicked,
                m_libraryDialog, &QDialog::hide);
        connect(m_librarySearch, &QLineEdit::textChanged,
                this, [this] { refreshLibraryManager(); });
        connect(m_libraryCategoryFilter,
                qOverload<int>(&QComboBox::currentIndexChanged),
                this, [this] { refreshLibraryManager(); });
        connect(m_librarySort, qOverload<int>(&QComboBox::currentIndexChanged),
                this, [this] { refreshLibraryManager(); });
        connect(m_libraryList, &QListWidget::itemSelectionChanged,
                this, &ReferencePanel::updateLibrarySelectionActions);
        connect(m_libraryCategoryEditor,
                qOverload<int>(&QComboBox::currentIndexChanged),
                this, [this] { updateLibraryCategory(); });
        connect(m_libraryCategoryApplyButton, &QPushButton::clicked,
                this, &ReferencePanel::applyLibraryCategoryToSelection);
        connect(m_libraryCategoryManagement,
                qOverload<int>(&QComboBox::currentIndexChanged),
                this, [this] { updateLibraryCategoryActions(); });
        connect(m_libraryCategoryAddButton, &QPushButton::clicked,
                this, &ReferencePanel::createLibraryCategory);
        connect(m_libraryCategoryRenameButton, &QPushButton::clicked,
                this, &ReferencePanel::renameLibraryCategory);
        connect(m_libraryCategoryDeleteButton, &QPushButton::clicked,
                this, &ReferencePanel::deleteLibraryCategory);
        connect(m_libraryLoadButton, &QPushButton::clicked,
                this, &ReferencePanel::loadSelectedLibraryReference);
        connect(m_libraryRenameButton, &QPushButton::clicked,
                this, &ReferencePanel::renameSelectedLibraryReference);
        connect(m_libraryDeleteButton, &QPushButton::clicked,
                this, &ReferencePanel::deleteSelectedLibraryReference);
    }

    refreshLibraryCategoryControls();
    refreshLibraryManager();
    m_libraryDialog->show();
    m_libraryDialog->raise();
    m_libraryDialog->activateWindow();
}

void ReferencePanel::refreshLibraryManager()
{
    if (!m_libraryList || !m_libraryDialog)
        return;

    refreshLibraryCategoryControls();
    QStringList selectedIds;
    for (QListWidgetItem *selected : m_libraryList->selectedItems()) {
        const QString id = selected->data(Qt::UserRole).toString();
        if (!id.isEmpty() && !selectedIds.contains(id))
            selectedIds.append(id);
    }

    QString error;
    QVector<LibraryEntry> entries = readLibraryIndex(&error);
    m_libraryList->clear();

    if (!error.isEmpty()) {
        auto *item = new QListWidgetItem(tr("Erro ao ler a biblioteca"));
        item->setToolTip(error);
        item->setFlags(Qt::NoItemFlags);
        m_libraryList->addItem(item);
        m_libraryLoadButton->setEnabled(false);
        m_libraryLoadButton->setText(tr("Adicionar ao painel"));
        m_libraryRenameButton->setEnabled(false);
        m_libraryDeleteButton->setEnabled(false);
        m_libraryDeleteButton->setText(tr("Excluir"));
        m_libraryCategoryEditor->setEnabled(false);
        m_libraryCategoryApplyButton->setEnabled(false);
        m_libraryCategoryManagement->setEnabled(false);
        m_libraryCategoryAddButton->setEnabled(false);
        m_libraryCategoryRenameButton->setEnabled(false);
        m_libraryCategoryDeleteButton->setEnabled(false);
        m_libraryDialog->setWindowTitle(tr("Biblioteca de referências"));
        return;
    }

    const QString search = m_librarySearch->text().trimmed();
    const QString categoryFilter = m_libraryCategoryFilter->currentData().toString();
    const int sortMode = m_librarySort ? m_librarySort->currentData().toInt() : 0;
    std::stable_sort(entries.begin(), entries.end(),
        [sortMode](const LibraryEntry &a, const LibraryEntry &b) {
            const int nameOrder = QString::compare(
                a.name, b.name, Qt::CaseInsensitive);
            const quint64 pixelsA = static_cast<quint64>(a.width)
                * static_cast<quint64>(a.height);
            const quint64 pixelsB = static_cast<quint64>(b.width)
                * static_cast<quint64>(b.height);
            switch (sortMode) {
            case 1:
                if (nameOrder != 0)
                    return nameOrder > 0;
                break;
            case 2:
                if (pixelsA != pixelsB)
                    return pixelsA > pixelsB;
                break;
            case 3:
                if (pixelsA != pixelsB)
                    return pixelsA < pixelsB;
                break;
            default:
                if (nameOrder != 0)
                    return nameOrder < 0;
                break;
            }
            if (nameOrder != 0)
                return nameOrder < 0;
            return a.id < b.id;
        });
    int visibleEntries = 0;
    for (const LibraryEntry &entry : entries) {
        const QString dimensions = QStringLiteral("%1x%2")
            .arg(entry.width).arg(entry.height);
        const QString searchableText = entry.name + QLatin1Char(' ')
            + entry.category + QLatin1Char(' ') + dimensions + QLatin1Char(' ')
            + QString::number(static_cast<quint64>(entry.width)
                              * static_cast<quint64>(entry.height));
        if (!search.isEmpty()
            && !searchableText.contains(search, Qt::CaseInsensitive))
            continue;
        if (!categoryFilter.isEmpty() && entry.category != categoryFilter)
            continue;

        ++visibleEntries;
        QImage thumbnail;
        QFile imageFile(libraryImagePath(entry.id));
        if (imageFile.open(QIODevice::ReadOnly)
            && imageFile.size() > 0 && imageFile.size() <= MaxLibraryImageBytes) {
            const QByteArray encoded = imageFile.readAll();
            const QString digest = QString::fromLatin1(
                QCryptographicHash::hash(encoded, QCryptographicHash::Sha256).toHex());
            if (digest == entry.sha256) {
                QBuffer buffer;
                buffer.setData(encoded);
                if (buffer.open(QIODevice::ReadOnly)) {
                    QImageReader reader(&buffer);
                    reader.setAutoTransform(false);
                    const QSize sourceSize = reader.size();
                    if (sourceSize.isValid()
                        && sourceSize.width() == entry.width
                        && sourceSize.height() == entry.height
                        && static_cast<quint64>(sourceSize.width())
                            * static_cast<quint64>(sourceSize.height()) <= 16777216ULL) {
                        reader.setScaledSize(sourceSize.scaled(
                            QSize(224, 156), Qt::KeepAspectRatio));
                        thumbnail = reader.read();
                    }
                }
            }
        }

        const QString label = entry.name + QStringLiteral("\n[")
            + entry.category + QStringLiteral("] · ")
            + dimensions;
        auto *item = new QListWidgetItem(
            thumbnail.isNull() ? QIcon() : QIcon(QPixmap::fromImage(thumbnail)),
            label);
        item->setTextAlignment(Qt::AlignHCenter);
        item->setData(Qt::UserRole, entry.id);
        item->setData(Qt::UserRole + 1, entry.category);
        item->setToolTip(tr("%1 × %2 pixels").arg(entry.width).arg(entry.height));
        if (thumbnail.isNull())
            item->setToolTip(tr("A prévia não pôde ser carregada. A integridade será verificada novamente ao adicionar."));
        m_libraryList->addItem(item);
        if (selectedIds.contains(entry.id))
            item->setSelected(true);
    }

    if (m_libraryList->count() > 0 && m_libraryList->selectedItems().isEmpty()) {
        m_libraryList->setCurrentRow(0);
        if (m_libraryList->currentItem())
            m_libraryList->currentItem()->setSelected(true);
    }

    if (m_libraryList->count() == 0) {
        auto *empty = new QListWidgetItem(search.isEmpty()
            ? tr("Nenhuma imagem salva nesta categoria")
            : tr("Nenhuma referência corresponde à busca"));
        empty->setFlags(Qt::NoItemFlags);
        m_libraryList->addItem(empty);
    }

    updateLibrarySelectionActions();
    m_libraryCategoryManagement->setEnabled(true);
    updateLibraryCategoryActions();
    m_libraryCategoryAddButton->setEnabled(true);
    m_libraryDialog->setWindowTitle(tr("Biblioteca de referências (%1/%2)")
        .arg(visibleEntries)
        .arg(entries.size()));
}

void ReferencePanel::updateLibrarySelectionActions()
{
    if (!m_libraryList || !m_libraryLoadButton || !m_libraryCategoryEditor)
        return;

    const QList<QListWidgetItem *> selected = m_libraryList->selectedItems();
    const bool hasSelection = !selected.isEmpty();
    const bool singleSelection = selected.size() == 1;
    const bool multipleSelection = selected.size() > 1;

    m_libraryLoadButton->setEnabled(hasSelection);
    m_libraryLoadButton->setText(multipleSelection
        ? tr("Adicionar %1 ao painel").arg(selected.size())
        : tr("Adicionar ao painel"));
    m_libraryRenameButton->setEnabled(singleSelection);
    m_libraryDeleteButton->setEnabled(hasSelection);
    m_libraryDeleteButton->setText(multipleSelection
        ? tr("Excluir %1").arg(selected.size()) : tr("Excluir"));
    m_libraryCategoryEditor->setEnabled(hasSelection);
    m_libraryCategoryApplyButton->setEnabled(multipleSelection);

    if (hasSelection) {
        QString commonCategory = selected.first()->data(Qt::UserRole + 1).toString();
        const bool mixedCategories = std::any_of(
            selected.cbegin() + 1, selected.cend(),
            [&commonCategory](const QListWidgetItem *item) {
                return item->data(Qt::UserRole + 1).toString() != commonCategory;
            });
        const QSignalBlocker blocker(m_libraryCategoryEditor);
        int targetIndex = -1;
        if (mixedCategories) {
            const QString mixedValue = QStringLiteral("__mixed_categories__");
            targetIndex = m_libraryCategoryEditor->findData(mixedValue);
            if (targetIndex < 0) {
                m_libraryCategoryEditor->addItem(
                    tr("Categorias variadas — escolha uma"), mixedValue);
                targetIndex = m_libraryCategoryEditor->count() - 1;
            }
        } else {
            targetIndex = m_libraryCategoryEditor->findData(commonCategory);
            const int mixedIndex = m_libraryCategoryEditor->findData(
                QStringLiteral("__mixed_categories__"));
            if (mixedIndex >= 0)
                m_libraryCategoryEditor->removeItem(mixedIndex);
        }
        m_libraryCategoryEditor->setCurrentIndex(qMax(0, targetIndex));
    } else {
        const QSignalBlocker blocker(m_libraryCategoryEditor);
        const int mixedIndex = m_libraryCategoryEditor->findData(
            QStringLiteral("__mixed_categories__"));
        if (mixedIndex >= 0)
            m_libraryCategoryEditor->removeItem(mixedIndex);
    }
}

void ReferencePanel::applyLibraryCategoryToSelection()
{
    if (!m_libraryList)
        return;
    QStringList selectedIds;
    for (const QListWidgetItem *item : m_libraryList->selectedItems()) {
        const QString id = item->data(Qt::UserRole).toString();
        if (!id.isEmpty() && !selectedIds.contains(id))
            selectedIds.append(id);
    }
    if (selectedIds.size() < 2)
        return;

    const QString category = m_libraryCategoryEditor->currentData().toString();
    if (category == QStringLiteral("__mixed_categories__")
        || !m_libraryCategories.contains(category)) {
        m_hint->setText(tr("Escolha uma categoria válida antes de aplicar às imagens."));
        return;
    }

    QString error;
    QVector<LibraryEntry> entries = readLibraryIndex(&error);
    if (!error.isEmpty()) {
        m_hint->setText(error);
        return;
    }

    int updated = 0;
    QSet<QString> ids;
    for (const QString &id : selectedIds)
        ids.insert(id);
    for (LibraryEntry &entry : entries) {
        if (ids.contains(entry.id) && entry.category != category) {
            entry.category = category;
            ++updated;
        }
    }
    if (updated == 0) {
        m_hint->setText(tr("As imagens selecionadas já pertencem a essa categoria."));
        return;
    }
    if (!writeLibraryIndex(entries, &error)) {
        m_hint->setText(error);
        return;
    }

    m_hint->setText(tr("%1 imagem(ns) movida(s) para “%2”.")
                        .arg(updated).arg(category));
    refreshLibraryManager();
}

void ReferencePanel::updateLibraryCategory()
{
    if (!m_libraryList || m_libraryList->selectedItems().size() != 1)
        return;
    const QListWidgetItem *selected = m_libraryList->selectedItems().first();
    const QString id = selected->data(Qt::UserRole).toString();
    const QString category = m_libraryCategoryEditor->currentData().toString();
    if (id.isEmpty() || !m_libraryCategories.contains(category))
        return;

    QString error;
    QVector<LibraryEntry> entries = readLibraryIndex(&error);
    if (!error.isEmpty()) {
        m_hint->setText(error);
        return;
    }
    auto it = std::find_if(entries.begin(), entries.end(),
        [&id](const LibraryEntry &entry) { return entry.id == id; });
    if (it == entries.end() || it->category == category)
        return;
    it->category = category;
    if (!writeLibraryIndex(entries, &error)) {
        m_hint->setText(error);
        return;
    }
    m_hint->setText(tr("Categoria da referência atualizada."));
    refreshLibraryManager();
}

void ReferencePanel::createLibraryCategory()
{
    if (m_libraryCategories.size() >= MaxLibraryCategories) {
        m_hint->setText(tr("A biblioteca aceita até %1 categorias.")
                            .arg(MaxLibraryCategories));
        return;
    }

    bool accepted = false;
    const QString name = QInputDialog::getText(
        m_libraryDialog, tr("Nova categoria"),
        tr("Nome da categoria (até %1 caracteres):")
            .arg(MaxLibraryCategoryNameLength),
        QLineEdit::Normal, QString(), &accepted).trimmed();
    if (!accepted)
        return;
    if (!isValidLibraryCategoryName(name)) {
        m_hint->setText(tr("Use um nome de 1 a %1 caracteres; “Todas” é reservado.")
                            .arg(MaxLibraryCategoryNameLength));
        return;
    }
    const bool duplicate = std::any_of(
        m_libraryCategories.cbegin(), m_libraryCategories.cend(),
        [&name](const QString &existing) {
            return existing.compare(name, Qt::CaseInsensitive) == 0;
        });
    if (duplicate) {
        m_hint->setText(tr("Já existe uma categoria com esse nome."));
        return;
    }

    QString error;
    const QVector<LibraryEntry> entries = readLibraryIndex(&error);
    if (!error.isEmpty()) {
        m_hint->setText(error);
        return;
    }
    m_libraryCategories.append(name);
    if (!writeLibraryIndex(entries, &error)) {
        m_libraryCategories.removeLast();
        m_hint->setText(error);
        return;
    }
    refreshLibraryManager();
    const int newIndex = m_libraryCategoryManagement->findData(name);
    if (newIndex >= 0)
        m_libraryCategoryManagement->setCurrentIndex(newIndex);
    m_hint->setText(tr("Categoria “%1” criada.").arg(name));
}

void ReferencePanel::renameLibraryCategory()
{
    if (!m_libraryCategoryManagement)
        return;
    const QString previous = m_libraryCategoryManagement
        ? m_libraryCategoryManagement->currentData().toString() : QString();
    if (previous.isEmpty() || previous == QStringLiteral("Geral"))
        return;

    bool accepted = false;
    const QString name = QInputDialog::getText(
        m_libraryDialog, tr("Renomear categoria"),
        tr("Novo nome da categoria:"), QLineEdit::Normal,
        previous, &accepted).trimmed();
    if (!accepted || name == previous)
        return;
    if (!isValidLibraryCategoryName(name)) {
        m_hint->setText(tr("Use um nome de 1 a %1 caracteres; “Todas” é reservado.")
                            .arg(MaxLibraryCategoryNameLength));
        return;
    }
    const bool duplicate = std::any_of(
        m_libraryCategories.cbegin(), m_libraryCategories.cend(),
        [&name, &previous](const QString &existing) {
            return existing != previous
                && existing.compare(name, Qt::CaseInsensitive) == 0;
        });
    if (duplicate) {
        m_hint->setText(tr("Já existe uma categoria com esse nome."));
        return;
    }

    QString error;
    QVector<LibraryEntry> entries = readLibraryIndex(&error);
    if (!error.isEmpty()) {
        m_hint->setText(error);
        return;
    }
    const int categoryIndex = m_libraryCategories.indexOf(previous);
    if (categoryIndex < 0)
        return;
    for (LibraryEntry &entry : entries)
        if (entry.category == previous)
            entry.category = name;

    m_libraryCategories[categoryIndex] = name;
    if (!writeLibraryIndex(entries, &error)) {
        m_libraryCategories[categoryIndex] = previous;
        m_hint->setText(error);
        return;
    }

    refreshLibraryManager();
    const int newIndex = m_libraryCategoryManagement->findData(name);
    if (newIndex >= 0)
        m_libraryCategoryManagement->setCurrentIndex(newIndex);
    updateLibraryCategoryActions();
    m_hint->setText(tr("Categoria renomeada para “%1”.").arg(name));
}

void ReferencePanel::deleteLibraryCategory()
{
    if (!m_libraryCategoryManagement)
        return;
    const QString category = m_libraryCategoryManagement
        ? m_libraryCategoryManagement->currentData().toString() : QString();
    if (category.isEmpty() || category == QStringLiteral("Geral"))
        return;

    QString error;
    QVector<LibraryEntry> entries = readLibraryIndex(&error);
    if (!error.isEmpty()) {
        m_hint->setText(error);
        return;
    }

    int affected = 0;
    for (LibraryEntry &entry : entries) {
        if (entry.category == category) {
            entry.category = QStringLiteral("Geral");
            ++affected;
        }
    }

    const QString question = affected == 0
        ? tr("Excluir a categoria “%1”?").arg(category)
        : tr("Excluir a categoria “%1”? %2 imagem(ns) será(ão) movida(s) para Geral; os arquivos serão preservados.")
              .arg(category).arg(affected);
    if (QMessageBox::question(
            m_libraryDialog, tr("Excluir categoria"), question,
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
        != QMessageBox::Yes)
        return;

    const int categoryIndex = m_libraryCategories.indexOf(category);
    if (categoryIndex < 0)
        return;
    m_libraryCategories.removeAt(categoryIndex);
    if (!writeLibraryIndex(entries, &error)) {
        m_libraryCategories.insert(categoryIndex, category);
        m_hint->setText(error);
        return;
    }

    refreshLibraryManager();
    const int generalIndex = m_libraryCategoryManagement->findData(
        QStringLiteral("Geral"));
    if (generalIndex >= 0)
        m_libraryCategoryManagement->setCurrentIndex(generalIndex);
    m_hint->setText(tr("Categoria excluída. As imagens foram preservadas em Geral."));
}

void ReferencePanel::renameSelectedLibraryReference()
{
    if (!m_libraryList || m_libraryList->selectedItems().size() != 1)
        return;

    const QListWidgetItem *selected = m_libraryList->selectedItems().first();
    const QString id = selected->data(Qt::UserRole).toString();
    if (id.isEmpty())
        return;

    const QString previousName = selected->text().section(
        QLatin1Char('\n'), 0, 0);
    bool accepted = false;
    const QString name = QInputDialog::getText(
        m_libraryDialog, tr("Renomear referência"),
        tr("Nome da imagem:"), QLineEdit::Normal, previousName, &accepted).trimmed();
    if (!accepted)
        return;
    if (name.isEmpty() || name.size() > 120) {
        m_hint->setText(tr("O nome deve conter entre 1 e 120 caracteres."));
        return;
    }

    QString error;
    QVector<LibraryEntry> entries = readLibraryIndex(&error);
    if (!error.isEmpty()) {
        m_hint->setText(error);
        return;
    }
    auto it = std::find_if(entries.begin(), entries.end(),
        [&id](const LibraryEntry &entry) { return entry.id == id; });
    if (it == entries.end()) {
        m_hint->setText(tr("A referência selecionada não está mais na biblioteca."));
        refreshLibraryManager();
        return;
    }
    if (it->name == name)
        return;

    it->name = name;
    if (!writeLibraryIndex(entries, &error)) {
        m_hint->setText(error);
        return;
    }

    m_hint->setText(tr("Referência renomeada."));
    refreshLibraryManager();
}

void ReferencePanel::loadSelectedLibraryReference()
{
    if (!m_libraryList)
        return;

    QStringList ids;
    for (int row = 0; row < m_libraryList->count(); ++row) {
        const QListWidgetItem *item = m_libraryList->item(row);
        if (!item->isSelected())
            continue;
        const QString id = item->data(Qt::UserRole).toString();
        if (!id.isEmpty())
            ids.append(id);
    }
    if (ids.isEmpty())
        return;

    int loaded = 0;
    QStringList failed;
    QString firstError;
    for (const QString &id : ids) {
        if (m_references.size() >= MaxReferenceImages) {
            firstError = tr("O painel aceita até %1 imagens de referência por vez.")
                .arg(MaxReferenceImages);
            break;
        }

        QString error;
        if (!loadLibraryReference(id, &error)) {
            if (firstError.isEmpty())
                firstError = error;
            failed.append(id);
            continue;
        }
        ++loaded;
    }

    if (loaded > 0) {
        const QString status = failed.isEmpty() && loaded == ids.size()
            ? tr("%1 referência(s) adicionada(s) ao painel.").arg(loaded)
            : tr("%1 referência(s) adicionada(s); %2 não puderam ser carregadas. %3")
                  .arg(loaded).arg(ids.size() - loaded).arg(firstError);
        refresh();
        m_hint->setText(status);
        refreshLibraryManager();
        return;
    }

    m_hint->setText(firstError.isEmpty()
        ? tr("Nenhuma referência pôde ser adicionada.")
        : firstError);
    refreshLibraryManager();
}

void ReferencePanel::deleteSelectedLibraryReference()
{
    if (!m_libraryList)
        return;

    QStringList selectedIds;
    for (const QListWidgetItem *item : m_libraryList->selectedItems()) {
        const QString id = item->data(Qt::UserRole).toString();
        if (!id.isEmpty() && !selectedIds.contains(id))
            selectedIds.append(id);
    }
    if (selectedIds.isEmpty())
        return;

    const bool multiple = selectedIds.size() > 1;
    const QString title = multiple
        ? tr("Excluir referências salvas") : tr("Excluir referência salva");
    const QString question = multiple
        ? tr("Excluir %1 imagens selecionadas da biblioteca? Os arquivos já abertos no painel não serão removidos.")
              .arg(selectedIds.size())
        : tr("Excluir esta imagem da biblioteca? A cópia já aberta no painel não será removida.");
    if (QMessageBox::question(
            m_libraryDialog, title, question,
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
        != QMessageBox::Yes)
        return;

    QString error;
    QVector<LibraryEntry> entries = readLibraryIndex(&error);
    if (!error.isEmpty()) {
        m_hint->setText(error);
        return;
    }

    QSet<QString> ids(selectedIds.cbegin(), selectedIds.cend());
    QStringList imagePaths;
    QVector<LibraryEntry> remaining;
    remaining.reserve(entries.size());
    int removed = 0;
    for (const LibraryEntry &entry : entries) {
        if (ids.contains(entry.id)) {
            imagePaths.append(libraryImagePath(entry.id));
            ++removed;
        } else {
            remaining.append(entry);
        }
    }
    if (removed == 0) {
        m_hint->setText(tr("As imagens selecionadas não estão mais na biblioteca."));
        refreshLibraryManager();
        return;
    }
    if (!writeLibraryIndex(remaining, &error)) {
        m_hint->setText(error);
        return;
    }

    // Primeiro publica o índice sem as entradas; só depois remove os PNGs.
    for (const QString &path : imagePaths)
        QFile::remove(path);
    m_libraryButton->setText(tr("Biblioteca (%1)").arg(remaining.size()));
    m_hint->setText(multiple
        ? tr("%1 imagens foram removidas da biblioteca.").arg(removed)
        : tr("Referência removida da biblioteca."));
    refreshLibraryManager();
}

void ReferencePanel::showEvent(QShowEvent *event)
{
    QDialog::showEvent(event);
    refresh();
}

void ReferencePanel::setPickedColor(const QColor &color)
{
    m_lastPickedColor = color;
    const bool valid = color.isValid();
    if (m_colorSwatch) {
        m_colorSwatch->setStyleSheet(valid
            ? QStringLiteral("background-color: %1; border: 1px solid palette(mid);")
                  .arg(color.name(QColor::HexRgb))
            : QStringLiteral("background-color: palette(base); border: 1px solid palette(mid);"));
        m_colorSwatch->setAccessibleName(valid
            ? tr("Cor capturada %1").arg(color.name(QColor::HexRgb))
            : tr("Nenhuma cor capturada"));
    }
    if (m_colorHex)
        m_colorHex->setText(valid ? color.name(QColor::HexRgb) : tr("Nenhuma cor"));
    if (m_colorRgb) {
        m_colorRgb->setText(valid
            ? tr("RGB: %1, %2, %3").arg(color.red()).arg(color.green()).arg(color.blue())
            : tr("RGB: —"));
    }
    if (m_copyHexButton)
        m_copyHexButton->setEnabled(valid);
    if (m_copyRgbButton)
        m_copyRgbButton->setEnabled(valid);
}

void ReferencePanel::updateTransformControls()
{
    if (!m_canvas || !m_positionX || !m_positionY || !m_scaleNumeric || !m_scale)
        return;

    const QPointF position = m_canvas->referencePosition();
    const QSignalBlocker xBlocker(m_positionX);
    const QSignalBlocker yBlocker(m_positionY);
    const QSignalBlocker numericScaleBlocker(m_scaleNumeric);
    const QSignalBlocker sliderBlocker(m_scale);
    m_positionX->setValue(position.x());
    m_positionY->setValue(position.y());
    const qreal scalePercent = m_canvas->referenceScale() * 100.0;
    m_scaleNumeric->setValue(scalePercent);
    m_scale->setValue(qRound(scalePercent));
    m_scaleValue->setText(QStringLiteral("%1%").arg(m_scale->value()));
}

QColor ReferencePanel::colorAt(const QPoint &point) const
{
    const QPixmap pixmap = m_thumb->pixmap();
    if (pixmap.isNull() || m_displayImage.isNull())
        return QColor();

    const qreal deviceRatio = pixmap.devicePixelRatio();
    const QPoint origin((m_thumb->width() - pixmap.width() / deviceRatio) / 2,
                        (m_thumb->height() - pixmap.height() / deviceRatio) / 2);
    const QSizeF shown(pixmap.width() / deviceRatio, pixmap.height() / deviceRatio);
    const QPointF local = QPointF(point - origin);
    if (local.x() < 0 || local.y() < 0
        || local.x() >= shown.width() || local.y() >= shown.height()) {
        return QColor();
    }

    const int x = qBound(0, int(local.x() / shown.width() * m_displayImage.width()),
                         m_displayImage.width() - 1);
    const int y = qBound(0, int(local.y() / shown.height() * m_displayImage.height()),
                         m_displayImage.height() - 1);
    const QColor color = m_displayImage.pixelColor(x, y);
    return color.alpha() == 0
        ? QColor()
        : QColor(color.red(), color.green(), color.blue());
}

bool ReferencePanel::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_thumb && (event->type() == QEvent::MouseButtonPress
                               || event->type() == QEvent::MouseMove)) {
        auto *mouse = static_cast<QMouseEvent *>(event);
        if (mouse->buttons() & Qt::LeftButton) {
            const QColor color = colorAt(mouse->position().toPoint());
            if (color.isValid()) {
                setPickedColor(color);
                emit colorPicked(color);
            }
            return true;
        }
    }
    return QDialog::eventFilter(watched, event);
}
