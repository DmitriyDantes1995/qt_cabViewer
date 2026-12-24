QT += network core testlib widgets quickwidgets quick qml multimedia svg
CONFIG += console c++17 testcase
TEMPLATE = app
TARGET = tst_bindings
INCLUDEPATH += ../..
include(../../constructor.pri)
include(../../viewertranslations.pri)
SOURCES += ../../panelinspectormodel.cpp ../../commandlogmodel.cpp
HEADERS += ../../panelinspectormodel.h ../../commandlogmodel.h

SOURCES += tst_bindings.cpp \
    ../../bindingmanager.cpp ../../bindingeditorwidget.cpp ../../mainwindow.cpp ../../panelscenario.cpp ../../scenarioeditor.cpp ../../mainwindow_project.cpp ../../mainwindow_ui.cpp \
    ../../modeldatabridge.cpp \
    ../../simplifielcabview.cpp ../../scenewindow.cpp ../../panelinspectorwidget.cpp ../../panelcheck.cpp ../../panelcheckreport.cpp ../../selfcheckwidget.cpp \
    $$sharedDir/componentlibrarysettings.cpp
HEADERS += ../../bindingmanager.h ../../bindingeditorwidget.h ../../mainwindow.h ../../panelscenario.h ../../scenarioeditor.h \
    ../../modeldatabridge.h ../../simplifielcabview.h \
    ../../scenewindow.h ../../panelinspectorwidget.h ../../panelcheck.h ../../selfcheckwidget.h \
    $$sharedDir/componentlibrarysettings.h

win32: LIBS += -ladvapi32

DEFINES += TEST_MODEL_KAB=\\\"$$shell_quote($$editorDir/debug/import/ModelKab.rmp)\\\"

include(../../testmodel.pri)
