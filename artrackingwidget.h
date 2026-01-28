#ifndef ARTRACKINGWIDGET_H
#define ARTRACKINGWIDGET_H

#include <QWidget>
#include <QTimer>
#include "ui_artrackingwidget.h"

// 引入切片视图
#include "imageviewerwidget.h"

// SDKs
#include <libobsensor/ObSensor.hpp>
#include <opencv2/opencv.hpp>
#include <opencv2/objdetect/aruco_detector.hpp>

// VTK
#include <vtkSmartPointer.h>
#include <vtkActor.h>
#include <vtkVolume.h>
#include <vtkRenderer.h>
#include <vtkGenericOpenGLRenderWindow.h>
#include <QVTKOpenGLNativeWidget.h>
#include <vtkOrientationMarkerWidget.h>
#include <vtkImageData.h>

class ACMsgReportImpl;

class ARTrackingWidget : public QWidget
{
    Q_OBJECT

public:
    explicit ARTrackingWidget(ACMsgReportImpl *msgReport, const QString& modelPath = "", QWidget *parent = nullptr);
    ~ARTrackingWidget();

    // === 核心控制 ===
    bool startTracking();
    void stopTracking();

    // === 数据加载接口 ===
    void setModelPath(const QString& path);
    void setCTData(vtkSmartPointer<vtkImageData> imageData);
    void loadModels(const QString& upperPath, const QString& lowerPath, const QString& crownPath); // 加载多模型

    // === 交互接口 ===
    void enablePickingMode(bool enable);
    void setUserMatrix(vtkMatrix4x4* matrix);

signals:
    void toolRelativePoseUpdated(double x, double y, double z);
    void virtualPointPicked(double x, double y, double z);

private slots:
    void updateFrame();
    void onBtnViewResetClicked();
    void onBtnViewFrontClicked();
    void onBtnViewTopClicked();
    void onBtnViewLeftClicked();
    void onBtnStartCalibClicked();
    void onLayerToggled(bool checked);

private:
    Ui::ARTrackingWidget *ui;
    ACMsgReportImpl *m_MsgReport;

    // 相机与追踪
    std::shared_ptr<ob::Pipeline> pipeline;
    QTimer *timer = nullptr;
    cv::aruco::ArucoDetector arucoDetector;
    cv::Mat cameraMatrix, distCoeffs;
    bool toolDetected = false, modelDetected = false;
    cv::Mat toolMatrix, modelMatrix, toolMatrixRaw, modelMatrixRaw;

    // 3D 渲染
    QVTKOpenGLNativeWidget* vtkWidget = nullptr;
    vtkSmartPointer<vtkRenderer> renderer;
    vtkSmartPointer<vtkGenericOpenGLRenderWindow> renderWindow;

    // Actors
    vtkSmartPointer<vtkActor> m_toolActor;
    vtkSmartPointer<vtkActor> m_tipActor;
    vtkSmartPointer<vtkActor> m_upperJawActor;
    vtkSmartPointer<vtkActor> m_lowerJawActor;
    vtkSmartPointer<vtkActor> m_crownActor;
    vtkSmartPointer<vtkVolume> m_ctVolume;
    vtkSmartPointer<vtkActor> m_planeActor;
    vtkSmartPointer<vtkOrientationMarkerWidget> m_axesWidget;

    // 切片视图指针
    ImageViewerWidget* m_sliceX = nullptr;
    ImageViewerWidget* m_sliceY = nullptr;
    ImageViewerWidget* m_sliceZ = nullptr;

    // 标定变量
    bool m_isCalibrating = false;
    std::vector<cv::Mat> m_calibData;
    cv::Point3f m_toolTipOffset;
    bool m_isToolCalibrated = false;
    QString m_modelPath;

    // 辅助函数
    void setup3DView();
    void setupSliceViews(); // 初始化底部切片
    void updateToolPose();
    void updateModelPose();
    cv::Point3f calculatePivotPoint(const std::vector<cv::Mat>& motions);
};

#endif // ARTRACKINGWIDGET_H
