#include "DawWindow.h"

#include <QApplication>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    DawWindow window;
    window.show();
    return app.exec();
}
