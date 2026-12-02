QT += core testlib widgets quickwidgets quick qml multimedia svg
CONFIG += console c++17 testcase
TEMPLATE = app
TARGET = tst_bindings
INCLUDEPATH += ../..
SOURCES += tst_bindings.cpp \
    ../../bindingmanager.cpp ../../bindingeditorwidget.cpp ../../mainwindow.cpp \
    ../../readranet.cpp ../../common/ModelCommonHeader.cpp ../../modeldatabridge.cpp \
    ../../simplifielcabview.cpp ../../scenewindow.cpp ../../panelinspectorwidget.cpp \
    ../../../shared/panelshapegeometry.cpp \
    ../../../shared/componentlibrarysettings.cpp
HEADERS += ../../bindingmanager.h ../../bindingeditorwidget.h ../../mainwindow.h \
    ../../readranet.h ../../modeldatabridge.h ../../simplifielcabview.h \
    ../../scenewindow.h ../../panelinspectorwidget.h \
    ../../../shared/panelshapegeometry.h \
    ../../../shared/componentlibrarysettings.h
RESOURCES += ../../qml.qrc
win32: LIBS += -ladvapi32
