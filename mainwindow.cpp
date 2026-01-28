#include "mainwindow.h"
#include "qprocess.h"
#include "ui_mainwindow.h"
#include "renderwidget3d.h"
#include "imageviewerwidget.h"
#include "surfacemethod.h"
#include "volumemethod.h"
#include "log/acmsgreportimpl.h"
#include "segmentationpanel.h"
#include "patientmanager.h"
#include "global_headers.h"

#include <vtkXMLImageDataReader.h>
#include <vtkMarchingCubes.h>
#include <vtkImageThreshold.h>
#include <vtkSmoothPolyDataFilter.h>
#include <vtkCylinderSource.h>
#include <vtkConeSource.h>
#include <vtkCubeSource.h>
#include <vtkAppendPolyData.h>
#include <vtkTransform.h>
#include <vtkTransformPolyDataFilter.h>
#include <vtkImageGaussianSmooth.h>
#include <vtkWindowedSincPolyDataFilter.h>
#include <vtkPolyDataNormals.h>
#include <vtkActor.h>
#include <vtkProperty.h>
#include <vtkSphereSource.h>
#include <vtkAssembly.h>
#include <vtkSTLReader.h>
#include <vtkNIFTIImageReader.h>
#include <vtkTextActor.h>
#include <vtkTextProperty.h>
#include <vtkCaptionActor2D.h>
#include <vtkVectorText.h>
#include <vtkFollower.h>
#include <vtkImageData.h>
#include <vtkSTLWriter.h>
#include <vtkWindowedSincPolyDataFilter.h>
#include <vtkPolyDataNormals.h>

#include <QMdiSubWindow>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QFile>
#include <QFileInfo>
#include <QDir>

// ==================================================================================
//全局配置区域
// ==================================================================================
// Python 虚拟环境解释器路径 (请根据实际部署环境修改)
const QString PYTHON_EXE_PATH = "D:/anaconda3/envs/dental_seg/python.exe";
// Python 脚本存放根目录
const QString SCRIPT_ROOT_DIR = "E:/Code/01HandleDemo/3DReconstruction/";

// ==================================================================================
// 常量定义
// ==================================================================================
const double SPHERE_RADIUS = 2.0;          // 标记点球体半径(mm)
const double TEXT_SIZE = 4.0;              // 标记点文本大小
const int PYTHON_DICOM_TIMEOUT = 60000;    // Python DICOM转换超时(ms)
const int PYTHON_SEG_TIMEOUT = 300000;     // Python分割超时(ms)
const int SMOOTH_ITERATIONS = 20;          // 表面平滑迭代次数
const double SMOOTH_RELAXATION = 0.1;      // 表面平滑松弛因子
const double WINDOW_WIDTH = 2000;          // CT窗宽
const double WINDOW_LEVEL = 500;           // CT窗位
const double SAFE_SCALE_RATIO = 0.6;       // 相机安全缩放比例

// ==================================================================================
// 辅助函数：JSON 解析与元数据加载
// ==================================================================================

/**
 * @brief 加载患者基本信息 JSON
 * 读取文件夹下的 patient_info.json 并更新界面上的标签 (姓名, ID, 年龄, 性别)
 */
void MainWindow::LoadPatientMetaJSON(QString folderPath) {
    QString jsonPath = folderPath + "/patient_info.json";
    QFile file(jsonPath);

    if (!file.open(QIODevice::ReadOnly)) {
        m_msgReport->PrintError("无法打开患者信息JSON文件: " + jsonPath);
        return;
    }

    QByteArray jsonData = file.readAll();
    QJsonDocument doc = QJsonDocument::fromJson(jsonData);
    QJsonObject root = doc.object();

    if (root.contains("name")) ui->lblCurrentName->setText(root["name"].toString());
    if (root.contains("id"))   ui->lblCurrentID->setText(root["id"].toString());
    if (root.contains("gender")) ui->lblCurrentGender->setText(root["gender"].toString());
    if (root.contains("age")) {
        QJsonValue ageVal = root["age"];
        if (ageVal.isString())
            ui->lblCurrentAge->setText(ageVal.toString());
        else
            ui->lblCurrentAge->setText(QString::number(ageVal.toInt()));
    }

    m_msgReport->PrintOkMsg("已加载患者详细信息: " + QFileInfo(jsonPath).fileName());
}

/**
 * @brief 从 JSON 文件加载 3D 标记点 (Landmarks)
 * 解析包含解剖标志点坐标的 JSON，在 3D 场景中创建红球和文字标签
 * @param jsonPath JSON 文件路径
 * @param renderer VTK 渲染器指针
 */
void MainWindow::DrawLandmarksFromJSON(QString jsonPath, vtkRenderer* renderer) {
    QFile file(jsonPath);
    if (!file.open(QIODevice::ReadOnly)) {
        qDebug() << "Error: 无法打开标记点JSON文件: " << jsonPath;
        return;
    }

    QByteArray data = file.readAll();
    QJsonDocument doc = QJsonDocument::fromJson(data);
    QJsonObject root = doc.object();
    QJsonArray markups = root["markups"].toArray();
    if (markups.isEmpty()) return;

    QJsonArray controlPoints = markups[0].toObject()["controlPoints"].toArray();

    for (const QJsonValue &val : controlPoints) {
        QJsonObject point = val.toObject();
        QJsonArray pos = point["position"].toArray();
        QString labelID = point["label"].toString();

        double x = pos[0].toDouble();
        double y = pos[1].toDouble();
        double z = pos[2].toDouble();

        vtkSmartPointer<vtkSphereSource> sphere = vtkSmartPointer<vtkSphereSource>::New();
        sphere->SetCenter(x, y, z);
        sphere->SetRadius(SPHERE_RADIUS); // 球半径 2mm

        vtkSmartPointer<vtkPolyDataMapper> mapper = vtkSmartPointer<vtkPolyDataMapper>::New();
        mapper->SetInputConnection(sphere->GetOutputPort());

        vtkSmartPointer<vtkActor> actor = vtkSmartPointer<vtkActor>::New();
        actor->SetMapper(mapper);
        actor->GetProperty()->SetColor(1.0, 0.0, 0.0); // 红色
        renderer->AddActor(actor);
        m_landmarkProps.append(actor);

        vtkSmartPointer<vtkVectorText> textSource = vtkSmartPointer<vtkVectorText>::New();
        textSource->SetText(labelID.toStdString().c_str());

        vtkSmartPointer<vtkPolyDataMapper> textMapper = vtkSmartPointer<vtkPolyDataMapper>::New();
        textMapper->SetInputConnection(textSource->GetOutputPort());

        vtkSmartPointer<vtkFollower> textActor = vtkSmartPointer<vtkFollower>::New();
        textActor->SetMapper(textMapper);

        double textSize = TEXT_SIZE;
        textActor->SetScale(TEXT_SIZE, TEXT_SIZE, TEXT_SIZE);
        textActor->SetPosition(x + SPHERE_RADIUS, y + SPHERE_RADIUS, z + SPHERE_RADIUS);
        textActor->GetProperty()->SetColor(1.0, 1.0, 0.0);
        textActor->SetCamera(renderer->GetActiveCamera());

        renderer->AddActor(textActor);
        m_landmarkProps.append(textActor);
    }
}

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    this->setWindowTitle("3D reconstruction of medical images");
    this->setWindowIcon(QIcon(":/resource/icon/tooth.png"));

    m_msgReport=new ACMsgReportImpl(ui->textBrowser);

    // 设置MDI多文档区域为子窗口模式
    ui->mdiArea->setViewMode(QMdiArea::SubWindowView);
    this->setCentralWidget( ui->mdiArea);

    // 1. 创建三个查看器
    m_viewerX = new ImageViewerWidget;
    m_viewerY = new ImageViewerWidget;
    m_viewerZ = new ImageViewerWidget;

    // 2. 设置标题
    m_viewerX->setWindowTitle("Sagittal (X)");
    m_viewerY->setWindowTitle("Coronal (Y)");
    m_viewerZ->setWindowTitle("Axial (Z)");

    // 3. 添加到 MDI 并获取外框指针
    m_subWinX = ui->mdiArea->addSubWindow(m_viewerX);
    m_subWinY = ui->mdiArea->addSubWindow(m_viewerY);
    m_subWinZ = ui->mdiArea->addSubWindow(m_viewerZ);

    m_subWinX->installEventFilter(this);
    m_subWinY->installEventFilter(this);
    m_subWinZ->installEventFilter(this);

    // 4. 【关键防崩】设置关闭行为：只隐藏，不删除
    m_subWinX->setAttribute(Qt::WA_DeleteOnClose, false);
    m_subWinY->setAttribute(Qt::WA_DeleteOnClose, false);
    m_subWinZ->setAttribute(Qt::WA_DeleteOnClose, false);

    // 为了双重保险，里面的 widget 也设一下
    m_viewerX->setAttribute(Qt::WA_DeleteOnClose, false);
    m_viewerY->setAttribute(Qt::WA_DeleteOnClose, false);
    m_viewerZ->setAttribute(Qt::WA_DeleteOnClose, false);

    // 5. 禁止关闭时销毁，改为隐藏
    m_viewerX->setAttribute(Qt::WA_DeleteOnClose, false);
    m_viewerY->setAttribute(Qt::WA_DeleteOnClose, false);
    m_viewerZ->setAttribute(Qt::WA_DeleteOnClose, false);

    // 连接最大化信号 (ImageViewerWidget 右下角那个按钮)
    connect(m_viewerX, &ImageViewerWidget::maximizeRequested, this, &MainWindow::onViewerMaximize);
    connect(m_viewerY, &ImageViewerWidget::maximizeRequested, this, &MainWindow::onViewerMaximize);
    connect(m_viewerZ, &ImageViewerWidget::maximizeRequested, this, &MainWindow::onViewerMaximize);

    // 6. 显示窗口
    m_subWinX->show();
    m_subWinY->show();
    m_subWinZ->show();

    // 创建DICOM读取器
    m_dicomReader = vtkSmartPointer<vtkDICOMImageReader>::New();

    // 设置浅色主题
    ChangeStyle("light");

    // 设置等值面滑动条和数值框范围
    ui->horizontalSlider_iso->setRange(0,255);
    ui->doubleSpinBox->setRange(0,255);
    ui->horizontalSlider_iso->setValue(120);// 默认阈值120

    connect(PatientManager::instance(), &PatientManager::currentPatientChanged,
            this, &MainWindow::onPatientChanged);

    m_msgReport->PrintOkMsg("系统初始化完成");
}

MainWindow::~MainWindow()
{
    // 释放AR追踪窗口
    if (m_arTrackingWidget) {
        delete m_arTrackingWidget;
        m_arTrackingWidget = nullptr;
    }

    // 释放消息报告对象
    delete m_msgReport;
    delete ui;
}

// ==================================================================================
// 界面风格与语言设置
// ==================================================================================

void MainWindow::ChangeLanguage(QString lang)
{
    // TODO: 实现多语言切换
}

void MainWindow::ChangeStyle(QString style)
{
    QString qssPath;
    if(style=="black")
    {
        QFile file(":/resource/qss/blackStyle.qss");
        file.open(QFile::ReadOnly);
        if (file.isOpen())
        {
            QString styleSheet = this->styleSheet();
            styleSheet += QLatin1String(file.readAll());
            qApp->setStyleSheet(styleSheet);
            file.close();
        }
    }
    else if(style=="light")
    {
        QFile file(":/resource/qss/base.qss");
        file.open(QFile::ReadOnly);
        if (file.isOpen())
        {
            QString styleSheet = this->styleSheet();
            styleSheet += QLatin1String(file.readAll());
            qApp->setStyleSheet(styleSheet);
            file.close();
        }
    }
}

// ==================================================================================
// 核心业务功能：导入数据与预处理
// ==================================================================================

/**
 * @brief 导入 CT 数据 (DICOM 文件夹)
 * 流程:
 * 1. 选择文件夹
 * 2. 调用 Python 脚本将 DICOM 转换为 NIfTI
 * 3. 读取生成的 NIfTI 文件到 VTK
 * 4. 刷新三个正交视图
 */
void MainWindow::on_actionimportCTFile_triggered()
{
    // 如果窗口是关着的，先帮用户打开
    if (m_subWinX && !m_subWinX->isVisible()) {
        on_actionToggleSlices_triggered();
        QCoreApplication::processEvents();
    }

    QString myPath = QFileDialog::getExistingDirectory(this, "选择数据文件夹", "./");
    if(myPath.isEmpty()) return;

    QDir dir(myPath);
    QString targetPathForPython = myPath;

    if (dir.exists("CT")) {
        targetPathForPython = dir.filePath("CT");
    }

    QApplication::setOverrideCursor(Qt::WaitCursor);
    m_msgReport->PrintOkMsg("正在解析 DICOM 序列，请稍候...");

    QString pythonExe = PYTHON_EXE_PATH;
    QString scriptPath = SCRIPT_ROOT_DIR + "dicom_loader.py";
    QString tempNiftiPath = QDir::tempPath() + "/temp_ct_cache.nii";

    QFile::remove(tempNiftiPath);

    QStringList params;
    params << scriptPath << targetPathForPython << tempNiftiPath;

    QProcess process;
    process.setProcessChannelMode(QProcess::MergedChannels); // 合并输出流
    process.start(pythonExe, params);

    if (!process.waitForFinished(PYTHON_DICOM_TIMEOUT)) {
        QApplication::restoreOverrideCursor();
        m_msgReport->PrintError("错误：数据解析超时，请检查 Python 环境或文件大小。");
        return;
    }
    if (!QFile::exists(tempNiftiPath)) {
        QApplication::restoreOverrideCursor();
        QString errorLog = QString::fromLocal8Bit(process.readAll());
        m_msgReport->PrintError("数据转换失败。详细日志:\n" + errorLog);
        return;
    }

    QApplication::restoreOverrideCursor();

    vtkSmartPointer<vtkNIFTIImageReader> niiReader = vtkSmartPointer<vtkNIFTIImageReader>::New();
    niiReader->SetFileName(tempNiftiPath.toStdString().c_str());
    niiReader->Update();

    m_ctImageData = niiReader->GetOutput();
    if (!m_ctImageData) {
        m_msgReport->PrintError("错误：无法读取图像数据。");
        return;
    }

    m_viewerX->setImageData(m_ctImageData); m_viewerX->setSliceOrientation(0);
    m_viewerY->setImageData(m_ctImageData); m_viewerY->setSliceOrientation(1);
    m_viewerZ->setImageData(m_ctImageData); m_viewerZ->setSliceOrientation(2);

    int midZ = m_viewerZ->getSliceMax() / 2;
    m_viewerZ->setSlice(midZ);
    m_viewerX->setSlice(m_viewerX->getSliceMax() / 2);
    m_viewerY->setSlice(m_viewerY->getSliceMax() / 2);

    double w = WINDOW_WIDTH, l = WINDOW_LEVEL;

    m_viewerZ->setColorWindow(w); m_viewerZ->setColorLevel(l);
    m_viewerX->setColorWindow(w); m_viewerX->setColorLevel(l);
    m_viewerY->setColorWindow(w); m_viewerY->setColorLevel(l);

    if (PatientManager::instance()->loadPatient(myPath)) {
        PatientData* p = PatientManager::instance()->getCurrentPatient();
        ui->lblCurrentName->setText(p->name);
        ui->lblCurrentID->setText(p->patientId);
        ui->lblCurrentAge->setText(QString::number(p->age));
        ui->lblCurrentGender->setText(p->gender);
        ui->tabWidget->setCurrentIndex(2);
    }

    LoadPatientMetaJSON(myPath);

    double* center = m_ctImageData->GetCenter();
    double length = m_ctImageData->GetLength();
    double safeScale = length * SAFE_SCALE_RATIO;

    m_viewerX->setupCustomCamera(center, length, safeScale, 0);
    m_viewerY->setupCustomCamera(center, length, safeScale, 1);
    m_viewerZ->setupCustomCamera(center, length, safeScale, 2);

    m_msgReport->PrintOkMsg(QString("CT 数据加载成功。总切片数: %1").arg(midZ*2));
}

/**
 * @brief 手动或自动加载 NIfTI 文件
 * 优先加载缓存的 temp_ct_cache.nii，如果不存在则弹出文件选择框
 */
void MainWindow::on_pushButton_loadNifti_clicked()
{
    QString autoPath = QDir::tempPath() + "/temp_ct_cache.nii";

    if (QFile::exists(autoPath)) {
        currentNiftiFile = autoPath;
        currentDicomFolder.clear();

        m_msgReport->PrintOkMsg("已自动加载转换后的 NIfTI: " + autoPath);
    }
    else {
        m_msgReport->PrintWarning("未检测到自动转换的缓存文件，请手动选择...");

        QString niftiFile = QFileDialog::getOpenFileName(
            this,
            "Select NIfTI file",
            "./",
            "NIfTI Files (*.nii *.nii.gz)"
            );

        if(niftiFile.isEmpty()) return;

        currentNiftiFile = niftiFile;
        currentDicomFolder.clear();
        m_msgReport->PrintOkMsg("手动加载 NIfTI 成功: " + niftiFile);
    }
}

// ==================================================================================
// 核心业务功能：AI 分割与三维重建
// ==================================================================================

/**
 * @brief 执行 AI 分割
 * 调用 segment.py 对当前 CT 数据进行分割，并显示结果
 */
void MainWindow::on_pushButton_clicked()
{
    if(currentDicomFolder.isEmpty() && currentNiftiFile.isEmpty())
    {
        m_msgReport->PrintError("请先加载 CT 数据再进行分割。");
        return;
    }

    m_msgReport->PrintOkMsg("正在运行分割算法，请稍候...");
    QApplication::setOverrideCursor(Qt::WaitCursor);

    QString pythonExe = PYTHON_EXE_PATH;
    QString pythonScript = SCRIPT_ROOT_DIR + "segment.py";
    QString outputDir = SCRIPT_ROOT_DIR + "segment_output/";
    QString outputFile = outputDir + "result.nii.gz";
    QString vtiFile = outputDir + "result.vti";

    QDir().mkpath(outputDir); // 确保输出目录存在

    // =========================================================
    //  运行前，必须先删除旧文件
    // =========================================================
    if (QFile::exists(outputFile)) {
        QFile::remove(outputFile);
        m_msgReport->PrintMsg("已清理旧的 NIfTI 结果缓存。");
    }
    if (QFile::exists(vtiFile)) {
        QFile::remove(vtiFile);
        m_msgReport->PrintMsg("已清理旧的 VTI 模型缓存。");
    }
    // =========================================================

    QStringList arguments;
    arguments << pythonScript;
    // 优先使用缓存的NIfTI，如果没有则使用当前加载的路径
    QString inputPath = currentNiftiFile.isEmpty() ? (QDir::tempPath() + "/temp_ct_cache.nii") : currentNiftiFile;
    // 如果还没文件，说明逻辑有漏洞，这里简单处理
    if(!QFile::exists(inputPath)) inputPath = currentDicomFolder;
    arguments << inputPath << outputFile;

    QProcess process;
    process.start(pythonExe, arguments);

    if(!process.waitForFinished(PYTHON_SEG_TIMEOUT))
    {
        QApplication::restoreOverrideCursor();
        m_msgReport->PrintError("错误：算法响应超时 ");
        return;
    }

    QApplication::restoreOverrideCursor();
    QString stdError = QString::fromLocal8Bit(process.readAllStandardError());

    if(QFile::exists(outputFile))
    {
        m_msgReport->PrintOkMsg("分割完成，正在渲染结果...");

        QString vtiFile = outputFile;
        vtiFile.replace(".nii.gz", ".vti");

        if(QFile::exists(vtiFile))
        {
            SegmentationPanel* segPanel = new SegmentationPanel();
            segPanel->setSegmentationData(vtiFile);
            QMdiSubWindow* subWin = ui->mdiArea->addSubWindow(segPanel);
            segPanel->show();
            m_msgReport->PrintOkMsg("结果已显示。");
        }
        else {
            m_msgReport->PrintWarning("警告：未找到 VTI 格式结果，仅生成了 NIfTI。");
        }
    }
    else{
            // 如果文件被删了且没生成新的，就会走到这里
            m_msgReport->PrintError("分割失败或未生成结果文件。\n原因可能是：\n1. 输入的 CT 不是牙齿数据（算法不兼容）\n2. 显卡内存不足\n\nPython输出:\n" + stdError);
    }

}

/**
 * @brief 显示 VTI 格式的分割结果
 * 包含 Marching Cubes 提取、平滑处理和渲染
 */
void MainWindow::loadAndDisplaySegmentation(const QString& vtiFile)
{
    //读取分割结果文件（.vti格式）
    vtkSmartPointer<vtkXMLImageDataReader> vtiReader = vtkSmartPointer<vtkXMLImageDataReader>::New();
    vtiReader->SetFileName(vtiFile.toStdString().c_str());
    vtiReader->Update();
    m_segmentationData = vtiReader->GetOutput();

    //阈值处理 - 提取分割标签
    vtkSmartPointer<vtkImageThreshold> threshold = vtkSmartPointer<vtkImageThreshold>::New();
    threshold->SetInputData(m_segmentationData);
    threshold->ThresholdByLower(1);
    threshold->ReplaceInOn();
    threshold->SetInValue(255);
    threshold->ReplaceOutOn();
    threshold->SetOutValue(0);

    //等值面提取 - 生成3D表面网格
    vtkSmartPointer<vtkMarchingCubes> surface = vtkSmartPointer<vtkMarchingCubes>::New();
    surface->SetInputConnection(threshold->GetOutputPort());
    surface->SetValue(0, 1);
    surface->ComputeNormalsOn();
    surface->Update();

    //表面平滑处理 - 让模型更光滑
    vtkSmartPointer<vtkSmoothPolyDataFilter> smooth = vtkSmartPointer<vtkSmoothPolyDataFilter>::New();
    smooth->SetInputConnection(surface->GetOutputPort());
    smooth->SetNumberOfIterations(SMOOTH_ITERATIONS);
    smooth->SetRelaxationFactor(SMOOTH_RELAXATION);
    smooth->Update();

    //创建映射器
    vtkSmartPointer<vtkPolyDataMapper> mapper = vtkSmartPointer<vtkPolyDataMapper>::New();
    mapper->SetInputConnection(smooth->GetOutputPort());
    mapper->ScalarVisibilityOff();

    //创建Actor并设置颜色
    vtkSmartPointer<vtkActor> actor = vtkSmartPointer<vtkActor>::New();
    actor->SetMapper(mapper);
    actor->GetProperty()->SetColor(0.9, 0.9, 0.95);

    //在3D渲染窗口中显示
    RenderWidget3D* renderWidget = new RenderWidget3D();
    renderWidget->setAttribute(Qt::WA_DeleteOnClose);
    renderWidget->m_msgReport = m_msgReport;
    renderWidget->setActor(actor);
    ui->mdiArea->addSubWindow(renderWidget);
    renderWidget->show();

    m_msgReport->PrintOkMsg("分割结果已加载至 3D 视图。");
}

/**
 * @brief 表面重建 (Surface Reconstruction)
 * 基于当前 CT 数据和阈值滑块生成 ISO Surface
 */
void MainWindow::on_actionrecSurface_triggered()
{
    SurfaceMethod  surfaceMethod;
    surfaceMethod.setImageData(m_ctImageData);

    vtkSmartPointer<vtkActor> actor= surfaceMethod.buildSurface(ui->horizontalSlider_iso->value());

    RenderWidget3D* mRenderWidget;
    mRenderWidget=new RenderWidget3D();
    mRenderWidget->setAttribute(Qt::WA_DeleteOnClose);
    mRenderWidget->m_msgReport=m_msgReport;

    mRenderWidget->setActor(actor);
    ui->mdiArea->addSubWindow(mRenderWidget);

    mRenderWidget->show();
}

/**
 * @brief 体绘制 (Volume Rendering)
 * 基于当前 CT 数据进行体渲染
 */
void MainWindow::on_actionrecVolume_triggered()
{
    VolumeMethod  volumeMethod;
    volumeMethod.setImageData(m_ctImageData);

    // 设置体绘制参数
    VolumeParam  para;
    para.shade=ui->checkBoxShade->isChecked();
    volumeMethod.param=para;

    // 执行体绘制
    vtkSmartPointer<vtkVolume> actor= volumeMethod.buildVolume();

    RenderWidget3D* mRenderWidget;
    mRenderWidget=new RenderWidget3D();
    mRenderWidget->setAttribute(Qt::WA_DeleteOnClose);
    mRenderWidget->m_msgReport=m_msgReport;

    mRenderWidget->setVolume(actor);
    ui->mdiArea->addSubWindow(mRenderWidget);

    mRenderWidget->show();
}

// ==================================================================================
// AR 导航与模型加载
// ==================================================================================

/**
 * @brief 启动 AR 导航窗口
 * 初始化光学追踪设备并打开追踪视图
 */
// mainwindow.cpp

void MainWindow::on_actionStartARTracking_triggered()
{
    if (m_arTrackingWidget) {
        m_arTrackingWidget->show();
        m_arTrackingWidget->raise();
        m_arTrackingWidget->activateWindow();
        return;
    }

    // 定义路径变量
    QString upperPath = "";
    QString lowerPath = "";
    QString crownPath = "";

    PatientData* patient = PatientManager::instance()->getCurrentPatient();

    m_msgReport->PrintOkMsg("正在准备导航数据...");

    // 1. 尝试自动转换 (如果存在分割结果)
    if (patient) {
        QString vtiPath = SCRIPT_ROOT_DIR + "segment_output/result.vti";

        // 只有当 result.vti 存在时才进行转换
        if (QFile::exists(vtiPath)) {
            QString stlFolder = patient->getStlFolderPath();
            upperPath = stlFolder + "/auto_upper_jaw.stl";
            lowerPath = stlFolder + "/auto_lower_jaw.stl";

            m_msgReport->PrintMsg("正在生成上颌骨模型 (Label 3)...");
            // Label 3 = Upper Teeth
            if (!convertVtiToStl(vtiPath, upperPath, 3)) upperPath = "";

            m_msgReport->PrintMsg("正在生成下颌骨模型 (Label 4)...");
            // Label 4 = Lower Teeth
            if (!convertVtiToStl(vtiPath, lowerPath, 4)) lowerPath = "";

            m_msgReport->PrintOkMsg("模型生成完毕。");
        }
    }

    // 2. 创建窗口
    m_arTrackingWidget = new ARTrackingWidget(m_msgReport, "");

    // 3. 分别加载上牙和下牙
    // 参数顺序：loadModels(UpperPath, LowerPath, CrownPath)
    m_arTrackingWidget->loadModels(upperPath, lowerPath, "");

    // 4. 传递 CT 数据
    if (m_ctImageData) {
        m_arTrackingWidget->setCTData(m_ctImageData);
    } else {
        QString cachePath = QDir::tempPath() + "/temp_ct_cache.nii";
        if(QFile::exists(cachePath)) {
            vtkSmartPointer<vtkNIFTIImageReader> reader = vtkSmartPointer<vtkNIFTIImageReader>::New();
            reader->SetFileName(cachePath.toLocal8Bit().data());
            reader->Update();
            m_arTrackingWidget->setCTData(reader->GetOutput());
        }
    }

    m_arTrackingWidget->setAttribute(Qt::WA_DeleteOnClose, false);
    m_arTrackingWidget->setWindowFlags(Qt::Window);
    m_arTrackingWidget->setWindowTitle("AR Tracking System");
    m_arTrackingWidget->show();

    if(m_arTrackingWidget->startTracking())
        m_msgReport->PrintOkMsg("AR 导航系统启动成功。");
    else
        m_msgReport->PrintError("相机启动失败。");
}

/**
 * @brief 加载患者特定的 STL 模型
 * 扫描患者目录下的 STL 文件夹，加载所有模型并在 MDI 窗口中显示
 */
void MainWindow::on_btnLoadModel_clicked()
{
    PatientData* patient = PatientManager::instance()->getCurrentPatient();
    if (!patient) {
        m_msgReport->PrintError("没有加载病人数据！");
        return;
    }

    QString rawPath = patient->getCtFolderPath();
    QDir dirCheck(rawPath);

    QString stlFolderPathA = dirCheck.absolutePath() + "/STL";

    dirCheck.cdUp();
    QString pathOptionB = dirCheck.absolutePath() + "/STL";

    QString stlPath = "";

    if (QDir(stlFolderPathA).exists()) {
        stlPath = stlFolderPathA;
    }
    else if (QDir(pathOptionB).exists()) {
        stlPath = pathOptionB;
    }
    else {
        m_msgReport->PrintError("无法找到 STL 文件夹！已尝试路径:");
        return;
    }

    m_msgReport->PrintOkMsg("目标锁定: " + stlPath);
    QDir dir(stlPath);

    QStringList stlFiles = dir.entryList(QStringList() << "*.stl" << "*.STL", QDir::Files);

    if (stlFiles.isEmpty()) {
        m_msgReport->PrintError("文件夹为空！没有找到 .stl 文件");
        return;
    }

    QDir markupDir(stlPath);
    markupDir.cdUp();
    QString jsonBasePath = markupDir.absolutePath() + "/Markups/";

    for (const QString& fileName : stlFiles) {

        RenderWidget3D* subWindow = new RenderWidget3D();
        subWindow->m_msgReport = m_msgReport;

        QString fullStlPath = stlPath + "/" + fileName;
        vtkSmartPointer<vtkSTLReader> stlReader = vtkSmartPointer<vtkSTLReader>::New();
        stlReader->SetFileName(fullStlPath.toStdString().c_str());
        stlReader->Update();

        vtkSmartPointer<vtkPolyDataMapper> mapper = vtkSmartPointer<vtkPolyDataMapper>::New();
        mapper->SetInputConnection(stlReader->GetOutputPort());

        vtkSmartPointer<vtkActor> actor = vtkSmartPointer<vtkActor>::New();
        actor->SetMapper(mapper);
        actor->GetProperty()->SetColor(0.95, 0.90, 0.85); // 骨骼色

        if (subWindow->GetRenderer()) {
            subWindow->GetRenderer()->AddActor(actor);
        }

        // 匹配窗口标题和 JSON
        QString lowerName = fileName.toLower();
        QString targetJson = "";
        QString windowTitle = "Model View";

        if (lowerName.contains("hip") || lowerName.contains("tha")) {
            targetJson = jsonBasePath + "tha.mrk.json";
            windowTitle = "Hip / THA View";
        }
        else if (lowerName.contains("knee") || lowerName.contains("tka")) {
            targetJson = jsonBasePath + "tka.mrk.json";
            windowTitle = "Knee / TKA View";
        }
        else if (lowerName.contains("ankle")) {
            targetJson = jsonBasePath + "ankle.mrk.json";
            windowTitle = "Ankle View";
        }

        subWindow->setWindowTitle(windowTitle);

        ui->mdiArea->addSubWindow(subWindow);
        subWindow->show();

        if (subWindow->GetRenderer()) {
            subWindow->GetRenderer()->ResetCamera();
        }
    }
    if (!stlFiles.isEmpty()) {
        m_msgReport->PrintOkMsg(QString("已加载 %1 个 3D 模型文件。").arg(stlFiles.count()));
    }

    ui->mdiArea->tileSubWindows();
}

/**
 * @brief 显示/隐藏标记点 (Landmarks)
 * 这是一个 CheckBox 的槽函数。选中时加载 JSON，取消选中时移除 Actor。
 */
void MainWindow::on_btnShowLandmarks_clicked(bool checked)
{
    QMdiSubWindow *activeSubWindow = ui->mdiArea->currentSubWindow();
    if (!activeSubWindow) {
        m_msgReport->PrintError("请先打开一个加载了模型的 3D 窗口！");
        ui->btnShowLandmarks->setChecked(false);
        return;
    }

    RenderWidget3D *w = qobject_cast<RenderWidget3D*>(activeSubWindow->widget());
    if (!w || !w->GetRenderer()) {
        m_msgReport->PrintError("无法获取 3D 渲染环境！");
        return;
    }

    vtkRenderer* renderer = w->GetRenderer();
    if (checked){
        PatientData* patient = PatientManager::instance()->getCurrentPatient();
        if (!patient) return;
        QString rawPath = patient->getCtFolderPath();
        QDir dir(rawPath);
        QString pathA = dir.absolutePath() + "/Markups";
        dir.cdUp();
        QString pathB = dir.absolutePath() + "/Markups";
        QString dataPath = "";

        if (QDir(pathA).exists()) {
            dataPath = pathA;
        }
        else if (QDir(pathB).exists()) {
            dataPath = pathB;
        }
        else {
            m_msgReport->PrintError("找不到 Markups 文件夹！请检查路径。");
            if(checked) ui->btnShowLandmarks->setChecked(false);
            return;
        }

        m_msgReport->PrintOkMsg("正在加载标注点...");
        DrawLandmarksFromJSON(dataPath + "/tha.mrk.json", renderer);   // 髋
        DrawLandmarksFromJSON(dataPath + "/tka.mrk.json", renderer);   // 膝
        DrawLandmarksFromJSON(dataPath + "/ankle.mrk.json", renderer); // 踝

        m_msgReport->PrintOkMsg("标注点已显示");
    }
    else {
        if (m_landmarkProps.isEmpty()) return;
        for (auto prop : m_landmarkProps) {
            renderer->RemoveActor(prop);
        }
        m_landmarkProps.clear();
        m_msgReport->PrintOkMsg("标注点已隐藏");
    }
    w->GetRenderWindow()->Render();
    // QString dataPath = "E:/Code/01HandleDemo/3DReconstruction/patientdata/BAI_XIU_HUA_Y8338958_R/";
}

/**
 * @brief 将分割结果(VTI)转换为STL模型并保存
 * @param vtiPath 输入的VTI文件路径
 * @param saveStlPath 输出的STL文件路径
 * @param labelValue 要提取的标签值 (根据 dataset.json，3是上牙，4是下牙。如果要都显示，需要特殊处理，这里演示提取全部非0区域)
 */
bool MainWindow::convertVtiToStl(const QString& vtiPath, const QString& saveStlPath, int labelID)
{
    // 1. 读取 VTI
    vtkSmartPointer<vtkXMLImageDataReader> reader = vtkSmartPointer<vtkXMLImageDataReader>::New();
    reader->SetFileName(vtiPath.toLocal8Bit().data());
    reader->Update();

    // 2. 提取特定标签 (Skull=1, Jaw=2, Upper=3, Lower=4)
    vtkSmartPointer<vtkImageThreshold> threshold = vtkSmartPointer<vtkImageThreshold>::New();
    threshold->SetInputConnection(reader->GetOutputPort());

    // 只提取指定的 labelID
    threshold->ThresholdBetween(labelID, labelID);

    threshold->ReplaceInOn();
    threshold->SetInValue(1);       // 选中的区域设为 1 (前景)
    threshold->ReplaceOutOn();
    threshold->SetOutValue(0);      // 其他区域设为 0 (背景)

    // 关键：转为浮点数以便高斯平滑
    threshold->SetOutputScalarTypeToFloat();
    threshold->Update();

    // 3. 高斯平滑 (消除阶梯纹)
    vtkSmartPointer<vtkImageGaussianSmooth> gaussian = vtkSmartPointer<vtkImageGaussianSmooth>::New();
    gaussian->SetInputConnection(threshold->GetOutputPort());
    gaussian->SetStandardDeviations(1.0, 1.0, 1.0);
    gaussian->SetRadiusFactors(1.5, 1.5, 1.5);
    gaussian->Update();

    // 4. Marching Cubes
    vtkSmartPointer<vtkMarchingCubes> surface = vtkSmartPointer<vtkMarchingCubes>::New();
    surface->SetInputConnection(gaussian->GetOutputPort());
    surface->SetValue(0, 0.5);
    surface->Update();

    // 5. WindowedSinc 平滑
    vtkSmartPointer<vtkWindowedSincPolyDataFilter> smoother = vtkSmartPointer<vtkWindowedSincPolyDataFilter>::New();
    smoother->SetInputConnection(surface->GetOutputPort());
    smoother->SetNumberOfIterations(20);
    smoother->SetPassBand(0.1);
    smoother->FeatureEdgeSmoothingOff();
    smoother->BoundarySmoothingOff();
    smoother->NonManifoldSmoothingOn();
    smoother->NormalizeCoordinatesOn();
    smoother->Update();

    // 6. 计算法线
    vtkSmartPointer<vtkPolyDataNormals> normals = vtkSmartPointer<vtkPolyDataNormals>::New();
    normals->SetInputConnection(smoother->GetOutputPort());
    normals->ComputePointNormalsOn();
    normals->SplittingOff();
    normals->Update();

    // 7. 保存 STL
    QFileInfo fileInfo(saveStlPath);
    QDir dir = fileInfo.absoluteDir();
    if (!dir.exists()) dir.mkpath(".");

    vtkSmartPointer<vtkSTLWriter> writer = vtkSmartPointer<vtkSTLWriter>::New();
    writer->SetFileName(saveStlPath.toLocal8Bit().data());
    writer->SetInputConnection(normals->GetOutputPort());
    writer->SetFileTypeToBinary();

    return (writer->Write() == 1);
}

// ==================================================================================
// 工具函数与其他槽函数
// ==================================================================================

// 辅助：加载单个 STL (用于调试或扩展)
void MainWindow::onViewPatientStl(const QString& stlPath)
{
    vtkSmartPointer<vtkSTLReader> stlReader = vtkSmartPointer<vtkSTLReader>::New();
    stlReader->SetFileName(stlPath.toStdString().c_str());
    stlReader->Update();

    vtkSmartPointer<vtkPolyDataMapper> mapper = vtkSmartPointer<vtkPolyDataMapper>::New();
    mapper->SetInputConnection(stlReader->GetOutputPort());

    vtkSmartPointer<vtkActor> boneActor = vtkSmartPointer<vtkActor>::New();
    boneActor->SetMapper(mapper);
    boneActor->GetProperty()->SetColor(0.9, 0.9, 0.95);

    RenderWidget3D* renderWidget = new RenderWidget3D();
    renderWidget->setAttribute(Qt::WA_DeleteOnClose);
    renderWidget->m_msgReport = m_msgReport;

    renderWidget->setActor(boneActor);

    ui->mdiArea->addSubWindow(renderWidget);
    renderWidget->show();

    m_msgReport->PrintOkMsg("STL Model Loaded: " + QFileInfo(stlPath).fileName());
}

// 辅助：刷新 CT 视图 (用于缓存恢复)
void MainWindow::onViewPatientCt() {
    PatientData* patient = PatientManager::instance()->getCurrentPatient();
    if(!patient) return;

    QString tempNiftiPath = QDir::tempPath() + "/temp_ct_cache.nii";
    vtkSmartPointer<vtkImageData> tempCtiData;

    if (QFile::exists(tempNiftiPath)) {
        vtkSmartPointer<vtkNIFTIImageReader> niiReader = vtkSmartPointer<vtkNIFTIImageReader>::New();
        niiReader->SetFileName(tempNiftiPath.toStdString().c_str());
        niiReader->Update();
        tempCtiData = niiReader->GetOutput();
        m_msgReport->PrintOkMsg("已通过缓存恢复 CT 视图");
    }
    else {
        QString ctPath = patient->getCtFolderPath();
        m_msgReport->PrintWarning("缓存丢失，尝试直接读取 DICOM...");
        m_dicomReader->SetDirectoryName(ctPath.toStdString().c_str());
        m_dicomReader->Update();
        tempCtiData = m_dicomReader->GetOutput();
    }

    if (!tempCtiData) return;
    m_ctImageData = tempCtiData;
    m_viewerX->setImageData(tempCtiData);

    m_viewerX->setImageData(tempCtiData);
    m_viewerY->setImageData(tempCtiData);
    m_viewerZ->setImageData(tempCtiData);

    double* bounds = tempCtiData->GetBounds();
    double zLength = bounds[5] - bounds[4];
    double xLength = bounds[1] - bounds[0];
    double yLength = bounds[3] - bounds[2];

    double finalScale = std::max(zLength, std::max(xLength, yLength)) / 2.0 * 1.1;

    m_viewerX->setParallelScale(finalScale);
    m_viewerY->setParallelScale(finalScale);
    m_viewerZ->setParallelScale(finalScale);

    // 调用之前定义的 render() 接口
    m_viewerX->render();
    m_viewerY->render();
    m_viewerZ->render();
}

// 槽：患者切换时更新 UI 标签
void MainWindow::onPatientChanged(PatientData* patient) {
    if(!patient) return;
    ui->lblCurrentName->setText(patient->name);
    ui->lblCurrentID->setText(patient->patientId);
    ui->lblCurrentAge->setText(QString::number(patient->age));
    ui->lblCurrentGender->setText(patient->gender);
}

// 槽：主题切换
void MainWindow::on_actionLightStyle_triggered()
{
    ChangeStyle("light");
}

void MainWindow::on_actionBlackStyle_triggered()
{
    ChangeStyle("black");
}

// 槽：MDI 窗口布局管理
void MainWindow::on_actionMDIMode_triggered(bool checked)
{
    if (checked)
    {
        // Tab多页显示模式
        ui->mdiArea->setViewMode(QMdiArea::TabbedView);
        ui->mdiArea->setTabsClosable(true);

    }
    // 子窗口模式
    else
    {
        ui->mdiArea->setViewMode(QMdiArea::SubWindowView);

    }
}

void MainWindow::on_actionTileMode_triggered()
{
    // 设置平铺模式
    ui->mdiArea->tileSubWindows();

}

void MainWindow::on_actioncascadMode_triggered()
{
    // 设置级联模式
    ui->mdiArea->cascadeSubWindows();
}

// 槽：等值面滑块联动
void MainWindow::on_horizontalSlider_iso_valueChanged(int value)
{
    ui->doubleSpinBox->setValue(value);
}

// 槽：来控制其他窗口的显示与隐藏
void MainWindow::onViewerMaximize(ImageViewerWidget* sender, bool maximized)
{
    // 定义一个列表，包含所有视窗
    QList<ImageViewerWidget*> viewers;
    viewers << m_viewerX << m_viewerY << m_viewerZ;

    if (maximized) {
        // === 最大化模式 ===
        for (auto v : viewers) {
            if (v == sender) {
                v->show();
            } else {
                v->hide();
            }
        }
    } else {
        // === 恢复模式 ===
        for (auto v : viewers) {
            v->show();
        }
    }
}

//槽：slice窗口显示与否
void MainWindow::on_actionToggleSlices_triggered()
{
    // 【新增安全检查】如果指针为空，直接返回，防止崩溃
    if (!m_subWinX || !m_subWinY || !m_subWinZ) {
        m_msgReport->PrintError("错误：切片窗口未初始化！");
        return;
    }

    // 检查当前状态：只要有一个是显示的，就认为是显示状态
    bool isVisible = m_subWinX->isVisible() || m_subWinY->isVisible() || m_subWinZ->isVisible();

    if (isVisible) {
        m_subWinX->hide();
        m_subWinY->hide();
        m_subWinZ->hide();
    } else {
        m_subWinX->show();
        m_subWinY->show();
        m_subWinZ->show();

        // 恢复正常大小并自动排列
        m_subWinX->showNormal();
        m_subWinY->showNormal();
        m_subWinZ->showNormal();

        updateSliceLayout();

        QCoreApplication::processEvents();

        m_viewerX->resetCamera();
        m_viewerY->resetCamera();
        m_viewerZ->resetCamera();
    }
}

// 辅助：自动计算并排列左侧三个窗口
void MainWindow::updateSliceLayout()
{
    // 如果窗口指针无效，或者被隐藏了，就不排了
    if (!m_subWinX || !m_subWinY || !m_subWinZ) return;

    // 如果任何一个窗口处于“最大化”状态（我们自定义的最大化），则不执行自动排列
    // (通过判断是否有一个窗口特别大来识别)
    if (m_subWinX->width() > ui->mdiArea->width() - 50) return;

    // 获取 MDI 区域当前的宽和高
    int w = ui->mdiArea->width();
    int h = ui->mdiArea->height();
    if (h == 0) return;

    // 设定侧边栏宽度：占总宽度的 25%，但限制在 [300, 500] 之间
    int sideWidth = w * 0.25;
    if (sideWidth < 300) sideWidth = 300;
    if (sideWidth > 500) sideWidth = 500;

    // 高度平分 3 份
    int eachHeight = h / 3;

    // 强制设置几何位置 (x, y, w, h)
    // 这样无论怎么拉伸主窗口，它们永远整齐地贴在左边
    m_subWinX->setGeometry(0, 0,            sideWidth, eachHeight);
    m_subWinY->setGeometry(0, eachHeight,   sideWidth, eachHeight);
    m_subWinZ->setGeometry(0, eachHeight*2, sideWidth, h - eachHeight*2); // 最后一份填满剩余
}

// 辅助：当主窗口拉伸时，自动触发上面的布局函数
void MainWindow::resizeEvent(QResizeEvent *event)
{
    QMainWindow::resizeEvent(event); // 必须调用父类
    updateSliceLayout();             // 重新计算位置
}

// mainwindow.cpp - 文件末尾

// 辅助：拦截关闭事件，防止 VTK 上下文丢失导致白屏
bool MainWindow::eventFilter(QObject *obj, QEvent *event)
{
    // 1. 判断是不是那三个切片窗口发出的事件
    if (obj == m_subWinX || obj == m_subWinY || obj == m_subWinZ) {

        // 2. 判断是不是“关闭”请求 (用户点了 x)
        if (event->type() == QEvent::Close) {

            // 3. Hide
            QMdiSubWindow *subWin = qobject_cast<QMdiSubWindow*>(obj);
            if (subWin) {
                subWin->hide();
            }

            return true;
        }
    }

    // 对于其他组件或其他事件，走默认流程，互不影响
    return QMainWindow::eventFilter(obj, event);
}
