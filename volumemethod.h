#ifndef VOLUMEMETHOD_H
#define VOLUMEMETHOD_H
#include"global_headers.h"

// 体绘制参数结构体
struct VolumeParam{
    bool   shade=false;// 是否启用阴影效果，提升3D视觉真实感

};

// 体绘制方法类，用于直接可视化3D医学图像体数据
class VolumeMethod
{
public:
    VolumeMethod();

    VolumeParam param;// 体绘制参数配置
    // 设置输入的3D图像数据（CT扫描数据）
    void  setImageData(  vtkSmartPointer<vtkImageData>  imageData);
    // 构建体绘制对象
    // 返回: 用于直接渲染的vtkVolume对象
    vtkSmartPointer<vtkVolume> buildVolume();

private:
    // 存储的图像数据
    vtkSmartPointer<vtkImageData>  m_ImageData;
};

#endif // VOLUMEMETHOD_H
