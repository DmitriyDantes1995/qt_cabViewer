QT += core testlib widgets quickwidgets quick qml multimedia
CONFIG += console c++17 testcase
TEMPLATE = app
TARGET = tst_ranetboundary
INCLUDEPATH += ../..
include(../../constructor.pri)
SOURCES += ../../panelinspectormodel.cpp ../../commandlogmodel.cpp
HEADERS += ../../panelinspectormodel.h ../../commandlogmodel.h

SOURCES += tst_ranetboundary.cpp ../../readranet.cpp ../../common/ModelCommonHeader.cpp
HEADERS += ../../readranet.h ../../ranetintegerreader.h
SOURCES += ../../modeldatabridge.cpp ../../bindingmanager.cpp ../../simplifielcabview.cpp
HEADERS += ../../modeldatabridge.h ../../bindingmanager.h ../../simplifielcabview.h

QT += svg

DEFINES += TEST_MODEL_KAB=\\\"$$shell_quote($$editorDir/debug/import/ModelKab.rmp)\\\"
