#include "surfacemethod.h"

SurfaceMethod::SurfaceMethod()
{

}

void SurfaceMethod::setImageData(vtkSmartPointer<vtkImageData> imageData)
{
    m_ImageData=imageData;

}

vtkSmartPointer<vtkActor> SurfaceMethod::buildSurface(double iso)
{
    /*
    注意vtkImageShiftScale的参数，对f(x,y)和参数shift、scale，灰度映射后的结果是 g(x,y)=(f(x,y)+shift)*scale ，
  原始dicom文件中的像素值一般就是CT值，取值一般是-1024~3096，
  可以通过灰度直方图和需求设定这两个参数，shift一般取1024都是没有问题的。
     * */
    vtkSmartPointer<vtkImageShiftScale> imgShiftScale =vtkSmartPointer<vtkImageShiftScale>::New();
    imgShiftScale->SetOutputScalarTypeToUnsignedChar();
    imgShiftScale->ClampOverflowOn();
    imgShiftScale->SetShift(1024);
    imgShiftScale->SetScale(0.08);
    imgShiftScale->SetInputData(m_ImageData);
    imgShiftScale->Update();

    //抽取等值面为骨头的信息
    vtkSmartPointer< vtkMarchingCubes > boneExtractor = vtkSmartPointer< vtkMarchingCubes >::New();
    boneExtractor->SetInputData( imgShiftScale->GetOutput());
    boneExtractor->SetValue(0,iso); //设置提取的等值信息
    //  boneExtractor->SetNumberOfContours(1);
    boneExtractor->Update();

    //剔除旧的或废除的数据单元，提高绘制速度(可略去这一步)
    vtkSmartPointer< vtkStripper > boneStripper = vtkSmartPointer< vtkStripper >::New(); //三角带连接
    boneStripper->SetInputConnection(boneExtractor->GetOutputPort());
    boneStripper->Update();

    //建立映射
    vtkSmartPointer< vtkPolyDataMapper > boneMapper = vtkSmartPointer< vtkPolyDataMapper >::New();
    boneMapper->SetInputData(boneStripper->GetOutput());
    boneMapper->ScalarVisibilityOff();

    //建立角色
    vtkSmartPointer< vtkActor > bone = vtkSmartPointer< vtkActor >::New();
    bone->SetMapper(boneMapper);

    return bone;
}
