#ifndef SURFACEMETHOD_H
#define SURFACEMETHOD_H
#include"global_headers.h"


class SurfaceMethod
{
public:
    SurfaceMethod();
    //设置输入的3D图像数据（CT扫描数据）
    void  setImageData(  vtkSmartPointer<vtkImageData>  imageData);

    // 构建面绘制模型
    // iso: 等值面阈值，决定提取哪个密度值的表面（如骨骼、软组织）
    // 返回: 生成的3D 面绘制Actor
    vtkSmartPointer<vtkActor> buildSurface(double iso);

private:
    // 存储的图像数据
    vtkSmartPointer<vtkImageData>  m_ImageData;
};

#endif // SURFACEMETHOD_H
