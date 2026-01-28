#include "imageviewerwidget.h"
#include "ui_imageviewerwidget.h"
#include "qvtkopenglnativewidget.h"
#include <vtkImageActor.h>
#include <vtkImageProperty.h>
#include <vtkCamera.h>

// =========================================================================
// 初始化与资源释放
// =========================================================================

ImageViewerWidget::ImageViewerWidget(QWidget *parent) :
    QWidget(parent),
    ui(new Ui::ImageViewerWidget)
{
    ui->setupUi(this);

    // 初始化 VTK 环境
    m_renderWindow = vtkSmartPointer<vtkGenericOpenGLRenderWindow>::New();
    m_imageRenderWidget = new QVTKOpenGLNativeWidget(this);
    m_imageRenderWidget->setRenderWindow(m_renderWindow);

    m_renderer = vtkSmartPointer<vtkRenderer>::New();
    m_renderWindow->AddRenderer(m_renderer);

    m_interactor = vtkRenderWindowInteractor::SafeDownCast(m_renderWindow->GetInteractor());

    m_imageViewer = vtkSmartPointer<vtkImageViewer2>::New();
    m_imageViewer->SetRenderWindow(m_renderWindow);
    m_imageViewer->SetRenderer(m_renderer);
    m_imageViewer->SetupInteractor(m_interactor);

    // 默认设置
    m_imageViewer->SetSliceOrientation(vtkImageViewer2::SLICE_ORIENTATION_XY);
    m_imageViewer->SetColorLevel(500);  // 默认窗位
    m_imageViewer->SetColorWindow(2000);// 默认窗宽

    // 将 Widget 插入布局顶层
    ui->verticalLayout->insertWidget(0, m_imageRenderWidget);
    ui->verticalLayout->setStretch(0, 1);
    ui->verticalLayout->setStretch(1, 0);
}

ImageViewerWidget::~ImageViewerWidget()
{
    delete ui;
}

// =========================================================================
// 核心业务逻辑实现
// =========================================================================

void ImageViewerWidget::setImageData(vtkSmartPointer<vtkImageData> data)
{
    if (!data) return;
    m_imageData = data;
    m_imageViewer->SetInputData(m_imageData);

    // 自动计算窗宽窗位
    double* range = data->GetScalarRange();
    m_imageViewer->SetColorWindow(range[1] - range[0]);
    m_imageViewer->SetColorLevel((range[1] + range[0]) / 2.0);

    // 初始化切片
    int minSlice = m_imageViewer->GetSliceMin();
    int maxSlice = m_imageViewer->GetSliceMax();
    int midSlice = (minSlice + maxSlice) / 2;

    ui->horizontalSlider->blockSignals(true);
    ui->horizontalSlider->setRange(minSlice, maxSlice);
    ui->horizontalSlider->setValue(midSlice);
    ui->horizontalSlider->blockSignals(false);

    m_imageViewer->SetSlice(midSlice);
    updateSliceInfo(midSlice, maxSlice);

    // 设置线性插值，图像更平滑
    if(m_imageViewer->GetImageActor())
        m_imageViewer->GetImageActor()->GetProperty()->SetInterpolationTypeToLinear();

    resetCamera();
}

// 注意：这里改为了小写开头，与头文件一致
void ImageViewerWidget::setSliceOrientation(int ori)
{
    m_imageViewer->SetSliceOrientation(ori);

    if (m_imageData) {
        // 方向改变，切片范围也会改变
        int min = m_imageViewer->GetSliceMin();
        int max = m_imageViewer->GetSliceMax();
        int mid = (min + max) / 2;

        ui->horizontalSlider->blockSignals(true);
        ui->horizontalSlider->setRange(min, max);
        ui->horizontalSlider->setValue(mid);
        ui->horizontalSlider->blockSignals(false);

        m_imageViewer->SetSlice(mid);
        updateSliceInfo(mid, max);
    }
    resetCamera();
}

void ImageViewerWidget::setSlice(int slice)
{
    m_imageViewer->SetSlice(slice);
    render();
}

void ImageViewerWidget::setColorLevel(double level) {
    m_imageViewer->SetColorLevel(level);
    render();
}

void ImageViewerWidget::setColorWindow(double window) {
    m_imageViewer->SetColorWindow(window);
    render();
}

void ImageViewerWidget::setParallelScale(double scale) {
    if(m_renderer->GetActiveCamera())
        m_renderer->GetActiveCamera()->SetParallelScale(scale);
    render();
}

int ImageViewerWidget::getSliceMin() const { return m_imageViewer->GetSliceMin(); }
int ImageViewerWidget::getSliceMax() const { return m_imageViewer->GetSliceMax(); }

void ImageViewerWidget::render()
{
    if (m_imageViewer) m_imageViewer->Render();
}

void ImageViewerWidget::resetCamera()
{
    if (m_renderer) {
        m_renderer->ResetCamera();
        m_renderer->GetActiveCamera()->SetParallelProjection(true);
        render();
    }
}

void ImageViewerWidget::setupCustomCamera(double* center, double length, double safeScale, int orientation)
{
    // 复用之前写好的逻辑
    if (!m_renderer) return;
    vtkCamera* cam = m_renderer->GetActiveCamera();
    cam->SetFocalPoint(center);

    if (orientation == 0) { // Sagittal (X)
        cam->SetPosition(center[0] + length, center[1], center[2]);
        cam->SetViewUp(0, 0, 1);
    } else if (orientation == 1) { // Coronal (Y)
        cam->SetPosition(center[0], center[1] - length, center[2]);
        cam->SetViewUp(0, 0, 1);
    } else { // Axial (Z)
        cam->SetPosition(center[0], center[1], center[2] - length);
        cam->SetViewUp(0, -1, 0);
    }
    cam->SetParallelProjection(true);
    m_renderer->ResetCamera();
    render();
}

void ImageViewerWidget::on_horizontalSlider_valueChanged(int value)
{
    setSlice(value);
    updateSliceInfo(value, getSliceMax());
}

void ImageViewerWidget::on_btnMaximize_clicked(bool checked)
{
    emit maximizeRequested(this, checked);
}

void ImageViewerWidget::updateSliceInfo(int current, int max)
{
    ui->lblSliceInfo->setText(QString("Slice: %1 / %2").arg(current).arg(max));
}
