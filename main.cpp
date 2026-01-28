#include "mainwindow.h"

#include <QApplication>
#include<vtkOutputWindow.h>
#include <QSurfaceFormat>
#include <QVTKOpenGLNativeWidget.h>
int main(int argc, char *argv[])
{
    QSurfaceFormat::setDefaultFormat(QVTKOpenGLNativeWidget::defaultFormat());

    QApplication a(argc, argv);

    vtkOutputWindow::SetGlobalWarningDisplay(0);

    MainWindow w;
    w.show();
    return a.exec();
}
