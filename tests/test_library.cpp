#include "ui/LibraryWindow.h"

#include <QDir>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QStackedWidget>
#include <QTemporaryDir>
#include <QToolButton>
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
};

QTEST_MAIN(LibraryWindowTest)
#include "test_library.moc"
