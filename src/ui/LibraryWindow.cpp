#include "ui/LibraryWindow.h"

#include "core/Document.h"
#include "core/FileIO.h"
#include "ui/Icons.h"
#include "ui/MainWindow.h"

#include <algorithm>

#include <QApplication>
#include <QButtonGroup>
#include <QComboBox>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLocale>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QScrollArea>
#include <QSpinBox>
#include <QSettings>
#include <QStandardPaths>
#include <QStackedWidget>
#include <QStatusBar>
#include <QStyle>
#include <QToolButton>
#include <QVBoxLayout>
#include <QDialogButtonBox>

namespace {

QString defaultLibraryFolder()
{
    QString base = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    if (base.isEmpty())
        base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    return QDir(base).filePath(QStringLiteral("ArisPaint"));
}

QLabel *makeSectionLabel(const QString &text, QWidget *parent = nullptr)
{
    auto *label = new QLabel(text, parent);
    label->setObjectName(QStringLiteral("librarySectionLabel"));
    return label;
}

QPixmap projectPreview(const QString &path, QWidget *owner)
{
    QPixmap preview(144, 128);
    preview.fill(QColor("#ffffff"));

    // Fundo quadriculado discreto para preservar a leitura de transparências.
    QPainter painter(&preview);
    constexpr int cell = 12;
    const QColor light("#f0f1f4");
    const QColor dark("#e3e5e9");
    for (int y = 0; y < preview.height(); y += cell) {
        for (int x = 0; x < preview.width(); x += cell) {
            const bool alternate = ((x / cell) + (y / cell)) % 2 == 0;
            painter.fillRect(QRect(x, y, cell, cell), alternate ? light : dark);
        }
    }

    Document document;
    QString error;
    if (FileIO::loadProject(document, path, &error)) {
        const QImage art = document.composite();
        if (!art.isNull()) {
            const QSize fitted = art.size().scaled(preview.size() - QSize(12, 12),
                                                   Qt::KeepAspectRatio);
            const QRect target(QPoint((preview.width() - fitted.width()) / 2,
                                      (preview.height() - fitted.height()) / 2), fitted);
            painter.setRenderHint(QPainter::SmoothPixmapTransform);
            painter.drawImage(target, art);
            return preview;
        }
    }

    painter.end();
    return owner->style()->standardIcon(QStyle::SP_FileIcon)
        .pixmap(preview.size());
}

class NewCanvasDialog final : public QDialog
{
public:
    explicit NewCanvasDialog(QWidget *parent = nullptr) : QDialog(parent)
    {
        setObjectName(QStringLiteral("newCanvasDialog"));
        setWindowTitle(tr("Nova ilustração"));
        setModal(true);
        resize(690, 540);
        setMinimumWidth(620);

        auto *root = new QVBoxLayout(this);
        root->setContentsMargins(26, 24, 26, 22);
        root->setSpacing(16);

        auto *heading = new QLabel(tr("Comece uma nova ilustração"), this);
        heading->setObjectName(QStringLiteral("dialogHeading"));
        root->addWidget(heading);
        auto *subheading = new QLabel(
            tr("Escolha um formato pronto ou defina as dimensões da sua tela."),
            this);
        subheading->setObjectName(QStringLiteral("dialogSubheading"));
        root->addWidget(subheading);

        root->addWidget(makeSectionLabel(tr("FORMATOS SUGERIDOS"), this));
        auto *grid = new QGridLayout;
        grid->setHorizontalSpacing(10);
        grid->setVerticalSpacing(10);
        auto *group = new QButtonGroup(this);
        group->setExclusive(true);

        auto addPreset = [&](int column, int row, const QString &name,
                             const QString &dimensions, int width, int height,
                             bool selected = false) {
            auto *button = new QPushButton(
                QStringLiteral("%1\n%2 × %3 px").arg(name, QString::number(width),
                                                      QString::number(height)), this);
            button->setObjectName(QStringLiteral("canvasPresetCard"));
            button->setCheckable(true);
            button->setMinimumHeight(78);
            button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
            button->setProperty("presetDimensions", dimensions);
            group->addButton(button);
            grid->addWidget(button, row, column);
            connect(button, &QPushButton::clicked, this, [this, width, height] {
                m_width->setValue(width);
                m_height->setValue(height);
            });
            if (selected)
                button->setChecked(true);
        };

        addPreset(0, 0, tr("Personalizado"), QStringLiteral("custom"), 1920, 1080, true);
        addPreset(1, 0, tr("HD · Paisagem"), QStringLiteral("hd"), 3208, 1440);
        addPreset(0, 1, tr("Quadrado · 2K"), QStringLiteral("square"), 2048, 2048);
        addPreset(1, 1, tr("A4 · Retrato"), QStringLiteral("a4"), 2480, 3508);
        root->addLayout(grid);

        root->addWidget(makeSectionLabel(tr("DIMENSÕES E FUNDO"), this));
        auto *form = new QFormLayout;
        form->setHorizontalSpacing(18);
        form->setVerticalSpacing(10);
        m_width = new QSpinBox(this);
        m_height = new QSpinBox(this);
        for (QSpinBox *spin : {m_width, m_height}) {
            spin->setRange(1, Document::MaxSide);
            spin->setSuffix(tr(" px"));
            spin->setMinimumHeight(34);
        }
        m_width->setObjectName(QStringLiteral("newCanvasWidth"));
        m_height->setObjectName(QStringLiteral("newCanvasHeight"));
        auto *dimensions = new QWidget(this);
        auto *dimensionLayout = new QHBoxLayout(dimensions);
        dimensionLayout->setContentsMargins(0, 0, 0, 0);
        dimensionLayout->setSpacing(10);
        dimensionLayout->addWidget(m_width);
        auto *separator = new QLabel("×", dimensions);
        separator->setObjectName(QStringLiteral("dimensionSeparator"));
        dimensionLayout->addWidget(separator);
        dimensionLayout->addWidget(m_height);
        form->addRow(tr("Largura × altura"), dimensions);

        m_background = new QComboBox(this);
        m_background->setObjectName(QStringLiteral("newCanvasBackground"));
        m_background->addItem(tr("Branco"), QColor(Qt::white));
        m_background->addItem(tr("Transparente"), QColor(Qt::transparent));
        m_background->addItem(tr("Preto"), QColor(Qt::black));
        m_background->setMinimumHeight(34);
        form->addRow(tr("Cor de fundo"), m_background);
        root->addLayout(form);

        auto *hint = new QLabel(
            tr("Limite desta versão: 32 milhões de pixels por tela."),
            this);
        hint->setObjectName(QStringLiteral("dialogHint"));
        root->addWidget(hint);

        auto *buttons = new QDialogButtonBox(
            QDialogButtonBox::Cancel | QDialogButtonBox::Ok, this);
        buttons->button(QDialogButtonBox::Ok)->setText(tr("Criar ilustração"));
        buttons->button(QDialogButtonBox::Ok)->setProperty("primary", true);
        buttons->button(QDialogButtonBox::Ok)->setMinimumHeight(38);
        buttons->button(QDialogButtonBox::Cancel)->setMinimumHeight(38);
        connect(buttons, &QDialogButtonBox::accepted, this, [this] {
            const quint64 pixels = static_cast<quint64>(m_width->value())
                * static_cast<quint64>(m_height->value());
            if (pixels > Document::MaxPixels) {
                QMessageBox::warning(this, tr("Tela muito grande"),
                    tr("A combinação escolhida ultrapassa o limite de 32 milhões de pixels."));
                return;
            }
            accept();
        });
        connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
        root->addStretch();
        root->addWidget(buttons);
    }

    QSize canvasSize() const { return QSize(m_width->value(), m_height->value()); }
    QColor backgroundColor() const
    {
        return m_background->currentData().value<QColor>();
    }

private:
    QSpinBox *m_width = nullptr;
    QSpinBox *m_height = nullptr;
    QComboBox *m_background = nullptr;
};

} // namespace

LibraryWindow::LibraryWindow(const QString &libraryFolder, QWidget *parent)
    : QMainWindow(parent)
{
    QSettings settings(QSettings::defaultFormat(), QSettings::UserScope,
                       QStringLiteral("ArisPaint"), QStringLiteral("ArisPaint"));
    m_rootFolder = libraryFolder.isEmpty()
        ? settings.value(QStringLiteral("library/folder"), defaultLibraryFolder()).toString()
        : libraryFolder;
    m_rootFolder = QDir::cleanPath(m_rootFolder);
    QDir().mkpath(m_rootFolder);
    m_currentFolder = m_rootFolder;

    setWindowTitle(tr("ArisPaint — Biblioteca"));
    setWindowIcon(Icons::applicationIcon());
    setMinimumSize(960, 650);
    resize(1440, 900);
    buildUi();
    refreshProjects();
}

void LibraryWindow::buildUi()
{
    auto *central = new QWidget(this);
    central->setObjectName(QStringLiteral("libraryRoot"));
    auto *root = new QVBoxLayout(central);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    auto *header = new QWidget(central);
    header->setObjectName(QStringLiteral("libraryHeader"));
    auto *headerLayout = new QHBoxLayout(header);
    headerLayout->setContentsMargins(28, 14, 28, 14);
    headerLayout->setSpacing(14);

    auto *mark = new QLabel(header);
    mark->setPixmap(QPixmap::fromImage(Icons::applicationIconImage(42)));
    mark->setFixedSize(42, 42);
    headerLayout->addWidget(mark);

    auto *brand = new QVBoxLayout;
    brand->setSpacing(1);
    auto *brandName = new QLabel(QStringLiteral("ArisPaint"), header);
    brandName->setObjectName(QStringLiteral("brandName"));
    auto *brandCaption = new QLabel(tr("ESTÚDIO DE ILUSTRAÇÃO"), header);
    brandCaption->setObjectName(QStringLiteral("brandCaption"));
    brand->addWidget(brandName);
    brand->addWidget(brandCaption);
    headerLayout->addLayout(brand);
    headerLayout->addStretch();

    auto *openButton = new QToolButton(header);
    openButton->setObjectName(QStringLiteral("openProjectButton"));
    openButton->setText(tr("Abrir projeto"));
    openButton->setToolButtonStyle(Qt::ToolButtonTextOnly);
    openButton->setMinimumHeight(38);
    connect(openButton, &QToolButton::clicked, this, [this] {
        const QString path = QFileDialog::getOpenFileName(
            this, tr("Abrir projeto"), m_currentFolder,
            tr("Projetos e imagens (*.aris *.psd *.png *.jpg *.jpeg *.bmp)"));
        if (!path.isEmpty())
            openInEditor(path);
    });
    headerLayout->addWidget(openButton);
    root->addWidget(header);

    auto *body = new QWidget(central);
    auto *bodyLayout = new QHBoxLayout(body);
    bodyLayout->setContentsMargins(0, 0, 0, 0);
    bodyLayout->setSpacing(0);

    auto *sidebar = new QWidget(body);
    sidebar->setObjectName(QStringLiteral("librarySidebar"));
    sidebar->setFixedWidth(224);
    auto *sideLayout = new QVBoxLayout(sidebar);
    sideLayout->setContentsMargins(18, 24, 18, 18);
    sideLayout->setSpacing(8);
    sideLayout->addWidget(makeSectionLabel(tr("BIBLIOTECA"), sidebar));

    auto makeNavButton = [sidebar](const QString &text, const QString &name) {
        auto *button = new QToolButton(sidebar);
        button->setObjectName(name);
        button->setText(text);
        button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        button->setToolButtonStyle(Qt::ToolButtonTextOnly);
        button->setCheckable(true);
        button->setMinimumHeight(42);
        button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        return button;
    };
    auto *libraryButton = makeNavButton(tr("Minha galeria"), QStringLiteral("libraryHomeButton"));
    libraryButton->setChecked(true);
    auto *recentButton = makeNavButton(tr("Recentes"), QStringLiteral("libraryRecentButton"));
    sideLayout->addWidget(libraryButton);
    sideLayout->addWidget(recentButton);
    connect(libraryButton, &QToolButton::clicked, this, [this, libraryButton, recentButton] {
        libraryButton->setChecked(true);
        recentButton->setChecked(false);
        setLocation(m_rootFolder, false);
    });
    connect(recentButton, &QToolButton::clicked, this, [this, libraryButton, recentButton] {
        libraryButton->setChecked(false);
        recentButton->setChecked(true);
        setLocation(m_rootFolder, true);
    });

    sideLayout->addSpacing(18);
    sideLayout->addWidget(makeSectionLabel(tr("LOCAL DE ARMAZENAMENTO"), sidebar));
    m_storagePath = new QLabel(QDir::toNativeSeparators(m_rootFolder), sidebar);
    m_storagePath->setObjectName(QStringLiteral("libraryStoragePath"));
    m_storagePath->setWordWrap(true);
    sideLayout->addWidget(m_storagePath);
    sideLayout->addStretch();

    auto *folderButton = new QToolButton(sidebar);
    folderButton->setObjectName(QStringLiteral("openLibraryFolderButton"));
    folderButton->setText(tr("Escolher pasta da biblioteca…"));
    folderButton->setToolButtonStyle(Qt::ToolButtonTextOnly);
    folderButton->setMinimumHeight(36);
    connect(folderButton, &QToolButton::clicked, this, [this, libraryButton, recentButton] {
        const QString folder = QFileDialog::getExistingDirectory(
            this, tr("Escolher pasta da biblioteca"), m_currentFolder);
        if (!folder.isEmpty()) {
            m_rootFolder = QDir::cleanPath(folder);
            QDir().mkpath(m_rootFolder);
            QSettings settings(QSettings::defaultFormat(), QSettings::UserScope,
                               QStringLiteral("ArisPaint"), QStringLiteral("ArisPaint"));
            settings.setValue(QStringLiteral("library/folder"), m_rootFolder);
            m_storagePath->setText(QDir::toNativeSeparators(m_rootFolder));
            libraryButton->setChecked(true);
            recentButton->setChecked(false);
            setLocation(m_rootFolder, false);
        }
    });
    sideLayout->addWidget(folderButton);
    bodyLayout->addWidget(sidebar);

    m_content = new QWidget(body);
    m_content->setObjectName(QStringLiteral("libraryContent"));
    auto *contentLayout = new QVBoxLayout(m_content);
    contentLayout->setContentsMargins(34, 28, 34, 24);
    contentLayout->setSpacing(16);

    auto *titleRow = new QHBoxLayout;
    auto *titleColumn = new QVBoxLayout;
    titleColumn->setSpacing(3);
    auto *title = new QLabel(tr("Minha galeria"), m_content);
    title->setObjectName(QStringLiteral("libraryTitle"));
    titleColumn->addWidget(title);
    m_locationLabel = new QLabel(tr("Seus projetos em um só lugar"), m_content);
    m_locationLabel->setObjectName(QStringLiteral("librarySubtitle"));
    titleColumn->addWidget(m_locationLabel);
    titleRow->addLayout(titleColumn);
    titleRow->addStretch();

    auto *importButton = new QPushButton(tr("Importar imagem"), m_content);
    importButton->setObjectName(QStringLiteral("importImageButton"));
    importButton->setMinimumHeight(40);
    connect(importButton, &QPushButton::clicked, this, &LibraryWindow::importImage);
    titleRow->addWidget(importButton);

    m_newButton = new QToolButton(m_content);
    m_newButton->setObjectName(QStringLiteral("newProjectButton"));
    m_newButton->setText(tr("Nova tela"));
    m_newButton->setToolButtonStyle(Qt::ToolButtonTextOnly);
    m_newButton->setPopupMode(QToolButton::MenuButtonPopup);
    m_newButton->setMinimumHeight(40);
    m_newButton->setProperty("primary", true);
    connect(m_newButton, &QToolButton::clicked, this, &LibraryWindow::createNewDocument);
    auto *newMenu = new QMenu(m_newButton);
    newMenu->addAction(tr("Nova ilustração…"), this, &LibraryWindow::createNewDocument);
    newMenu->addAction(tr("Nova pasta…"), this, &LibraryWindow::createFolder);
    newMenu->addSeparator();
    newMenu->addAction(tr("Importar foto…"), this, &LibraryWindow::importImage);
    m_newButton->setMenu(newMenu);
    titleRow->addWidget(m_newButton);
    contentLayout->addLayout(titleRow);

    auto *toolbar = new QHBoxLayout;
    m_upButton = new QToolButton(m_content);
    m_upButton->setObjectName(QStringLiteral("libraryUpButton"));
    m_upButton->setText(tr("← Voltar"));
    m_upButton->setToolButtonStyle(Qt::ToolButtonTextOnly);
    m_upButton->setMinimumHeight(34);
    connect(m_upButton, &QToolButton::clicked, this, [this] {
        const QString parent = QFileInfo(m_currentFolder).dir().absolutePath();
        if (parent == m_currentFolder || !parent.startsWith(m_rootFolder))
            setLocation(m_rootFolder, false);
        else
            setLocation(parent, false);
    });
    toolbar->addWidget(m_upButton);

    m_search = new QLineEdit(m_content);
    m_search->setObjectName(QStringLiteral("librarySearchField"));
    m_search->setPlaceholderText(tr("Buscar desenhos e pastas…"));
    m_search->setClearButtonEnabled(true);
    m_search->setMinimumHeight(36);
    connect(m_search, &QLineEdit::textChanged, this, &LibraryWindow::filterProjects);
    toolbar->addWidget(m_search, 1);

    m_sort = new QComboBox(m_content);
    m_sort->setObjectName(QStringLiteral("librarySortCombo"));
    m_sort->addItem(tr("Mais recentes"), 0);
    m_sort->addItem(tr("Mais antigos"), 1);
    m_sort->addItem(tr("Nome"), 2);
    m_sort->setMinimumHeight(36);
    connect(m_sort, qOverload<int>(&QComboBox::currentIndexChanged),
            this, &LibraryWindow::refreshProjects);
    toolbar->addWidget(m_sort);
    contentLayout->addLayout(toolbar);

    m_countLabel = new QLabel(m_content);
    m_countLabel->setObjectName(QStringLiteral("libraryItemCount"));
    contentLayout->addWidget(m_countLabel);

    m_stack = new QStackedWidget(m_content);
    m_projects = new QListWidget(m_stack);
    m_projects->setObjectName(QStringLiteral("projectGrid"));
    m_projects->setViewMode(QListView::IconMode);
    m_projects->setFlow(QListView::LeftToRight);
    m_projects->setWrapping(true);
    m_projects->setResizeMode(QListView::Adjust);
    m_projects->setMovement(QListView::Static);
    m_projects->setSelectionMode(QAbstractItemView::SingleSelection);
    m_projects->setIconSize(QSize(144, 128));
    m_projects->setGridSize(QSize(190, 196));
    m_projects->setSpacing(12);
    connect(m_projects, &QListWidget::itemDoubleClicked,
            this, &LibraryWindow::openEntry);
    m_projects->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_projects, &QListWidget::customContextMenuRequested, this,
            [this](const QPoint &position) {
        QListWidgetItem *item = m_projects->itemAt(position);
        if (!item)
            return;
        const QString path = item->data(Qt::UserRole).toString();
        const bool isFolder = item->data(Qt::UserRole + 1).toBool();
        QMenu menu(this);
        QAction *openAction = menu.addAction(isFolder ? tr("Abrir pasta") : tr("Abrir"));
        QAction *renameAction = menu.addAction(tr("Renomear"));
        QAction *deleteAction = isFolder ? nullptr : menu.addAction(tr("Excluir projeto"));
        QAction *chosen = menu.exec(m_projects->viewport()->mapToGlobal(position));
        if (chosen == openAction) {
            openEntry(item);
            return;
        }
        if (chosen == renameAction) {
            const QString oldName = isFolder ? QFileInfo(path).fileName()
                                             : QFileInfo(path).completeBaseName();
            bool accepted = false;
            const QString name = QInputDialog::getText(
                this, tr("Renomear"), tr("Novo nome:"), QLineEdit::Normal,
                oldName, &accepted).trimmed();
            if (!accepted || name.isEmpty())
                return;
            if (QFileInfo(name).fileName() != name || name == QStringLiteral(".")
                || name == QStringLiteral("..")) {
                QMessageBox::warning(this, tr("Nome inválido"),
                                     tr("Escolha um nome simples para o item."));
                return;
            }
            const QFileInfo info(path);
            const QString targetName = isFolder ? name
                : name + QStringLiteral(".") + info.suffix();
            const QString target = info.dir().filePath(targetName);
            const bool renamed = isFolder ? QDir().rename(path, target)
                                          : QFile::rename(path, target);
            if (!renamed)
                QMessageBox::warning(this, tr("Não foi possível renomear"),
                                     tr("O destino já existe ou não permite gravação."));
            refreshProjects();
            return;
        }
        if (chosen == deleteAction
            && QMessageBox::question(this, tr("Excluir projeto"),
                tr("Excluir “%1”? Esta ação não pode ser desfeita.")
                    .arg(QFileInfo(path).fileName()),
                QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes) {
            if (!QFile::remove(path))
                QMessageBox::warning(this, tr("Não foi possível excluir"),
                                     tr("O arquivo não pôde ser removido."));
            refreshProjects();
        }
    });
    m_stack->addWidget(m_projects);

    auto *empty = new QWidget(m_stack);
    auto *emptyLayout = new QVBoxLayout(empty);
    emptyLayout->setAlignment(Qt::AlignCenter);
    emptyLayout->setSpacing(12);
    auto *emptyIcon = new QLabel(empty);
    emptyIcon->setPixmap(style()->standardIcon(QStyle::SP_FileDialogNewFolder)
                             .pixmap(QSize(58, 58)));
    emptyIcon->setAlignment(Qt::AlignCenter);
    emptyLayout->addWidget(emptyIcon);
    m_emptyTitle = new QLabel(tr("Sua galeria está vazia"), empty);
    m_emptyTitle->setObjectName(QStringLiteral("libraryEmptyTitle"));
    m_emptyTitle->setAlignment(Qt::AlignCenter);
    emptyLayout->addWidget(m_emptyTitle);
    m_emptyDescription = new QLabel(
        tr("Crie sua primeira ilustração ou importe uma imagem para começar."),
        empty);
    m_emptyDescription->setObjectName(QStringLiteral("libraryEmptyDescription"));
    m_emptyDescription->setAlignment(Qt::AlignCenter);
    m_emptyDescription->setWordWrap(true);
    m_emptyDescription->setMaximumWidth(420);
    emptyLayout->addWidget(m_emptyDescription);
    auto *firstProject = new QPushButton(tr("Criar primeira ilustração"), empty);
    firstProject->setObjectName(QStringLiteral("emptyCreateProjectButton"));
    firstProject->setProperty("primary", true);
    firstProject->setMinimumHeight(42);
    firstProject->setMaximumWidth(240);
    connect(firstProject, &QPushButton::clicked,
            this, &LibraryWindow::createNewDocument);
    emptyLayout->addWidget(firstProject, 0, Qt::AlignHCenter);
    m_stack->addWidget(empty);
    contentLayout->addWidget(m_stack, 1);

    bodyLayout->addWidget(m_content, 1);
    root->addWidget(body, 1);
    setCentralWidget(central);

    statusBar()->setObjectName(QStringLiteral("libraryStatusBar"));
    statusBar()->showMessage(tr("Biblioteca local · Seus projetos permanecem neste computador."));
    setStyleSheet(QStringLiteral(R"(
#libraryRoot { background: #f4f5f7; }
#libraryHeader { background: #20232b; border-bottom: 1px solid #343945; }
#brandName { color: #f4f5f8; font-size: 20px; font-weight: 700; }
#brandCaption { color: #9ba4b5; font-size: 9px; font-weight: 700; letter-spacing: 1px; }
#librarySidebar { background: #eceef2; border-right: 1px solid #dfe2e8; }
#libraryContent { background: #f7f8fa; }
#librarySectionLabel { color: #7d8798; font-size: 10px; font-weight: 700; letter-spacing: 1px; padding: 5px 3px; }
#libraryTitle { color: #252b36; font-size: 28px; font-weight: 700; }
#librarySubtitle { color: #737e90; font-size: 12px; }
#libraryStoragePath { color: #8992a0; font-size: 10px; }
QToolButton, QPushButton { color: #303744; background: #ffffff; border: 1px solid #d9dee7; border-radius: 8px; padding: 8px 13px; font-weight: 600; }
QToolButton:hover, QPushButton:hover { background: #f0f3f8; border-color: #bdc8d8; }
QToolButton:checked { background: #e1e9f8; color: #315b9e; border-color: #bdcce6; }
QToolButton[primary="true"], QPushButton[primary="true"] { background: #376cc0; color: #ffffff; border: 1px solid #376cc0; }
QToolButton[primary="true"]:hover, QPushButton[primary="true"]:hover { background: #2f5fae; }
#newProjectButton { padding-left: 18px; padding-right: 18px; }
QLineEdit, QComboBox { color: #303744; background: #ffffff; border: 1px solid #d9dee7; border-radius: 8px; padding: 7px 10px; }
QLineEdit:focus, QComboBox:focus { border: 1px solid #6793d0; }
#libraryItemCount { color: #8992a0; font-size: 11px; font-weight: 600; }
#projectGrid { background: transparent; border: none; outline: none; padding: 6px; }
#projectGrid::item { color: #303744; background: #ffffff; border: 1px solid #e0e4eb; border-radius: 12px; padding: 8px; margin: 4px; }
#projectGrid::item:hover { background: #fdfefe; border: 1px solid #9fb6d8; }
#projectGrid::item:selected { background: #eaf1fc; border: 2px solid #5b83c1; color: #243b5b; }
#libraryEmptyTitle { color: #2f3744; font-size: 20px; font-weight: 700; }
#libraryEmptyDescription { color: #778293; font-size: 12px; }
#dialogHeading { color: #f4f5f8; font-size: 22px; font-weight: 700; }
#dialogSubheading, #dialogHint { color: #aeb6c4; font-size: 11px; }
#canvasPresetCard { background: #292d37; color: #e7eaf0; border: 1px solid #414957; border-radius: 10px; text-align: left; padding: 12px 16px; font-size: 13px; font-weight: 600; }
#canvasPresetCard:hover { background: #343b49; border-color: #6e89b4; }
#canvasPresetCard:checked { background: #2e4568; border: 2px solid #6d99d8; color: #ffffff; }
#dimensionSeparator { color: #8e98a9; font-size: 16px; font-weight: 700; }
QDialog#newCanvasDialog { background: #20232b; }
QDialog#newCanvasDialog QLabel#librarySectionLabel { color: #9da8bb; }
QDialog#newCanvasDialog QSpinBox, QDialog#newCanvasDialog QComboBox { color: #e7eaf0; background: #292d37; border: 1px solid #414957; border-radius: 7px; padding: 5px 9px; }
QStatusBar { background: #eceef2; color: #7c8798; border-top: 1px solid #dfe2e8; font-size: 10px; }
QMenu { background: #ffffff; color: #303744; border: 1px solid #d9dee7; padding: 5px; }
QMenu::item { padding: 8px 24px; border-radius: 5px; }
QMenu::item:selected { background: #e8effa; }
)"));
}

void LibraryWindow::refreshProjects()
{
    m_projects->clear();
    if (m_currentFolder.isEmpty() || !QDir(m_currentFolder).exists())
        m_currentFolder = m_rootFolder;

    QFileInfoList folders;
    QVector<QFileInfo> projects;

    if (m_recentMode) {
        QDirIterator iterator(m_rootFolder, {QStringLiteral("*.aris")}, QDir::Files,
                              QDirIterator::Subdirectories);
        while (iterator.hasNext())
            projects.push_back(QFileInfo(iterator.next()));
    } else {
        QDir directory(m_currentFolder);
        folders = directory.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot,
                                           QDir::Name | QDir::IgnoreCase);
        const QFileInfoList files = directory.entryInfoList(
            {QStringLiteral("*.aris")}, QDir::Files, QDir::NoSort);
        for (const QFileInfo &file : files)
            projects.push_back(file);
    }

    const int sortMode = m_sort ? m_sort->currentData().toInt() : 0;
    std::sort(projects.begin(), projects.end(), [sortMode](const QFileInfo &a,
                                                           const QFileInfo &b) {
        if (sortMode == 2)
            return a.fileName().compare(b.fileName(), Qt::CaseInsensitive) < 0;
        if (sortMode == 1)
            return a.lastModified() < b.lastModified();
        return a.lastModified() > b.lastModified();
    });

    if (!m_recentMode) {
        for (const QFileInfo &folder : folders) {
            auto *item = new QListWidgetItem(
                style()->standardIcon(QStyle::SP_DirIcon), folder.fileName(), m_projects);
            item->setData(Qt::UserRole, folder.absoluteFilePath());
            item->setData(Qt::UserRole + 1, true);
            item->setToolTip(QDir::toNativeSeparators(folder.absoluteFilePath()));
            item->setSizeHint(QSize(190, 196));
        }
    }

    int index = 0;
    for (const QFileInfo &file : projects) {
        if (index++ >= 80)
            break;
        const QPixmap thumbnail = projectPreview(file.absoluteFilePath(), this);
        auto *item = new QListWidgetItem(QIcon(thumbnail), file.completeBaseName(), m_projects);
        item->setData(Qt::UserRole, file.absoluteFilePath());
        item->setData(Qt::UserRole + 1, false);
        item->setToolTip(tr("%1\nModificado em %2")
            .arg(QDir::toNativeSeparators(file.absoluteFilePath()),
                 QLocale().toString(file.lastModified(), QLocale::ShortFormat)));
        item->setSizeHint(QSize(190, 196));
    }

    filterProjects();
    if (m_countLabel) {
        const int count = m_projects->count();
        m_countLabel->setText(m_recentMode
            ? tr("%1 projetos recentes").arg(count)
            : tr("%1 itens").arg(count));
    }
    if (m_upButton)
        m_upButton->setVisible(!m_recentMode && m_currentFolder != m_rootFolder);
}

void LibraryWindow::filterProjects()
{
    const QString query = m_search ? m_search->text().trimmed() : QString();
    int visible = 0;
    for (int i = 0; i < m_projects->count(); ++i) {
        QListWidgetItem *item = m_projects->item(i);
        const bool match = query.isEmpty()
            || item->text().contains(query, Qt::CaseInsensitive);
        item->setHidden(!match);
        if (match)
            ++visible;
    }

    const bool hasEntries = m_projects->count() > 0;
    const bool showEmpty = visible == 0;
    m_stack->setCurrentIndex(showEmpty ? 1 : 0);
    if (!hasEntries && query.isEmpty()) {
        m_emptyTitle->setText(m_recentMode ? tr("Nenhum projeto recente")
                                           : tr("Sua galeria está vazia"));
        m_emptyDescription->setText(
            tr("Crie sua primeira ilustração ou importe uma imagem para começar."));
    } else if (visible == 0) {
        m_emptyTitle->setText(tr("Nenhum resultado encontrado"));
        m_emptyDescription->setText(tr("Tente outro termo de busca."));
    }
}

void LibraryWindow::setLocation(const QString &folder, bool recent)
{
    m_recentMode = recent;
    m_currentFolder = recent ? m_rootFolder : QDir::cleanPath(folder);
    m_locationLabel->setText(recent ? tr("Projetos abertos ou modificados recentemente")
                                    : (m_currentFolder == m_rootFolder
                                        ? tr("Seus projetos em um só lugar")
                                        : QDir::toNativeSeparators(m_currentFolder)));
    refreshProjects();
}

void LibraryWindow::openEntry(QListWidgetItem *item)
{
    if (!item)
        return;
    const QString path = item->data(Qt::UserRole).toString();
    if (item->data(Qt::UserRole + 1).toBool()) {
        setLocation(path, false);
        return;
    }
    openInEditor(path);
}

void LibraryWindow::createNewDocument()
{
    NewCanvasDialog dialog(this);
    if (dialog.exec() != QDialog::Accepted)
        return;
    openInEditor(QString(), true, dialog.canvasSize(), dialog.backgroundColor());
}

void LibraryWindow::createFolder()
{
    bool accepted = false;
    const QString name = QInputDialog::getText(
        this, tr("Nova pasta"), tr("Nome da pasta:"), QLineEdit::Normal,
        QString(), &accepted).trimmed();
    if (!accepted || name.isEmpty())
        return;
    if (QFileInfo(name).fileName() != name || name == QStringLiteral(".")
        || name == QStringLiteral("..")) {
        QMessageBox::warning(this, tr("Nome inválido"),
                             tr("Escolha um nome simples para a pasta."));
        return;
    }
    if (!QDir(m_currentFolder).mkdir(name)) {
        QMessageBox::warning(this, tr("Não foi possível criar a pasta"),
                             tr("Já existe uma pasta com esse nome ou o local não permite gravação."));
        return;
    }
    refreshProjects();
}

void LibraryWindow::importImage()
{
    const QString path = QFileDialog::getOpenFileName(
        this, tr("Importar imagem"), m_currentFolder,
        tr("Imagens (*.png *.jpg *.jpeg *.bmp);;Todos os arquivos (*)"));
    if (!path.isEmpty())
        openInEditor(path);
}

void LibraryWindow::openInEditor(const QString &path, bool createNew,
                                 const QSize &size, const QColor &background)
{
    if (!createNew) {
        Document validation;
        QString error;
        const bool isProject = QFileInfo(path).suffix().compare(
            QStringLiteral("aris"), Qt::CaseInsensitive) == 0;
        const bool valid = isProject ? FileIO::loadProject(validation, path, &error)
                                     : FileIO::importImage(validation, path, &error);
        if (!valid) {
            QMessageBox::warning(this, tr("Não foi possível abrir o arquivo"), error);
            return;
        }
    }

    auto *editor = new MainWindow;
    editor->setAttribute(Qt::WA_DeleteOnClose);
    const QString saveFolder = m_recentMode ? m_rootFolder : m_currentFolder;
    editor->setDefaultProjectFolder(saveFolder);
    editor->startAutoSave(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
                          + QStringLiteral("/recuperacao"));
    connect(editor, &QObject::destroyed, this, [this] {
        refreshProjects();
        show();
        raise();
        activateWindow();
    });

    if (createNew)
        editor->initializeNewDocument(size, background);
    else
        editor->openPath(path);

    hide();
    editor->show();
    editor->offerRecovery();
}
