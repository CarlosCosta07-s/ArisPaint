#include "ui/MainWindow.h"
#include "ui/LibraryWindow.h"
#include "ui/UiKit.h"
#include "ui/Icons.h"
#include "ui/UpdateManager.h"

#include <QApplication>
#include <QLibraryInfo>
#include <QStandardPaths>
#include <QTranslator>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName("ArisPaint");
    QApplication::setApplicationVersion(ARISPAINT_VERSION);
    QApplication::setWindowIcon(Icons::applicationIcon());

    // Traduz os diálogos padrão do Qt (abrir, salvar, escolher cor).
    QTranslator translator;
    // Instalado no sistema há qtbase_pt_BR; o windeployqt gera qt_pt_BR.
    const QStringList folders{QLibraryInfo::path(QLibraryInfo::TranslationsPath),
                              QApplication::applicationDirPath() + "/translations"};
    for (const QString &folder : folders) {
        if (translator.load("qtbase_pt_BR", folder) || translator.load("qt_pt_BR", folder)) {
            app.installTranslator(&translator);
            break;
        }
    }

    UiKit::apply(app);

    UpdateManager updateManager(&app);
    updateManager.start();

    if (app.arguments().size() > 1) {
        MainWindow window;
        window.startAutoSave(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
                             + "/recuperacao");
        window.show();
        window.openStudioColumn();
        window.openPath(app.arguments().at(1));
        window.offerRecovery();
        return app.exec();
    }

    LibraryWindow window;
    window.show();
    return app.exec();
}
