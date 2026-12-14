#include "ui/LibraryWindow.h"
#include "ui/NewCanvasDialog.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSettings>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QStackedWidget>
#include <QTemporaryDir>
#include <QToolButton>
#include <QComboBox>
#include <QSpinBox>
#include <QtTest>

class LibraryWindowTest final : public QObject
{
    Q_OBJECT

private slots:
    void startsWithAnEmptyLibrary()
    {
        QTemporaryDir folder;
        QVERIFY(folder.isValid());

        LibraryWindow window(folder.path());
        auto *grid = window.findChild<QListWidget *>(QStringLiteral("projectGrid"));
        auto *emptyTitle = window.findChild<QLabel *>(QStringLiteral("libraryEmptyTitle"));
        auto *newButton = window.findChild<QToolButton *>(QStringLiteral("newProjectButton"));
        auto *search = window.findChild<QLineEdit *>(QStringLiteral("librarySearchField"));

        QVERIFY(grid);
        QVERIFY(emptyTitle);
        QVERIFY(newButton);
        QVERIFY(search);
        QCOMPARE(grid->count(), 0);
        QCOMPARE(emptyTitle->text(), QStringLiteral("Sua galeria está vazia"));
    }

    void libraryCreatesItsStorageFolder()
    {
        QTemporaryDir parent;
        QVERIFY(parent.isValid());
        const QString library = parent.filePath(QStringLiteral("MinhaBiblioteca"));

        LibraryWindow window(library);
        QVERIFY(QDir(library).exists());
    }

    void recentProjectsFollowLastOpenedOrderAndIgnoreMissingFiles()
    {
        QTemporaryDir folder;
        QVERIFY(folder.isValid());

        const QString newestPath = folder.filePath(QStringLiteral("Novo.aris"));
        const QString olderPath = folder.filePath(QStringLiteral("Antigo.aris"));
        const QString missingPath = folder.filePath(QStringLiteral("Removido.aris"));

        QFile newestFile(newestPath);
        QVERIFY(newestFile.open(QIODevice::WriteOnly));
        newestFile.close();
        QFile olderFile(olderPath);
        QVERIFY(olderFile.open(QIODevice::WriteOnly));
        olderFile.close();

        QSettings settings(QSettings::defaultFormat(), QSettings::UserScope,
                           QStringLiteral("ArisPaint"), QStringLiteral("ArisPaint"));
        const QString key = QStringLiteral("library/recentProjects");
        struct SettingsRestore {
            QSettings &settings;
            QString key;
            bool existed;
            QVariant previous;
            ~SettingsRestore()
            {
                if (existed)
                    settings.setValue(key, previous);
                else
                    settings.remove(key);
            }
        } restore{settings, key, settings.contains(key), settings.value(key)};

        settings.setValue(key, QStringList{
            QFileInfo(newestPath).absoluteFilePath(),
            QFileInfo(olderPath).absoluteFilePath(),
            missingPath
        });

        LibraryWindow window(folder.path());
        auto *recentButton = window.findChild<QToolButton *>(
            QStringLiteral("libraryRecentButton"));
        auto *grid = window.findChild<QListWidget *>(QStringLiteral("projectGrid"));
        QVERIFY(recentButton);
        QVERIFY(grid);

        recentButton->click();

        QCOMPARE(grid->count(), 2);
        QCOMPARE(grid->item(0)->text(), QStringLiteral("Novo"));
        QCOMPARE(grid->item(1)->text(), QStringLiteral("Antigo"));
        QCOMPARE(settings.value(key).toStringList().size(), 2);
    }
    void favoriteProjectsPreserveOrderAndIgnoreMissingFiles()
    {
        QTemporaryDir folder;
        QVERIFY(folder.isValid());

        const QString firstPath = folder.filePath(QStringLiteral("Primeiro.aris"));
        const QString secondPath = folder.filePath(QStringLiteral("Segundo.aris"));
        const QString missingPath = folder.filePath(QStringLiteral("Removido.aris"));

        for (const QString &path : {firstPath, secondPath}) {
            QFile file(path);
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write("test");
        }

        QSettings settings(QSettings::defaultFormat(), QSettings::UserScope,
                           QStringLiteral("ArisPaint"), QStringLiteral("ArisPaint"));
        const QString key = QStringLiteral("library/favoriteProjects");
        struct SettingsRestore {
            QSettings &settings;
            QString key;
            bool existed;
            QVariant previous;
            ~SettingsRestore()
            {
                if (existed)
                    settings.setValue(key, previous);
                else
                    settings.remove(key);
            }
        } restore{settings, key, settings.contains(key), settings.value(key)};

        settings.setValue(key, QStringList{
            QFileInfo(secondPath).absoluteFilePath(),
            QFileInfo(firstPath).absoluteFilePath(),
            missingPath
        });

        LibraryWindow window(folder.path());
        auto *favoritesButton = window.findChild<QToolButton *>(
            QStringLiteral("libraryFavoritesButton"));
        auto *grid = window.findChild<QListWidget *>(QStringLiteral("projectGrid"));
        auto *count = window.findChild<QLabel *>(QStringLiteral("libraryItemCount"));
        QVERIFY(favoritesButton);
        QVERIFY(grid);
        QVERIFY(count);

        favoritesButton->click();

        QCOMPARE(grid->count(), 2);
        QCOMPARE(grid->item(0)->text(), QStringLiteral("Segundo"));
        QCOMPARE(grid->item(1)->text(), QStringLiteral("Primeiro"));
        QCOMPARE(count->text(), QStringLiteral("2 projetos favoritos"));
        QCOMPARE(settings.value(key).toStringList().size(), 2);

        auto *search = window.findChild<QLineEdit *>(
            QStringLiteral("librarySearchField"));
        QVERIFY(search);
        search->setText(QStringLiteral("Segundo"));
        QCOMPARE(count->text(), QStringLiteral("1 resultado de 2 projetos favoritos"));
        QVERIFY(!grid->item(0)->isHidden());
        QVERIFY(grid->item(1)->isHidden());
    }

    void newCanvasDialogUsesPresetDimensions()
    {
        NewCanvasDialog dialog;
        QCOMPARE(dialog.canvasSize(), QSize(1920, 1080));

        const auto cards = dialog.findChildren<QToolButton *>(
            QStringLiteral("canvasPresetCard"));
        QCOMPARE(cards.size(), 4);
        cards.at(2)->click();
        QCOMPARE(dialog.canvasSize(), QSize(2048, 2048));

        auto *background = dialog.findChild<QComboBox *>(
            QStringLiteral("newCanvasBackground"));
        QVERIFY(background);
        background->setCurrentIndex(1);
        QCOMPARE(dialog.backgroundColor().alpha(), 0);
    }

};

QTEST_MAIN(LibraryWindowTest)
#include "test_library.moc"
