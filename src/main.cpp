#include <QApplication>

#include "gui/MainWindow.h"

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("netsim"));   // also names the data folder for the DB

    MainWindow window;
    window.resize(1280, 800);
    window.show();
    return app.exec();
}
