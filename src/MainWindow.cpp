#include "MainWindow.h"

#include <QLabel>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setWindowTitle(QStringLiteral("Yet Another Audio Editor"));
    resize(900, 500);
    setCentralWidget(new QLabel(QStringLiteral("Open an audio file to begin"), this));
}
