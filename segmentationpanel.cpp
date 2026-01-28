#include "segmentationpanel.h"
#include "QVTKOpenGLNativeWidget.h"
#include "ui_segmentationpanel.h"
#include <vtkXMLImageDataReader.h>
#include <QVBoxLayout>
#include <vtkImageThreshold.h>
#include <vtkMarchingCubes.h>
#include <vtkSmoothPolyDataFilter.h>
#include <vtkInteractorStyleTrackballCamera.h>
#include <vtkPolyDataNormals.h>
#include <vtkWindowedSincPolyDataFilter.h>
#include <vtkDecimatePro.h>
#include <vtkDecimatePro.h>
#include"global_headers.h"

SegmentationPanel::SegmentationPanel(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::SegmentationPanel)
{
    ui->setupUi(this);

    initConfig();

    mVTKWidget = new QVTKOpenGLNativeWidget(this);
    mRenderer = vtkSmartPointer<vtkRenderer>::New();
    mRenderWindow = vtkSmartPointer<vtkGenericOpenGLRenderWindow>::New();
    mRenderWindow->AddRenderer(mRenderer);
    mVTKWidget->setRenderWindow(mRenderWindow);
    vtkSmartPointer<vtkInteractorStyleTrackballCamera> style = vtkSmartPointer<vtkInteractorStyleTrackballCamera>::New();
    if (mRenderWindow->GetInteractor()) { // 加个判断更保险
        mRenderWindow->GetInteractor()->SetInteractorStyle(style);
    }

    mRenderer->SetBackground(0.1, 0.1, 0.15);
    mRenderer->SetBackground2(0.25, 0.25, 0.35);
    mRenderer->GradientBackgroundOn();

    if(ui->widget->layout()) delete ui->widget->layout(); // 清理旧布局
    QVBoxLayout* rightLayout = new QVBoxLayout(ui->widget);
    rightLayout->setContentsMargins(0,0,0,0);
    rightLayout->addWidget(mVTKWidget);

    QVBoxLayout* controlLayout = ui->verticalLayout;

    for(const auto& meta : m_configList) {
        QCheckBox* cb = new QCheckBox(this);
        cb->setText(QString("%1 (%2)").arg(meta.name).arg(meta.labelID));
        cb->setChecked(true); // 默认选中
        cb->setProperty("labelID", meta.labelID); // 存储 ID 供槽函数使用

        cb->setCursor(Qt::PointingHandCursor);

        controlLayout->insertWidget(controlLayout->count() - 2, cb); // 插在 Spacer 和 Button 之前

        m_checkBoxMap.insert(meta.labelID, cb);

        connect(cb, &QCheckBox::toggled, this, &SegmentationPanel::onDynamicFilterChanged);
    }

    connect(ui->btnApply, &QPushButton::clicked, this, &SegmentationPanel::on_btnApply_clicked);
    connect(ui->btnExport, &QPushButton::clicked, this, &SegmentationPanel::on_btnExport_clicked);
    connect(ui->checkBox, &QCheckBox::stateChanged, this, &SegmentationPanel::on_checkAll_stateChanged);

    this->setStyleSheet(R"(
        /* 整体背景 */
        QWidget {
            background-color: #FFFFFF;
            font-family: "Segoe UI", "Microsoft YaHei";
            font-size: 14px;
            color: #333333;
        }

        /* 左侧面板区域 */
        QWidget#widget_2 {
            background-color: #F9FAFB;
            border-right: 1px solid #E0E0E0;
        }

        /* 标题 Label */
        QLabel {
            font-weight: bold;
            font-size: 16px;
            color: #007AFF;
            padding: 10px 0;
            border-bottom: 2px solid #E0E0E0;
        }

        /* 复选框美化 */
        QCheckBox {
            spacing: 8px;
            padding: 5px;
        }
        QCheckBox::indicator {
            width: 20px;
            height: 20px;
            border: 2px solid #BDC3C7;
            border-radius: 4px;
            background: white;
        }
        QCheckBox::indicator:hover {
            border-color: #007AFF;
        }
        QCheckBox::indicator:checked {
            background-color: #007AFF;
            border-color: #007AFF;
            /* 这里可以使用自定义勾选图标，如果没有，Qt 会绘制默认的 */
            image: url(:/resource/icon/check_white.png);
        }
        QCheckBox:hover {
            background-color: #F0F7FF;
            border-radius: 4px;
        }

        /* 按钮美化 */
        QPushButton {
            background-color: white;
            border: 1px solid #007AFF;
            color: #007AFF;
            border-radius: 6px;
            padding: 6px 12px;
            font-weight: 600;
        }
        QPushButton:hover {
            background-color: #F0F9FF;
        }
        QPushButton:pressed {
            background-color: #007AFF;
            color: white;
        }

        /* 特别强调 'Apply' 按钮 */
        QPushButton#pushButton {
            background-color: #007AFF;
            color: white;
            border: none;
        }
        QPushButton#pushButton:hover {
            background-color: #0062CC;
        }
    )");

}

SegmentationPanel::~SegmentationPanel()
{
    delete ui;
}

// 初始化数据字典
void SegmentationPanel::initConfig() {
    m_configList.clear();
    // 格式: {LabelID, Name, {R, G, B}}
    m_configList.append({1, "Skull",       {0.9, 0.9, 0.8}});
    m_configList.append({2, "JawBone",     {0.95, 0.95, 0.9}});
    m_configList.append({3, "Upper Teeth", {1.0, 1.0, 1.0}}); // 注意：你的注释里写 4，我这里改回 3，请核对 dataset.json
    m_configList.append({4, "Lower Teeth", {1.0, 1.0, 1.0}});
    m_configList.append({5, "Nerve Canal", {1.0, 0.6, 0.2}}); // 橙色更醒目
}

void SegmentationPanel::setSegmentationData(const QString& vtiFilePath)
{
    // 1. 安全检查：确保文件存在且不为空
    QFileInfo fileInfo(vtiFilePath);
    if (!fileInfo.exists() || fileInfo.size() == 0) {
        qDebug() << "Error: VTI file is empty or missing!";
        return;
    }

    // 清理旧数据
    for(auto actor : m_actorMap) mRenderer->RemoveActor(actor);
    m_actorMap.clear();

    vtkSmartPointer<vtkXMLImageDataReader> reader = vtkSmartPointer<vtkXMLImageDataReader>::New();
    reader->SetFileName(vtiFilePath.toStdString().c_str());
    reader->Update();

    mSegmentationData = reader->GetOutput();
    if (!mSegmentationData) return; // 防止空指针崩溃

    // 根据配置列表生成 Actor
    for(const auto& meta : m_configList) {

        // --- 1. 提取 (Threshold) ---
        vtkSmartPointer<vtkImageThreshold> threshold = vtkSmartPointer<vtkImageThreshold>::New();
        threshold->SetInputData(mSegmentationData);
        threshold->ThresholdBetween(meta.labelID, meta.labelID);
        threshold->ReplaceInOn(); threshold->SetInValue(1);
        threshold->ReplaceOutOn(); threshold->SetOutValue(0);
        threshold->Update();

        // --- 2. 移动立方体 (Marching Cubes) ---
        vtkSmartPointer<vtkMarchingCubes> surface = vtkSmartPointer<vtkMarchingCubes>::New();
        surface->SetInputConnection(threshold->GetOutputPort());
        surface->SetValue(0, 0.5);
        surface->Update();

        // 如果该标签没有提取到任何点，跳过
        if(surface->GetOutput()->GetNumberOfPoints() == 0) continue;

        // 防止头骨模型过大导致内存溢出闪退
        vtkSmartPointer<vtkDecimatePro> decimate = vtkSmartPointer<vtkDecimatePro>::New();
        decimate->SetInputConnection(surface->GetOutputPort());
        decimate->SetTargetReduction(0.5); // 减少 50% 的面片 (根据需要调整，0.5-0.8都很安全)
        decimate->PreserveTopologyOn();
        decimate->Update();

        // --- 3. 平滑 (WindowedSinc) ---
        vtkSmartPointer<vtkWindowedSincPolyDataFilter> smooth = vtkSmartPointer<vtkWindowedSincPolyDataFilter>::New();
        smooth->SetInputConnection(decimate->GetOutputPort());
        smooth->SetNumberOfIterations(15); // 降低迭代次数也能省内存
        smooth->FeatureEdgeSmoothingOff();
        smooth->BoundarySmoothingOff();
        smooth->NonManifoldSmoothingOn();
        smooth->NormalizeCoordinatesOn();
        smooth->Update();

        // --- 4. 计算法线 ---
        vtkSmartPointer<vtkPolyDataNormals> normals = vtkSmartPointer<vtkPolyDataNormals>::New();
        normals->SetInputConnection(smooth->GetOutputPort());
        normals->ComputePointNormalsOn();
        normals->Update();

        // --- 5. 渲染 ---
        vtkSmartPointer<vtkPolyDataMapper> mapper = vtkSmartPointer<vtkPolyDataMapper>::New();
        mapper->SetInputConnection(normals->GetOutputPort());
        mapper->ScalarVisibilityOff();

        vtkSmartPointer<vtkActor> actor = vtkSmartPointer<vtkActor>::New();
        actor->SetMapper(mapper);
        actor->GetProperty()->SetColor(meta.color[0], meta.color[1], meta.color[2]);
        actor->GetProperty()->SetSpecular(0.2);
        actor->GetProperty()->SetSpecularPower(10);

        mRenderer->AddActor(actor);
        m_actorMap.insert(meta.labelID, actor);
    }

    mRenderer->ResetCamera();
    mRenderWindow->Render();
}

// 全选/反选
void SegmentationPanel::on_checkAll_stateChanged(int arg1)
{
    bool checked = (arg1 == Qt::Checked);
    // 遍历所有动态生成的 CheckBox 并设置状态
    // 由于我们连接了 toggled 信号，这里设置状态会自动触发 onDynamicFilterChanged 更新 3D
    for(auto cb : m_checkBoxMap) {
        cb->setChecked(checked);
    }
}

void SegmentationPanel::on_btnApply_clicked()
{
    if (mRenderer) {
        mRenderer->ResetCamera(); // 重置相机视角
        mRenderWindow->Render();
    }
}

void SegmentationPanel::on_btnExport_clicked()
{
    // 目前这里可以留空，或者打印一条日志
    // 后面可以在这里实现导出 STL 或 Mask 的功能
    qDebug() << "Export button clicked (Functionality to be implemented)";
}
// 动态 CheckBox 的槽函数：即点即现
void SegmentationPanel::onDynamicFilterChanged() {
    QCheckBox* senderBox = qobject_cast<QCheckBox*>(sender());
    if(!senderBox) return;

    int labelID = senderBox->property("labelID").toInt();
    bool isVisible = senderBox->isChecked();

    if(m_actorMap.contains(labelID)) {
        m_actorMap[labelID]->SetVisibility(isVisible);
        mRenderWindow->Render();
    }
}
void SegmentationPanel::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event); // 调用父类方法

    // 只有当渲染器存在时才重置
    if (mRenderer) {
        // 强制重置相机，确保模型在视野正中心
        mRenderer->ResetCamera();

        // 再次渲染，刷新画面
        mRenderWindow->Render();
    }
}
