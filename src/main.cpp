#include "ui/MainWindow.h"
#include "ui/Theme.h"

#include <QApplication>
#include <QLibraryInfo>
#include <QStandardPaths>
#include <QStyleFactory>
#include <QTranslator>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName("ArisPaint");
    QApplication::setApplicationVersion(ARISPAINT_VERSION);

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

    app.setStyle(QStyleFactory::create("Fusion"));
    QPalette dark(QColor(58, 58, 65), QColor(37, 37, 41));
    dark.setColor(QPalette::Base, QColor(37, 37, 41));
    for (auto role : {QPalette::Text, QPalette::WindowText, QPalette::ButtonText})
        dark.setColor(role, QColor(225, 225, 230));
    dark.setColor(QPalette::Highlight, QColor(61, 111, 209));
    dark.setColor(QPalette::HighlightedText, Qt::white);
    app.setPalette(dark);
    app.setStyleSheet(arisStyleSheet());

    MainWindow window;
    window.startAutoSave(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
                         + "/recuperacao");
    window.show();
    if (app.arguments().size() > 1)
        window.openPath(app.arguments().at(1));
    window.offerRecovery();
    return app.exec();
}
