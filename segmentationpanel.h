#ifndef SEGMENTATIONPANEL_H
#define SEGMENTATIONPANEL_H

#include <QWidget>
#include <QMap>
#include <QCheckBox>
#include "global_headers.h"

class QVTKOpenGLNativeWidget;

namespace Ui {
class SegmentationPanel;
}

struct SegmentMeta {
    int labelID;
    QString name;
    double color[3];
};

class SegmentationPanel : public QWidget
{
    Q_OBJECT

public:
    explicit SegmentationPanel(QWidget *parent = nullptr);
    ~SegmentationPanel();
    void setSegmentationData(const QString& vtiFilePath);

private slots:
    void on_btnExport_clicked(); // 改名更清晰
    void on_btnApply_clicked();  // 改名更清晰
    void on_checkAll_stateChanged(int arg1);// 全选/反选

    // 动态生成的 CheckBox 槽函数
    void onDynamicFilterChanged();

protected:
    void showEvent(QShowEvent *event) override;

private:
    Ui::SegmentationPanel *ui;
    // VTK 相关成员变量
    QVTKOpenGLNativeWidget* mVTKWidget;
    vtkSmartPointer<vtkRenderer> mRenderer;
    vtkSmartPointer<vtkGenericOpenGLRenderWindow> mRenderWindow;
    vtkSmartPointer<vtkImageData> mSegmentationData;  // 保存分割结果数据

    // Key: labelID, Value: vtkActor
    QMap<int, vtkSmartPointer<vtkActor>> m_actorMap;

    // Key: labelID, Value: 对应的 CheckBox 指针
    QMap<int, QCheckBox*> m_checkBoxMap;

    // 存储配置信息
    QList<SegmentMeta> m_configList;

    void initConfig(); // 初始化配置
    void clearOldData();
};

#endif // SEGMENTATIONPANEL_H
