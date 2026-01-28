QT       += core gui
QT       += openglwidgets

greaterThan(QT_MAJOR_VERSION, 4): QT += widgets

CONFIG += c++11

# The following define makes your compiler emit warnings if you use
# any Qt feature that has been marked deprecated (the exact warnings
# depend on your compiler). Please consult the documentation of the
# deprecated API in order to know how to port your code away from it.
DEFINES += QT_DEPRECATED_WARNINGS

# You can also make your code fail to compile if it uses deprecated APIs.
# In order to do so, uncomment the following line.
# You can also select to disable deprecated APIs only up to a certain version of Qt.
#DEFINES += QT_DISABLE_DEPRECATED_BEFORE=0x060000    # disables all the APIs deprecated before Qt 6.0.0
#VTK
INCLUDEPATH +=$$quote(E:/BuildVTK/install/include/vtk-9.4)

CONFIG(debug,debug|release){
    LIBS +=$$quote(E:/BuildVTK/install/lib/Debug/*.lib)

}else{
    LIBS +=$$quote(E:/BuildVTK/install/lib/Release/*.lib)

}



SOURCES += \
    artrackingwidget.cpp \
    imageviewerwidget.cpp \
    log/acmsgreportimpl.cpp \
    main.cpp \
    mainwindow.cpp \
    patientdata.cpp \
    patientmanager.cpp \
    renderwidget3d.cpp \
    segmentationpanel.cpp \
    surfacemethod.cpp \
    volumemethod.cpp

HEADERS += \
    artrackingwidget.h \
    global_headers.h \
    imageviewerwidget.h \
    log/acmsgreportimpl.h \
    log/acmsgreportimplevent.h \
    log/msgreport.h \
    mainwindow.h \
    patientdata.h \
    patientmanager.h \
    renderwidget3d.h \
    segmentationpanel.h \
    surfacemethod.h \
    volumemethod.h

FORMS += \
    artrackingwidget.ui \
    imageviewerwidget.ui \
    mainwindow.ui \
    renderwidget3d.ui \
    segmentationpanel.ui

# Default rules for deployment.
qnx: target.path = /tmp/$${TARGET}/bin
else: unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target

RESOURCES += \
    res.qrc

DISTFILES += \
    dicom_loader.py \
    segment.py


win32: LIBS += -L$$PWD/../../../anacunda/libs/ -lpython38

INCLUDEPATH += $$PWD/../../../anacunda/include
DEPENDPATH += $$PWD/../../../anacunda/include

win32:!win32-g++: PRE_TARGETDEPS += $$PWD/../../../anacunda/libs/python38.lib
else:win32-g++: PRE_TARGETDEPS += $$PWD/../../../anacunda/libs/libpython38.a

# Orbbec SDK 配置
INCLUDEPATH += E:/OrbbecSDK/SDK/include

LIBS += -LE:/OrbbecSDK/SDK/lib -lOrbbecSDK

# OpenCV 4.10 配置
INCLUDEPATH += E:/opencv4.10/opencv/build/include

LIBS += -LE:/opencv4.10/opencv/build/x64/vc16/lib \
        -lopencv_world4100

CONFIG(debug, debug|release) {
    LIBS += -lopencv_world4100d
} else {
    LIBS += -lopencv_world4100
}
