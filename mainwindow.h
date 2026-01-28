#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include "vtkActor.h"
#include <vtkDICOMImageReader.h>
#include <vtkSmartPointer.h>
#include <vtkProp.h>
#include <libobsensor/ObSensor.hpp>
#include <QTimer>
#include <QList>
#include <QMainWindow>
#include <QMdiSubWindow>
#include <QResizeEvent>
#include "artrackingwidget.h"
#include "patientmanager.h"
#include <opencv2/opencv.hpp>
#include <opencv2/objdetect/aruco_detector.hpp>

QT_BEGIN_NAMESPACE
namespace Ui { class MainWindow; }
QT_END_NAMESPACE

class RenderWidget3D;
class ImageViewerWidget;
class ACMsgReportImpl;
class SegmentationPanel;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

    /// 三个正交视图查看器
    ImageViewerWidget*  m_viewerX;
    ImageViewerWidget*  m_viewerY;
    ImageViewerWidget*  m_viewerZ;

    /// 切换语言
    void ChangeLanguage(QString lang);
    void ChangeStyle(QString style);
    void LoadPatientMetaJSON(QString folderPath);

protected:
    // 监听主窗口大小改变，自动调整左侧三个窗口的位置
    void resizeEvent(QResizeEvent *event) override;

    bool eventFilter(QObject *obj, QEvent *event) override;

private slots:
    void on_actionimportCTFile_triggered();
    void on_actionrecSurface_triggered();
    void on_actionLightStyle_triggered();
    void on_actionBlackStyle_triggered();
    void on_actionMDIMode_triggered(bool checked);
    void on_actionrecVolume_triggered();
    void on_horizontalSlider_iso_valueChanged(int value);
    void on_actionTileMode_triggered();
    void on_actioncascadMode_triggered();
    void on_pushButton_clicked();
    void on_pushButton_loadNifti_clicked();
    void on_actionStartARTracking_triggered();
    void on_btnLoadModel_clicked();
    void on_btnShowLandmarks_clicked(bool checked);
    void onPatientChanged(PatientData* patient);
    void onViewPatientCt();
    void onViewPatientStl(const QString& stlPath);
    void onViewerMaximize(ImageViewerWidget* sender, bool maximized);
    void on_actionToggleSlices_triggered();

private:
    Ui::MainWindow *ui;
    vtkSmartPointer<vtkImageData>  m_ctImageData;
    vtkSmartPointer<vtkDICOMImageReader> m_dicomReader;
    vtkSmartPointer<vtkImageData> m_segmentationData;

    ACMsgReportImpl* m_msgReport;
    ARTrackingWidget* m_arTrackingWidget = nullptr;

    QString currentDicomFolder;
    QString currentNiftiFile;

    void loadAndDisplaySegmentation(const QString& vtiFile);
    void DrawLandmarksFromJSON(QString jsonPath, vtkRenderer* renderer);
    void setupViewerCamera(ImageViewerWidget* viewer, double* center, double length, double safeScale, int orientation);

    QList<vtkSmartPointer<vtkProp>> m_landmarkProps;

    QMdiSubWindow *m_subWinX;
    QMdiSubWindow *m_subWinY;
    QMdiSubWindow *m_subWinZ;

    void updateSliceLayout();

    bool convertVtiToStl(const QString& vtiPath, const QString& saveStlPath, int labelID);
};
#endif // MAINWINDOW_H
