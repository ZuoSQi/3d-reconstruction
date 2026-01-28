#ifndef IMAGEVIEWERWIDGET_H
#define IMAGEVIEWERWIDGET_H

#include <QWidget>
#include <QObject>
#include"global_headers.h"

namespace Ui {
class ImageViewerWidget;
}

class QVTKOpenGLNativeWidget;

class ImageViewerWidget : public QWidget
{
    Q_OBJECT
public:
    explicit ImageViewerWidget(QWidget *parent = nullptr);
    ~ImageViewerWidget();

    void  setImageData(vtkSmartPointer<vtkImageData>  data);

    void setSliceOrientation(int ori);
    void setColorLevel(double level);
    void setColorWindow(double window);
    void setSlice(int slice);
    void setParallelScale(double scale);

    int getSliceMin() const;
    int getSliceMax() const;

    void render();
    void resetCamera();

    void setupCustomCamera(double* center, double length, double safeScale, int orientation);


signals:
    void maximizeRequested(ImageViewerWidget* sender, bool maximized);

private slots:
    void on_horizontalSlider_valueChanged(int value);
    void on_btnMaximize_clicked(bool checked);

private:
    Ui::ImageViewerWidget *ui;

    vtkSmartPointer<vtkImageViewer2> m_imageViewer;
    vtkSmartPointer< vtkRenderer > m_renderer;
    vtkSmartPointer< vtkGenericOpenGLRenderWindow > m_renderWindow;
    vtkSmartPointer< vtkRenderWindowInteractor > m_interactor;
    vtkSmartPointer<vtkImageData>  m_imageData;
    QVTKOpenGLNativeWidget* m_imageRenderWidget;

    void updateSliceInfo(int current, int max);

};

#endif // IMAGEVIEWERWIDGET_H
