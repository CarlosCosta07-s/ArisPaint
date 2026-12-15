#pragma once

#include <QColor>
#include <QMainWindow>
#include <QSize>
#include <QString>
#include <QStringList>

class QLabel;
class QLineEdit;
class QListWidget;
class QListWidgetItem;
class QComboBox;
class QStackedWidget;
class QToolButton;
class AnimatedToolButton;
class QCloseEvent;
class QGraphicsOpacityEffect;
class QPropertyAnimation;
class QShowEvent;
class QResizeEvent;

class LibraryWindow final : public QMainWindow
{
    Q_OBJECT
public:
    explicit LibraryWindow(const QString &libraryFolder = QString(), QWidget *parent = nullptr);

protected:
    void closeEvent(QCloseEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private:
    enum class ItemAction { Open, Edit, Speedpaint, Favorite, Duplicate, Rename, Delete };

    void buildUi();
    QWidget *buildInspector(QWidget *parent);
    QWidget *buildActionBar(QWidget *parent);
    void updateActions();
    void runItemAction(QListWidgetItem *item, ItemAction action, bool confirmed = false);
    void runSelected(ItemAction action);
    void exportSelected();
    QStringList selectedPaths() const;
    QListWidgetItem *itemForPath(const QString &path) const;
    bool isFavorite(const QString &path) const;
    void refreshProjects();
    void filterProjects();
    void setStackPageAnimated(int index);
    void setLocation(const QString &folder, bool recent = false,
                     bool favorites = false);
    void openEntry(QListWidgetItem *item);
    void createNewDocument();
    void createFolder();
    void importImage();
    void openInEditor(const QString &path, bool createNew = false,
                      const QSize &size = QSize(), const QColor &background = Qt::white,
                      int kind = 0, int framesPerSecond = 12);

    QString m_rootFolder;
    QString m_currentFolder;
    bool m_recentMode = false;
    bool m_favoritesMode = false;

    QWidget *m_content = nullptr;
    QLabel *m_title = nullptr;
    QToolButton *m_selectButton = nullptr;
    QToolButton *m_infoButton = nullptr;
    QToolButton *m_speedpaintButton = nullptr;
    QToolButton *m_exportButton = nullptr;
    QToolButton *m_moreButton = nullptr;
    QToolButton *m_editButton = nullptr;
    QWidget *m_inspector = nullptr;
    QLabel *m_inspectorPreview = nullptr;
    QLabel *m_inspectorName = nullptr;
    QLabel *m_inspectorInfo = nullptr;
    QToolButton *m_newButton = nullptr;
    AnimatedToolButton *m_upButton = nullptr;
    QLabel *m_locationLabel = nullptr;
    QLabel *m_countLabel = nullptr;
    QLabel *m_storagePath = nullptr;
    QLineEdit *m_search = nullptr;
    QComboBox *m_sort = nullptr;
    QListWidget *m_projects = nullptr;
    QStackedWidget *m_stack = nullptr;
    QGraphicsOpacityEffect *m_stackOpacityEffect = nullptr;
    QPropertyAnimation *m_stackAnimation = nullptr;
    QLabel *m_emptyTitle = nullptr;
    QLabel *m_emptyDescription = nullptr;
};
