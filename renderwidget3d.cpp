
#include "renderwidget3d.h"
#include "ui_renderwidget3d.h"
#include "qvtkopenglnativewidget.h"
#include <vtkCaptionActor2D.h>
#include <vtkProperty2D.h>
#include <vtkOrientationMarkerWidget.h>
#include <vtkTextProperty.h>
#include <vtkBoxWidget.h>
#include <vtkCallbackCommand.h>
#include <vtkClipPolyData.h>
#include <vtkImplicitPlaneWidget2.h>
#include "vtkImplicitPlaneRepresentation.h"
#include <vtkPlane.h>
#include "log/acmsgreportimpl.h"
#include "patientdata.h"
#include <vtkSphereSource.h>
#include <vtkCamera.h>
#include <vtkTransform.h>
#include <QColorDialog>
#include <vtkInteractorStyleTrackballCamera.h>
#include <vtkInteractorStyleTrackballActor.h>

namespace {

class vtkMyCallback : public vtkCommand
{
public:
    static vtkMyCallback* New() { return new vtkMyCallback; }

    virtual void Execute(vtkObject* caller, unsigned long, void*) override
    {
        vtkNew<vtkTransform> t;
        vtkBoxWidget* widget = reinterpret_cast<vtkBoxWidget*>(caller);
        widget->GetTransform(t);
        widget->GetProp3D()->SetUserTransform(t);
    }
};

class vtkIPWCallback : public vtkCommand
{
public:
    static vtkIPWCallback* New() { return new vtkIPWCallback; }

    virtual void Execute(vtkObject* caller, unsigned long, void*) override
    {
        vtkImplicitPlaneWidget2* planeWidget =
            reinterpret_cast<vtkImplicitPlaneWidget2*>(caller);
        vtkImplicitPlaneRepresentation* rep =
            reinterpret_cast<vtkImplicitPlaneRepresentation*>(
                planeWidget->GetRepresentation());
        rep->GetPlane(this->Plane);

        Renderer->GetRenderWindow()->Render();
    }

    vtkIPWCallback() : Plane(nullptr), Actor(nullptr), clip(nullptr), Renderer(nullptr) {}

    vtkPlane* Plane;
    vtkActor* Actor;
    vtkClipPolyData* clip;
    vtkRenderer* Renderer;
};

} // namespace

RenderWidget3D::RenderWidget3D(QWidget *parent) :
    QMainWindow(parent),
    ui(new Ui::RenderWidget3D),
    m_openGLWidget(nullptr),
    m_actor(nullptr),
    m_clippedActor(nullptr)
{
    ui->setupUi(this);
    this->setWindowTitle("Result");

    m_openGLWidget = new QVTKOpenGLNativeWidget(this);

    m_renderer = vtkSmartPointer<vtkRenderer>::New();
    m_renderWindow = vtkSmartPointer<vtkGenericOpenGLRenderWindow>::New();

    m_renderWindow->SetSupportsOpenGL(1);
    m_renderWindow->SetNumberOfLayers(2);
    m_renderWindow->SetAlphaBitPlanes(true);

    m_renderer->SetBackground2(0.0, 0.0, 0.0);
    m_renderer->SetBackground(0, 0.5, 1);
    m_renderer->SetGradientBackground(true);

    m_renderWindow->AddRenderer(m_renderer);
    m_openGLWidget->setRenderWindow(m_renderWindow);
    this->setCentralWidget(m_openGLWidget);

    initAxes();
    initCornerText();

    this->setMinimumSize(300, 300);

    m_boxWidget = vtkSmartPointer<vtkBoxWidget>::New();
    m_planeWidget = vtkSmartPointer<vtkImplicitPlaneWidget2>::New();
}

RenderWidget3D::~RenderWidget3D()
{
    delete ui;
}

void RenderWidget3D::setActor(vtkSmartPointer<vtkActor> actor)
{
    m_actor = actor;
    m_renderer->AddActor(actor);
    m_renderer->ResetCamera();
    updateVTKView();

    m_msgReport->PrintOkMsg("Reconstruction completed!");
}

void RenderWidget3D::setVolume(vtkSmartPointer<vtkVolume> v)
{
    m_renderer->AddVolume(v);
    m_renderer->ResetCamera();
    updateVTKView();
}

void RenderWidget3D::initCornerText()
{
    m_logoCorner = vtkSmartPointer<vtkCornerAnnotation>::New();
    m_logoCorner->SetMaximumFontSize(22);
    m_logoCorner->SetText(3, "Post Process View");
    m_logoCorner->GetTextProperty()->SetColor(0, 0, 0);
    m_logoCorner->GetTextProperty()->SetJustification(true);

    if (!m_renderer->HasViewProp(m_logoCorner)) {
        m_renderer->AddActor2D(m_logoCorner);
    }
}

void RenderWidget3D::initAxes()
{
    m_orientationMarkerWidget = vtkSmartPointer<vtkOrientationMarkerWidget>::New();

    vtkSmartPointer<vtkAxesActor> axes = vtkSmartPointer<vtkAxesActor>::New();

    axes->GetXAxisCaptionActor2D()->GetProperty()->SetColor(1, 0, 0);
    axes->GetYAxisCaptionActor2D()->GetProperty()->SetColor(0, 1, 0);
    axes->GetZAxisCaptionActor2D()->GetProperty()->SetColor(0, 0, 1);
    axes->GetXAxisCaptionActor2D()->GetCaptionTextProperty()->SetColor(1, 0, 0);
    axes->GetYAxisCaptionActor2D()->GetCaptionTextProperty()->SetColor(0, 1, 0);
    axes->GetZAxisCaptionActor2D()->GetCaptionTextProperty()->SetColor(0, 0, 1);

    axes->SetXAxisLabelText("X");
    axes->SetYAxisLabelText("Y");
    axes->SetZAxisLabelText("Z");

    m_orientationMarkerWidget->SetOutlineColor(0.93, 0.57, 0.13);
    m_orientationMarkerWidget->SetOrientationMarker(axes);
    m_orientationMarkerWidget->SetInteractor(m_renderWindow->GetInteractor());
    m_orientationMarkerWidget->SetViewport(0.0, 0.0, 0.2, 0.2);
    m_orientationMarkerWidget->SetEnabled(1);
    m_orientationMarkerWidget->InteractiveOff();
}

void RenderWidget3D::updateVTKView()
{
    m_renderWindow->Render();
    m_openGLWidget->update();
}

void RenderWidget3D::viewDirection(double lookX, double lookY, double lookZ,
                                   double upX, double upY, double upZ)
{
    vtkCamera* camera = m_renderer->GetActiveCamera();
    camera->SetPosition(lookX, lookY, lookZ);
    camera->SetFocalPoint(0, 0, 0);
    camera->SetViewUp(upX, upY, upZ);

    m_renderer->ResetCamera();
    updateVTKView();
}

void RenderWidget3D::FitView()
{
    m_renderer->ResetCamera();
    updateVTKView();
}

// ==================== 视角切换实现 ====================

void RenderWidget3D::viewDirection_XOY()
{
    viewDirection(0, 0, 1, 0, 1, 0);
}

void RenderWidget3D::viewDirection_YOX()
{
    viewDirection(0, 0, 1, 0, 1, 0);
}

void RenderWidget3D::viewDirection_ZOY()
{
    viewDirection(-1, 0, 0, 0, 1, 0);
}

void RenderWidget3D::viewDirection_YOZ()
{
    viewDirection(1, 0, 0, 0, 1, 0);
}

void RenderWidget3D::viewDirection_XOZ()
{
    viewDirection(0, 1, 0, 0, 0, 1);
}

void RenderWidget3D::viewDirection_ZOX()
{
    viewDirection(0, -1, 0, 0, 0, 1);
}

// ==================== 缩放控制实现 ====================

void RenderWidget3D::modelZoomIn()
{
    vtkCamera* camera = m_renderer->GetActiveCamera();
    camera->Zoom(1.2);
    updateVTKView();
}

void RenderWidget3D::modelZoomOut()
{
    vtkCamera* camera = m_renderer->GetActiveCamera();
    camera->Zoom(0.8);
    updateVTKView();
}

// ==================== 投影方式切换 ====================

void RenderWidget3D::setParallelProjection(bool parallel)
{
    vtkCamera* camera = m_renderer->GetActiveCamera();
    camera->SetParallelProjection(parallel);
    updateVTKView();
}

// ==================== 模型旋转实现 ====================

void RenderWidget3D::RotateX90()
{
    if (!m_actor) return;

    vtkSmartPointer<vtkTransform> transform = vtkSmartPointer<vtkTransform>::New();
    transform->PostMultiply();

    if (m_actor->GetUserTransform()) {
        transform->SetMatrix(m_actor->GetUserTransform()->GetMatrix());
    }

    transform->RotateX(90);
    m_actor->SetUserTransform(transform);

    if (m_clippedActor) {
        m_clippedActor->SetUserTransform(transform);
    }

    updateVTKView();
}

void RenderWidget3D::RotateY90()
{
    if (!m_actor) return;

    vtkSmartPointer<vtkTransform> transform = vtkSmartPointer<vtkTransform>::New();
    transform->PostMultiply();

    if (m_actor->GetUserTransform()) {
        transform->SetMatrix(m_actor->GetUserTransform()->GetMatrix());
    }

    transform->RotateY(90);
    m_actor->SetUserTransform(transform);

    if (m_clippedActor) {
        m_clippedActor->SetUserTransform(transform);
    }

    updateVTKView();
}

void RenderWidget3D::RotateZ90()
{
    if (!m_actor) return;

    vtkSmartPointer<vtkTransform> transform = vtkSmartPointer<vtkTransform>::New();
    transform->PostMultiply();

    if (m_actor->GetUserTransform()) {
        transform->SetMatrix(m_actor->GetUserTransform()->GetMatrix());
    }

    transform->RotateZ(90);
    m_actor->SetUserTransform(transform);

    if (m_clippedActor) {
        m_clippedActor->SetUserTransform(transform);
    }

    updateVTKView();
}

// ==================== 交互模式切换 ====================

void RenderWidget3D::enterMouseMoveInteraction(bool checked)
{
    if (!m_renderWindow || !m_renderWindow->GetInteractor()) return;

    vtkRenderWindowInteractor* interactor = m_renderWindow->GetInteractor();

    if (checked) {
        vtkSmartPointer<vtkInteractorStyleTrackballCamera> style =
            vtkSmartPointer<vtkInteractorStyleTrackballCamera>::New();
        interactor->SetInteractorStyle(style);
    }
}

void RenderWidget3D::enterMouseRotateInteraction(bool checked)
{
    if (!m_renderWindow || !m_renderWindow->GetInteractor()) return;

    vtkRenderWindowInteractor* interactor = m_renderWindow->GetInteractor();

    if (checked) {
        vtkSmartPointer<vtkInteractorStyleTrackballActor> style =
            vtkSmartPointer<vtkInteractorStyleTrackballActor>::New();
        interactor->SetInteractorStyle(style);
    }
}

// ==================== 地标点显示 ====================

void RenderWidget3D::toggleLandmarks(const QVector<Landmark>& landmarks, bool show)
{
    for (auto actor : m_landmarkActors) {
        if (m_renderer) m_renderer->RemoveActor(actor);
    }
    m_landmarkActors.clear();

    if (!show) {
        if (m_renderWindow) m_renderWindow->Render();
        if (m_openGLWidget) m_openGLWidget->update();
        return;
    }

    for (const Landmark& lm : landmarks) {
        if (lm.position.size() < 3) continue;

        vtkSmartPointer<vtkSphereSource> sphere = vtkSmartPointer<vtkSphereSource>::New();
        sphere->SetCenter(lm.position[0], lm.position[1], lm.position[2]);
        sphere->SetRadius(3.0);
        sphere->SetPhiResolution(20);
        sphere->SetThetaResolution(20);

        vtkSmartPointer<vtkPolyDataMapper> mapper = vtkSmartPointer<vtkPolyDataMapper>::New();
        mapper->SetInputConnection(sphere->GetOutputPort());

        vtkSmartPointer<vtkActor> actor = vtkSmartPointer<vtkActor>::New();
        actor->SetMapper(mapper);
        actor->GetProperty()->SetColor(1.0, 0.0, 0.0);

        if (m_renderer) m_renderer->AddActor(actor);
        m_landmarkActors.append(actor);
    }

    if (m_renderWindow) m_renderWindow->Render();
    if (m_openGLWidget) m_openGLWidget->update();
}

// ==================== Slots 实现 ====================

void RenderWidget3D::on_actionResetView_triggered()
{
    FitView();
}

void RenderWidget3D::on_actionXOY_triggered()
{
    viewDirection_XOY();
}

void RenderWidget3D::on_actionYOX_triggered()
{
    viewDirection_YOX();
}

void RenderWidget3D::on_actioncut_triggered()
{
    vtkNew<vtkPlane> plane;
    vtkNew<vtkClipPolyData> clipper;
    clipper->SetClipFunction(plane);
    clipper->InsideOutOn();
    clipper->SetInputData(m_actor->GetMapper()->GetInput());

    vtkNew<vtkPolyDataMapper> mapper;
    mapper->SetInputConnection(clipper->GetOutputPort());
    mapper->SetScalarVisibility(0);

    vtkNew<vtkActor> actor;
    actor->SetMapper(mapper);

    m_clippedActor = actor;
    m_renderer->AddActor(actor);
    m_renderer->RemoveActor(m_actor);

    vtkNew<vtkIPWCallback> myCallback;
    myCallback->Plane = plane;
    myCallback->Actor = m_actor;
    myCallback->Renderer = m_renderer;
    myCallback->clip = clipper.GetPointer();

    vtkNew<vtkImplicitPlaneRepresentation> rep;
    rep->SetPlaceFactor(1.25);
    rep->PlaceWidget(m_actor->GetBounds());
    rep->SetNormal(plane->GetNormal());

    m_planeWidget->SetInteractor(m_renderWindow->GetInteractor());
    m_planeWidget->SetRepresentation(rep);
    m_planeWidget->AddObserver(vtkCommand::InteractionEvent, myCallback);
    m_planeWidget->On();
}

void RenderWidget3D::on_actionColor_triggered()
{
    QColor color = QColorDialog::getColor(Qt::white, this, "选择颜色");

    if (color.isValid()) {
        m_actor->GetProperty()->SetColor(color.redF(), color.greenF(), color.blueF());
        if (m_clippedActor) {
            m_clippedActor->GetProperty()->SetColor(color.redF(), color.greenF(), color.blueF());
        }
    }
    updateVTKView();
}

void RenderWidget3D::on_actiontransform_triggered()
{
    m_boxWidget->SetInteractor(m_renderWindow->GetInteractor());
    m_boxWidget->SetProp3D(m_actor);
    m_boxWidget->SetPlaceFactor(1.25);
    m_boxWidget->PlaceWidget();

    vtkNew<vtkMyCallback> callback;
    m_boxWidget->AddObserver(vtkCommand::InteractionEvent, callback);
    m_boxWidget->On();
}
