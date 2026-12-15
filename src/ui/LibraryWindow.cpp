#include "ui/LibraryWindow.h"
#include "ui/ArtworkViewerDialog.h"
#include "ui/NewCanvasDialog.h"

#include "core/Document.h"
#include "core/FileIO.h"
#include "ui/Icons.h"
#include "ui/AnimatedToolButton.h"
#include "ui/MainWindow.h"
#include "ui/SpeedpaintDialog.h"
#include "ui/VideoExportDialog.h"
#include "core/ProcessRecorder.h"

#include <algorithm>

#include <QApplication>
#include <QButtonGroup>
#include <QCloseEvent>
#include <QComboBox>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QImageReader>
#include <QFormLayout>
#include <QGridLayout>
#include <QGraphicsOpacityEffect>
#include <QPropertyAnimation>
#include <QProgressDialog>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLocale>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QCoreApplication>
#include <QMetaObject>
#include <QThreadPool>
#include <QRunnable>
#include <QMutexLocker>
#include <QMutex>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QScrollArea>
#include <QSet>
#include <QShortcut>
#include <QShowEvent>
#include <QSpinBox>
#include <QSettings>
#include <QStandardPaths>
#include <QStackedWidget>
#include <QStatusBar>
#include <QStyle>
#include <QToolButton>
#include <QVBoxLayout>
#include <QDialogButtonBox>
#include <QDateTime>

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

QString quickWheelUsageScopeForPath(const QString &path)
{
    const QString normalizedPath = QDir::cleanPath(QFileInfo(path).absoluteFilePath());
    return QString::fromLatin1(QCryptographicHash::hash(
        normalizedPath.toUtf8(), QCryptographicHash::Sha256).toHex());
}

void moveQuickWheelUsageSettings(QSettings &settings,
                                 const QString &oldProjectPath,
                                 const QString &newProjectPath)
{
    const QString oldGroup = QStringLiteral("quickWheel/artworkUsage/%1")
        .arg(quickWheelUsageScopeForPath(oldProjectPath));
    const QString newGroup = QStringLiteral("quickWheel/artworkUsage/%1")
        .arg(quickWheelUsageScopeForPath(newProjectPath));
    const QString oldPrefix = oldGroup + QLatin1Char('/');
    const QStringList keys = settings.allKeys();
    for (const QString &key : keys) {
        if (!key.startsWith(oldPrefix))
            continue;
        const QString suffix = key.mid(oldPrefix.size());
        settings.setValue(newGroup + QLatin1Char('/') + suffix, settings.value(key));
    }
    settings.remove(oldGroup);
}

void recordRecentProject(const QString &path)
{
    const QFileInfo file(path);
    if (!file.isFile()
        || file.suffix().compare(QStringLiteral("aris"), Qt::CaseInsensitive) != 0)
        return;

    QSettings settings(QSettings::defaultFormat(), QSettings::UserScope,
                       QStringLiteral("ArisPaint"), QStringLiteral("ArisPaint"));
    QStringList recent = settings.value(
        QStringLiteral("library/recentProjects")).toStringList();
    const QString absolutePath = QDir::cleanPath(file.absoluteFilePath());
    recent.removeAll(absolutePath);
    recent.prepend(absolutePath);
    while (recent.size() > 30)
        recent.removeLast();
    settings.setValue(QStringLiteral("library/recentProjects"), recent);
}

void moveLibraryPathReferences(QSettings &settings,
                               const QString &oldPath,
                               const QString &newPath,
                               bool includeDescendants)
{
    const QString oldRoot = QDir::cleanPath(QFileInfo(oldPath).absoluteFilePath());
    const QString newRoot = QDir::cleanPath(QFileInfo(newPath).absoluteFilePath());

    for (const QString &key : {
             QStringLiteral("library/favoriteProjects"),
             QStringLiteral("library/recentProjects")}) {
        QStringList paths = settings.value(key).toStringList();
        bool changed = false;
        for (QString &storedPath : paths) {
            const QString normalized = QDir::cleanPath(
                QFileInfo(storedPath).absoluteFilePath());
            const bool exactMatch = normalized == oldRoot;
            const bool descendant = includeDescendants
                && normalized.startsWith(oldRoot + QLatin1Char('/'));
            if (!exactMatch && !descendant)
                continue;

            const QString relative = exactMatch
                ? QString() : QDir(oldRoot).relativeFilePath(normalized);
            storedPath = relative.isEmpty()
                ? newRoot : QDir(newRoot).filePath(relative);
            storedPath = QDir::cleanPath(storedPath);
            changed = true;
        }
        if (changed) {
            paths.removeDuplicates();
            settings.setValue(key, paths);
        }
    }
}

QString projectPreviewFingerprint(const QFileInfo &source)
{
    return QStringLiteral("%1|%2|%3")
        .arg(QDir::cleanPath(source.absoluteFilePath()))
        .arg(source.lastModified().toMSecsSinceEpoch())
        .arg(source.size());
}

QString projectPreviewCachePath(const QFileInfo &source)
{
    const QByteArray key = QCryptographicHash::hash(
        projectPreviewFingerprint(source).toUtf8(), QCryptographicHash::Sha256).toHex();
    const QString cacheDirectory = QDir(
        QStandardPaths::writableLocation(QStandardPaths::CacheLocation))
        .filePath(QStringLiteral("thumbnails"));
    return QDir(cacheDirectory).filePath(QString::fromLatin1(key) + QStringLiteral(".png"));
}

QMutex &projectPreviewJobsMutex()
{
    static QMutex mutex;
    return mutex;
}

QSet<QString> &activeProjectPreviewJobs()
{
    static QSet<QString> jobs;
    return jobs;
}

QThreadPool &projectPreviewThreadPool()
{
    static QThreadPool pool;
    static const bool configured = [] {
        pool.setMaxThreadCount(1);
        pool.setExpiryTimeout(30000);
        return true;
    }();
    Q_UNUSED(configured);
    return pool;
}

void paintCheckerboard(QPainter &painter, const QRect &area)
{
    constexpr int cell = 8;
    painter.save();
    painter.setClipRect(area);
    for (int y = area.top(); y <= area.bottom(); y += cell) {
        for (int x = area.left(); x <= area.right(); x += cell) {
            const bool alternate = ((x - area.left()) / cell + (y - area.top()) / cell) % 2 == 0;
            painter.fillRect(QRect(x, y, cell, cell),
                             alternate ? QColor("#f0f1f4") : QColor("#dfe2e7"));
        }
    }
    painter.restore();
}

QPixmap folderPixmap()
{
    QPixmap pixmap(144, 128);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor("#5a4cc4"));
    painter.drawRoundedRect(QRectF(20, 24, 52, 24), 8, 8);
    painter.drawRoundedRect(QRectF(20, 34, 104, 72), 9, 9);
    painter.setBrush(QColor("#8476f5"));
    painter.drawRoundedRect(QRectF(20, 46, 104, 62), 9, 9);
    return pixmap;
}

QImage renderProjectPreview(const QString &path)
{
    QImage preview(144, 128, QImage::Format_ARGB32_Premultiplied);
    preview.fill(Qt::transparent);

    Document document;
    QString error;
    if (!FileIO::loadProject(document, path, &error))
        return {};

    const QImage art = document.composite();
    if (art.isNull())
        return {};

    const QSize fitted = art.size().scaled(preview.size() - QSize(12, 12),
                                           Qt::KeepAspectRatio);
    const QRect target(QPoint((preview.width() - fitted.width()) / 2,
                              (preview.height() - fitted.height()) / 2), fitted);
    QPainter painter(&preview);
    // O quadriculado fica somente sob a página: assim a miniatura mostra a
    // proporção real e o que é transparente no desenho.
    paintCheckerboard(painter, target);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.drawImage(target, art);
    // Contorno fino: uma página branca não pode sumir no cartão branco.
    painter.setPen(QPen(QColor("#55527a"), 1));
    painter.setBrush(Qt::NoBrush);
    painter.drawRect(target.adjusted(0, 0, -1, -1));
    painter.end();
    return preview;
}

QPixmap projectPreview(const QString &path)
{
    const QFileInfo source(path);
    const QString cachePath = projectPreviewCachePath(source);
    // O cache tem dimensões fixas. Confere o cabeçalho antes de decodificar:
    // arquivos PNG corrompidos ou substituídos não podem disparar alocações enormes.
    QImageReader cacheReader(cachePath);
    if (cacheReader.size() == QSize(144, 128)) {
        const QImage cachedImage = cacheReader.read();
        if (!cachedImage.isNull() && cachedImage.pixelColor(0, 0).alpha() == 0)
            return QPixmap::fromImage(cachedImage);
    }

    // A grade fica disponível imediatamente; a composição do projeto é feita em segundo plano.
    QPixmap placeholder(144, 128);
    placeholder.fill(Qt::transparent);
    {
        QPainter painter(&placeholder);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(QPen(QColor("#b8c0cc"), 2));
        painter.setBrush(QColor("#ffffff"));
        const QRect page(50, 31, 44, 62);
        painter.drawRoundedRect(page, 4, 4);
        painter.setPen(QPen(QColor("#d0d5dd"), 2));
        painter.drawLine(59, 47, 85, 47);
        painter.drawLine(59, 56, 85, 56);
        painter.drawLine(59, 65, 78, 65);
    }

    const QString fingerprint = projectPreviewFingerprint(source);
    {
        QMutexLocker locker(&projectPreviewJobsMutex());
        if (activeProjectPreviewJobs().contains(cachePath))
            return placeholder;
        activeProjectPreviewJobs().insert(cachePath);
    }

    projectPreviewThreadPool().start(QRunnable::create(
        [path, cachePath, fingerprint] {
            const QImage image = renderProjectPreview(path);
            if (!image.isNull()) {
                QDir().mkpath(QFileInfo(cachePath).absolutePath());
                image.save(cachePath, "PNG");
            }

            {
                QMutexLocker locker(&projectPreviewJobsMutex());
                activeProjectPreviewJobs().remove(cachePath);
            }

            if (image.isNull() || !QCoreApplication::instance())
                return;

            // Atualiza todas as janelas de biblioteca que ainda exibem este projeto.
            QMetaObject::invokeMethod(QCoreApplication::instance(),
                [path, fingerprint, image] {
                    const QFileInfo currentSource(path);
                    if (!currentSource.exists()
                        || projectPreviewFingerprint(currentSource) != fingerprint)
                        return;

                    const QString normalizedPath = QDir::cleanPath(
                        currentSource.absoluteFilePath());
                    const QIcon thumbnail(QPixmap::fromImage(image));
                    // Mais de uma janela pode ter solicitado a mesma miniatura durante o processamento.
                    for (QWidget *topLevel : QApplication::topLevelWidgets()) {
                        auto *grid = topLevel->findChild<QListWidget *>(
                            QStringLiteral("projectGrid"));
                        if (!grid)
                            continue;
                        for (int i = 0; i < grid->count(); ++i) {
                            QListWidgetItem *item = grid->item(i);
                            if (item->data(Qt::UserRole + 1).toBool())
                                continue;
                            const QString itemPath = QDir::cleanPath(
                                QFileInfo(item->data(Qt::UserRole).toString()).absoluteFilePath());
                            if (itemPath == normalizedPath)
                                item->setIcon(thumbnail);
                        }
                    }
                }, Qt::QueuedConnection);
        }));
    return placeholder;
}


} // namespace

LibraryWindow::LibraryWindow(const QString &libraryFolder, QWidget *parent)
    : QMainWindow(parent)
{
    QApplication::setQuitOnLastWindowClosed(false);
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

    auto *openButton = new AnimatedToolButton(header);
    openButton->setAccentColor(QColor("#7c6cf2"));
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
        auto *button = new AnimatedToolButton(sidebar);
        button->setAccentColor(QColor("#7c6cf2"));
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
    auto *favoritesButton = makeNavButton(tr("Favoritos"), QStringLiteral("libraryFavoritesButton"));
    sideLayout->addWidget(libraryButton);
    sideLayout->addWidget(recentButton);
    sideLayout->addWidget(favoritesButton);
    connect(libraryButton, &QToolButton::clicked, this,
            [this, libraryButton, recentButton, favoritesButton] {
        libraryButton->setChecked(true);
        recentButton->setChecked(false);
        favoritesButton->setChecked(false);
        setLocation(m_rootFolder, false, false);
    });
    connect(recentButton, &QToolButton::clicked, this,
            [this, libraryButton, recentButton, favoritesButton] {
        libraryButton->setChecked(false);
        recentButton->setChecked(true);
        favoritesButton->setChecked(false);
        setLocation(m_rootFolder, true, false);
    });
    connect(favoritesButton, &QToolButton::clicked, this,
            [this, libraryButton, recentButton, favoritesButton] {
        libraryButton->setChecked(false);
        recentButton->setChecked(false);
        favoritesButton->setChecked(true);
        setLocation(m_rootFolder, false, true);
    });

    sideLayout->addSpacing(18);
    sideLayout->addWidget(makeSectionLabel(tr("LOCAL DE ARMAZENAMENTO"), sidebar));
    m_storagePath = new QLabel(QDir::toNativeSeparators(m_rootFolder), sidebar);
    m_storagePath->setObjectName(QStringLiteral("libraryStoragePath"));
    m_storagePath->setWordWrap(true);
    sideLayout->addWidget(m_storagePath);
    sideLayout->addStretch();

    auto *folderButton = new AnimatedToolButton(sidebar);
    folderButton->setAccentColor(QColor("#7c6cf2"));
    folderButton->setObjectName(QStringLiteral("openLibraryFolderButton"));
    folderButton->setText(tr("Alterar pasta…"));
    folderButton->setToolButtonStyle(Qt::ToolButtonTextOnly);
    folderButton->setMinimumHeight(36);
    connect(folderButton, &QToolButton::clicked, this,
            [this, libraryButton, recentButton, favoritesButton] {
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
            favoritesButton->setChecked(false);
            setLocation(m_rootFolder, false, false);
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

    auto *importButton = new AnimatedToolButton(m_content);
    importButton->setAccentColor(QColor("#7c6cf2"));
    importButton->setText(tr("Importar imagem"));
    importButton->setToolButtonStyle(Qt::ToolButtonTextOnly);
    importButton->setObjectName(QStringLiteral("importImageButton"));
    importButton->setMinimumHeight(40);
    connect(importButton, &QToolButton::clicked, this, &LibraryWindow::importImage);
    titleRow->addWidget(importButton);

    m_newButton = new AnimatedToolButton(m_content);
    static_cast<AnimatedToolButton *>(m_newButton)->setPrimary(true);
    static_cast<AnimatedToolButton *>(m_newButton)->setAccentColor(QColor("#7c6cf2"));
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

    auto *newShortcut = new QShortcut(QKeySequence::New, this);
    newShortcut->setObjectName(QStringLiteral("libraryNewShortcut"));
    connect(newShortcut, &QShortcut::activated,
            this, &LibraryWindow::createNewDocument);

    contentLayout->addLayout(titleRow);

    m_quickStart = buildQuickStart(m_content);
    contentLayout->addWidget(m_quickStart);

    auto *toolbar = new QHBoxLayout;
    m_upButton = new AnimatedToolButton(m_content);
    m_upButton->setAccentColor(QColor("#7c6cf2"));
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
    auto *findShortcut = new QShortcut(QKeySequence::Find, this);
    findShortcut->setObjectName(QStringLiteral("libraryFindShortcut"));
    connect(findShortcut, &QShortcut::activated, this, [this] {
        m_search->setFocus(Qt::ShortcutFocusReason);
        m_search->selectAll();
    });
    toolbar->addWidget(m_search, 1);

    m_sort = new QComboBox(m_content);
    m_sort->setObjectName(QStringLiteral("librarySortCombo"));
    m_sort->addItem(tr("Mais recentes"), 0);
    m_sort->addItem(tr("Mais antigos"), 1);
    m_sort->addItem(tr("Nome"), 2);
    m_sort->setMinimumHeight(36);
    QSettings librarySettings(QSettings::defaultFormat(), QSettings::UserScope,
                              QStringLiteral("ArisPaint"), QStringLiteral("ArisPaint"));
    const int savedSort = librarySettings.value(
        QStringLiteral("library/sortMode"), 0).toInt();
    m_sort->setCurrentIndex(qBound(0, savedSort, m_sort->count() - 1));
    connect(m_sort, qOverload<int>(&QComboBox::currentIndexChanged),
            this, [this](int index) {
        QSettings settings(QSettings::defaultFormat(), QSettings::UserScope,
                           QStringLiteral("ArisPaint"), QStringLiteral("ArisPaint"));
        settings.setValue(QStringLiteral("library/sortMode"), index);
        refreshProjects();
    });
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
    connect(m_projects, &QListWidget::itemActivated,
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
        const auto offer = [&menu](const QString &text, ItemAction action) {
            menu.addAction(text)->setData(int(action));
        };
        offer(isFolder ? tr("Abrir pasta") : tr("Visualizar"), ItemAction::Open);
        if (!isFolder) {
            offer(tr("Editar"), ItemAction::Edit);
            if (QFileInfo::exists(path + QStringLiteral(".speedpaint")))
                offer(tr("Assistir speedpaint…"), ItemAction::Speedpaint);
            offer(isFavorite(path) ? tr("Remover dos favoritos")
                                   : tr("Adicionar aos favoritos"), ItemAction::Favorite);
            offer(tr("Duplicar"), ItemAction::Duplicate);
        }
        offer(tr("Renomear"), ItemAction::Rename);
        if (!isFolder)
            offer(tr("Excluir projeto"), ItemAction::Delete);
        if (const QAction *chosen = menu.exec(m_projects->viewport()->mapToGlobal(position)))
            runItemAction(item, ItemAction(chosen->data().toInt()));
    });
    m_stack->addWidget(m_projects);

    auto *empty = new QWidget(m_stack);
    auto *emptyLayout = new QVBoxLayout(empty);
    emptyLayout->setAlignment(Qt::AlignCenter);
    emptyLayout->setSpacing(12);
    auto *emptyIcon = new QLabel(empty);
    emptyIcon->setPixmap(folderPixmap().scaled(QSize(88, 78), Qt::KeepAspectRatio,
                                              Qt::SmoothTransformation));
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
    auto *firstProject = new AnimatedToolButton(empty);
    firstProject->setPrimary(true);
    firstProject->setAccentColor(QColor("#7c6cf2"));
    firstProject->setText(tr("Criar primeira ilustração"));
    firstProject->setToolButtonStyle(Qt::ToolButtonTextOnly);
    firstProject->setObjectName(QStringLiteral("emptyCreateProjectButton"));
    firstProject->setProperty("primary", true);
    firstProject->setMinimumHeight(42);
    firstProject->setMaximumWidth(240);
    connect(firstProject, &QToolButton::clicked,
            this, &LibraryWindow::createNewDocument);
    emptyLayout->addWidget(firstProject, 0, Qt::AlignHCenter);
    m_stack->addWidget(empty);
    m_stackOpacityEffect = new QGraphicsOpacityEffect(m_stack);
    m_stackOpacityEffect->setOpacity(1.0);
    m_stack->setGraphicsEffect(m_stackOpacityEffect);
    auto *browser = new QHBoxLayout;
    browser->setSpacing(14);
    browser->addWidget(m_stack, 1);
    m_inspector = buildInspector(m_content);
    browser->addWidget(m_inspector);
    contentLayout->addLayout(browser, 1);
    connect(m_projects, &QListWidget::itemSelectionChanged,
            this, &LibraryWindow::updateInspector);

    bodyLayout->addWidget(m_content, 1);
    root->addWidget(body, 1);
    setCentralWidget(central);

    statusBar()->setObjectName(QStringLiteral("libraryStatusBar"));
    statusBar()->showMessage(tr("Biblioteca local · Seus projetos permanecem neste computador."));
    setStyleSheet(QStringLiteral(R"(
#libraryRoot, #libraryContent { background: #14131c; }
#libraryHeader { background: #1b1a26; border-bottom: 1px solid #2d2b40; }
#brandName { color: #f6f5ff; font-size: 20px; font-weight: 700; }
#brandCaption { color: #a19db9; font-size: 9px; font-weight: 700; letter-spacing: 1px; }
#librarySidebar { background: #1b1a26; border-right: 1px solid #2d2b40; }
#librarySectionLabel { color: #a19db9; font-size: 10px; font-weight: 700; letter-spacing: 1px; padding: 5px 3px; }
#libraryTitle { color: #f6f5ff; font-size: 26px; font-weight: 700; }
#librarySubtitle { color: #a19db9; font-size: 12px; }
#libraryStoragePath { color: #8d89ab; font-size: 10px; }
QToolButton, QPushButton { color: #ecebf5; background: #252436; border: 1px solid #36344b; border-radius: 12px; padding: 8px 13px; font-weight: 600; }
QToolButton:hover, QPushButton:hover { background: #2f2d45; border-color: #55527a; }
QToolButton:checked { background: #3a3368; color: #ffffff; border-color: #8c7cff; }
QToolButton[primary="true"], QPushButton[primary="true"] { background: qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 #6f61f0, stop:1 #a45ae0); color: #ffffff; border: 1px solid #9d90ff; }
QToolButton[primary="true"]:hover, QPushButton[primary="true"]:hover { background: qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 #8173ff, stop:1 #b56cf0); }
#newProjectButton { padding-left: 18px; padding-right: 18px; min-width: 112px; }
#newProjectButton::menu-button { width: 32px; border: none; }
QToolButton#quickStartCard { text-align: left; border-radius: 16px; padding: 8px 14px; }
QToolButton#quickStartCard:hover { background: #312c5a; border-color: #9d90ff; }
QLineEdit, QComboBox { color: #ecebf5; background: #252436; border: 1px solid #36344b; border-radius: 12px; padding: 7px 12px; }
QLineEdit:focus, QComboBox:focus { border: 1px solid #9d90ff; }
#libraryItemCount { color: #8d89ab; font-size: 11px; font-weight: 600; }
#projectGrid { background: transparent; border: none; outline: none; padding: 0; }
#projectGrid::item { color: #ecebf5; background: #252436; border: 1px solid #36344b; border-radius: 16px; padding: 8px; margin: 4px; }
#projectGrid::item:hover { background: #2c2b41; border: 1px solid #6a6692; }
#projectGrid::item:selected { background: #332d5c; border: 2px solid #9d90ff; color: #ffffff; }
#libraryInspector { background: #1f1e2c; border: 1px solid #36344b; border-radius: 18px; }
#libraryInspector QPushButton { padding: 4px 8px; min-height: 20px; }
#inspectorName { color: #f6f5ff; font-size: 15px; font-weight: 700; }
#inspectorInfo { color: #a19db9; font-size: 11px; }
#libraryEmptyTitle { color: #f6f5ff; font-size: 20px; font-weight: 700; }
#libraryEmptyDescription { color: #a19db9; font-size: 12px; }
#dialogHeading { color: #f6f5ff; font-size: 22px; font-weight: 700; }
#dialogSubheading, #dialogHint { color: #a19db9; font-size: 11px; }
#canvasPresetCard { background: #252436; color: #ecebf5; border: 1px solid #403e5a; border-radius: 12px; text-align: left; padding: 12px 16px; font-size: 13px; font-weight: 600; }
#canvasPresetCard:hover { background: #2f2d45; border-color: #6a6692; }
#newCanvasFolder, #newCanvasImport, #newCanvasSwap { color: #ecebf5; background: #252436; border: 1px solid #403e5a; border-radius: 11px; padding: 5px 10px; }
#canvasPresetCard:checked { background: #3a3368; border: 2px solid #9d90ff; color: #ffffff; }
#dimensionSeparator { color: #a19db9; font-size: 16px; font-weight: 700; }
QDialog#newCanvasDialog { background: #1b1a26; }
QDialog#newCanvasDialog QLabel#librarySectionLabel { color: #a19db9; }
QDialog#newCanvasDialog QSpinBox, QDialog#newCanvasDialog QComboBox { color: #ecebf5; background: #252436; border: 1px solid #403e5a; border-radius: 9px; padding: 5px 9px; }
QStatusBar { background: #1b1a26; color: #8d89ab; border-top: 1px solid #2d2b40; font-size: 10px; }
QMenu { background: #252436; color: #ecebf5; border: 1px solid #47445f; padding: 6px; }
QMenu::item { padding: 8px 24px; border-radius: 7px; }
QMenu::item:selected { background: #453c80; }
)"));;
}

void LibraryWindow::refreshProjects()
{
    m_projects->clear();
    if (m_currentFolder.isEmpty() || !QDir(m_currentFolder).exists())
        m_currentFolder = m_rootFolder;

    QFileInfoList folders;
    QVector<QFileInfo> projects;

    if (m_recentMode || m_favoritesMode) {
        QSettings settings(QSettings::defaultFormat(), QSettings::UserScope,
                           QStringLiteral("ArisPaint"), QStringLiteral("ArisPaint"));
        const QString settingsKey = m_recentMode
            ? QStringLiteral("library/recentProjects")
            : QStringLiteral("library/favoriteProjects");
        const QStringList storedPaths = settings.value(settingsKey).toStringList();
        QStringList validPaths;
        validPaths.reserve(storedPaths.size());

        for (const QString &path : storedPaths) {
            const QFileInfo file(path);
            if (!file.exists() || !file.isFile()
                || file.suffix().compare(QStringLiteral("aris"), Qt::CaseInsensitive) != 0)
                continue;

            const QString absolutePath = QDir::cleanPath(file.absoluteFilePath());
            if (validPaths.contains(absolutePath))
                continue;

            validPaths.append(absolutePath);
            projects.push_back(QFileInfo(absolutePath));
            if (projects.size() >= 100)
                break;
        }

        // Remove arquivos apagados e caminhos repetidos sem alterar a ordem restante.
        if (validPaths != storedPaths)
            settings.setValue(settingsKey, validPaths);
    } else {
        QDir directory(m_currentFolder);
        folders = directory.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot,
                                           QDir::Name | QDir::IgnoreCase);
        const QFileInfoList files = directory.entryInfoList(
            {QStringLiteral("*.aris")}, QDir::Files, QDir::NoSort);
        for (const QFileInfo &file : files)
            projects.push_back(file);
    }

    // Recentes e Favoritos preservam a ordem do usuário; a galeria usa a ordenação escolhida.
    if (!m_recentMode && !m_favoritesMode) {
        const int sortMode = m_sort ? m_sort->currentData().toInt() : 0;
        std::sort(projects.begin(), projects.end(), [sortMode](const QFileInfo &a,
                                                               const QFileInfo &b) {
            if (sortMode == 2)
                return a.fileName().compare(b.fileName(), Qt::CaseInsensitive) < 0;
            if (sortMode == 1)
                return a.lastModified() < b.lastModified();
            return a.lastModified() > b.lastModified();
        });
    }

    if (!m_recentMode && !m_favoritesMode) {
        for (const QFileInfo &folder : folders) {
            auto *item = new QListWidgetItem(
                QIcon(folderPixmap()), folder.fileName(), m_projects);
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
        const QPixmap thumbnail = projectPreview(file.absoluteFilePath());
        auto *item = new QListWidgetItem(QIcon(thumbnail), file.completeBaseName(), m_projects);
        item->setData(Qt::UserRole, file.absoluteFilePath());
        item->setData(Qt::UserRole + 1, false);
        item->setToolTip(tr("%1\nModificado em %2")
            .arg(QDir::toNativeSeparators(file.absoluteFilePath()),
                 QLocale().toString(file.lastModified(), QLocale::ShortFormat)));
        item->setSizeHint(QSize(190, 196));
    }

    filterProjects();
    updateInspector();
    if (m_quickStart)
        m_quickStart->setVisible(!m_recentMode && !m_favoritesMode);
    if (m_upButton)
        m_upButton->setVisible(!m_recentMode && !m_favoritesMode
                               && m_currentFolder != m_rootFolder);
}

void LibraryWindow::setStackPageAnimated(int index)
{
    if (!m_stack || !m_stackOpacityEffect)
        return;
    if (m_stackAnimation) {
        m_stackAnimation->stop();
        m_stackAnimation->deleteLater();
        m_stackAnimation = nullptr;
    }
    if (m_stack->currentIndex() == index) {
        m_stackOpacityEffect->setOpacity(1.0);
        return;
    }

    auto *fadeOut = new QPropertyAnimation(m_stackOpacityEffect, "opacity", this);
    m_stackAnimation = fadeOut;
    fadeOut->setDuration(90);
    fadeOut->setStartValue(m_stackOpacityEffect->opacity());
    fadeOut->setEndValue(0.0);
    fadeOut->setEasingCurve(QEasingCurve::OutCubic);
    connect(fadeOut, &QPropertyAnimation::finished, this, [this, index, fadeOut] {
        if (m_stack)
            m_stack->setCurrentIndex(index);
        auto *fadeIn = new QPropertyAnimation(m_stackOpacityEffect, "opacity", this);
        m_stackAnimation = fadeIn;
        fadeIn->setDuration(150);
        fadeIn->setStartValue(0.0);
        fadeIn->setEndValue(1.0);
        fadeIn->setEasingCurve(QEasingCurve::OutCubic);
        connect(fadeIn, &QPropertyAnimation::finished, this, [this, fadeIn] {
            if (m_stackAnimation == fadeIn)
                m_stackAnimation = nullptr;
            fadeIn->deleteLater();
        });
        fadeIn->start();
        fadeOut->deleteLater();
    });
    fadeOut->start();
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

    const int total = m_projects->count();
    if (m_countLabel) {
        const QString category = m_recentMode ? tr("projetos recentes")
            : (m_favoritesMode ? tr("projetos favoritos") : tr("itens"));
        if (query.isEmpty()) {
            m_countLabel->setText(tr("%1 %2").arg(total).arg(category));
        } else {
            const QString resultWord = visible == 1 ? tr("resultado") : tr("resultados");
            m_countLabel->setText(tr("%1 %2 de %3 %4")
                .arg(visible).arg(resultWord).arg(total).arg(category));
        }
    }

    const bool hasEntries = total > 0;
    const bool showEmpty = visible == 0;
    setStackPageAnimated(showEmpty ? 1 : 0);
    if (!hasEntries && query.isEmpty()) {
        m_emptyTitle->setText(m_recentMode ? tr("Nenhum projeto recente")
            : (m_favoritesMode ? tr("Nenhum favorito ainda")
                               : tr("Sua galeria está vazia")));
        m_emptyDescription->setText(m_favoritesMode
            ? tr("Adicione projetos aos favoritos pelo menu de contexto de cada desenho.")
            : tr("Crie sua primeira ilustração ou importe uma imagem para começar."));
    } else if (visible == 0) {
        m_emptyTitle->setText(tr("Nenhum resultado encontrado"));
        m_emptyDescription->setText(tr("Tente outro termo de busca."));
    }
}

void LibraryWindow::setLocation(const QString &folder, bool recent, bool favorites)
{
    m_recentMode = recent;
    m_favoritesMode = favorites;
    m_currentFolder = (recent || favorites) ? m_rootFolder : QDir::cleanPath(folder);
    m_locationLabel->setText(recent ? tr("Projetos abertos recentemente")
        : (favorites ? tr("Seus projetos marcados como favoritos")
            : (m_currentFolder == m_rootFolder
                ? tr("Seus projetos em um só lugar")
                : QDir::toNativeSeparators(m_currentFolder))));
    refreshProjects();
}

bool LibraryWindow::isFavorite(const QString &path) const
{
    const QSettings settings(QSettings::defaultFormat(), QSettings::UserScope,
                             QStringLiteral("ArisPaint"), QStringLiteral("ArisPaint"));
    return settings.value(QStringLiteral("library/favoriteProjects")).toStringList()
        .contains(QDir::cleanPath(QFileInfo(path).absoluteFilePath()));
}

void LibraryWindow::runItemAction(QListWidgetItem *item, ItemAction action)
{
    if (!item)
        return;
    const QString path = item->data(Qt::UserRole).toString();
    const QString normalizedPath = QDir::cleanPath(QFileInfo(path).absoluteFilePath());
    const bool isFolder = item->data(Qt::UserRole + 1).toBool();
    QSettings settings(QSettings::defaultFormat(), QSettings::UserScope,
                       QStringLiteral("ArisPaint"), QStringLiteral("ArisPaint"));
    QStringList favorites = settings.value(
        QStringLiteral("library/favoriteProjects")).toStringList();
    const bool wasFavorite = favorites.contains(normalizedPath);
    if (action == ItemAction::Open) {
        openEntry(item);
        return;
    }
    if (action == ItemAction::Edit) {
        openInEditor(path);
        return;
    }
    if (action == ItemAction::Speedpaint) {
        ProcessRecorder recorder;
        QString recordingError;
        const QString archivePath = path + QStringLiteral(".speedpaint");
        if (!recorder.loadArchive(archivePath, &recordingError)) {
            QMessageBox::warning(this, tr("Não foi possível abrir o speedpaint"),
                                 recordingError);
        } else {
            SpeedpaintDialog dialog(recorder, this);
            dialog.exec();
        }
        return;
    }
    if (action == ItemAction::Duplicate) {
        const QFileInfo info(path);
        QString target;
        for (int copy = 1; target.isEmpty() || QFileInfo::exists(target); ++copy) {
            target = info.dir().filePath(copy == 1
                ? tr("%1 (cópia).%2").arg(info.completeBaseName(), info.suffix())
                : tr("%1 (cópia %2).%3").arg(info.completeBaseName(),
                                             QString::number(copy), info.suffix()));
        }
        if (!QFile::copy(path, target))
            QMessageBox::warning(this, tr("Não foi possível duplicar"),
                                 tr("O local não permite gravação."));
        refreshProjects();
        return;
    }
    if (action == ItemAction::Favorite) {
        favorites.removeAll(normalizedPath);
        if (!wasFavorite)
            favorites.prepend(normalizedPath);
        while (favorites.size() > 100)
            favorites.removeLast();
        settings.setValue(QStringLiteral("library/favoriteProjects"), favorites);
        refreshProjects();
        return;
    }
    if (action == ItemAction::Rename) {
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
        const bool renamed = isFolder ? info.dir().rename(info.fileName(), targetName)
                                      : QFile::rename(path, target);
        if (!renamed) {
            QMessageBox::warning(this, tr("Não foi possível renomear"),
                                 tr("O destino já existe ou não permite gravação."));
        } else if (!isFolder) {
            const QString oldArchive = path + QStringLiteral(".speedpaint");
            const QString newArchive = target + QStringLiteral(".speedpaint");
            if (QFileInfo::exists(oldArchive) && !QFile::rename(oldArchive, newArchive)) {
                QMessageBox::warning(this, tr("Speedpaint não renomeado"),
                    tr("O projeto foi renomeado, mas o arquivo de speedpaint permaneceu "
                       "com o nome antigo."));
            }
            moveQuickWheelUsageSettings(settings, path, target);
            moveLibraryPathReferences(settings, path, target, false);
        } else {
            // Renomear uma pasta preserva os históricos de uso e as listas da biblioteca.
            moveLibraryPathReferences(settings, path, target, true);
            QDirIterator projects(target, {QStringLiteral("*.aris")},
                                  QDir::Files, QDirIterator::Subdirectories);
            while (projects.hasNext()) {
                const QString newProjectPath = projects.next();
                const QString relativePath = QDir(target).relativeFilePath(newProjectPath);
                const QString oldProjectPath = QDir(path).filePath(relativePath);
                moveQuickWheelUsageSettings(settings, oldProjectPath, newProjectPath);
            }
        }
        refreshProjects();
        return;
    }
    if (action == ItemAction::Delete
        && QMessageBox::question(this, tr("Excluir projeto"),
            tr("Excluir “%1”? Esta ação não pode ser desfeita.")
                .arg(QFileInfo(path).fileName()),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes) {
        if (!QFile::remove(path)) {
            QMessageBox::warning(this, tr("Não foi possível excluir"),
                                 tr("O arquivo não pôde ser removido."));
        } else {
            const QString archivePath = path + QStringLiteral(".speedpaint");
            if (QFileInfo::exists(archivePath) && !QFile::remove(archivePath)) {
                QMessageBox::warning(this, tr("Speedpaint não removido"),
                    tr("O projeto foi excluído, mas o arquivo de speedpaint permaneceu "
                       "no armazenamento."));
            }
            for (const QString &key : {
                     QStringLiteral("library/favoriteProjects"),
                     QStringLiteral("library/recentProjects")}) {
                QStringList paths = settings.value(key).toStringList();
                paths.removeAll(normalizedPath);
                settings.setValue(key, paths);
            }
            settings.remove(QStringLiteral("quickWheel/artworkUsage/%1")
                .arg(quickWheelUsageScopeForPath(path)));
        }
        refreshProjects();
    }
}

// Painel de detalhes: acompanha o desenho selecionado.
QWidget *LibraryWindow::buildInspector(QWidget *parent)
{
    auto *panel = new QFrame(parent);
    panel->setObjectName(QStringLiteral("libraryInspector"));
    panel->setFixedWidth(232);
    auto *layout = new QVBoxLayout(panel);
    layout->setContentsMargins(16, 16, 16, 16);
    layout->setSpacing(8);
    m_inspectorPreview = new QLabel(panel);
    m_inspectorPreview->setAlignment(Qt::AlignCenter);
    m_inspectorPreview->setFixedHeight(104);
    layout->addWidget(m_inspectorPreview);
    m_inspectorName = new QLabel(panel);
    m_inspectorName->setObjectName(QStringLiteral("inspectorName"));
    m_inspectorName->setWordWrap(true);
    layout->addWidget(m_inspectorName);
    m_inspectorInfo = new QLabel(panel);
    m_inspectorInfo->setObjectName(QStringLiteral("inspectorInfo"));
    m_inspectorInfo->setWordWrap(true);
    layout->addWidget(m_inspectorInfo);
    layout->addSpacing(6);
    // Ações principais ocupam a largura toda; as demais ficam em pares para o
    // painel caber mesmo em telas baixas.
    auto *pairs = new QGridLayout;
    pairs->setSpacing(6);
    const auto add = [this, panel](const QString &text, const char *name, ItemAction action) {
        auto *button = new QPushButton(text, panel);
        button->setObjectName(QLatin1String(name));
        connect(button, &QPushButton::clicked, this, [this, action] {
            runItemAction(m_projects->currentItem(), action);
        });
        return button;
    };
    QPushButton *edit = add(tr("Editar"), "inspectorEdit", ItemAction::Edit);
    edit->setProperty("primary", true);
    layout->addWidget(edit);
    layout->addWidget(add(tr("Visualizar"), "inspectorView", ItemAction::Open));
    m_inspectorFavorite = add(QString(), "inspectorFavorite", ItemAction::Favorite);
    layout->addWidget(m_inspectorFavorite);
    pairs->addWidget(add(tr("Duplicar"), "inspectorDuplicate", ItemAction::Duplicate), 0, 0);
    pairs->addWidget(add(tr("Renomear"), "inspectorRename", ItemAction::Rename), 0, 1);
    layout->addLayout(pairs);
    layout->addWidget(add(tr("Excluir"), "inspectorDelete", ItemAction::Delete));
    layout->addStretch();
    panel->hide();
    return panel;
}

void LibraryWindow::updateInspector()
{
    if (!m_inspector)
        return;
    const QList<QListWidgetItem *> selected = m_projects->selectedItems();
    QListWidgetItem *item = selected.isEmpty() ? nullptr : selected.first();
    if (!item || item->isHidden() || item->data(Qt::UserRole + 1).toBool()) {
        m_inspector->hide();
        return;
    }
    const QString path = item->data(Qt::UserRole).toString();
    const QFileInfo file(path);
    m_inspectorPreview->setPixmap(item->icon().pixmap(QSize(117, 104)));
    m_inspectorName->setText(file.completeBaseName());
    m_inspectorInfo->setText(tr("Modificado em %1\n%2")
        .arg(QLocale().toString(file.lastModified(), QLocale::ShortFormat),
             QLocale().formattedDataSize(file.size())));
    m_inspectorFavorite->setText(isFavorite(path) ? tr("Remover dos favoritos")
                                                  : tr("Favoritar"));
    m_inspector->show();
}

// Atalhos de criação: um clique abre a tela no formato escolhido.
QWidget *LibraryWindow::buildQuickStart(QWidget *parent)
{
    auto *strip = new QWidget(parent);
    strip->setObjectName(QStringLiteral("quickStart"));
    auto *layout = new QHBoxLayout(strip);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(10);
    const auto card = [strip, layout](const QString &text, const QSize &shape) {
        QPixmap pixmap(40, 40);
        pixmap.fill(Qt::transparent);
        {
            QPainter painter(&pixmap);
            painter.setRenderHint(QPainter::Antialiasing);
            painter.setPen(QPen(QColor("#b0a6ff"), 2));
            painter.setBrush(QColor(124, 108, 242, 60));
            const QSizeF size = QSizeF(shape).scaled(QSizeF(34, 34), Qt::KeepAspectRatio);
            painter.drawRoundedRect(QRectF(QPointF(20 - size.width() / 2,
                                                   20 - size.height() / 2), size), 4, 4);
        }
        auto *button = new QToolButton(strip);
        button->setObjectName(QStringLiteral("quickStartCard"));
        button->setText(text);
        button->setIcon(QIcon(pixmap));
        button->setIconSize(pixmap.size());
        button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        button->setMinimumHeight(64);
        button->setCursor(Qt::PointingHandCursor);
        layout->addWidget(button);
        return button;
    };
    struct Preset { QString name; QSize size; };
    for (const Preset &preset : {Preset{tr("Paisagem"), QSize(1920, 1080)},
                                 Preset{tr("Quadrado"), QSize(2048, 2048)},
                                 Preset{tr("Folha A4"), QSize(2480, 3508)}}) {
        QToolButton *button = card(tr("%1\n%2 × %3").arg(preset.name)
            .arg(preset.size.width()).arg(preset.size.height()), preset.size);
        connect(button, &QToolButton::clicked, this, [this, size = preset.size] {
            openInEditor(QString(), true, size, Qt::white);
        });
    }
    QToolButton *custom = card(tr("Outro formato\nescolher medidas"), QSize(5, 4));
    connect(custom, &QToolButton::clicked, this, &LibraryWindow::createNewDocument);
    return strip;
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

    Document document;
    QString error;
    if (!FileIO::loadProject(document, path, &error)) {
        QMessageBox::warning(this, tr("Não foi possível visualizar o desenho"), error);
        return;
    }
    recordRecentProject(path);

    ProcessRecorder recorder;
    const QString archivePath = path + QStringLiteral(".speedpaint");
    const bool hasArchive = QFileInfo::exists(archivePath)
        && recorder.loadArchive(archivePath, &error);
    if (!hasArchive && QFileInfo::exists(archivePath))
        statusBar()->showMessage(tr("A gravação não pôde ser carregada: %1").arg(error), 6000);

    const QFileInfo info(path);
    while (true) {
        ArtworkViewerDialog viewer(info.completeBaseName(), document.composite(),
                                   document.size(), info.lastModified(),
                                   hasArchive && recorder.frameCount() > 1, this);
        if (viewer.exec() != QDialog::Accepted)
            return;

        switch (viewer.requestedAction()) {
        case ArtworkViewerDialog::Action::Edit:
            openInEditor(path);
            return;
        case ArtworkViewerDialog::Action::PlaySpeedpaint: {
            SpeedpaintDialog playback(recorder, this);
            playback.exec();
            break;
        }
        case ArtworkViewerDialog::Action::ExportSpeedpaint: {
            VideoExportDialog settings(recorder, this);
            if (settings.exec() != QDialog::Accepted)
                break;
            const VideoExportOptions exportOptions = settings.options();

            const bool hasFfmpeg = ProcessRecorder::supportsH264Export();
            const QString defaultExtension = hasFfmpeg
                ? QStringLiteral("mp4") : QStringLiteral("avi");
            const QString suggestedName = info.completeBaseName()
                + QStringLiteral("-Speedpaint.") + defaultExtension;
            QStringList filters;
            if (hasFfmpeg) {
                filters << tr("Vídeo MP4 (H.264) (*.mp4)")
                        << tr("Vídeo MOV (H.264) (*.mov)");
            }
            filters << tr("Vídeo AVI (Motion JPEG) (*.avi)");
            QString selectedFilter = hasFfmpeg ? filters.first() : filters.last();
            const QString output = QFileDialog::getSaveFileName(
                this, tr("Salvar vídeo do processo"),
                QDir(m_currentFolder).filePath(suggestedName),
                filters.join(QStringLiteral(";;")), &selectedFilter);
            if (output.isEmpty())
                break;

            QString videoPath = output;
            if (QFileInfo(videoPath).suffix().isEmpty()) {
                if (selectedFilter.contains(QStringLiteral("*.mp4")))
                    videoPath += QStringLiteral(".mp4");
                else if (selectedFilter.contains(QStringLiteral("*.mov")))
                    videoPath += QStringLiteral(".mov");
                else
                    videoPath += QStringLiteral(".avi");
            }
            QProgressDialog exportProgress(
                tr("Preparando os quadros e codificando o vídeo…"),
                tr("Cancelar"), 0, 100, this);
            exportProgress.setWindowTitle(tr("Exportando speedpaint"));
            exportProgress.setWindowModality(Qt::WindowModal);
            exportProgress.setMinimumDuration(0);
            exportProgress.setAutoClose(false);
            exportProgress.setAutoReset(false);
            exportProgress.setValue(0);
            const bool saved = recorder.saveVideo(
                videoPath, exportOptions, &error, [&exportProgress](int value) {
                    exportProgress.setValue(value);
                    return !exportProgress.wasCanceled();
                });
            const bool cancelled = exportProgress.wasCanceled();
            exportProgress.close();
            if (!saved) {
                if (cancelled)
                    statusBar()->showMessage(tr("Exportação cancelada."), 4000);
                else
                    QMessageBox::warning(this, tr("Falha ao salvar o vídeo"), error);
                break;
            }
            QMessageBox::information(
                this, tr("Vídeo salvo"),
                tr("O vídeo do processo foi salvo em %1 com duração de %2 segundos.")
                    .arg(QFileInfo(videoPath).suffix().toUpper())
                    .arg(exportOptions.targetDurationSeconds));
            break;
        }
        case ArtworkViewerDialog::Action::None:
            return;
        }
    }
}

void LibraryWindow::createNewDocument()
{
    NewCanvasDialog dialog(this);
    dialog.addLibraryActions();
    if (dialog.exec() != QDialog::Accepted)
        return;
    switch (dialog.libraryAction()) {
    case NewCanvasDialog::LibraryAction::NewFolder:
        createFolder();
        return;
    case NewCanvasDialog::LibraryAction::ImportPhoto:
        importImage();
        return;
    case NewCanvasDialog::LibraryAction::None:
        break;
    }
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

        if (isProject)
            recordRecentProject(path);
    }

    auto *editor = new MainWindow;
    editor->setAttribute(Qt::WA_DeleteOnClose);
    editor->setGalleryAvailable(true);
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

    hide();
    editor->show();
    editor->openStudioColumn();
    if (createNew)
        editor->initializeNewDocument(size, background);
    else
        editor->openPath(path);
    editor->offerRecovery();
}

void LibraryWindow::showEvent(QShowEvent *event)
{
    QMainWindow::showEvent(event);
    setWindowOpacity(0.0);
    auto *fade = new QPropertyAnimation(this, "windowOpacity", this);
    fade->setDuration(170);
    fade->setStartValue(0.0);
    fade->setEndValue(1.0);
    fade->setEasingCurve(QEasingCurve::OutCubic);
    fade->start(QAbstractAnimation::DeleteWhenStopped);
}

void LibraryWindow::closeEvent(QCloseEvent *event)
{
    event->accept();
    QApplication::quit();
}
