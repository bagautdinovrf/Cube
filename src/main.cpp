#include <QApplication>
#include <QLibraryInfo>
#include <QSurfaceFormat>
#include <QTranslator>
#include "mainwindow.h"

int main(int argc, char **argv)
{
    QSurfaceFormat format;
    format.setSamples(4);
    QSurfaceFormat::setDefaultFormat(format);

    QApplication app(argc, argv);
    app.setOrganizationName("Cube");
    app.setApplicationName("Cube");
    QTranslator qtRussian;
    if (qtRussian.load("qtbase_ru", app.applicationDirPath() + "/translations")
        || qtRussian.load("qtbase_ru", QLibraryInfo::path(QLibraryInfo::TranslationsPath)))
        app.installTranslator(&qtRussian);
    MainWindow window;
    if (app.arguments().size() == 2)
        window.openFile(app.arguments().at(1));
    window.show();
    return app.exec();
}
