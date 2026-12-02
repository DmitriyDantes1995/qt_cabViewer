QT += svg core gui qml quick quickwidgets widgets multimedia
CONFIG += c++17
DEFINES += QT_DEPRECATED_WARNINGS

SOURCES += \
    bindingeditorwidget.cpp \
    bindingmanager.cpp \
    common/ModelCommonHeader.cpp \
    main.cpp \
    mainwindow.cpp \
    modeldatabridge.cpp \
    panelinspectorwidget.cpp \
    readranet.cpp \
    scenewindow.cpp \
    simplifielcabview.cpp \
    ../shared/panelshapegeometry.cpp \
    ../shared/componentlibrarysettings.cpp

HEADERS += \
    ../shared/componentlibraryimports.h \
    bindingeditorwidget.h \
    bindingmanager.h \
    mainwindow.h \
    modeldatabridge.h \
    panelinspectorwidget.h \
    ranetintegerreader.h \
    readranet.h \
    scenewindow.h \
    simplifielcabview.h \
    ../shared/panelshapegeometry.h \
    ../shared/componentlibrarysettings.h

# Default rules for deployment.
qnx: target.path = /tmp/$${TARGET}/bin
else: unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target

RESOURCES += qml.qrc
