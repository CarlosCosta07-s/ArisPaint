#pragma once

#include <QColor>
#include <QMainWindow>
#include <QSize>
#include <QString>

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

class LibraryWindow final : public QMainWindow
{
    Q_OBJECT
public:
    explicit LibraryWindow(const QString &libraryFolder = QString(), QWidget *parent = nullptr);

protected:
    void closeEvent(QCloseEvent *event) override;
    void showEvent(QShowEvent *event) override;

private:
    void buildUi();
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
                      const QSize &size = QSize(), const QColor &background = Qt::white);

    QString m_rootFolder;
    QString m_currentFolder;
    bool m_recentMode = false;
    bool m_favoritesMode = false;

    QWidget *m_content = nullptr;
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
