#include "volumemethod.h"

VolumeMethod::VolumeMethod()
{

}

void VolumeMethod::setImageData(vtkSmartPointer<vtkImageData> imageData)
{
    m_ImageData=imageData;
}

vtkSmartPointer<vtkVolume> VolumeMethod::buildVolume()
{
    vtkSmartPointer<vtkImageShiftScale> imgShiftScale =vtkSmartPointer<vtkImageShiftScale>::New();
    imgShiftScale->SetOutputScalarTypeToUnsignedChar();
    imgShiftScale->ClampOverflowOn();
    imgShiftScale->SetShift(1024);
    imgShiftScale->SetScale(0.08);
    imgShiftScale->SetInputData(imgShiftScale->GetOutput());
    imgShiftScale->Update();

    //vtkVolumeRayCastMapper定义了一个光线投影体绘制Mapper
    vtkSmartPointer<vtkFixedPointVolumeRayCastMapper> volumeMapper = vtkSmartPointer<vtkFixedPointVolumeRayCastMapper>::New();
    volumeMapper->SetInputData(m_ImageData);

    //设置光线采样距离
    //volumeMapper->SetSampleDistance(volumeMapper->GetSampleDistance()*4);
    //设置图像采样步长
    //volumeMapper->SetAutoAdjustSampleDistances(0);
    //volumeMapper->SetImageSampleDistance(4);
    /*************************************************************************/

    vtkSmartPointer<vtkVolumeProperty> volumeProperty = vtkSmartPointer<vtkVolumeProperty>::New();
    volumeProperty->SetInterpolationTypeToLinear();
    if(param.shade)
    {
         volumeProperty->ShadeOn();  //打开或者关闭阴影测试
    }
    else
    {
        volumeProperty->ShadeOff();  //打开或者关闭阴影测试
    }

    volumeProperty->SetAmbient(0.4);
    volumeProperty->SetDiffuse(0.6);  //漫反射
    volumeProperty->SetSpecular(0.2); //镜面反射
    //设置不透明度
    vtkSmartPointer<vtkPiecewiseFunction> compositeOpacity = vtkSmartPointer<vtkPiecewiseFunction>::New();
    compositeOpacity->AddPoint(70, 0.00);
    compositeOpacity->AddPoint(90, 0.40);
    compositeOpacity->AddPoint(180, 0.60);
    volumeProperty->SetScalarOpacity(compositeOpacity); //设置不透明度传输函数

    //compositeOpacity->AddPoint(120,  0.00);//测试隐藏部分数据,对比不同的设置
    //compositeOpacity->AddPoint(180,  0.60);
    //volumeProperty->SetScalarOpacity(compositeOpacity);

    //设置梯度不透明属性
    vtkSmartPointer<vtkPiecewiseFunction> volumeGradientOpacity = vtkSmartPointer<vtkPiecewiseFunction>::New();
    volumeGradientOpacity->AddPoint(10, 0.0);
    volumeGradientOpacity->AddPoint(90, 0.5);
    volumeGradientOpacity->AddPoint(100, 1.0);
    ///volumeProperty->SetGradientOpacity(volumeGradientOpacity);//设置梯度不透明度效果对比

    //设置颜色属性
    vtkSmartPointer<vtkColorTransferFunction> color = vtkSmartPointer<vtkColorTransferFunction>::New();
    color->AddRGBPoint(0.000, 0.00, 0.00, 0.00);
    color->AddRGBPoint(64.00, 1.00, 0.52, 0.30);
    color->AddRGBPoint(190.0, 1.00, 1.00, 1.00);
    color->AddRGBPoint(220.0, 0.20, 0.20, 0.20);

    volumeProperty->SetColor(color);
    /********************************************************************************/
    vtkSmartPointer<vtkVolume> volume = vtkSmartPointer<vtkVolume>::New();
    volume->SetMapper(volumeMapper);
    volume->SetProperty(volumeProperty);

    return volume;
}
