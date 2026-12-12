#include "arispaint/MainWindow.hpp"

#include <QApplication>
#include <QStyle>
#include <QStyleFactory>

int main(int argc, char* argv[])
{
    QApplication application(argc, argv);
    application.setApplicationName(QStringLiteral("ArisPaint"));
    application.setApplicationDisplayName(QStringLiteral("ArisPaint"));
    application.setOrganizationName(QStringLiteral("ArisPaint Project"));
    application.setApplicationVersion(QStringLiteral(ARISPAINT_VERSION));

    if (QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
        application.setStyle(fusion);
    }

    arispaint::MainWindow window;
    window.show();
    return application.exec();
}
