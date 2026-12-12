#include "ui/MainWindow.h"

#include <QApplication>
#include <QLibraryInfo>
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
    QPalette dark(QColor(58, 58, 62), QColor(43, 43, 47));
    dark.setColor(QPalette::Base, QColor(36, 36, 40));
    dark.setColor(QPalette::Text, QColor(232, 232, 232));
    dark.setColor(QPalette::WindowText, QColor(232, 232, 232));
    dark.setColor(QPalette::ButtonText, QColor(232, 232, 232));
    dark.setColor(QPalette::Highlight, QColor(64, 120, 210));
    dark.setColor(QPalette::HighlightedText, Qt::white);
    app.setPalette(dark);

    MainWindow window;
    window.show();
    if (app.arguments().size() > 1)
        window.openPath(app.arguments().at(1));
    return app.exec();
}
