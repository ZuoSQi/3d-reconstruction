#include "artrackingwidget.h"
#include "log/acmsgreportimpl.h"

// Qt
#include <QImage>
#include <QPixmap>
#include <QDebug>
#include <QFile>
#include <QVBoxLayout>

// VTK
#include <vtkSTLReader.h>
#include <vtkPolyDataMapper.h>
#include <vtkProperty.h>
#include <vtkTransform.h>
#include <vtkTransformPolyDataFilter.h>
#include <vtkSphereSource.h>
#include <vtkPlaneSource.h>
#include <vtkAxesActor.h>
#include <vtkCamera.h>
#include <vtkColorTransferFunction.h>
#include <vtkPiecewiseFunction.h>
#include <vtkVolumeProperty.h>
#include <vtkGPUVolumeRayCastMapper.h>
#include <vtkNIFTIImageReader.h>
#include <vtkXMLImageDataReader.h>
#include <QFileInfo>
#include <vtkPointPicker.h>
#include <vtkCallbackCommand.h>
#include <vtkRendererCollection.h>

ARTrackingWidget::ARTrackingWidget(ACMsgReportImpl *msgReport, const QString& modelPath, QWidget *parent)
    : QWidget(parent)
    , m_MsgReport(msgReport)
{
    ui = new Ui::ARTrackingWidget();
    ui->setupUi(this);

    // =========================================================
    // 1. 设置医疗风格样式表 (包含新增的图层按钮样式)
    // =========================================================
    this->setStyleSheet(R"(
        /* 全局样式 */
        QWidget { font-family: "Segoe UI", "Microsoft YaHei"; font-size: 13px; color: #333; }

        /* 右侧面板 GroupBox */
        QGroupBox {
            background-color: white; border: 1px solid #E0E0E0; border-radius: 8px; margin-top: 10px; padding-top: 15px;
        }
        QGroupBox::title {
            subcontrol-origin: margin; left: 10px; padding: 0 5px; color: #007AFF; font-weight: bold; font-size: 12px; background-color: white;
        }

        /* 蓝色按钮 */
        QPushButton {
            background-color: #F0F5FF; color: #007AFF; border: none; border-radius: 6px; padding: 8px 16px; font-weight: 600;
        }
        QPushButton:hover { background-color: #E1EBFF; }
        QPushButton:pressed { background-color: #007AFF; color: white; }

        /* 导出按钮 */
        QPushButton#btnExport { background-color: #007AFF; color: white; }
        QPushButton#btnExport:hover { background-color: #0062CC; }

        /* === 图层控制按钮样式 === */
        QWidget#layerGroupBox QPushButton {
            background-color: white; border: 1px solid #E5E5E5; border-radius: 6px; padding: 8px 12px; text-align: left; color: #555555;
        }
        QWidget#layerGroupBox QPushButton:hover { background-color: #F7F9FC; border-color: #D0D0D0; }
        QWidget#layerGroupBox QPushButton:checked {
            background-color: #F0F9FF; border: 1px solid #007AFF; color: #007AFF; font-weight: bold;
        }
    )");

    // =========================================================
    // 2. 初始化功能模块
    // =========================================================

    // ArUco 参数
    cv::aruco::DetectorParameters detectorParams = cv::aruco::DetectorParameters();
    cv::aruco::Dictionary dictionary = cv::aruco::getPredefinedDictionary(cv::aruco::DICT_4X4_50);
    arucoDetector = cv::aruco::ArucoDetector(dictionary, detectorParams);

    // 初始化 3D 视图 (核心)
    setup3DView();

    // 初始化 切片视图 (核心)
    setupSliceViews();

    // 如果构造函数传入了模型路径，尝试加载为上颌骨
    if (!modelPath.isEmpty()) {
        loadModels(modelPath, "", "");
    }

    // =========================================================
    // 3. 信号连接
    // =========================================================
    connect(ui->btnStartCalib, &QPushButton::clicked, this, &ARTrackingWidget::onBtnStartCalibClicked);

    connect(ui->btnViewReset, &QPushButton::clicked, this, &ARTrackingWidget::onBtnViewResetClicked);
    connect(ui->btnViewFront, &QPushButton::clicked, this, &ARTrackingWidget::onBtnViewFrontClicked);
    connect(ui->btnViewTop,   &QPushButton::clicked, this, &ARTrackingWidget::onBtnViewTopClicked);
    connect(ui->btnViewLeft,  &QPushButton::clicked, this, &ARTrackingWidget::onBtnViewLeftClicked);

    // 图层切换连接
    connect(ui->btnToggleUpper, &QPushButton::toggled, this, &ARTrackingWidget::onLayerToggled);
    connect(ui->btnToggleLower, &QPushButton::toggled, this, &ARTrackingWidget::onLayerToggled);
    connect(ui->btnToggleCT,    &QPushButton::toggled, this, &ARTrackingWidget::onLayerToggled);
    connect(ui->btnToggleCrown, &QPushButton::toggled, this, &ARTrackingWidget::onLayerToggled);

    m_MsgReport->PrintOkMsg("AR 导航系统就绪。");
}

ARTrackingWidget::~ARTrackingWidget()
{
    stopTracking();
    delete ui;
}

// =========================================================
// 视图初始化
// =========================================================

void ARTrackingWidget::setup3DView()
{
    // 1. 创建 VTK Widget
    vtkWidget = new QVTKOpenGLNativeWidget();
    renderWindow = vtkSmartPointer<vtkGenericOpenGLRenderWindow>::New();
    vtkWidget->setRenderWindow(renderWindow);
    renderer = vtkSmartPointer<vtkRenderer>::New();

    // 设置纯白/渐变背景 (医疗风格)
    renderer->SetBackground(1.0, 1.0, 1.0);
    renderer->SetBackground2(0.92, 0.94, 0.96);
    renderer->SetGradientBackground(true);

    renderWindow->AddRenderer(renderer);

    // 2. 将 Widget 添加到 UI 容器，并处理覆盖层级 (Overlay)
    // 核心：使用 Grid 布局把 3D 视图放在底层，Camera Label 放在顶层
    QVBoxLayout* layout = new QVBoxLayout(ui->vtkContainer);
    layout->setContentsMargins(0,0,0,0);
    layout->addWidget(vtkWidget);

    ui->vtkContainer->lower(); // 3D 沉底
    ui->cameraLabel->raise();  // 相机 浮起

    // 3. 初始化必要的 Actors

    // (A) 工具模型 (黄色)
    vtkSmartPointer<vtkSTLReader> toolReader = vtkSmartPointer<vtkSTLReader>::New();
    toolReader->SetFileName("E:\\teeth stl\\tool.stl"); // 请确保此文件存在或使用内置资源
    toolReader->Update();

    // 修正工具模型的初始姿态 (使其直立并居中)
    double bounds[6]; toolReader->GetOutput()->GetBounds(bounds);
    double cx = (bounds[0]+bounds[1])/2.0, cy = (bounds[2]+bounds[3])/2.0, cz = (bounds[4]+bounds[5])/2.0;

    vtkSmartPointer<vtkTransform> toolCorr = vtkSmartPointer<vtkTransform>::New();
    toolCorr->PostMultiply();
    toolCorr->Scale(0.001, 0.001, 0.001); // mm -> m
    toolCorr->Translate(-cx*0.001, -cy*0.001, -cz*0.001); // 归零

    vtkSmartPointer<vtkTransformPolyDataFilter> tf = vtkSmartPointer<vtkTransformPolyDataFilter>::New();
    tf->SetInputConnection(toolReader->GetOutputPort());
    tf->SetTransform(toolCorr);

    vtkSmartPointer<vtkPolyDataMapper> toolMapper = vtkSmartPointer<vtkPolyDataMapper>::New();
    toolMapper->SetInputConnection(tf->GetOutputPort());

    m_toolActor = vtkSmartPointer<vtkActor>::New();
    m_toolActor->SetMapper(toolMapper);
    m_toolActor->GetProperty()->SetColor(1.0, 0.8, 0.2); // 金黄色
    m_toolActor->SetVisibility(false);
    renderer->AddActor(m_toolActor);

    // (B) 尖端红球
    vtkSmartPointer<vtkSphereSource> sphere = vtkSmartPointer<vtkSphereSource>::New();
    sphere->SetRadius(0.002); // 2mm
    vtkSmartPointer<vtkPolyDataMapper> sphereMapper = vtkSmartPointer<vtkPolyDataMapper>::New();
    sphereMapper->SetInputConnection(sphere->GetOutputPort());
    m_tipActor = vtkSmartPointer<vtkActor>::New();
    m_tipActor->SetMapper(sphereMapper);
    m_tipActor->GetProperty()->SetColor(1.0, 0.0, 0.0);
    m_tipActor->SetVisibility(false);
    renderer->AddActor(m_tipActor);

    // (C) 坐标轴 Widget
    vtkSmartPointer<vtkAxesActor> axes = vtkSmartPointer<vtkAxesActor>::New();
    m_axesWidget = vtkSmartPointer<vtkOrientationMarkerWidget>::New();
    m_axesWidget->SetOrientationMarker(axes);
    m_axesWidget->SetInteractor(renderWindow->GetInteractor());
    m_axesWidget->SetViewport(0.0, 0.8, 0.2, 1.0); // 左上角
    m_axesWidget->SetEnabled(1);
    m_axesWidget->InteractiveOff();

    // (D) 参考平面 (网格)
    vtkSmartPointer<vtkPlaneSource> plane = vtkSmartPointer<vtkPlaneSource>::New();
    plane->SetOrigin(-0.15, -0.15, 0.0);
    plane->SetPoint1(0.15, -0.15, 0.0);
    plane->SetPoint2(-0.15, 0.15, 0.0);
    plane->SetXResolution(10); plane->SetYResolution(10);

    vtkSmartPointer<vtkPolyDataMapper> planeMapper = vtkSmartPointer<vtkPolyDataMapper>::New();
    planeMapper->SetInputConnection(plane->GetOutputPort());
    m_planeActor = vtkSmartPointer<vtkActor>::New();
    m_planeActor->SetMapper(planeMapper);
    m_planeActor->GetProperty()->SetRepresentationToWireframe();
    m_planeActor->GetProperty()->SetColor(0.8, 0.8, 0.8);
    m_planeActor->SetPosition(0, 0, -0.1); // 放在下方一点
    renderer->AddActor(m_planeActor);

    // 初始化相机视角
    renderer->GetActiveCamera()->SetPosition(0, -0.5, 0.3);
    renderer->GetActiveCamera()->SetFocalPoint(0, 0, 0);
    renderer->GetActiveCamera()->SetViewUp(0, 0, 1);
}

void ARTrackingWidget::setupSliceViews()
{
    // 清空 UI 设计器中的占位符 (Labels)
    QLayoutItem *child;
    while ((child = ui->horizontalLayout_Slices->takeAt(0)) != 0) {
        if(child->widget()) delete child->widget();
        delete child;
    }

    // 创建三个真实的 ImageViewerWidget
    m_sliceX = new ImageViewerWidget(this); // 矢状面
    m_sliceY = new ImageViewerWidget(this); // 冠状面
    m_sliceZ = new ImageViewerWidget(this); // 横断面

    // 设置切片类型 (如果 ImageViewerWidget 有此接口)
    m_sliceX->setSliceOrientation(0); // Sagittal
    m_sliceY->setSliceOrientation(1); // Coronal
    m_sliceZ->setSliceOrientation(2); // Axial

    // 添加到布局
    ui->horizontalLayout_Slices->addWidget(m_sliceX);
    ui->horizontalLayout_Slices->addWidget(m_sliceY);
    ui->horizontalLayout_Slices->addWidget(m_sliceZ);
}

// =========================================================
// 数据加载与图层控制
// =========================================================

void ARTrackingWidget::setCTData(vtkSmartPointer<vtkImageData> imageData)
{
    if (!imageData) return;

    // 1. 设置给切片视图
    if (m_sliceX) m_sliceX->setImageData(imageData);
    if (m_sliceY) m_sliceY->setImageData(imageData);
    if (m_sliceZ) m_sliceZ->setImageData(imageData);

    // 2. 创建体渲染 (Volume Rendering) 用于 3D 视图
    vtkSmartPointer<vtkGPUVolumeRayCastMapper> volumeMapper = vtkSmartPointer<vtkGPUVolumeRayCastMapper>::New();
    volumeMapper->SetInputData(imageData);

    vtkSmartPointer<vtkVolumeProperty> volumeProperty = vtkSmartPointer<vtkVolumeProperty>::New();
    volumeProperty->ShadeOn();
    volumeProperty->SetInterpolationTypeToLinear();

    // 设置简单的透明度函数 (骨骼)
    vtkSmartPointer<vtkPiecewiseFunction> compositeOpacity = vtkSmartPointer<vtkPiecewiseFunction>::New();
    compositeOpacity->AddPoint(0.0, 0.0);
    compositeOpacity->AddPoint(300.0, 0.0); // 软组织透明
    compositeOpacity->AddPoint(800.0, 0.5); // 骨骼半透明
    compositeOpacity->AddPoint(1500.0, 0.9);
    volumeProperty->SetScalarOpacity(compositeOpacity);

    vtkSmartPointer<vtkColorTransferFunction> color = vtkSmartPointer<vtkColorTransferFunction>::New();
    color->AddRGBPoint(0.0, 0.0, 0.0, 0.0);
    color->AddRGBPoint(500.0, 0.9, 0.7, 0.7); // 肉色
    color->AddRGBPoint(1000.0, 1.0, 0.9, 0.9); // 骨白
    volumeProperty->SetColor(color);

    m_ctVolume = vtkSmartPointer<vtkVolume>::New();
    m_ctVolume->SetMapper(volumeMapper);
    m_ctVolume->SetProperty(volumeProperty);

    // 默认隐藏
    m_ctVolume->SetVisibility(false);
    renderer->AddVolume(m_ctVolume);

    renderWindow->Render();
}

void ARTrackingWidget::loadModels(const QString& upperPath, const QString& lowerPath, const QString& crownPath)
{
    // 辅助 lambda: 加载并创建 Actor
    auto loadSTL = [&](const QString& path, double r, double g, double b) -> vtkSmartPointer<vtkActor> {
        if (path.isEmpty() || !QFile::exists(path)) return nullptr;

        vtkSmartPointer<vtkSTLReader> reader = vtkSmartPointer<vtkSTLReader>::New();
        reader->SetFileName(path.toLocal8Bit().data());
        reader->Update();

        vtkSmartPointer<vtkPolyDataMapper> mapper = vtkSmartPointer<vtkPolyDataMapper>::New();
        mapper->SetInputConnection(reader->GetOutputPort());

        vtkSmartPointer<vtkActor> actor = vtkSmartPointer<vtkActor>::New();
        actor->SetMapper(mapper);
        actor->GetProperty()->SetColor(r, g, b);
        actor->GetProperty()->SetSpecular(0.3);
        actor->GetProperty()->SetSpecularPower(20);

        // 缩放 mm -> m
        actor->SetScale(0.001, 0.001, 0.001);
        actor->GetProperty()->SetInterpolationToPhong(); // 开启平滑着色

        return actor;
    };

    // 1. 加载上颌骨 (白色)
    if (!upperPath.isEmpty()) {
        if (m_upperJawActor) renderer->RemoveActor(m_upperJawActor);
        m_upperJawActor = loadSTL(upperPath, 0.9, 0.9, 0.85);
        if (m_upperJawActor) {
            m_upperJawActor->SetVisibility(ui->btnToggleUpper->isChecked());
            renderer->AddActor(m_upperJawActor);
        }
    }

    // 2. 加载下颌骨 (稍灰)
    if (!lowerPath.isEmpty()) {
        if (m_lowerJawActor) renderer->RemoveActor(m_lowerJawActor);
        m_lowerJawActor = loadSTL(lowerPath, 0.8, 0.8, 0.8);
        if (m_lowerJawActor) {
            m_lowerJawActor->SetVisibility(ui->btnToggleLower->isChecked());
            renderer->AddActor(m_lowerJawActor);
        }
    }

    // 3. 加载牙冠 (蓝色高亮)
    if (!crownPath.isEmpty()) {
        if (m_crownActor) renderer->RemoveActor(m_crownActor);
        m_crownActor = loadSTL(crownPath, 0.0, 0.6, 1.0);
        if (m_crownActor) {
            m_crownActor->SetVisibility(ui->btnToggleCrown->isChecked());
            renderer->AddActor(m_crownActor);
        }
    }

    renderer->ResetCamera();
    renderWindow->Render();
}

void ARTrackingWidget::onLayerToggled(bool checked)
{
    QPushButton* btn = qobject_cast<QPushButton*>(sender());
    if (!btn) return;

    if (btn == ui->btnToggleUpper && m_upperJawActor) {
        m_upperJawActor->SetVisibility(checked);
    }
    else if (btn == ui->btnToggleLower && m_lowerJawActor) {
        m_lowerJawActor->SetVisibility(checked);
    }
    else if (btn == ui->btnToggleCT && m_ctVolume) {
        m_ctVolume->SetVisibility(checked);
    }
    else if (btn == ui->btnToggleCrown && m_crownActor) {
        m_crownActor->SetVisibility(checked);
    }

    if (renderWindow) renderWindow->Render();
}

// =========================================================
// 追踪与更新循环
// =========================================================

bool ARTrackingWidget::startTracking()
{
    try {
        m_MsgReport->PrintOkMsg("正在启动 Orbbec 相机...");
        pipeline = std::make_shared<ob::Pipeline>();

        auto config = std::make_shared<ob::Config>();
        // 简化的流配置逻辑
        try {
            auto profiles = pipeline->getStreamProfileList(OB_SENSOR_COLOR);
            auto profile = profiles->getVideoStreamProfile(1280, 720, OB_FORMAT_RGB888, 30);
            config->enableStream(profile);
        } catch(...) {
            m_MsgReport->PrintWarning("无法请求 1280x720 RGB888, 尝试默认配置");
            // 降级策略：默认流
        }

        pipeline->start(config);

        // 获取内参
        auto param = pipeline->getCameraParam().rgbIntrinsic;
        cameraMatrix = cv::Mat::eye(3, 3, CV_64F);
        cameraMatrix.at<double>(0,0) = param.fx; cameraMatrix.at<double>(1,1) = param.fy;
        cameraMatrix.at<double>(0,2) = param.cx; cameraMatrix.at<double>(1,2) = param.cy;
        distCoeffs = cv::Mat::zeros(5, 1, CV_64F); // 假设畸变已校正或忽略

        timer = new QTimer(this);
        connect(timer, &QTimer::timeout, this, &ARTrackingWidget::updateFrame);
        timer->start(33);

        return true;
    } catch (const std::exception &e) {
        m_MsgReport->PrintError(QString("相机启动失败: %1").arg(e.what()));
        return false;
    }
}

void ARTrackingWidget::stopTracking() {
    if (timer) timer->stop();
    if (pipeline) pipeline->stop();
}

void ARTrackingWidget::updateFrame()
{
    if (!pipeline) return;

    // 1. 获取帧
    auto frameset = pipeline->waitForFrames(10); // 非阻塞式等待
    if (!frameset) return;
    auto colorFrame = frameset->colorFrame();
    if (!colorFrame) return;

    // 2. OpenCV 处理
    cv::Mat colorMat(colorFrame->height(), colorFrame->width(), CV_8UC3, (void*)colorFrame->data());

    std::vector<int> ids;
    std::vector<std::vector<cv::Point2f>> corners;
    arucoDetector.detectMarkers(colorMat, corners, ids);

    toolDetected = false;
    modelDetected = false;

    // 3. 解析 Marker
    if (!ids.empty()) {
        cv::aruco::drawDetectedMarkers(colorMat, corners, ids);

        // 姿态解算参数
        float markerSize = 0.05; // 5cm
        std::vector<cv::Point3f> objPoints = {
            {-markerSize/2, markerSize/2, 0}, {markerSize/2, markerSize/2, 0},
            {markerSize/2, -markerSize/2, 0}, {-markerSize/2, -markerSize/2, 0}
        };

        for (size_t i = 0; i < ids.size(); i++) {
            cv::Vec3d rvec, tvec;
            cv::solvePnP(objPoints, corners[i], cameraMatrix, distCoeffs, rvec, tvec);
            cv::drawFrameAxes(colorMat, cameraMatrix, distCoeffs, rvec, tvec, 0.03);

            // 转换为 4x4 矩阵
            cv::Mat rot; cv::Rodrigues(rvec, rot);
            cv::Mat rawMat = cv::Mat::eye(4,4, CV_64F);
            rot.copyTo(rawMat(cv::Rect(0,0,3,3)));
            rawMat.at<double>(0,3) = tvec[0]; rawMat.at<double>(1,3) = tvec[1]; rawMat.at<double>(2,3) = tvec[2];

            // 转换到 VTK 坐标系 (Y翻转, Z翻转)
            cv::Mat vtkMat = rawMat.clone();
            vtkMat.row(1) = -vtkMat.row(1);
            vtkMat.row(2) = -vtkMat.row(2);

            // 1. 计算欧拉角 (Euler Angles: Rx, Ry, Rz)
            // 从旋转矩阵 rawMat 反解出角度，用于界面显示
            double r21 = rawMat.at<double>(2, 1);
            double r22 = rawMat.at<double>(2, 2);
            double r20 = rawMat.at<double>(2, 0);
            double r10 = rawMat.at<double>(1, 0);
            double r00 = rawMat.at<double>(0, 0);

            double rx = atan2(r21, r22) * 180.0 / CV_PI;
            double ry = atan2(-r20, sqrt(r21*r21 + r22*r22)) * 180.0 / CV_PI;
            double rz = atan2(r10, r00) * 180.0 / CV_PI;

            if (ids[i] == 0) { // 工具 ID 0
                toolDetected = true;
                toolMatrix = vtkMat;
                toolMatrixRaw = rawMat;

                // 标定采集逻辑
                if (m_isCalibrating) {
                    m_calibData.push_back(rawMat.clone());
                    ui->progressCalib->setValue(m_calibData.size());
                }

                // 更新 UI 显示 (X, Y, Z, Rx, Ry, Rz) ===
                // 即使界面上有些 Label 隐藏了，写上也不会报错，方便以后开启
                if(ui->toolXLabel) ui->toolXLabel->setText(QString::number(rawMat.at<double>(0,3), 'f', 3));
                if(ui->toolYLabel) ui->toolYLabel->setText(QString::number(rawMat.at<double>(1,3), 'f', 3));
                if(ui->toolZLabel) ui->toolZLabel->setText(QString::number(rawMat.at<double>(2,3), 'f', 3));

                // 显示旋转角度 (Rx, Ry, Rz)
                if(ui->toolRxLabel) ui->toolRxLabel->setText(QString::number(rx, 'f', 1));
                if(ui->toolRyLabel) ui->toolRyLabel->setText(QString::number(ry, 'f', 1));
                if(ui->toolRzLabel) ui->toolRzLabel->setText(QString::number(rz, 'f', 1));
            }
            else if (ids[i] == 1) { // 参考架 ID 1
                modelDetected = true;
                modelMatrix = vtkMat;
                modelMatrixRaw = rawMat;

                // ui->modelStatusLabel->setText("Status: Detected");
                // ui->modelStatusLabel->setStyleSheet("color: green;");
            }
        }
    }

    // 4. 显示相机画面 (转换为 RGB 给 Qt)
    QImage qimg(colorMat.data, colorMat.cols, colorMat.rows, colorMat.step, QImage::Format_RGB888);
    ui->cameraLabel->setPixmap(QPixmap::fromImage(qimg).scaled(
        ui->cameraLabel->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));

    // 5. 更新 3D 场景
    if (toolDetected) updateToolPose();
    else if (m_toolActor) m_toolActor->SetVisibility(false);

    // 如果有配准矩阵，这里应该基于参考架(modelDetected)来移动整个场景
    // 目前简化处理，假设模型是静止的，或者这里写 modelActor 的更新逻辑

    // 6. 更新 UI 数据 (距离计算)
    if (toolDetected && modelDetected) {
        // 计算工具尖端在参考架坐标系下的位置
        cv::Mat T_inv_ref = modelMatrixRaw.inv();
        cv::Mat T_rel = T_inv_ref * toolMatrixRaw;

        cv::Mat P_tip_local = (cv::Mat_<double>(4, 1) << m_toolTipOffset.x, m_toolTipOffset.y, m_toolTipOffset.z, 1.0);
        cv::Mat P_tip_ref = T_rel * P_tip_local;

        double x = P_tip_ref.at<double>(0);
        double y = P_tip_ref.at<double>(1);
        double z = P_tip_ref.at<double>(2);

        // 发送给主窗口 (配准/导航用)
        emit toolRelativePoseUpdated(x, y, z);

        // 假设目标点是原点，计算距离
        double dist = sqrt(x*x + y*y + z*z) * 1000.0; // mm
        ui->distanceValueLabel->setText(QString::number(dist, 'f', 1) + " mm");
        ui->distanceStatusLabel->setText("Tracking");
        ui->distanceStatusLabel->setStyleSheet("color: #007AFF;"); // Blue
    } else {
        ui->distanceValueLabel->setText("-- mm");
        ui->distanceStatusLabel->setText("Waiting...");
        ui->distanceStatusLabel->setStyleSheet("color: #FFA500;"); // Orange
    }
    if (modelDetected) {
        updateModelPose();
    }
    if (vtkWidget) renderWindow->Render();
}

void ARTrackingWidget::updateToolPose()
{
    if (!m_toolActor) return;

    // 将 OpenCV 矩阵转为 VTK 变换
    vtkSmartPointer<vtkMatrix4x4> vtkMat = vtkSmartPointer<vtkMatrix4x4>::New();
    for(int r=0; r<4; r++)
        for(int c=0; c<4; c++)
            vtkMat->SetElement(r, c, toolMatrix.at<double>(r, c));

    vtkSmartPointer<vtkTransform> transform = vtkSmartPointer<vtkTransform>::New();
    transform->SetMatrix(vtkMat);

    m_toolActor->SetUserTransform(transform);
    m_toolActor->SetVisibility(true);

    // 更新红球尖端
    if (m_isToolCalibrated && m_tipActor) {
        // 计算尖端的世界坐标 (VTK系)
        // P_world = T_vtk * P_tip_local (注意这里 offset 不需要翻转，因为 transform 已经翻转了坐标系)
        // 但由于 toolActor 内部已经包含了 Correction 变换，这里为了简单，直接用矩阵算：

        // 简单做法：把红球作为 toolActor 的子节点（VTK Assembly），或者单独算
        // 这里单独算：
        double r00 = toolMatrix.at<double>(0,0), r01 = toolMatrix.at<double>(0,1), r02 = toolMatrix.at<double>(0,2), tx = toolMatrix.at<double>(0,3);
        double r10 = toolMatrix.at<double>(1,0), r11 = toolMatrix.at<double>(1,1), r12 = toolMatrix.at<double>(1,2), ty = toolMatrix.at<double>(1,3);
        double r20 = toolMatrix.at<double>(2,0), r21 = toolMatrix.at<double>(2,1), r22 = toolMatrix.at<double>(2,2), tz = toolMatrix.at<double>(2,3);

        // 注意：m_toolTipOffset 是基于原始 OpenCV 坐标系的
        // 在 VTK 坐标系下，offset 的 Y 和 Z 分量应该取反?
        // 这是一个复杂的变换问题。最稳妥的方法是：
        // 1. 在 Raw 坐标系算出 Tip_Raw
        // 2. 将 Tip_Raw 转换到 VTK 坐标系 (Y, Z 取反)

        double tip_raw_x = toolMatrixRaw.at<double>(0,0)*m_toolTipOffset.x + toolMatrixRaw.at<double>(0,1)*m_toolTipOffset.y + toolMatrixRaw.at<double>(0,2)*m_toolTipOffset.z + toolMatrixRaw.at<double>(0,3);
        double tip_raw_y = toolMatrixRaw.at<double>(1,0)*m_toolTipOffset.x + toolMatrixRaw.at<double>(1,1)*m_toolTipOffset.y + toolMatrixRaw.at<double>(1,2)*m_toolTipOffset.z + toolMatrixRaw.at<double>(1,3);
        double tip_raw_z = toolMatrixRaw.at<double>(2,0)*m_toolTipOffset.x + toolMatrixRaw.at<double>(2,1)*m_toolTipOffset.y + toolMatrixRaw.at<double>(2,2)*m_toolTipOffset.z + toolMatrixRaw.at<double>(2,3);

        m_tipActor->SetPosition(tip_raw_x, -tip_raw_y, -tip_raw_z);
        m_tipActor->SetVisibility(true);
    }
}

// 标定与计算 (保持原样，略微整理)
void ARTrackingWidget::onBtnStartCalibClicked() {
    if (!m_isCalibrating) {
        m_calibData.clear();
        m_isCalibrating = true;
        ui->btnStartCalib->setText("Stop & Calculate");
        ui->progressCalib->setRange(0, 300);
        ui->progressCalib->setValue(0);
    } else {
        m_isCalibrating = false;
        ui->btnStartCalib->setText("Start Calibration");
        if (m_calibData.size() > 50) {
            m_toolTipOffset = calculatePivotPoint(m_calibData);
            m_isToolCalibrated = true;
            m_MsgReport->PrintOkMsg("Calibration Success!");
        } else {
            m_MsgReport->PrintError("Not enough data.");
        }
    }
}

cv::Point3f ARTrackingWidget::calculatePivotPoint(const std::vector<cv::Mat>& motions) {
    int n = motions.size();
    cv::Mat A = cv::Mat(3 * n, 6, CV_64F);
    cv::Mat b = cv::Mat(3 * n, 1, CV_64F);
    for (int i = 0; i < n; i++) {
        cv::Mat R = motions[i](cv::Rect(0,0,3,3));
        cv::Mat t = motions[i](cv::Rect(3,0,1,3));
        R.copyTo(A(cv::Rect(0, 3*i, 3, 3)));
        A.at<double>(3*i, 3) = -1; A.at<double>(3*i+1, 4) = -1; A.at<double>(3*i+2, 5) = -1;
        t.copyTo(b(cv::Rect(0, 3*i, 1, 3)));
        b(cv::Rect(0, 3*i, 1, 3)) *= -1;
    }
    cv::Mat x;
    cv::solve(A, b, x, cv::DECOMP_SVD);
    return cv::Point3f(x.at<double>(0), x.at<double>(1), x.at<double>(2));
}

// 视图控制
void ARTrackingWidget::onBtnViewResetClicked() { if(renderer) renderer->ResetCamera(); renderWindow->Render(); }
void ARTrackingWidget::onBtnViewFrontClicked() {
    renderer->GetActiveCamera()->SetPosition(0,0,1); renderer->GetActiveCamera()->SetViewUp(0,1,0); renderer->ResetCamera(); renderWindow->Render();
}
void ARTrackingWidget::onBtnViewTopClicked() {
    renderer->GetActiveCamera()->SetPosition(0,1,0); renderer->GetActiveCamera()->SetViewUp(0,0,-1); renderer->ResetCamera(); renderWindow->Render();
}
void ARTrackingWidget::onBtnViewLeftClicked() {
    renderer->GetActiveCamera()->SetPosition(-1,0,0); renderer->GetActiveCamera()->SetViewUp(0,1,0); renderer->ResetCamera(); renderWindow->Render();
}

// 静态回调函数：处理 VTK 点击事件
static void PickingCallbackFunction(vtkObject* caller, long unsigned int eventId, void* clientData, void* callData) {
    vtkRenderWindowInteractor* interactor = static_cast<vtkRenderWindowInteractor*>(caller);
    ARTrackingWidget* widget = static_cast<ARTrackingWidget*>(clientData);

    // 1. 获取鼠标点击的屏幕位置 (x, y)
    int* pos = interactor->GetEventPosition();

    // 2. 创建拾取器 (PointPicker)
    vtkSmartPointer<vtkPointPicker> picker = vtkSmartPointer<vtkPointPicker>::New();

    // 3. 执行拾取 (注意：这里需要访问 widget 的 renderer)
    // 我们在 ARTrackingWidget.h 里虽然 renderer 是私有的，
    // 但因为这是 ARTrackingWidget 的成员函数/友元逻辑，
    // 如果编译报错说 renderer 私有，请在 ARTrackingWidget.h 的 public 区加一行:
    // vtkRenderer* getRenderer() { return renderer; }
    // 然后这里改成: picker->Pick(pos[0], pos[1], 0, widget->getRenderer());

    // 既然你在 .cpp 里，通常可以直接访问（如果是友元），或者我们用 renderWindow 获取
    vtkRenderer* ren = interactor->GetRenderWindow()->GetRenderers()->GetFirstRenderer();
    picker->Pick(pos[0], pos[1], 0, ren);

    // 4. 判断是否点到了东西
    double* worldPos = picker->GetPickPosition();
    if (picker->GetActor()) {
        qDebug() << "Picked Point:" << worldPos[0] << worldPos[1] << worldPos[2];

        // 5. 发送信号通知主程序 (注意单位转换，如果需要)
        emit widget->virtualPointPicked(worldPos[0], worldPos[1], worldPos[2]);
    }
}

void ARTrackingWidget::enablePickingMode(bool enable) {
    if (!renderWindow || !renderWindow->GetInteractor()) return;

    if (enable) {
        vtkSmartPointer<vtkCallbackCommand> clickCallback = vtkSmartPointer<vtkCallbackCommand>::New();
        clickCallback->SetCallback(PickingCallbackFunction);
        clickCallback->SetClientData(this);
        renderWindow->GetInteractor()->AddObserver(vtkCommand::LeftButtonPressEvent, clickCallback);
        m_MsgReport->PrintOkMsg("已进入选点模式：请在模型上点击...");
    } else {
        renderWindow->GetInteractor()->RemoveObservers(vtkCommand::LeftButtonPressEvent);
        m_MsgReport->PrintOkMsg("已退出选点模式");
    }
}
void ARTrackingWidget::updateModelPose() {
    // 如果没检测到参考架，就不动
    if (!modelDetected) return;

    // 1. 将 OpenCV 矩阵 (modelMatrix) 转为 VTK 变换
    vtkSmartPointer<vtkMatrix4x4> vtkMat = vtkSmartPointer<vtkMatrix4x4>::New();
    for(int r=0; r<4; r++)
        for(int c=0; c<4; c++)
            vtkMat->SetElement(r, c, modelMatrix.at<double>(r, c));

    // 2. 创建变换对象
    vtkSmartPointer<vtkTransform> transform = vtkSmartPointer<vtkTransform>::New();
    transform->SetMatrix(vtkMat);

    // 3. 应用到所有相关的 Actor 上
    // 这样，当你移动 ID 1 标记时，所有虚拟模型都会跟着一起动！
    if (m_upperJawActor) m_upperJawActor->SetUserTransform(transform);
    if (m_lowerJawActor) m_lowerJawActor->SetUserTransform(transform);
    if (m_crownActor)    m_crownActor->SetUserTransform(transform);
    if (m_ctVolume)      m_ctVolume->SetUserTransform(transform);
}

void ARTrackingWidget::setUserMatrix(vtkMatrix4x4* matrix) {
    // 将配准矩阵应用到所有模型 Actor 上 (Upper/Lower/Crown/CT)
    vtkSmartPointer<vtkTransform> t = vtkSmartPointer<vtkTransform>::New();
    t->SetMatrix(matrix);
    if(m_upperJawActor) m_upperJawActor->SetUserTransform(t);
    if(m_lowerJawActor) m_lowerJawActor->SetUserTransform(t);
    if(m_crownActor)    m_crownActor->SetUserTransform(t);
    if(m_ctVolume)      m_ctVolume->SetUserTransform(t);
    renderWindow->Render();
}
void ARTrackingWidget::setModelPath(const QString& path)
{
    m_modelPath = path;

    // 如果路径不为空，尝试加载该模型（默认为上颌骨）
    if (!m_modelPath.isEmpty()) {
        // 调用 loadModels，参数分别为：上颌骨路径、下颌骨路径(空)、牙冠路径(空)
        loadModels(m_modelPath, "", "");
    }
}
