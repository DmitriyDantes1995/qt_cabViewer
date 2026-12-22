QT += core testlib widgets quickwidgets quick qml multimedia svg
CONFIG += console c++17 testcase
TEMPLATE = app
TARGET = tst_bindings
INCLUDEPATH += ../..
include(../../constructor.pri)
SOURCES += ../../panelinspectormodel.cpp ../../commandlogmodel.cpp
HEADERS += ../../panelinspectormodel.h ../../commandlogmodel.h

SOURCES += tst_bindings.cpp \
    ../../bindingmanager.cpp ../../bindingeditorwidget.cpp ../../mainwindow.cpp ../../mainwindow_ui.cpp \
    ../../readranet.cpp ../../common/ModelCommonHeader.cpp ../../modeldatabridge.cpp \
    ../../simplifielcabview.cpp ../../scenewindow.cpp ../../panelinspectorwidget.cpp ../../panelcheck.cpp ../../selfcheckwidget.cpp \
    $$sharedDir/componentlibrarysettings.cpp
HEADERS += ../../bindingmanager.h ../../bindingeditorwidget.h ../../mainwindow.h \
    ../../readranet.h ../../modeldatabridge.h ../../simplifielcabview.h \
    ../../scenewindow.h ../../panelinspectorwidget.h ../../panelcheck.h ../../selfcheckwidget.h \
    $$sharedDir/componentlibrarysettings.h

win32: LIBS += -ladvapi32

DEFINES += TEST_MODEL_KAB=\\\"$$shell_quote($$editorDir/debug/import/ModelKab.rmp)\\\"
