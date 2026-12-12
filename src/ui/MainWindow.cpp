#include "ui/MainWindow.h"

#include "core/FileIO.h"
#include "ui/ColorPicker.h"
#include "ui/LayerPanel.h"

#include <QActionGroup>
#include <QApplication>
#include <QCheckBox>
#include <QCloseEvent>
#include <QColorDialog>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDockWidget>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontComboBox>
#include <QInputDialog>
#include <QIcon>
#include <QImageReader>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMenuBar>
#include <QMessageBox>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QSlider>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QStatusBar>
#include <QToolBar>
#include <QTextEdit>
#include <QVBoxLayout>

#include <cmath>

namespace {
QIcon brushPresetIcon(const BrushPreset &preset)
{
    QImage preview(32, 32, QImage::Format_ARGB32_Premultiplied);
    preview.fill(Qt::transparent);

    QPainter painter(&preview);
    painter.setRenderHint(QPainter::Antialiasing, preset.settings.antialias);
    painter.translate(16.0, 16.0);
    painter.rotate(preset.settings.tipRotation);
    painter.setOpacity(qBound(qreal(0.15), preset.settings.opacity, qreal(1.0)));
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(40, 40, 40));

    if (!preset.settings.customTip.isNull()) {
        const QImage tinted = tintBrushTipImage(preset.settings.customTip,
                                                QColor(40, 40, 40));
        const QImage fitted = tinted.scaled(QSize(24, 24), Qt::KeepAspectRatio,
                                            Qt::SmoothTransformation);
        painter.drawImage(QRectF(-fitted.width() / 2.0, -fitted.height() / 2.0,
                                 fitted.width(), fitted.height()), fitted);
    } else {
        painter.drawPath(brushTipPath(preset.settings.tipShape, 23.0));
    }

    painter.end();

    if (preset.settings.textureIntensity > 0.0) {
        const QImage sourceTexture = preset.settings.customTexture.isNull()
            ? brushTextureMask(preset.settings.texturePattern)
            : normalizeBrushTextureImage(preset.settings.customTexture);
        const QImage texture = scaleBrushTextureMask(
            sourceTexture, preset.settings.textureScale);
        if (!texture.isNull()) {
            const int strength = qBound(
                0, qRound(preset.settings.textureIntensity), 100);
            for (int y = 0; y < preview.height(); ++y) {
                QRgb *pixels = reinterpret_cast<QRgb *>(preview.scanLine(y));
                const uchar *textureRow =
                    texture.constScanLine(y % texture.height());
                for (int x = 0; x < preview.width(); ++x) {
                    const int factor = 255
                        - ((255 - textureRow[x % texture.width()]) * strength / 100);
                    const QRgb pixel = pixels[x];
                    pixels[x] = qRgba(qRed(pixel) * factor / 255,
                                      qGreen(pixel) * factor / 255,
                                      qBlue(pixel) * factor / 255,
                                      qAlpha(pixel) * factor / 255);
                }
            }
        }
    }
    return QIcon(QPixmap::fromImage(preview));
}
} // namespace

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent),
      m_canvas(new Canvas(&m_doc)),
      m_settings(QStringLiteral("ArisPaint"), QStringLiteral("ArisPaint")),
      m_brushPresetStore(m_settings)
{
    setCentralWidget(m_canvas);
    buildPanels();
    buildTools();
    buildMenus();

    auto *position = new QLabel;
    auto *zoom = new QLabel;
    statusBar()->addPermanentWidget(position);
    statusBar()->addPermanentWidget(zoom);
    connect(m_canvas, &Canvas::cursorMoved, this, [position](const QPoint &p) {
        position->setText(QStringLiteral("%1, %2").arg(p.x()).arg(p.y()));
    });
    connect(m_canvas, &Canvas::zoomChanged, this, [zoom](qreal z) {
        zoom->setText(QStringLiteral("%1%").arg(qRound(z * 100)));
    });
    connect(m_canvas, &Canvas::colorPicked, this, &MainWindow::setColor);
    connect(m_canvas, &Canvas::textRequested, this, [this](const QPoint &position) {
        QDialog dialog(this);
        dialog.setWindowTitle(tr("Inserir texto"));
        dialog.setMinimumWidth(460);

        auto *layout = new QVBoxLayout(&dialog);
        auto *form = new QFormLayout;
        auto *editor = new QTextEdit;
        editor->setAcceptRichText(false);
        editor->setPlaceholderText(tr("Digite o texto..."));
        editor->setMinimumHeight(110);

        auto *fontFamily = new QFontComboBox;
        fontFamily->setCurrentFont(QFont(QStringLiteral("Sans Serif")));
        auto *fontSize = new QSpinBox;
        fontSize->setRange(6, 512);
        fontSize->setValue(24);
        auto *boxWidth = new QSpinBox;
        const int availableWidth = qMax(1, m_doc.size().width() - position.x());
        boxWidth->setRange(1, availableWidth);
        boxWidth->setValue(qMin(400, availableWidth));
        auto *alignment = new QComboBox;
        alignment->addItem(tr("Esquerda"), int(Qt::AlignLeft));
        alignment->addItem(tr("Centro"), int(Qt::AlignHCenter));
        alignment->addItem(tr("Direita"), int(Qt::AlignRight));
        auto *bold = new QCheckBox(tr("Negrito"));
        auto *italic = new QCheckBox(tr("Itálico"));
        auto *styleRow = new QHBoxLayout;
        styleRow->addWidget(bold);
        styleRow->addWidget(italic);

        form->addRow(tr("Conteúdo"), editor);
        form->addRow(tr("Fonte"), fontFamily);
        form->addRow(tr("Tamanho"), fontSize);
        form->addRow(tr("Largura da caixa"), boxWidth);
        form->addRow(tr("Alinhamento"), alignment);
        form->addRow(tr("Estilo"), styleRow);
        layout->addLayout(form);

        auto *previewTitle = new QLabel(tr("Pré-visualização"));
        auto *preview = new QLabel;
        preview->setTextFormat(Qt::PlainText);
        preview->setWordWrap(true);
        preview->setAlignment(Qt::AlignLeft | Qt::AlignTop);
        preview->setMinimumHeight(110);
        preview->setFrameShape(QFrame::StyledPanel);
        preview->setMargin(8);
        layout->addWidget(previewTitle);
        layout->addWidget(preview);

        auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
        QPushButton *insertButton = buttons->button(QDialogButtonBox::Ok);
        insertButton->setText(tr("Inserir"));
        insertButton->setEnabled(false);
        layout->addWidget(buttons);

        const auto updatePreview = [=] {
            QFont font = fontFamily->currentFont();
            font.setPixelSize(fontSize->value());
            font.setBold(bold->isChecked());
            font.setItalic(italic->isChecked());
            preview->setFont(font);
            preview->setText(editor->toPlainText().isEmpty()
                                 ? tr("A pré-visualização aparecerá aqui.")
                                 : editor->toPlainText());
            preview->setAlignment(Qt::Alignment(alignment->currentData().toInt())
                                  | Qt::AlignTop);
            preview->setFixedWidth(qBound(120, boxWidth->value(), 420));
            QColor previewColor = m_canvas->color();
            previewColor.setAlphaF(m_canvas->settings().opacity);
            preview->setStyleSheet(
                QStringLiteral("color: rgba(%1, %2, %3, %4);")
                    .arg(previewColor.red()).arg(previewColor.green())
                    .arg(previewColor.blue()).arg(previewColor.alpha()));
            insertButton->setEnabled(!editor->toPlainText().trimmed().isEmpty());
        };

        connect(editor, &QTextEdit::textChanged, &dialog, updatePreview);
        connect(fontFamily, &QFontComboBox::currentFontChanged, &dialog,
                [updatePreview](const QFont &) { updatePreview(); });
        connect(fontSize, qOverload<int>(&QSpinBox::valueChanged), &dialog,
                [updatePreview](int) { updatePreview(); });
        connect(boxWidth, qOverload<int>(&QSpinBox::valueChanged), &dialog,
                [updatePreview](int) { updatePreview(); });
        connect(alignment, qOverload<int>(&QComboBox::currentIndexChanged), &dialog,
                [updatePreview](int) { updatePreview(); });
        connect(bold, &QCheckBox::toggled, &dialog, updatePreview);
        connect(italic, &QCheckBox::toggled, &dialog, updatePreview);
        connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        updatePreview();

        if (dialog.exec() != QDialog::Accepted)
            return;

        QFont font = fontFamily->currentFont();
        font.setPixelSize(fontSize->value());
        font.setBold(bold->isChecked());
        font.setItalic(italic->isChecked());
        const Qt::Alignment textAlignment =
            Qt::Alignment(alignment->currentData().toInt()) | Qt::AlignTop;
        if (!m_canvas->insertTextAt(position, editor->toPlainText(), font,
                                    boxWidth->value(), textAlignment)) {
            statusBar()->showMessage(
                tr("Não foi possível inserir o texto nessa posição."), 3000);
        }
    });
    connect(m_doc.undoStack(), &QUndoStack::cleanChanged, this,
            [this](bool clean) { setWindowModified(!clean); });

    setProjectPath(QString());
    resize(1280, 800);
}

void MainWindow::buildMenus()
{
    auto add = [this](QMenu *menu, const QString &text, const QKeySequence &key, auto action) {
        QAction *a = menu->addAction(text);
        a->setShortcut(key);
        connect(a, &QAction::triggered, this, [this, action] {
            m_canvas->finishInteraction();
            action();
        });
        return a;
    };

    QMenu *file = menuBar()->addMenu(tr("&Arquivo"));
    add(file, tr("&Novo…"), QKeySequence::New, [this] { newDocument(); });
    add(file, tr("&Abrir…"), QKeySequence::Open, [this] { open(); });
    add(file, tr("&Salvar"), QKeySequence::Save, [this] { save(); });
    add(file, tr("Salvar &como…"), QKeySequence(tr("Ctrl+Shift+S")), [this] { saveAs(); });
    add(file, tr("&Exportar imagem…"), QKeySequence(tr("Ctrl+E")), [this] { exportAs(); });
    file->addSeparator();
    add(file, tr("Sai&r"), QKeySequence(tr("Ctrl+Q")), [this] { close(); });

    QMenu *edit = menuBar()->addMenu(tr("&Editar"));
    add(edit, tr("&Desfazer"), QKeySequence::Undo, [this] { m_doc.undoStack()->undo(); });
    QAction *redo = add(edit, tr("&Refazer"), QKeySequence(), [this] { m_doc.undoStack()->redo(); });
    redo->setShortcuts({QKeySequence(tr("Ctrl+Y")), QKeySequence(tr("Ctrl+Shift+Z"))});
    edit->addSeparator();
    QMenu *transform = edit->addMenu(tr("Transformar seleção"));
    add(transform, tr("Redimensionar para 50%"), QKeySequence(),
        [this] { m_canvas->scaleSelection(0.5); });
    add(transform, tr("Redimensionar para 200%"), QKeySequence(),
        [this] { m_canvas->scaleSelection(2.0); });
    add(transform, tr("Girar 90° horário"), QKeySequence(),
        [this] { m_canvas->rotateSelection(90.0); });
    add(transform, tr("Girar 90° anti-horário"), QKeySequence(),
        [this] { m_canvas->rotateSelection(-90.0); });
    add(transform, tr("Espelhar horizontalmente"), QKeySequence(),
        [this] { m_canvas->flipSelection(Qt::Horizontal); });
    add(transform, tr("Espelhar verticalmente"), QKeySequence(),
        [this] { m_canvas->flipSelection(Qt::Vertical); });
    add(transform, tr("Recortar tela à seleção"), QKeySequence(),
        [this] {
            if (!m_canvas->cropToSelection())
                statusBar()->showMessage(tr("Faça uma seleção menor que a tela para recortar."), 3000);
        });
    edit->addSeparator();
    add(edit, tr("Trocar cores"), QKeySequence(tr("X")), [this] { swapColors(); });
    add(edit, tr("Apagar pixels selecionados"), QKeySequence(Qt::Key_Delete),
        [this] { m_canvas->deleteSelection(); });
    add(edit, tr("Cancelar seleção"), QKeySequence(tr("Ctrl+D")),
        [this] { m_canvas->clearSelection(); });
    add(edit, tr("Aumentar pincel"), QKeySequence(tr("]")),
        [this] { m_size->setValue(m_size->value() + qMax(1, m_size->value() / 8)); });
    add(edit, tr("Diminuir pincel"), QKeySequence(tr("[")),
        [this] { m_size->setValue(m_size->value() - qMax(1, m_size->value() / 8)); });

    QMenu *view = menuBar()->addMenu(tr("E&xibir"));
    add(view, tr("Aproximar"), QKeySequence::ZoomIn,
        [this] { m_canvas->zoomBy(1.25, m_canvas->rect().center()); });
    add(view, tr("Afastar"), QKeySequence::ZoomOut,
        [this] { m_canvas->zoomBy(0.8, m_canvas->rect().center()); });
    add(view, tr("Ajustar à janela"), QKeySequence(tr("Ctrl+0")), [this] { m_canvas->fitToWindow(); });
    add(view, tr("Tamanho real"), QKeySequence(tr("Ctrl+1")), [this] { m_canvas->setActualSize(); });

    QMenu *help = menuBar()->addMenu(tr("Aj&uda"));
    add(help, tr("Sobre o ArisPaint"), QKeySequence(), [this] {
        QMessageBox::about(this, tr("Sobre o ArisPaint"),
                           tr("<b>ArisPaint %1</b><p>Software livre de desenho e ilustração.<br>"
                              "Licença GPL-3.0.</p>").arg(QStringLiteral(ARISPAINT_VERSION)));
    });
}

void MainWindow::buildTools()
{
    auto *bar = new QToolBar(tr("Ferramentas"));
    bar->setMovable(false);
    addToolBar(Qt::LeftToolBarArea, bar);
    auto *group = new QActionGroup(this);

    using T = Canvas::Tool;
    const struct { T tool; QString text; const char *key; } tools[] = {
        {T::Brush, tr("Pincel"), "B"},       {T::Pencil, tr("Lápis"), "P"},
        {T::Eraser, tr("Borracha"), "E"},    {T::Fill, tr("Balde"), "G"},
        {T::SelectRect, tr("Seleção retangular"), "S"},
        {T::SelectFree, tr("Laço livre"), "F"},
        {T::Text, tr("Texto"), "T"},
        {T::Picker, tr("Conta-gotas"), "I"}, {T::Line, tr("Linha"), "L"},
        {T::Rectangle, tr("Retângulo"), "R"},{T::Ellipse, tr("Elipse"), "O"},
        {T::Move, tr("Mover"), "V"},         {T::Hand, tr("Mão"), "H"},
    };
    for (const auto &t : tools) {
        QAction *a = bar->addAction(t.text);
        a->setCheckable(true);
        a->setShortcut(QKeySequence(t.key));
        a->setToolTip(QStringLiteral("%1 (%2)").arg(t.text, t.key));
        group->addAction(a);
        const T tool = t.tool;
        connect(a, &QAction::triggered, this, [this, tool] { m_canvas->setTool(tool); });
        if (tool == T::Brush)
            a->setChecked(true);
    }
}

void MainWindow::buildPanels()
{
    auto makeDock = [this](const QString &title, QWidget *content) {
        auto *dock = new QDockWidget(title);
        dock->setFeatures(QDockWidget::NoDockWidgetFeatures);
        dock->setWidget(content);
        addDockWidget(Qt::RightDockWidgetArea, dock);
    };

    auto *colors = new QWidget;
    auto *colorLayout = new QVBoxLayout(colors);
    m_picker = new ColorPicker;
    m_swatch = new QPushButton;
    m_swatch->setFocusPolicy(Qt::NoFocus);
    colorLayout->addWidget(m_picker);
    colorLayout->addWidget(m_swatch);
    connect(m_picker, &ColorPicker::colorChanged, this, [this](const QColor &c) {
        m_canvas->setColor(c);
        setColor(c);
    });
    connect(m_swatch, &QPushButton::clicked, this, [this] {
        const QColor c = QColorDialog::getColor(m_canvas->color(), this, tr("Escolher cor"));
        if (c.isValid())
            setColor(c);
    });
    makeDock(tr("Cor"), colors);

    auto *brush = new QWidget;
    auto *form = new QFormLayout(brush);
    auto slider = [form](const QString &label, int min, int max, int value, auto onChange) {
        auto *s = new QSlider(Qt::Horizontal);
        s->setRange(min, max);
        s->setFocusPolicy(Qt::NoFocus);
        auto *number = new QLabel;
        number->setMinimumWidth(32);
        auto *row = new QHBoxLayout;
        row->addWidget(s);
        row->addWidget(number);
        QObject::connect(s, &QSlider::valueChanged, number, [number, onChange](int v) {
            number->setNum(v);
            onChange(v);
        });
        s->setValue(value);
        number->setNum(value);
        form->addRow(label, row);
        return s;
    };

    BrushSettings &settings = m_canvas->settings();
    m_size = slider(tr("Tamanho"), 1, 500, qRound(settings.size), [this, &settings](int v) {
        settings.size = v;
        m_canvas->update();
    });
    m_opacity = slider(tr("Opacidade"), 0, 100, qRound(settings.opacity * 100),
                       [&settings](int v) { settings.opacity = v / 100.0; });
    m_hardness = slider(tr("Dureza"), 0, 100, qRound(settings.hardness * 100),
                        [&settings](int v) { settings.hardness = v / 100.0; });

    m_tipShape = new QComboBox;
    m_tipShape->setObjectName(QStringLiteral("brushTipShapeCombo"));
    m_tipShape->addItem(tr("Redonda"), int(BrushTipShape::Round));
    m_tipShape->addItem(tr("Quadrada"), int(BrushTipShape::Square));
    m_tipShape->addItem(tr("Diamante"), int(BrushTipShape::Diamond));
    m_tipShape->setCurrentIndex(m_tipShape->findData(int(settings.tipShape)));
    connect(m_tipShape, qOverload<int>(&QComboBox::currentIndexChanged),
            this, [this, &settings](int index) {
                if (index < 0)
                    return;
                settings.tipShape = static_cast<BrushTipShape>(m_tipShape->itemData(index).toInt());
                m_canvas->update();
            });
    form->addRow(tr("Forma da ponta"), m_tipShape);

    auto *customTipRow = new QWidget;
    auto *customTipLayout = new QHBoxLayout(customTipRow);
    customTipLayout->setContentsMargins(0, 0, 0, 0);
    auto *loadCustomTip = new QPushButton(tr("Importar PNG"));
    loadCustomTip->setObjectName(QStringLiteral("loadCustomBrushTipButton"));
    m_clearCustomTipButton = new QPushButton(tr("Remover"));
    m_clearCustomTipButton->setObjectName(QStringLiteral("clearCustomBrushTipButton"));
    m_customTipInfo = new QLabel(tr("Sem ponta personalizada"));
    m_customTipInfo->setMinimumWidth(90);
    customTipLayout->addWidget(loadCustomTip);
    customTipLayout->addWidget(m_clearCustomTipButton);
    customTipLayout->addWidget(m_customTipInfo, 1);
    form->addRow(tr("Ponta personalizada"), customTipRow);

    connect(loadCustomTip, &QPushButton::clicked, this, [this] {
        const QString path = QFileDialog::getOpenFileName(
            this, tr("Importar ponta de pincel"), QString(),
            tr("Imagens PNG (*.png)"));
        if (path.isEmpty())
            return;

        QImageReader reader(path, QByteArrayLiteral("png"));
        const QSize sourceSize = reader.size();
        if (!sourceSize.isValid() || sourceSize.width() > 2048
            || sourceSize.height() > 2048
            || static_cast<qint64>(sourceSize.width()) * sourceSize.height() > 4194304) {
            QMessageBox::warning(this, tr("Ponta inválida"),
                tr("A imagem precisa ter no máximo 2048 × 2048 pixels."));
            return;
        }

        QImage image = reader.read();
        if (image.isNull() || !image.hasAlphaChannel()) {
            QMessageBox::warning(this, tr("Ponta inválida"),
                tr("Escolha um PNG com canal alfa e fundo transparente."));
            return;
        }

        image = image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
        if (image.width() > 256 || image.height() > 256) {
            image = image.scaled(QSize(256, 256), Qt::KeepAspectRatio,
                                 Qt::SmoothTransformation);
        }
        if (image.isNull()) {
            QMessageBox::warning(this, tr("Ponta inválida"),
                tr("Não foi possível preparar essa imagem."));
            return;
        }

        BrushSettings updated = m_canvas->settings();
        updated.customTip = image;
        applyBrushSettings(updated);
        statusBar()->showMessage(
            tr("Ponta personalizada importada: %1 × %2 px")
                .arg(image.width()).arg(image.height()), 4000);
    });

    connect(m_clearCustomTipButton, &QPushButton::clicked, this, [this] {
        BrushSettings updated = m_canvas->settings();
        updated.customTip = QImage();
        applyBrushSettings(updated);
        statusBar()->showMessage(tr("Ponta personalizada removida."), 3000);
    });

    m_rotation = slider(tr("Rotação da ponta"), 0, 359,
                        qRound(settings.tipRotation), [&settings](int v) {
                            settings.tipRotation = v;
                        });
    m_spacing = slider(tr("Espaçamento"), 5, 300, qRound(settings.spacing),
                       [&settings](int v) { settings.spacing = v; });
    m_scatterAmount = slider(tr("Dispersão"), 0, 100,
                             qRound(settings.scatterAmount),
                             [&settings](int v) { settings.scatterAmount = v; });
    m_scatterAmount->setObjectName(QStringLiteral("brushScatterAmountSlider"));
    m_scatterAmount->setToolTip(
        tr("Distância máxima dos carimbos extras, em porcentagem do tamanho do pincel."));
    m_scatterCount = slider(tr("Quantidade dispersa"), 1, 16,
                            settings.scatterCount,
                            [&settings](int v) { settings.scatterCount = v; });
    m_scatterCount->setObjectName(QStringLiteral("brushScatterCountSlider"));
    m_scatterCount->setToolTip(
        tr("Número total de carimbos por ponto; 1 mantém o pincel normal."));

    m_texturePattern = new QComboBox;
    m_texturePattern->setObjectName(QStringLiteral("brushTexturePatternCombo"));
    m_texturePattern->addItem(tr("Nenhuma"), int(BrushTexturePattern::None));
    m_texturePattern->addItem(tr("Papel"), int(BrushTexturePattern::Paper));
    m_texturePattern->addItem(tr("Tela"), int(BrushTexturePattern::Canvas));
    m_texturePattern->addItem(tr("Grãos"), int(BrushTexturePattern::Grain));
    m_texturePattern->addItem(tr("Pontos"), int(BrushTexturePattern::Dots));
    m_texturePattern->setCurrentIndex(
        m_texturePattern->findData(int(settings.texturePattern)));
    connect(m_texturePattern, qOverload<int>(&QComboBox::currentIndexChanged),
            this, [this, &settings](int index) {
                if (index >= 0) {
                    settings.texturePattern = static_cast<BrushTexturePattern>(
                        m_texturePattern->itemData(index).toInt());
                }
            });
    form->addRow(tr("Padrão de textura"), m_texturePattern);

    m_textureIntensity = slider(tr("Intensidade da textura"), 0, 100,
                                qRound(settings.textureIntensity),
                                [&settings](int v) { settings.textureIntensity = v; });
    m_textureIntensity->setObjectName(QStringLiteral("brushTextureIntensitySlider"));
    m_textureIntensity->setToolTip(
        tr("Controla quanto o padrão reduz a opacidade dos carimbos do pincel."));

    m_textureScale = slider(tr("Escala da textura"), 25, 400,
                            qRound(settings.textureScale),
                            [&settings](int v) { settings.textureScale = v; });
    m_textureScale->setObjectName(QStringLiteral("brushTextureScaleSlider"));
    m_textureScale->setToolTip(
        tr("Controla o tamanho do padrão repetido. Valores maiores deixam a textura mais ampla."));

    auto *customTextureRow = new QWidget;
    auto *customTextureLayout = new QHBoxLayout(customTextureRow);
    customTextureLayout->setContentsMargins(0, 0, 0, 0);
    m_loadCustomTextureButton = new QPushButton(tr("Importar PNG"));
    m_loadCustomTextureButton->setObjectName(
        QStringLiteral("loadCustomBrushTextureButton"));
    m_clearCustomTextureButton = new QPushButton(tr("Remover"));
    m_clearCustomTextureButton->setObjectName(
        QStringLiteral("clearCustomBrushTextureButton"));
    m_customTextureInfo = new QLabel(tr("Sem textura importada"));
    m_customTextureInfo->setMinimumWidth(90);
    customTextureLayout->addWidget(m_loadCustomTextureButton);
    customTextureLayout->addWidget(m_clearCustomTextureButton);
    customTextureLayout->addWidget(m_customTextureInfo, 1);
    form->addRow(tr("Textura personalizada"), customTextureRow);

    connect(m_loadCustomTextureButton, &QPushButton::clicked, this, [this] {
        const QString path = QFileDialog::getOpenFileName(
            this, tr("Importar textura do pincel"), QString(),
            tr("Imagens PNG (*.png)"));
        if (path.isEmpty())
            return;

        QImageReader reader(path, QByteArrayLiteral("png"));
        const QSize sourceSize = reader.size();
        if (!sourceSize.isValid() || sourceSize.width() > 4096
            || sourceSize.height() > 4096
            || static_cast<qint64>(sourceSize.width()) * sourceSize.height() > 16777216) {
            QMessageBox::warning(this, tr("Textura inválida"),
                tr("A imagem precisa ter no máximo 4096 × 4096 pixels."));
            return;
        }

        QImage image = reader.read();
        if (image.isNull()) {
            QMessageBox::warning(this, tr("Textura inválida"),
                tr("Não foi possível ler essa imagem PNG."));
            return;
        }
        if (image.width() > 256 || image.height() > 256) {
            image = image.scaled(QSize(256, 256), Qt::KeepAspectRatio,
                                 Qt::SmoothTransformation);
        }

        const QImage texture = normalizeBrushTextureImage(image);
        if (texture.isNull()) {
            QMessageBox::warning(this, tr("Textura inválida"),
                tr("Não foi possível preparar a imagem como uma máscara de textura."));
            return;
        }

        BrushSettings updated = m_canvas->settings();
        updated.customTexture = texture;
        if (updated.textureIntensity <= 0.0)
            updated.textureIntensity = 75.0;
        applyBrushSettings(updated);
        statusBar()->showMessage(
            tr("Textura importada: %1 × %2 px. Branco mantém a tinta; preto reduz a cobertura.")
                .arg(texture.width()).arg(texture.height()), 5000);
    });

    connect(m_clearCustomTextureButton, &QPushButton::clicked, this, [this] {
        BrushSettings updated = m_canvas->settings();
        updated.customTexture = QImage();
        applyBrushSettings(updated);
        statusBar()->showMessage(tr("Textura personalizada removida."), 3000);
    });

    slider(tr("Estabilizar"), 0, 95, 20, [this](int v) {
        m_canvas->setStabilizer(v / 100.0);
    });
    slider(tr("Tolerância"), 0, 255, 24, [this](int v) {
        m_canvas->setFillTolerance(v);
    });

    m_pressureSize = new QCheckBox(tr("Pressão altera o tamanho"));
    m_pressureSize->setChecked(settings.pressureSize);
    m_pressureSize->setFocusPolicy(Qt::NoFocus);
    connect(m_pressureSize, &QCheckBox::toggled, this, [&settings](bool on) {
        settings.pressureSize = on;
    });
    form->addRow(m_pressureSize);

    m_antialias = new QCheckBox(tr("Suavização de borda"));
    m_antialias->setChecked(settings.antialias);
    m_antialias->setFocusPolicy(Qt::NoFocus);
    connect(m_antialias, &QCheckBox::toggled, this, [this, &settings](bool on) {
        settings.antialias = on;
        m_canvas->update();
    });
    form->addRow(m_antialias);

    m_mirror = new QCheckBox(tr("Simetria horizontal"));
    m_mirror->setChecked(settings.mirror);
    m_mirror->setFocusPolicy(Qt::NoFocus);
    connect(m_mirror, &QCheckBox::toggled, this, [this, &settings](bool on) {
        settings.mirror = on;
        m_canvas->update();
    });
    form->addRow(m_mirror);

    auto *fillAllLayers = new QCheckBox(tr("Balde considera todas as camadas"));
    fillAllLayers->setFocusPolicy(Qt::NoFocus);
    connect(fillAllLayers, &QCheckBox::toggled, this, [this](bool on) {
        m_canvas->setFillAllLayers(on);
    });
    form->addRow(fillAllLayers);

    m_brushPresetSearch = new QLineEdit;
    m_brushPresetSearch->setObjectName(QStringLiteral("brushPresetSearch"));
    m_brushPresetSearch->setPlaceholderText(tr("Pesquisar por nome..."));
    form->addRow(tr("Pesquisar"), m_brushPresetSearch);

    m_brushPresetCategory = new QComboBox;
    m_brushPresetCategory->setObjectName(QStringLiteral("brushPresetCategoryCombo"));
    form->addRow(tr("Filtrar categoria"), m_brushPresetCategory);

    auto *presetRow = new QWidget;
    auto *presetLayout = new QHBoxLayout(presetRow);
    presetLayout->setContentsMargins(0, 0, 0, 0);
    m_brushPresets = new QComboBox;
    m_brushPresets->setObjectName(QStringLiteral("brushPresetCombo"));
    m_saveBrushPresetButton = new QPushButton(tr("Salvar"));
    m_duplicateBrushPresetButton = new QPushButton(tr("Duplicar"));
    m_duplicateBrushPresetButton->setObjectName(QStringLiteral("duplicateBrushPresetButton"));
    m_updateBrushPresetButton = new QPushButton(tr("Atualizar"));
    m_updateBrushPresetButton->setObjectName(QStringLiteral("updateBrushPresetButton"));
    m_deleteBrushPresetButton = new QPushButton(tr("Excluir"));
    presetLayout->addWidget(m_brushPresets, 1);
    presetLayout->addWidget(m_saveBrushPresetButton);
    presetLayout->addWidget(m_duplicateBrushPresetButton);
    presetLayout->addWidget(m_updateBrushPresetButton);
    presetLayout->addWidget(m_deleteBrushPresetButton);
    form->addRow(tr("Predefinições"), presetRow);

    auto *categoryRow = new QWidget;
    auto *categoryLayout = new QHBoxLayout(categoryRow);
    categoryLayout->setContentsMargins(0, 0, 0, 0);
    m_brushPresetAssignmentCategory = new QComboBox;
    m_brushPresetAssignmentCategory->setObjectName(
        QStringLiteral("brushPresetAssignmentCategoryCombo"));
    m_moveBrushPresetButton = new QPushButton(tr("Mover"));
    m_moveBrushPresetButton->setObjectName(QStringLiteral("moveBrushPresetCategoryButton"));
    m_addBrushPresetCategoryButton = new QPushButton(tr("Nova categoria"));
    m_addBrushPresetCategoryButton->setObjectName(QStringLiteral("addBrushPresetCategoryButton"));
    categoryLayout->addWidget(m_brushPresetAssignmentCategory, 1);
    categoryLayout->addWidget(m_moveBrushPresetButton);
    categoryLayout->addWidget(m_addBrushPresetCategoryButton);
    form->addRow(tr("Organizar"), categoryRow);

    reloadBrushPresetCategories();
    connect(m_brushPresetCategory, qOverload<int>(&QComboBox::currentIndexChanged),
            this, [this](int) { reloadBrushPresets(); });
    connect(m_brushPresetSearch, &QLineEdit::textChanged,
            this, [this](const QString &) { reloadBrushPresets(); });
    connect(m_brushPresets, qOverload<int>(&QComboBox::currentIndexChanged),
            this, &MainWindow::activateBrushPreset);
    connect(m_saveBrushPresetButton, &QPushButton::clicked, this, [this] {
        bool accepted = false;
        const QString name = QInputDialog::getText(
            this, tr("Salvar predefinição de pincel"), tr("Nome da predefinição:"),
            QLineEdit::Normal, QString(), &accepted).trimmed();
        if (!accepted)
            return;
        if (!m_brushPresetStore.save(name, m_canvas->settings(),
                                     QStringLiteral("Personalizados"))) {
            QMessageBox::warning(
                this, tr("Predefinição não salva"),
                tr("Use um nome único de até 32 caracteres. O limite é de 30 predefinições personalizadas."));
            return;
        }
        m_brushPresetCategory->setCurrentIndex(
            m_brushPresetCategory->findData(QStringLiteral("Personalizados")));
        m_brushPresetSearch->clear();
        reloadBrushPresets(name);
        activateBrushPreset(m_brushPresets->currentIndex());
        statusBar()->showMessage(tr("Predefinição salva."), 3000);
    });
    connect(m_duplicateBrushPresetButton, &QPushButton::clicked, this, [this] {
        const int currentIndex = m_brushPresets->currentIndex();
        if (currentIndex < 0)
            return;

        const QString sourceName = m_brushPresets->itemText(currentIndex);
        QString category = QStringLiteral("Personalizados");
        BrushSettings sourceSettings;
        bool sourceFound = false;
        for (const BrushPreset &preset : m_brushPresetStore.presets()) {
            if (preset.name.compare(sourceName, Qt::CaseInsensitive) == 0) {
                category = preset.category;
                sourceSettings = preset.settings;
                sourceFound = true;
                break;
            }
        }
        if (!sourceFound)
            return;

        bool accepted = false;
        const QString copyName = QInputDialog::getText(
            this, tr("Duplicar predefinição de pincel"), tr("Nome da cópia:"),
            QLineEdit::Normal, tr("%1 cópia").arg(sourceName), &accepted).trimmed();
        if (!accepted)
            return;

        if (!m_brushPresetStore.save(copyName, sourceSettings, category)) {
            QMessageBox::warning(
                this, tr("Cópia não criada"),
                tr("Use um nome único de até 32 caracteres. O limite é de 30 predefinições personalizadas."));
            return;
        }

        m_brushPresetCategory->setCurrentIndex(
            m_brushPresetCategory->findData(category));
        m_brushPresetSearch->clear();
        reloadBrushPresets(copyName);
        activateBrushPreset(m_brushPresets->currentIndex());
        statusBar()->showMessage(tr("Predefinição duplicada."), 3000);
    });
    connect(m_updateBrushPresetButton, &QPushButton::clicked, this, [this] {
        const int index = m_brushPresets->currentIndex();
        if (index < 0 || !m_brushPresets->currentData().toBool())
            return;

        const QString name = m_brushPresets->currentText();
        if (name.compare(m_activeBrushPresetName, Qt::CaseInsensitive) != 0)
            return;
        for (const BrushPreset &preset : m_brushPresetStore.presets()) {
            if (preset.name.compare(name, Qt::CaseInsensitive) == 0) {
                if (m_brushPresetStore.save(preset.name, m_canvas->settings(),
                                            preset.category)) {
                    reloadBrushPresets(preset.name);
                    statusBar()->showMessage(tr("Predefinição atualizada."), 3000);
                }
                return;
            }
        }
    });
    connect(m_moveBrushPresetButton, &QPushButton::clicked, this, [this] {
        const int index = m_brushPresets->currentIndex();
        if (index < 0 || !m_brushPresets->currentData().toBool())
            return;
        const QString name = m_brushPresets->currentText();
        const QString category = m_brushPresetAssignmentCategory->currentData().toString();
        if (m_brushPresetStore.setCategory(name, category)) {
            m_brushPresetCategory->setCurrentIndex(
                m_brushPresetCategory->findData(category));
            reloadBrushPresets(name);
            statusBar()->showMessage(tr("Categoria do pincel atualizada."), 3000);
        }
    });
    connect(m_addBrushPresetCategoryButton, &QPushButton::clicked, this, [this] {
        bool accepted = false;
        const QString name = QInputDialog::getText(
            this, tr("Criar categoria"), tr("Nome da categoria:"),
            QLineEdit::Normal, QString(), &accepted).trimmed();
        if (!accepted)
            return;
        if (!m_brushPresetStore.addCategory(name)) {
            QMessageBox::warning(
                this, tr("Categoria não criada"),
                tr("Use um nome único de até 24 caracteres. O limite é de 20 categorias personalizadas."));
            return;
        }
        reloadBrushPresetCategories();
        const int categoryIndex = m_brushPresetAssignmentCategory->findText(
            name, Qt::MatchFixedString);
        if (categoryIndex >= 0)
            m_brushPresetAssignmentCategory->setCurrentIndex(categoryIndex);
        statusBar()->showMessage(tr("Categoria criada. Selecione um preset personalizado e use Mover."), 4000);
    });
    connect(m_deleteBrushPresetButton, &QPushButton::clicked, this, [this] {
        if (m_brushPresets->currentIndex() < 0
            || !m_brushPresets->currentData().toBool()) {
            return;
        }
        const QString name = m_brushPresets->currentText();
        if (QMessageBox::question(
                this, tr("Excluir predefinição"),
                tr("Deseja excluir a predefinição “%1”?").arg(name))
            != QMessageBox::Yes) {
            return;
        }
        if (m_brushPresetStore.remove(name)) {
            const bool removedActive =
                name.compare(m_activeBrushPresetName, Qt::CaseInsensitive) == 0;
            if (removedActive) {
                m_activeBrushPresetName.clear();
                m_brushPresetSearch->clear();
                m_brushPresetCategory->setCurrentIndex(
                    m_brushPresetCategory->findData(QString()));
            }
            reloadBrushPresets(removedActive ? QStringLiteral("Pincel básico") : QString());
            if (removedActive)
                activateBrushPreset(m_brushPresets->currentIndex());
            statusBar()->showMessage(tr("Predefinição excluída."), 3000);
        }
    });

    reloadBrushPresets();
    activateBrushPreset(m_brushPresets->currentIndex());
    makeDock(tr("Pincel"), brush);

    makeDock(tr("Camadas"), new LayerPanel(&m_doc, m_canvas));
    setColor(m_canvas->color());
}

void MainWindow::reloadBrushPresetCategories()
{
    const QString selectedFilter = m_brushPresetCategory->currentData().toString();
    const QString selectedAssignment =
        m_brushPresetAssignmentCategory->currentData().toString();
    const QStringList categories = m_brushPresetStore.categories();

    {
        const QSignalBlocker filterBlocker(m_brushPresetCategory);
        m_brushPresetCategory->clear();
        m_brushPresetCategory->addItem(tr("Todas"), QString());
        for (const QString &category : categories)
            m_brushPresetCategory->addItem(category, category);
        int filterIndex = m_brushPresetCategory->findData(selectedFilter);
        m_brushPresetCategory->setCurrentIndex(filterIndex >= 0 ? filterIndex : 0);
    }
    {
        const QSignalBlocker assignmentBlocker(m_brushPresetAssignmentCategory);
        m_brushPresetAssignmentCategory->clear();
        for (const QString &category : categories)
            m_brushPresetAssignmentCategory->addItem(category, category);
        int assignmentIndex = m_brushPresetAssignmentCategory->findData(selectedAssignment);
        if (assignmentIndex < 0)
            assignmentIndex = m_brushPresetAssignmentCategory->findData(
                QStringLiteral("Personalizados"));
        m_brushPresetAssignmentCategory->setCurrentIndex(assignmentIndex);
    }
}

void MainWindow::reloadBrushPresets(const QString &preferredName)
{
    QString selectedName = preferredName;
    if (selectedName.isEmpty())
        selectedName = m_activeBrushPresetName;
    if (selectedName.isEmpty() && m_brushPresets->currentIndex() >= 0)
        selectedName = m_brushPresets->currentText();
    if (selectedName.isEmpty())
        selectedName = QStringLiteral("Pincel básico");

    const QString category = m_brushPresetCategory->currentData().toString();
    const QString query = m_brushPresetSearch->text().trimmed();
    const QList<BrushPreset> available = m_brushPresetStore.presets();

    int selectedIndex = -1;
    bool selectedIsCustom = false;
    bool selectedIsActive = false;
    QString selectedCategory;
    {
        const QSignalBlocker blocker(m_brushPresets);
        m_brushPresets->clear();
        for (const BrushPreset &preset : available) {
            if (!category.isEmpty() && preset.category != category)
                continue;
            if (!query.isEmpty()
                && !preset.name.contains(query, Qt::CaseInsensitive)) {
                continue;
            }

            const int itemIndex = m_brushPresets->count();
            m_brushPresets->addItem(brushPresetIcon(preset), preset.name,
                                    !preset.builtIn);
            m_brushPresets->setItemData(itemIndex,
                tr("Categoria: %1").arg(preset.category), Qt::ToolTipRole);
            if (preset.name.compare(selectedName, Qt::CaseInsensitive) == 0) {
                selectedIndex = itemIndex;
                selectedIsCustom = !preset.builtIn;
                selectedIsActive =
                    preset.name.compare(m_activeBrushPresetName, Qt::CaseInsensitive) == 0;
                selectedCategory = preset.category;
            }
        }
        m_brushPresets->setCurrentIndex(selectedIndex);
    }

    const bool hasSelection = selectedIndex >= 0;
    m_duplicateBrushPresetButton->setEnabled(hasSelection);
    m_deleteBrushPresetButton->setEnabled(hasSelection && selectedIsCustom);
    m_updateBrushPresetButton->setEnabled(
        hasSelection && selectedIsCustom && selectedIsActive);
    m_moveBrushPresetButton->setEnabled(hasSelection && selectedIsCustom);
    if (hasSelection) {
        const QSignalBlocker assignmentBlocker(m_brushPresetAssignmentCategory);
        const int assignmentIndex =
            m_brushPresetAssignmentCategory->findData(selectedCategory);
        if (assignmentIndex >= 0)
            m_brushPresetAssignmentCategory->setCurrentIndex(assignmentIndex);
    }
}

void MainWindow::activateBrushPreset(int index)
{
    if (index < 0 || index >= m_brushPresets->count())
        return;

    const QString name = m_brushPresets->itemText(index);
    const QList<BrushPreset> available = m_brushPresetStore.presets();
    for (const BrushPreset &preset : available) {
        if (preset.name.compare(name, Qt::CaseInsensitive) == 0) {
            m_activeBrushPresetName = preset.name;
            applyBrushSettings(preset.settings);
            m_deleteBrushPresetButton->setEnabled(!preset.builtIn);
            m_duplicateBrushPresetButton->setEnabled(true);
            m_updateBrushPresetButton->setEnabled(!preset.builtIn);
            m_moveBrushPresetButton->setEnabled(!preset.builtIn);
            const QSignalBlocker assignmentBlocker(m_brushPresetAssignmentCategory);
            const int assignmentIndex =
                m_brushPresetAssignmentCategory->findData(preset.category);
            if (assignmentIndex >= 0)
                m_brushPresetAssignmentCategory->setCurrentIndex(assignmentIndex);
            return;
        }
    }
}

void MainWindow::applyBrushSettings(const BrushSettings &requested)
{
    BrushSettings safe = requested;
    safe.size = qBound(qreal(1.0), std::isfinite(requested.size) ? requested.size : 12.0,
                       qreal(500.0));
    safe.opacity = qBound(qreal(0.0),
                           std::isfinite(requested.opacity) ? requested.opacity : 1.0,
                           qreal(1.0));
    safe.hardness = qBound(qreal(0.0),
                           std::isfinite(requested.hardness) ? requested.hardness : 0.8,
                           qreal(1.0));
    safe.spacing = qBound(qreal(5.0),
                           std::isfinite(requested.spacing) ? requested.spacing : 8.0,
                           qreal(300.0));
    safe.scatterAmount = qBound(
        qreal(0.0), std::isfinite(requested.scatterAmount)
            ? requested.scatterAmount : qreal(0.0), qreal(100.0));
    safe.scatterCount = qBound(1, requested.scatterCount, 16);
    safe.textureIntensity = qBound(
        qreal(0.0), std::isfinite(requested.textureIntensity)
            ? requested.textureIntensity : qreal(0.0), qreal(100.0));
    const int texturePattern = static_cast<int>(requested.texturePattern);
    safe.texturePattern = texturePattern >= 0 && texturePattern <= 4
        ? requested.texturePattern : BrushTexturePattern::None;
    safe.customTexture = normalizeBrushTextureImage(requested.customTexture);
    safe.textureScale = qBound(
        qreal(25.0), std::isfinite(requested.textureScale)
            ? requested.textureScale : qreal(100.0), qreal(400.0));
    safe.tipRotation = qBound(qreal(0.0),
                              std::isfinite(requested.tipRotation) ? requested.tipRotation : 0.0,
                              qreal(359.0));
    const int tipShape = static_cast<int>(requested.tipShape);
    safe.tipShape = tipShape >= 0 && tipShape <= 2
        ? requested.tipShape : BrushTipShape::Round;
    if (!requested.customTip.isNull()
        && requested.customTip.width() <= 256 && requested.customTip.height() <= 256
        && static_cast<qint64>(requested.customTip.width()) * requested.customTip.height() <= 65536) {
        safe.customTip = requested.customTip.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    } else {
        safe.customTip = QImage();
    }

    m_canvas->finishInteraction();
    m_size->setValue(qRound(safe.size));
    m_opacity->setValue(qRound(safe.opacity * 100.0));
    m_hardness->setValue(qRound(safe.hardness * 100.0));
    m_rotation->setValue(qRound(safe.tipRotation));
    m_spacing->setValue(qRound(safe.spacing));
    m_scatterAmount->setValue(qRound(safe.scatterAmount));
    m_scatterCount->setValue(safe.scatterCount);
    m_texturePattern->setCurrentIndex(
        m_texturePattern->findData(int(safe.texturePattern)));
    m_textureIntensity->setValue(qRound(safe.textureIntensity));
    m_textureScale->setValue(qRound(safe.textureScale));
    const bool hasCustomTexture = !safe.customTexture.isNull();
    m_texturePattern->setEnabled(!hasCustomTexture);
    m_clearCustomTextureButton->setEnabled(hasCustomTexture);
    m_customTextureInfo->setText(hasCustomTexture
        ? tr("%1 × %2 px").arg(safe.customTexture.width())
              .arg(safe.customTexture.height())
        : tr("Sem textura importada"));
    m_tipShape->setCurrentIndex(m_tipShape->findData(int(safe.tipShape)));
    const bool hasCustomTip = !safe.customTip.isNull();
    m_tipShape->setEnabled(!hasCustomTip);
    m_clearCustomTipButton->setEnabled(hasCustomTip);
    m_customTipInfo->setText(hasCustomTip
        ? tr("%1 × %2 px").arg(safe.customTip.width()).arg(safe.customTip.height())
        : tr("Sem ponta personalizada"));
    m_pressureSize->setChecked(safe.pressureSize);
    m_antialias->setChecked(safe.antialias);
    m_mirror->setChecked(safe.mirror);
    m_canvas->settings() = safe;
    m_canvas->update();
}

void MainWindow::setColor(const QColor &color)
{
    m_canvas->setColor(color);
    if (m_picker->color().rgb() != color.rgb())
        m_picker->setColor(color);
    m_swatch->setText(color.name().toUpper());
    m_swatch->setStyleSheet(QStringLiteral("background:%1; color:%2; padding:5px;")
                                .arg(color.name(), color.lightness() > 127 ? "black" : "white"));
}

void MainWindow::swapColors()
{
    const QColor previous = m_canvas->color();
    setColor(m_secondary);
    m_secondary = previous;
}

void MainWindow::newDocument()
{
    QDialog dialog(this);
    dialog.setWindowTitle(tr("Novo desenho"));
    auto *form = new QFormLayout(&dialog);
    auto *width = new QSpinBox;
    auto *height = new QSpinBox;
    for (QSpinBox *box : {width, height}) {
        box->setRange(1, Document::MaxSide);
        box->setSuffix(tr(" px"));
    }
    width->setValue(m_doc.size().width());
    height->setValue(m_doc.size().height());
    auto *background = new QComboBox;
    background->addItem(tr("Branco"), QColor(Qt::white));
    background->addItem(tr("Transparente"), QColor(Qt::transparent));
    background->addItem(tr("Preto"), QColor(Qt::black));
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    form->addRow(tr("Largura"), width);
    form->addRow(tr("Altura"), height);
    form->addRow(tr("Fundo"), background);
    form->addRow(buttons);
    if (dialog.exec() != QDialog::Accepted)
        return;

    const quint64 pixelCount = static_cast<quint64>(width->value())
        * static_cast<quint64>(height->value());
    if (pixelCount > Document::MaxPixels) {
        QMessageBox::warning(this, tr("Tela muito grande"),
                             tr("O limite desta versão é de 32 milhões de pixels."));
        return;
    }
    if (!confirmDiscard())
        return;

    m_doc.reset(QSize(width->value(), height->value()), background->currentData().value<QColor>());
    m_canvas->clearSelection();
    setProjectPath(QString());
    m_canvas->fitToWindow();
}

void MainWindow::open()
{
    const QString path = QFileDialog::getOpenFileName(
        this, tr("Abrir"), QString(), tr("Projetos e imagens (*.aris *.png *.jpg *.jpeg *.bmp)"));
    if (!path.isEmpty())
        openPath(path);
}

void MainWindow::openPath(const QString &path)
{
    // Valida e carrega em um documento temporário. O documento atual só é
    // substituído depois que o arquivo foi lido e o usuário confirmou descarte.
    Document candidate;
    QString error;
    const bool project = QFileInfo(path).suffix().compare("aris", Qt::CaseInsensitive) == 0;
    const bool ok = project ? FileIO::loadProject(candidate, path, &error)
                            : FileIO::importImage(candidate, path, &error);
    if (!ok) {
        QMessageBox::warning(this, tr("Não foi possível abrir"), error);
        return;
    }
    if (!confirmDiscard())
        return;

    m_doc.load(candidate.size(), candidate.layers());
    m_canvas->clearSelection();
    // Uma imagem importada não é sobrescrita por "Salvar": vira um novo projeto.
    setProjectPath(project ? path : QString());
    m_canvas->fitToWindow();
}

bool MainWindow::save()
{
    if (m_path.isEmpty())
        return saveAs();
    QString error;
    if (!FileIO::saveProject(m_doc, m_path, &error)) {
        QMessageBox::warning(this, tr("Não foi possível salvar"), error);
        return false;
    }
    m_doc.undoStack()->setClean();
    statusBar()->showMessage(tr("Salvo"), 3000);
    return true;
}

bool MainWindow::saveAs()
{
    QString path = QFileDialog::getSaveFileName(this, tr("Salvar projeto"), m_path,
                                                tr("Projeto ArisPaint (*.aris)"));
    if (path.isEmpty())
        return false;
    if (!path.endsWith(".aris", Qt::CaseInsensitive))
        path += ".aris";
    const QString previous = m_path;
    m_path = path;
    if (!save()) {
        m_path = previous;
        return false;
    }
    setProjectPath(path);
    return true;
}

void MainWindow::exportAs()
{
    QString filter;
    QString path = QFileDialog::getSaveFileName(this, tr("Exportar imagem"), QString(),
                                                tr("PNG (*.png);;JPEG (*.jpg);;BMP (*.bmp)"), &filter);
    if (path.isEmpty())
        return;
    if (QFileInfo(path).suffix().isEmpty())
        path += filter.startsWith("JPEG") ? ".jpg" : filter.startsWith("BMP") ? ".bmp" : ".png";
    QString error;
    if (!FileIO::exportImage(m_doc, path, &error))
        QMessageBox::warning(this, tr("Não foi possível exportar"), error);
    else
        statusBar()->showMessage(tr("Imagem exportada"), 3000);
}

void MainWindow::setProjectPath(const QString &path)
{
    m_path = path;
    const QString name = path.isEmpty() ? tr("Sem título") : QFileInfo(path).fileName();
    setWindowTitle(name + QStringLiteral("[*] — ArisPaint"));
    setWindowModified(!m_doc.undoStack()->isClean());
}

bool MainWindow::confirmDiscard()
{
    m_canvas->finishInteraction();
    if (m_doc.undoStack()->isClean())
        return true;
    QMessageBox box(QMessageBox::Question, tr("Alterações não salvas"),
                    tr("Deseja salvar o desenho antes de continuar?"), QMessageBox::NoButton, this);
    QPushButton *saveButton = box.addButton(tr("Salvar"), QMessageBox::AcceptRole);
    QPushButton *discard = box.addButton(tr("Descartar"), QMessageBox::DestructiveRole);
    box.addButton(tr("Cancelar"), QMessageBox::RejectRole);
    box.exec();
    if (box.clickedButton() == saveButton)
        return save();
    return box.clickedButton() == discard;
}

void MainWindow::closeEvent(QCloseEvent *e)
{
    if (confirmDiscard())
        e->accept();
    else
        e->ignore();
}
