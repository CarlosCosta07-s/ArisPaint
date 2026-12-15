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
#include <QStyledItemDelegate>
#include <QHash>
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
#include <QResizeEvent>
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

const QSize PreviewSize(360, 320);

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

// Galeria justificada: cada item tem a largura da própria página, sem cartão,
// com o nome embaixo.
class GalleryDelegate final : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    static constexpr int ThumbHeight = 176;

    QSize sizeHint(const QStyleOptionViewItem &, const QModelIndex &index) const override
    {
        const QImage page = pageOf(index);
        const int width = page.isNull() ? ThumbHeight
            : qRound(ThumbHeight * double(page.width()) / page.height());
        return QSize(qBound(140, width, 340) + 16, ThumbHeight + 44);
    }

    void paint(QPainter *painter, const QStyleOptionViewItem &option,
               const QModelIndex &index) const override
    {
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        painter->setRenderHint(QPainter::SmoothPixmapTransform);
        const QRect area = option.rect.adjusted(8, 8, -8, -36);
        const QImage page = pageOf(index);
        const bool selected = option.state & QStyle::State_Selected;
        QRect target = area;
        if (!page.isNull()) {
            const QSize fitted = page.size().scaled(area.size(), Qt::KeepAspectRatio);
            target = QRect(QPoint(area.center().x() - fitted.width() / 2,
                                  area.bottom() - fitted.height() + 1), fitted);
            painter->drawImage(target, page);
        }
        if (selected || (option.state & QStyle::State_MouseOver)) {
            painter->setPen(QPen(selected ? QColor(115, 184, 255) : QColor(116, 122, 135),
                                 selected ? 3 : 2));
            painter->setBrush(Qt::NoBrush);
            painter->drawRoundedRect(QRectF(target).adjusted(-4, -4, 4, 4), 8, 8);
        }
        const auto *view = qobject_cast<const QAbstractItemView *>(option.widget);
        if (view && view->selectionMode() == QAbstractItemView::MultiSelection) {
            const QRectF mark(target.right() - 26, target.top() + 6, 20, 20);
            painter->setPen(QPen(Qt::white, 2));
            painter->setBrush(selected ? QColor(76, 159, 255) : QColor(20, 19, 28, 150));
            painter->drawEllipse(mark);
            if (selected)
                painter->drawPolyline(QPolygonF({mark.topLeft() + QPointF(5, 10),
                    mark.topLeft() + QPointF(9, 14), mark.topLeft() + QPointF(15, 6)}));
        }
        const QRect label(option.rect.left(), option.rect.bottom() - 28, option.rect.width(), 22);
        painter->setPen(selected ? QColor(255, 255, 255) : QColor(236, 235, 245));
        painter->drawText(label, Qt::AlignCenter, option.fontMetrics.elidedText(
            index.data(Qt::DisplayRole).toString(), Qt::ElideRight, label.width() - 6));
        painter->restore();
    }

private:
    // Recorta as margens transparentes da miniatura: sobra a página na proporção real.
    QImage pageOf(const QModelIndex &index) const
    {
        const QPixmap pixmap = index.data(Qt::DecorationRole).value<QIcon>()
            .pixmap(PreviewSize);
        if (pixmap.isNull())
            return {};
        const auto cached = m_pages.constFind(pixmap.cacheKey());
        if (cached != m_pages.constEnd())
            return *cached;
        const QImage image = pixmap.toImage().convertToFormat(QImage::Format_ARGB32);
        int left = image.width(), top = image.height(), right = -1, bottom = -1;
        for (int y = 0; y < image.height(); ++y) {
            const auto *line = reinterpret_cast<const QRgb *>(image.constScanLine(y));
            for (int x = 0; x < image.width(); ++x) {
                if (qAlpha(line[x]) == 0)
                    continue;
                left = qMin(left, x);
                right = qMax(right, x);
                top = qMin(top, y);
                bottom = qMax(bottom, y);
            }
        }
        const QImage page = right < 0 ? image
            : image.copy(QRect(QPoint(left, top), QPoint(right, bottom)));
        if (m_pages.size() > 256)
            m_pages.clear();
        m_pages.insert(pixmap.cacheKey(), page);
        return page;
    }

    mutable QHash<qint64, QImage> m_pages;
};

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
    painter.setBrush(QColor("#245c91"));
    painter.drawRoundedRect(QRectF(20, 24, 52, 24), 8, 8);
    painter.drawRoundedRect(QRectF(20, 34, 104, 72), 9, 9);
    painter.setBrush(QColor("#63adff"));
    painter.drawRoundedRect(QRectF(20, 46, 104, 62), 9, 9);
    return pixmap;
}

QImage renderProjectPreview(const QString &path)
{
    QImage preview(PreviewSize, QImage::Format_ARGB32_Premultiplied);
    preview.fill(Qt::transparent);

    Document document;
    QString error;
    if (!FileIO::loadProject(document, path, &error))
        return {};

    const QImage art = document.composite();
    if (art.isNull())
        return {};

    const QSize fitted = art.size().scaled(preview.size() - QSize(24, 24),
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
    painter.setPen(QPen(QColor("#646a78"), 1));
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
    if (cacheReader.size() == PreviewSize) {
        const QImage cachedImage = cacheReader.read();
        if (!cachedImage.isNull() && cachedImage.pixelColor(0, 0).alpha() == 0)
            return QPixmap::fromImage(cachedImage);
    }

    // A grade fica disponível imediatamente; a composição do projeto é feita em segundo plano.
    QPixmap placeholder(PreviewSize);
    placeholder.fill(Qt::transparent);
    {
        QPainter painter(&placeholder);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.scale(PreviewSize.width() / 144.0, PreviewSize.height() / 128.0);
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
    setMinimumSize(800, 560);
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

    const auto flat = [](QWidget *parent, const QString &text, const char *name) {
        auto *button = new AnimatedToolButton(parent);
        button->setAccentColor(QColor("#4c9fff"));
        button->setObjectName(QLatin1String(name));
        button->setText(text);
        button->setToolButtonStyle(Qt::ToolButtonTextOnly);
        button->setMinimumHeight(38);
        return button;
    };

    // ---- topo: voltar, título com a contagem, busca e seleção
    auto *header = new QWidget(central);
    header->setObjectName(QStringLiteral("libraryHeader"));
    auto *headerLayout = new QHBoxLayout(header);
    headerLayout->setContentsMargins(24, 10, 24, 10);
    headerLayout->setSpacing(10);

    auto *mark = new QLabel(header);
    mark->setPixmap(QPixmap::fromImage(Icons::applicationIconImage(34)));
    mark->setFixedSize(34, 34);
    mark->setToolTip(QStringLiteral("ArisPaint"));
    headerLayout->addWidget(mark);
    m_upButton = flat(header, tr("‹  Voltar"), "libraryUpButton");
    connect(m_upButton, &QToolButton::clicked, this, [this] {
        const QString parent = QFileInfo(m_currentFolder).dir().absolutePath();
        if (parent == m_currentFolder || !parent.startsWith(m_rootFolder))
            setLocation(m_rootFolder, false);
        else
            setLocation(parent, false);
    });
    headerLayout->addWidget(m_upButton);

    auto *titleColumn = new QVBoxLayout;
    titleColumn->setSpacing(1);
    m_title = new QLabel(tr("Minha galeria"), header);
    m_title->setObjectName(QStringLiteral("libraryTitle"));
    titleColumn->addWidget(m_title);
    m_locationLabel = new QLabel(tr("Seus projetos em um só lugar"), header);
    m_locationLabel->setObjectName(QStringLiteral("librarySubtitle"));
    titleColumn->addWidget(m_locationLabel);
    headerLayout->addSpacing(6);
    headerLayout->addLayout(titleColumn);
    headerLayout->addStretch();

    m_search = new QLineEdit(header);
    m_search->setObjectName(QStringLiteral("librarySearchField"));
    m_search->setPlaceholderText(tr("Buscar desenhos e pastas…"));
    m_search->setClearButtonEnabled(true);
    m_search->setMinimumWidth(112);
    m_search->setMaximumWidth(260);
    m_search->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    connect(m_search, &QLineEdit::textChanged, this, &LibraryWindow::filterProjects);
    auto *findShortcut = new QShortcut(QKeySequence::Find, this);
    findShortcut->setObjectName(QStringLiteral("libraryFindShortcut"));
    connect(findShortcut, &QShortcut::activated, this, [this] {
        m_search->setFocus(Qt::ShortcutFocusReason);
        m_search->selectAll();
    });
    headerLayout->addWidget(m_search);

    m_sort = new QComboBox(header);
    m_sort->setObjectName(QStringLiteral("librarySortCombo"));
    m_sort->addItem(tr("Mais recentes"), 0);
    m_sort->addItem(tr("Mais antigos"), 1);
    m_sort->addItem(tr("Nome"), 2);
    m_sort->setMaximumWidth(150);
    QSettings librarySettings(QSettings::defaultFormat(), QSettings::UserScope,
                              QStringLiteral("ArisPaint"), QStringLiteral("ArisPaint"));
    m_sort->setCurrentIndex(qBound(0, librarySettings.value(
        QStringLiteral("library/sortMode"), 0).toInt(), m_sort->count() - 1));
    connect(m_sort, qOverload<int>(&QComboBox::currentIndexChanged),
            this, [this](int index) {
        QSettings settings(QSettings::defaultFormat(), QSettings::UserScope,
                           QStringLiteral("ArisPaint"), QStringLiteral("ArisPaint"));
        settings.setValue(QStringLiteral("library/sortMode"), index);
        refreshProjects();
    });
    headerLayout->addWidget(m_sort);

    auto *openButton = flat(header, tr("Abrir arquivo"), "openProjectButton");
    connect(openButton, &QToolButton::clicked, this, [this] {
        const QString path = QFileDialog::getOpenFileName(
            this, tr("Abrir projeto"), m_currentFolder,
            tr("Projetos e imagens (*.aris *.psd *.png *.jpg *.jpeg *.bmp)"));
        if (!path.isEmpty())
            openInEditor(path);
    });
    headerLayout->addWidget(openButton);
    m_selectButton = flat(header, tr("Selecionar"), "librarySelectButton");
    m_selectButton->setCheckable(true);
    connect(m_selectButton, &QToolButton::toggled, this, [this](bool selecting) {
        m_selectButton->setText(selecting ? tr("Concluir") : tr("Selecionar"));
        m_projects->clearSelection();
        m_projects->setSelectionMode(selecting ? QAbstractItemView::MultiSelection
                                               : QAbstractItemView::SingleSelection);
        m_projects->viewport()->update();
    });
    headerLayout->addWidget(m_selectButton);
    root->addWidget(header);

    // ---- abas e pasta da biblioteca
    m_content = new QWidget(central);
    m_content->setObjectName(QStringLiteral("libraryContent"));
    auto *contentLayout = new QVBoxLayout(m_content);
    contentLayout->setContentsMargins(24, 16, 24, 12);
    contentLayout->setSpacing(12);
    auto *tabs = new QHBoxLayout;
    tabs->setSpacing(6);
    auto *libraryButton = flat(m_content, tr("Galeria"), "libraryHomeButton");
    auto *recentButton = flat(m_content, tr("Recentes"), "libraryRecentButton");
    auto *favoritesButton = flat(m_content, tr("Favoritos"), "libraryFavoritesButton");
    for (AnimatedToolButton *button : {libraryButton, recentButton, favoritesButton}) {
        button->setCheckable(true);
        button->setMinimumWidth(96);
        tabs->addWidget(button);
    }
    libraryButton->setChecked(true);
    const auto showTab = [libraryButton, recentButton, favoritesButton](QToolButton *current) {
        for (QToolButton *button : {libraryButton, recentButton, favoritesButton})
            button->setChecked(button == current);
    };
    connect(libraryButton, &QToolButton::clicked, this, [this, showTab, libraryButton] {
        showTab(libraryButton);
        setLocation(m_rootFolder, false, false);
    });
    connect(recentButton, &QToolButton::clicked, this, [this, showTab, recentButton] {
        showTab(recentButton);
        setLocation(m_rootFolder, true, false);
    });
    connect(favoritesButton, &QToolButton::clicked, this, [this, showTab, favoritesButton] {
        showTab(favoritesButton);
        setLocation(m_rootFolder, false, true);
    });
    tabs->addStretch();
    m_countLabel = new QLabel(m_content);
    m_countLabel->setObjectName(QStringLiteral("libraryItemCount"));
    tabs->addWidget(m_countLabel);
    tabs->addSpacing(10);
    m_storagePath = new QLabel(QDir::toNativeSeparators(m_rootFolder), m_content);
    m_storagePath->setObjectName(QStringLiteral("libraryStoragePath"));
    m_storagePath->setMaximumWidth(320);
    tabs->addWidget(m_storagePath);
    auto *folderButton = flat(m_content, tr("Alterar pasta…"), "openLibraryFolderButton");
    connect(folderButton, &QToolButton::clicked, this, [this, showTab, libraryButton] {
        const QString folder = QFileDialog::getExistingDirectory(
            this, tr("Escolher pasta da biblioteca"), m_currentFolder);
        if (folder.isEmpty())
            return;
        m_rootFolder = QDir::cleanPath(folder);
        QDir().mkpath(m_rootFolder);
        QSettings settings(QSettings::defaultFormat(), QSettings::UserScope,
                           QStringLiteral("ArisPaint"), QStringLiteral("ArisPaint"));
        settings.setValue(QStringLiteral("library/folder"), m_rootFolder);
        m_storagePath->setText(QDir::toNativeSeparators(m_rootFolder));
        showTab(libraryButton);
        setLocation(m_rootFolder, false, false);
    });
    tabs->addWidget(folderButton);
    contentLayout->addLayout(tabs);

    // ---- grade
    m_stack = new QStackedWidget(m_content);
    m_projects = new QListWidget(m_stack);
    m_projects->setObjectName(QStringLiteral("projectGrid"));
    m_projects->setViewMode(QListView::IconMode);
    m_projects->setFlow(QListView::LeftToRight);
    m_projects->setWrapping(true);
    m_projects->setResizeMode(QListView::Adjust);
    m_projects->setMovement(QListView::Static);
    m_projects->setSelectionMode(QAbstractItemView::SingleSelection);
    m_projects->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_projects->setMouseTracking(true);
    m_projects->setSpacing(8);
    m_projects->setItemDelegate(new GalleryDelegate(m_projects));
    // A proporção só é conhecida quando a miniatura chega: refaz a disposição.
    connect(m_projects, &QListWidget::itemChanged, m_projects,
            [this] { m_projects->doItemsLayout(); });
    connect(m_projects, &QListWidget::itemActivated, this, [this](QListWidgetItem *item) {
        if (!m_selectButton->isChecked())
            openEntry(item);
    });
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
    emptyIcon->setObjectName(QStringLiteral("libraryEmptyIllustration"));
    emptyIcon->setPixmap(folderPixmap().scaled(QSize(104, 92), Qt::KeepAspectRatio,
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
    firstProject->setAccentColor(QColor("#4c9fff"));
    firstProject->setText(tr("Criar primeira ilustração"));
    firstProject->setToolButtonStyle(Qt::ToolButtonTextOnly);
    firstProject->setObjectName(QStringLiteral("emptyCreateProjectButton"));
    firstProject->setProperty("primary", true);
    firstProject->setMinimumHeight(42);
    firstProject->setMaximumWidth(240);
    firstProject->setMinimumWidth(176);
    connect(firstProject, &QToolButton::clicked,
            this, &LibraryWindow::createNewDocument);

    auto *emptyActions = new QHBoxLayout;
    emptyActions->setContentsMargins(0, 6, 0, 0);
    emptyActions->setSpacing(10);
    emptyActions->addWidget(firstProject);

    auto *emptyImport = new AnimatedToolButton(empty);
    emptyImport->setObjectName(QStringLiteral("emptyImportImageButton"));
    emptyImport->setText(tr("Importar imagem"));
    emptyImport->setToolButtonStyle(Qt::ToolButtonTextOnly);
    emptyImport->setMinimumSize(148, 42);
    emptyImport->setMaximumWidth(190);
    emptyImport->setAccentColor(QColor("#4c9fff"));
    connect(emptyImport, &QToolButton::clicked, this, &LibraryWindow::importImage);
    emptyActions->addWidget(emptyImport);
    emptyLayout->addLayout(emptyActions);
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
    root->addWidget(m_content, 1);
    root->addWidget(buildActionBar(central));
    connect(m_projects, &QListWidget::itemSelectionChanged,
            this, &LibraryWindow::updateActions);

    setCentralWidget(central);

    statusBar()->setObjectName(QStringLiteral("libraryStatusBar"));
    statusBar()->hide();
    connect(statusBar(), &QStatusBar::messageChanged, this,
            [this](const QString &text) { statusBar()->setVisible(!text.isEmpty()); });
    setStyleSheet(QStringLiteral(R"(
#libraryRoot, #libraryContent { background: #1e1f22; }
#libraryHeader { background: #27292d; border-bottom: 1px solid #3d4047; }
#brandName { color: #f4f5f7; font-size: 20px; font-weight: 700; }
#brandCaption { color: #a9adb6; font-size: 9px; font-weight: 700; letter-spacing: 1px; }
#libraryActionBar { background: #27292d; border-top: 1px solid #3d4047; }
#librarySectionLabel { color: #a9adb6; font-size: 10px; font-weight: 700; letter-spacing: 1px; padding: 5px 3px; }
#libraryTitle { color: #f4f5f7; font-size: 20px; font-weight: 700; }
#libraryHeader QToolButton, #libraryHeader QComboBox, #libraryHeader QLineEdit { min-height: 34px; }
#libraryActionBar QToolButton { min-height: 36px; padding: 7px 11px; }
#libraryEmptyIllustration { margin-bottom: 4px; }
#librarySubtitle { color: #a9adb6; font-size: 12px; }
#libraryStoragePath { color: #9297a1; font-size: 10px; }
QToolButton, QPushButton { color: #e8e9ed; background: #303238; border: 1px solid #484b53; border-radius: 12px; padding: 8px 13px; font-weight: 600; }
QToolButton:hover, QPushButton:hover { background: #3a3d44; border-color: #646a78; }
QToolButton:checked { background: #243d56; color: #ffffff; border-color: #73b8ff; }
QToolButton[primary="true"], QPushButton[primary="true"] { background: qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 #2678c8, stop:1 #4a9cf0); color: #ffffff; border: 1px solid #73b8ff; }
QToolButton[primary="true"]:hover, QPushButton[primary="true"]:hover { background: qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 #63adff, stop:1 #79bdff); }
#newProjectButton { padding-left: 18px; padding-right: 18px; min-width: 112px; }
#newProjectButton::menu-button { width: 32px; border: none; }
QToolButton:disabled { color: #777c86; }
QLineEdit, QComboBox { color: #e8e9ed; background: #303238; border: 1px solid #484b53; border-radius: 12px; padding: 7px 12px; }
QLineEdit:focus, QComboBox:focus { border: 1px solid #73b8ff; }
#libraryItemCount { color: #9297a1; font-size: 11px; font-weight: 600; }
#projectGrid { background: transparent; border: none; outline: none; padding: 0; }
#libraryInspector { background: #24262b; border: 1px solid #484b53; border-radius: 18px; }
#libraryInspector QPushButton { padding: 4px 8px; min-height: 20px; }
#inspectorName { color: #f4f5f7; font-size: 15px; font-weight: 700; }
#inspectorInfo { color: #a9adb6; font-size: 11px; }
#libraryEmptyTitle { color: #f4f5f7; font-size: 20px; font-weight: 700; }
#libraryEmptyDescription { color: #a9adb6; font-size: 12px; }
#dialogHeading { color: #f4f5f7; font-size: 22px; font-weight: 700; }
#dialogSubheading, #dialogHint { color: #a9adb6; font-size: 11px; }
#canvasPresetCard { background: #303238; color: #e8e9ed; border: 1px solid #4d515a; border-radius: 12px; text-align: left; padding: 12px 16px; font-size: 13px; font-weight: 600; }
#canvasPresetCard:hover { background: #3a3d44; border-color: #747a87; }
#newCanvasFolder, #newCanvasImport, #newCanvasSwap { color: #e8e9ed; background: #303238; border: 1px solid #4d515a; border-radius: 11px; padding: 5px 10px; }
#canvasPresetCard:checked { background: #243d56; border: 2px solid #73b8ff; color: #ffffff; }
#dimensionSeparator { color: #a9adb6; font-size: 16px; font-weight: 700; }
QDialog#newCanvasDialog { background: #27292d; }
QToolButton#newCanvasClose { border-radius: 14px; padding: 4px 9px; }
QDialog#newCanvasDialog QLabel#librarySectionLabel { color: #a9adb6; }
QDialog#newCanvasDialog QSpinBox, QDialog#newCanvasDialog QComboBox { color: #e8e9ed; background: #303238; border: 1px solid #4d515a; border-radius: 9px; padding: 5px 9px; }
QStatusBar { background: #27292d; color: #9297a1; border-top: 1px solid #3d4047; font-size: 10px; }
QMenu { background: #303238; color: #e8e9ed; border: 1px solid #50545d; padding: 6px; }
QMenu::item { padding: 8px 24px; border-radius: 7px; }
QMenu::item:selected { background: #2d5578; }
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
    }

    filterProjects();
    updateActions();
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
    // O título já traz o total; o contador só aparece durante uma busca.
    if (m_countLabel)
        m_countLabel->setVisible(!query.isEmpty());
    if (m_title) {
        const QString name = m_recentMode ? tr("Recentes")
            : (m_favoritesMode ? tr("Favoritos")
                : (m_currentFolder == m_rootFolder ? tr("Minha galeria")
                                                   : QFileInfo(m_currentFolder).fileName()));
        m_title->setText(tr("%1 (%2)").arg(name).arg(total));
    }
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

void LibraryWindow::runItemAction(QListWidgetItem *item, ItemAction action,
                                  bool confirmed)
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
        && (confirmed || QMessageBox::question(this, tr("Excluir projeto"),
            tr("Excluir “%1”? Esta ação não pode ser desfeita.")
                .arg(QFileInfo(path).fileName()),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes)) {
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
    panel->setMinimumWidth(176);
    panel->setMaximumWidth(232);
    auto *layout = new QVBoxLayout(panel);
    layout->setContentsMargins(14, 14, 14, 14);
    layout->setSpacing(8);
    m_inspectorPreview = new QLabel(panel);
    m_inspectorPreview->setAlignment(Qt::AlignCenter);
    m_inspectorPreview->setFixedHeight(176);
    layout->addWidget(m_inspectorPreview);
    m_inspectorName = new QLabel(panel);
    m_inspectorName->setObjectName(QStringLiteral("inspectorName"));
    m_inspectorName->setWordWrap(true);
    layout->addWidget(m_inspectorName);
    m_inspectorInfo = new QLabel(panel);
    m_inspectorInfo->setObjectName(QStringLiteral("inspectorInfo"));
    m_inspectorInfo->setWordWrap(true);
    layout->addWidget(m_inspectorInfo);
    layout->addStretch();
    panel->hide();
    return panel;
}

// Barra de ações da galeria: criar à esquerda, ações do item e Editar à direita.
QWidget *LibraryWindow::buildActionBar(QWidget *parent)
{
    auto *bar = new QFrame(parent);
    bar->setObjectName(QStringLiteral("libraryActionBar"));
    auto *layout = new QHBoxLayout(bar);
    layout->setContentsMargins(24, 12, 24, 12);
    layout->setSpacing(8);
    const auto add = [bar, layout](const QString &text, const char *name) {
        auto *button = new AnimatedToolButton(bar);
        button->setAccentColor(QColor("#4c9fff"));
        button->setObjectName(QLatin1String(name));
        button->setText(text);
        button->setToolButtonStyle(Qt::ToolButtonTextOnly);
        button->setMinimumSize(82, 38);
        layout->addWidget(button);
        return button;
    };

    auto *create = add(tr("＋  Nova"), "newProjectButton");
    create->setPrimary(true);
    create->setProperty("primary", true);
    create->setPopupMode(QToolButton::MenuButtonPopup);
    m_newButton = create;
    connect(create, &QToolButton::clicked, this, &LibraryWindow::createNewDocument);
    auto *newMenu = new QMenu(create);
    newMenu->addAction(tr("Nova ilustração…"), this, &LibraryWindow::createNewDocument);
    newMenu->addAction(tr("Nova pasta…"), this, &LibraryWindow::createFolder);
    newMenu->addSeparator();
    newMenu->addAction(tr("Importar foto…"), this, &LibraryWindow::importImage);
    create->setMenu(newMenu);
    auto *newShortcut = new QShortcut(QKeySequence::New, this);
    newShortcut->setObjectName(QStringLiteral("libraryNewShortcut"));
    connect(newShortcut, &QShortcut::activated, this, &LibraryWindow::createNewDocument);

    connect(add(tr("Importar foto"), "importImageButton"), &QToolButton::clicked,
            this, &LibraryWindow::importImage);
    layout->addSpacing(18);

    m_infoButton = add(tr("Informações"), "libraryInfoButton");
    m_infoButton->setCheckable(true);
    connect(m_infoButton, &QToolButton::toggled, this, &LibraryWindow::updateActions);
    m_speedpaintButton = add(tr("▶  Speedpaint"), "librarySpeedpaintButton");
    connect(m_speedpaintButton, &QToolButton::clicked, this, [this] {
        runSelected(ItemAction::Speedpaint);
    });
    m_exportButton = add(tr("Exportar"), "libraryExportButton");
    connect(m_exportButton, &QToolButton::clicked, this, &LibraryWindow::exportSelected);
    m_moreButton = add(tr("⋮  Mais"), "libraryMoreButton");
    auto *more = new QMenu(m_moreButton);
    more->setObjectName(QStringLiteral("libraryMoreMenu"));
    const auto offer = [this, more](const QString &text, const char *name, ItemAction action) {
        QAction *entry = more->addAction(text);
        entry->setObjectName(QLatin1String(name));
        connect(entry, &QAction::triggered, this, [this, action] { runSelected(action); });
    };
    offer(tr("Visualizar"), "libraryViewAction", ItemAction::Open);
    offer(tr("Favoritar ou desfavoritar"), "libraryFavoriteAction", ItemAction::Favorite);
    offer(tr("Duplicar"), "libraryDuplicateAction", ItemAction::Duplicate);
    offer(tr("Renomear"), "libraryRenameAction", ItemAction::Rename);
    more->addSeparator();
    offer(tr("Excluir"), "libraryDeleteAction", ItemAction::Delete);
    m_moreButton->setMenu(more);
    m_moreButton->setPopupMode(QToolButton::InstantPopup);

    layout->addStretch();
    m_editButton = add(tr("Editar"), "libraryEditButton");
    static_cast<AnimatedToolButton *>(m_editButton)->setPrimary(true);
    m_editButton->setProperty("primary", true);
    m_editButton->setMinimumWidth(124);
    connect(m_editButton, &QToolButton::clicked, this, [this] { runSelected(ItemAction::Edit); });
    return bar;
}

QStringList LibraryWindow::selectedPaths() const
{
    QStringList paths;
    for (const QListWidgetItem *item : m_projects->selectedItems())
        if (!item->isHidden())
            paths << item->data(Qt::UserRole).toString();
    return paths;
}

QListWidgetItem *LibraryWindow::itemForPath(const QString &path) const
{
    for (int i = 0; i < m_projects->count(); ++i)
        if (m_projects->item(i)->data(Qt::UserRole).toString() == path)
            return m_projects->item(i);
    return nullptr;
}

// Aplica a ação a tudo o que estiver selecionado.
void LibraryWindow::runSelected(ItemAction action)
{
    const QStringList paths = selectedPaths();
    if (paths.isEmpty())
        return;
    if (paths.size() == 1) {
        runItemAction(itemForPath(paths.first()), action);
        return;
    }
    const bool removing = action == ItemAction::Delete;
    if (removing && QMessageBox::question(this, tr("Excluir projetos"),
            tr("Excluir %1 projetos? Esta ação não pode ser desfeita.").arg(paths.size()),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
        return;
    const bool allFavorite = std::all_of(paths.begin(), paths.end(),
        [this](const QString &path) { return isFavorite(path); });
    for (const QString &path : paths) {
        QListWidgetItem *item = itemForPath(path);
        if (!item || item->data(Qt::UserRole + 1).toBool())
            continue;
        if (action == ItemAction::Favorite && !allFavorite && isFavorite(path))
            continue;
        runItemAction(item, action, true);
    }
}

void LibraryWindow::exportSelected()
{
    const QStringList paths = selectedPaths();
    if (paths.size() != 1)
        return;
    Document document;
    QString error;
    if (!FileIO::loadProject(document, paths.first(), &error)) {
        QMessageBox::warning(this, tr("Não foi possível exportar"), error);
        return;
    }
    const QString output = QFileDialog::getSaveFileName(
        this, tr("Exportar imagem"),
        QDir(m_currentFolder).filePath(QFileInfo(paths.first()).completeBaseName()
                                       + QStringLiteral(".png")),
        tr("PNG (*.png);;JPEG (*.jpg *.jpeg);;BMP (*.bmp)"));
    if (output.isEmpty())
        return;
    if (!FileIO::exportImage(document, output, &error))
        QMessageBox::warning(this, tr("Não foi possível exportar"), error);
    else
        statusBar()->showMessage(tr("Imagem exportada."), 4000);
}

// Liga e desliga os botões conforme a seleção e atualiza o painel de informações.
void LibraryWindow::updateActions()
{
    if (!m_editButton)
        return;
    const QStringList paths = selectedPaths();
    QListWidgetItem *item = paths.size() == 1 ? itemForPath(paths.first()) : nullptr;
    const bool project = item && !item->data(Qt::UserRole + 1).toBool();
    m_editButton->setEnabled(project);
    m_exportButton->setEnabled(project);
    m_speedpaintButton->setEnabled(
        project && QFileInfo::exists(paths.first() + QStringLiteral(".speedpaint")));
    m_moreButton->setEnabled(!paths.isEmpty());

    if (!project || !m_infoButton->isChecked()) {
        m_inspector->hide();
        return;
    }
    const QFileInfo file(paths.first());
    m_inspectorPreview->setPixmap(item->icon().pixmap(QSize(198, 176)));
    m_inspectorName->setText(file.completeBaseName());
    m_inspectorInfo->setText(tr("Modificado em %1\n%2\n%3")
        .arg(QLocale().toString(file.lastModified(), QLocale::ShortFormat),
             QLocale().formattedDataSize(file.size()),
             isFavorite(paths.first()) ? tr("Nos favoritos") : QString()));
    m_inspector->show();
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
    openInEditor(QString(), true, dialog.canvasSize(), dialog.backgroundColor(),
                 int(dialog.kind()), dialog.framesPerSecond());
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
                                 const QSize &size, const QColor &background,
                                 int kind, int framesPerSecond)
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
    if (createNew) {
        editor->initializeNewDocument(size, background);
        if (kind == int(NewCanvasDialog::Kind::Animation))
            editor->startAnimation(framesPerSecond);
        else if (kind == int(NewCanvasDialog::Kind::Manuscript))
            editor->startManuscript();
    } else
        editor->openPath(path);
    editor->offerRecovery();
}

void LibraryWindow::resizeEvent(QResizeEvent *event)
{
    QMainWindow::resizeEvent(event);
    const int availableWidth = width();

    if (m_locationLabel)
        m_locationLabel->setVisible(availableWidth >= 980);
    if (m_storagePath)
        m_storagePath->setVisible(availableWidth >= 1040);
    if (m_sort)
        m_sort->setVisible(availableWidth >= 900);
    if (m_upButton)
        m_upButton->setText(availableWidth < 900 ? tr("‹") : tr("‹  Voltar"));
    if (m_search)
        m_search->setMaximumWidth(availableWidth < 1100 ? 180 : 260);
    if (m_inspector)
        m_inspector->setFixedWidth(qBound(176, availableWidth / 6, 232));

    if (QWidget *actionBar = findChild<QWidget *>(QStringLiteral("libraryActionBar"))) {
        if (auto *box = qobject_cast<QHBoxLayout *>(actionBar->layout())) {
            const int margin = availableWidth < 1000 ? 14 : 24;
            box->setContentsMargins(margin, 12, margin, 12);
            box->setSpacing(availableWidth < 1000 ? 6 : 8);
        }
        const int buttonWidth = availableWidth < 1000 ? 76 : 82;
        for (QToolButton *button : actionBar->findChildren<QToolButton *>()) {
            button->setMinimumWidth(button == m_editButton
                ? (availableWidth < 1000 ? 108 : 124) : buttonWidth);
            button->setMinimumHeight(availableWidth < 1000 ? 36 : 38);
        }
    }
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
    if (!QCoreApplication::instance()->property("arispaint/updateShutdown").toBool())
        QApplication::quit();
}
