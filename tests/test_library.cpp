#include <QAction>
#include "ui/LibraryWindow.h"
#include "ui/ColorPicker.h"
#include "ui/VideoExportDialog.h"
#include "ui/SpeedpaintDialog.h"
#include "core/ProcessRecorder.h"
#include "ui/NewCanvasDialog.h"
#include "core/Document.h"
#include "core/FileIO.h"

#include <QDir>
#include <QStandardPaths>
#include <QCryptographicHash>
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
    void colorPickerPreservesAlphaTransparency()
    {
        ColorPicker picker;
        picker.setColor(QColor(120, 80, 210, 73));
        QCOMPARE(picker.color().alpha(), 73);
        QVERIFY(qAbs(picker.color().red() - 120) <= 1);
        QVERIFY(qAbs(picker.color().green() - 80) <= 1);
        QVERIFY(qAbs(picker.color().blue() - 210) <= 1);
        QVERIFY(picker.sizeHint().height() >= 240);
    }

    void speedpaintPlayerOffersSeparateProcessAndVideoExports()
    {
        ProcessRecorder recorder;
        QImage frame(48, 32, QImage::Format_RGB32);
        frame.fill(Qt::red);
        recorder.addFrame(frame);
        frame.fill(Qt::blue);
        recorder.addFrame(frame);

        SpeedpaintDialog dialog(recorder);
        auto *videoExport = dialog.findChild<QPushButton *>(
            QStringLiteral("speedpaintExportVideoButton"));
        auto *processExport = dialog.findChild<QPushButton *>(
            QStringLiteral("speedpaintExportProcessButton"));

        QVERIFY(videoExport);
        QVERIFY(processExport);
        QVERIFY(videoExport->isEnabled());
        QVERIFY(processExport->isEnabled());
    }

    void speedpaintVideoExportOffersBackgroundMusicOptions()
    {
        ProcessRecorder recorder;
        QImage frame(48, 32, QImage::Format_RGB32);
        frame.fill(Qt::red);
        recorder.addFrame(frame);
        frame.fill(Qt::blue);
        recorder.addFrame(frame);

        VideoExportDialog dialog(recorder);
        auto *audioPath = dialog.findChild<QLineEdit *>(
            QStringLiteral("videoExportBackgroundAudioPath"));
        auto *audioVolume = dialog.findChild<QSpinBox *>(
            QStringLiteral("videoExportBackgroundAudioVolume"));
        auto *chooseAudio = dialog.findChild<QPushButton *>(
            QStringLiteral("videoExportChooseAudioButton"));
        auto *audioNote = dialog.findChild<QLabel *>(
            QStringLiteral("videoExportAudioNote"));

        QVERIFY(audioPath);
        QVERIFY(audioVolume);
        QVERIFY(chooseAudio);
        QVERIFY(audioNote);
        QCOMPARE(dialog.options().backgroundAudioPath, QString());
        QCOMPARE(audioVolume->value(), 70);
        QCOMPARE(dialog.options().backgroundAudioVolume, 70);
        QCOMPARE(chooseAudio->isEnabled(), ProcessRecorder::supportsH264Export());
    }

    void startsWithAnEmptyLibrary()
    {
        QTemporaryDir folder;
        QVERIFY(folder.isValid());

        LibraryWindow window(folder.path());
        auto *grid = window.findChild<QListWidget *>(QStringLiteral("projectGrid"));
        auto *emptyTitle = window.findChild<QLabel *>(QStringLiteral("libraryEmptyTitle"));
        auto *newButton = window.findChild<QToolButton *>(QStringLiteral("newProjectButton"));
        auto *search = window.findChild<QLineEdit *>(QStringLiteral("librarySearchField"));
        auto *importButton = window.findChild<QToolButton *>(QStringLiteral("emptyImportImageButton"));

        QVERIFY(grid);
        QVERIFY(emptyTitle);
        QVERIFY(newButton);
        QVERIFY(search);
        QVERIFY(importButton);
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

    void projectThumbnailsAreGeneratedInBackgroundAndCached()
    {
        QTemporaryDir folder;
        QVERIFY(folder.isValid());
        const QString projectPath = folder.filePath(QStringLiteral("Thumbnail.aris"));

        Document document;
        document.reset(QSize(80, 60), Qt::red);
        QString error;
        QVERIFY2(FileIO::saveProject(document, projectPath, &error), qPrintable(error));

        const QFileInfo source(projectPath);
        const QString fingerprint = QStringLiteral("%1|%2|%3")
            .arg(QDir::cleanPath(source.absoluteFilePath()))
            .arg(source.lastModified().toMSecsSinceEpoch())
            .arg(source.size());
        const QByteArray key = QCryptographicHash::hash(
            fingerprint.toUtf8(), QCryptographicHash::Sha256).toHex();
        const QString cachePath = QDir(
            QStandardPaths::writableLocation(QStandardPaths::CacheLocation))
            .filePath(QStringLiteral("thumbnails/%1.png").arg(QString::fromLatin1(key)));
        QFile::remove(cachePath);

        LibraryWindow window(folder.path());
        auto *grid = window.findChild<QListWidget *>(QStringLiteral("projectGrid"));
        QVERIFY(grid);
        QCOMPARE(grid->count(), 1);
        QListWidgetItem *item = grid->item(0);

        // Duas janelas podem solicitar a mesma miniatura antes de a primeira tarefa terminar.
        LibraryWindow secondWindow(folder.path());
        auto *secondGrid = secondWindow.findChild<QListWidget *>(
            QStringLiteral("projectGrid"));
        QVERIFY(secondGrid);
        QCOMPARE(secondGrid->count(), 1);

        // A miniatura começa como placeholder e só muda após a decodificação em segundo plano.
        const QImage placeholder = item->icon().pixmap(QSize(144, 128)).toImage();
        QVERIFY(!placeholder.isNull());
        QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(cachePath), 10000);
        QTRY_COMPARE_WITH_TIMEOUT(
            item->icon().pixmap(QSize(144, 128)).toImage().pixelColor(72, 64),
            QColor(Qt::red), 10000);
        QTRY_COMPARE_WITH_TIMEOUT(
            secondGrid->item(0)->icon().pixmap(QSize(144, 128)).toImage()
                .pixelColor(72, 64), QColor(Qt::red), 10000);

        // A alteração do projeto cria uma nova chave e não reutiliza a miniatura antiga.
        QTest::qWait(20);
        document.reset(QSize(120, 80), Qt::blue);
        QVERIFY2(FileIO::saveProject(document, projectPath, &error), qPrintable(error));
        const QFileInfo updatedSource(projectPath);
        const QString updatedFingerprint = QStringLiteral("%1|%2|%3")
            .arg(QDir::cleanPath(updatedSource.absoluteFilePath()))
            .arg(updatedSource.lastModified().toMSecsSinceEpoch())
            .arg(updatedSource.size());
        const QByteArray updatedKey = QCryptographicHash::hash(
            updatedFingerprint.toUtf8(), QCryptographicHash::Sha256).toHex();
        const QString updatedCachePath = QDir(
            QStandardPaths::writableLocation(QStandardPaths::CacheLocation))
            .filePath(QStringLiteral("thumbnails/%1.png")
                .arg(QString::fromLatin1(updatedKey)));
        QVERIFY(updatedCachePath != cachePath);

        LibraryWindow updatedWindow(folder.path());
        auto *updatedGrid = updatedWindow.findChild<QListWidget *>(
            QStringLiteral("projectGrid"));
        QVERIFY(updatedGrid);
        QCOMPARE(updatedGrid->count(), 1);
        QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(updatedCachePath), 10000);
        QTRY_COMPARE_WITH_TIMEOUT(
            updatedGrid->item(0)->icon().pixmap(QSize(144, 128)).toImage()
                .pixelColor(72, 64), QColor(Qt::blue), 10000);
    }

    void oversizedProjectThumbnailCacheIsRejectedAndRegenerated()
    {
        QTemporaryDir folder;
        QVERIFY(folder.isValid());
        const QString projectPath = folder.filePath(QStringLiteral("Cache.aris"));

        Document document;
        document.reset(QSize(80, 60), Qt::red);
        QString error;
        QVERIFY2(FileIO::saveProject(document, projectPath, &error), qPrintable(error));

        const QFileInfo source(projectPath);
        const QString fingerprint = QStringLiteral("%1|%2|%3")
            .arg(QDir::cleanPath(source.absoluteFilePath()))
            .arg(source.lastModified().toMSecsSinceEpoch())
            .arg(source.size());
        const QByteArray key = QCryptographicHash::hash(
            fingerprint.toUtf8(), QCryptographicHash::Sha256).toHex();
        const QString cachePath = QDir(
            QStandardPaths::writableLocation(QStandardPaths::CacheLocation))
            .filePath(QStringLiteral("thumbnails/%1.png").arg(QString::fromLatin1(key)));
        QVERIFY(QDir().mkpath(QFileInfo(cachePath).absolutePath()));

        // Um cache válido precisa ser 360x320. Este PNG grande tem o marcador
        // transparente esperado, mas não pode ser carregado como miniatura.
        QImage malformedCache(1024, 1024, QImage::Format_ARGB32_Premultiplied);
        malformedCache.fill(Qt::transparent);
        QVERIFY(malformedCache.save(cachePath, "PNG"));
        QCOMPARE(QImage(cachePath).size(), QSize(1024, 1024));

        LibraryWindow window(folder.path());
        auto *grid = window.findChild<QListWidget *>(QStringLiteral("projectGrid"));
        QVERIFY(grid);
        QCOMPARE(grid->count(), 1);

        // O cache inválido é substituído por uma miniatura gerada do projeto.
        QTRY_COMPARE_WITH_TIMEOUT(QImage(cachePath).size(), QSize(360, 320), 10000);
        QTRY_COMPARE_WITH_TIMEOUT(
            QImage(cachePath).pixelColor(72, 64), QColor(Qt::red), 10000);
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

    void actionBarFollowsSelectionAndActsOnSeveralProjects()
    {
        QTemporaryDir folder;
        QVERIFY(folder.isValid());
        Document document;
        document.reset(QSize(64, 48), Qt::white);
        QString error;
        QVERIFY2(FileIO::saveProject(document, folder.filePath(QStringLiteral("Mar.aris")), &error),
                 qPrintable(error));
        LibraryWindow window(folder.path());
        window.show();
        auto *grid = window.findChild<QListWidget *>(QStringLiteral("projectGrid"));
        auto *inspector = window.findChild<QWidget *>(QStringLiteral("libraryInspector"));
        auto *edit = window.findChild<QToolButton *>(QStringLiteral("libraryEditButton"));
        auto *info = window.findChild<QToolButton *>(QStringLiteral("libraryInfoButton"));
        auto *title = window.findChild<QLabel *>(QStringLiteral("libraryTitle"));
        QVERIFY(grid && inspector && edit && info && title);
        QCOMPARE(title->text(), QStringLiteral("Minha galeria (1)"));
        QVERIFY(!edit->isEnabled());

        grid->setCurrentItem(grid->item(0));
        QVERIFY(edit->isEnabled());
        QVERIFY(inspector->isHidden());
        info->setChecked(true);
        QVERIFY(!inspector->isHidden());
        QCOMPARE(window.findChild<QLabel *>(QStringLiteral("inspectorName"))->text(),
                 QStringLiteral("Mar"));

        auto *duplicate = window.findChild<QAction *>(QStringLiteral("libraryDuplicateAction"));
        QVERIFY(duplicate);
        duplicate->trigger();
        QCOMPARE(grid->count(), 2);
        QVERIFY(QFile::exists(folder.filePath(QStringLiteral("Mar (cópia).aris"))));

        // Modo "Selecionar": a mesma ação vale para vários desenhos.
        window.findChild<QToolButton *>(QStringLiteral("librarySelectButton"))->setChecked(true);
        grid->item(0)->setSelected(true);
        grid->item(1)->setSelected(true);
        QVERIFY(!edit->isEnabled());
        duplicate->trigger();
        QCOMPARE(grid->count(), 4);
        QCOMPARE(title->text(), QStringLiteral("Minha galeria (4)"));
    }

    void newPanelOffersLibraryActionsAndRotation()
    {
        NewCanvasDialog dialog;
        QVERIFY(!dialog.findChild<QToolButton *>(QStringLiteral("newCanvasFolder")));
        dialog.addLibraryActions();

        const QSize before = dialog.canvasSize();
        auto *swap = dialog.findChild<QToolButton *>(QStringLiteral("newCanvasSwap"));
        QVERIFY(swap);
        swap->click();
        QCOMPARE(dialog.canvasSize(), before.transposed());

        auto *folder = dialog.findChild<QToolButton *>(QStringLiteral("newCanvasFolder"));
        QVERIFY(folder);
        folder->click();
        QCOMPARE(dialog.result(), int(QDialog::Accepted));
        QCOMPARE(dialog.libraryAction(), NewCanvasDialog::LibraryAction::NewFolder);
    }

    void newPanelStartsAnimationsAndManuscripts()
    {
        NewCanvasDialog dialog;
        QCOMPARE(dialog.kind(), NewCanvasDialog::Kind::Illustration);
        const auto kinds = dialog.findChildren<QToolButton *>(QStringLiteral("canvasKindPreset"));
        QCOMPARE(kinds.size(), 4); // 3 animações e 1 manuscrito
        auto preset = [&kinds](const QString &id) -> QToolButton * {
            for (QToolButton *button : kinds)
                if (button->property("presetDimensions").toString() == id)
                    return button;
            return nullptr;
        };
        auto *wideAnimation = preset(QStringLiteral("anim-wide"));
        auto *manuscript = preset(QStringLiteral("manuscript"));
        auto *fps = dialog.findChild<QSpinBox *>(QStringLiteral("newCanvasFps"));
        auto *create = dialog.findChild<QPushButton *>(QStringLiteral("newCanvasCreate"));
        QVERIFY(wideAnimation);
        QVERIFY(manuscript);
        QVERIFY(fps && create);
        QVERIFY(!fps->isVisibleTo(&dialog));
        wideAnimation->click();
        QCOMPARE(dialog.kind(), NewCanvasDialog::Kind::Animation);
        QCOMPARE(dialog.canvasSize(), QSize(1920, 1080));
        QVERIFY(fps->isVisibleTo(&dialog));
        fps->setValue(24);
        QCOMPARE(dialog.framesPerSecond(), 24);
        QCOMPARE(create->text(), QStringLiteral("Criar animação"));
        manuscript->click();
        QCOMPARE(dialog.kind(), NewCanvasDialog::Kind::Manuscript);
        QVERIFY(!fps->isVisibleTo(&dialog));
        dialog.findChild<QSpinBox *>(QStringLiteral("newCanvasWidth"))->setValue(900);
        QCOMPARE(dialog.kind(), NewCanvasDialog::Kind::Illustration); // medida própria
    }

    void newCanvasDialogUsesPresetDimensions()
    {
        NewCanvasDialog dialog;
        QCOMPARE(dialog.canvasSize(), QSize(1920, 1080));

        const auto cards = dialog.findChildren<QToolButton *>(
            QStringLiteral("canvasPresetCard"));
        auto square = [&cards]() -> QToolButton * {
            for (QToolButton *card : cards)
                if (card->property("presetDimensions").toString()
                    == QStringLiteral("square"))
                    return card;
            return nullptr;
        };
        QToolButton *squarePreset = square();
        QVERIFY(squarePreset);
        squarePreset->click();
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
