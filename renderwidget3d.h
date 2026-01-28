#ifndef RENDERWIDGET3D_H
#define RENDERWIDGET3D_H

#include <QMainWindow>
#include "global_headers.h"
#include "patientdata.h"
#include "log/acmsgreportimpl.h"

class QVTKOpenGLNativeWidget;
class ACMsgReportImpl;

namespace Ui {
class RenderWidget3D;
}

class RenderWidget3D : public QMainWindow
{
    Q_OBJECT

public:
    explicit RenderWidget3D(QWidget *parent = nullptr);
    ~RenderWidget3D();

    ACMsgReportImpl* m_msgReport;

    void setActor(vtkSmartPointer<vtkActor> actor);
    void setVolume(vtkSmartPointer<vtkVolume> v);

    void toggleLandmarks(const QVector<Landmark>& landmarks, bool show);

    vtkRenderer* GetRenderer() { return m_renderer; }
    vtkRenderWindow* GetRenderWindow() { return m_renderWindow; }

    // 视图控制
    void FitView();
    void updateVTKView();

    // 视角切换 - 六个标准方向
    void viewDirection_XOY();
    void viewDirection_YOX();
    void viewDirection_ZOY();
    void viewDirection_YOZ();
    void viewDirection_XOZ();
    void viewDirection_ZOX();

    // 缩放控制
    void modelZoomIn();
    void modelZoomOut();

    // 投影方式切换（正交/透视）
    void setParallelProjection(bool parallel);

    // 模型旋转（围绕各轴旋转90度）
    void RotateX90();
    void RotateY90();
    void RotateZ90();

    // 交互模式切换
    void enterMouseMoveInteraction(bool checked);
    void enterMouseRotateInteraction(bool checked);

private slots:
    void on_actionResetView_triggered();
    void on_actionXOY_triggered();
    void on_actionYOX_triggered();
    void on_actioncut_triggered();
    void on_actionColor_triggered();
    void on_actiontransform_triggered();

private:
    Ui::RenderWidget3D *ui;

    // Qt-VTK组件
    QVTKOpenGLNativeWidget* m_openGLWidget;
    vtkSmartPointer<vtkGenericOpenGLRenderWindow> m_renderWindow;
    vtkSmartPointer<vtkRenderer> m_renderer;

    // 场景元素
    vtkSmartPointer<vtkActor> m_actor;
    vtkSmartPointer<vtkCornerAnnotation> m_logoCorner;
    vtkSmartPointer<vtkOrientationMarkerWidget> m_orientationMarkerWidget;

    // 交互工具
    vtkSmartPointer<vtkImplicitPlaneWidget2> m_planeWidget;
    vtkSmartPointer<vtkBoxWidget> m_boxWidget;
    vtkSmartPointer<vtkActor> m_clippedActor;

    // 地标点管理
    QVector<vtkSmartPointer<vtkActor>> m_landmarkActors;

    // 内部辅助函数
    void initCornerText();
    void initAxes();
    void viewDirection(double lookX, double lookY, double lookZ,
                       double upX, double upY, double upZ);
};

#endif // RENDERWIDGET3D_H
