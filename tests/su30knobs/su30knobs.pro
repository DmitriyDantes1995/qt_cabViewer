QT += core gui widgets quickwidgets quick qml svg testlib
CONFIG += console c++17 testcase
TEMPLATE = app
TARGET = tst_su30knobs
INCLUDEPATH += ../..
include(../../constructor.pri)

SOURCES += tst_su30knobs.cpp ../../bindingmanager.cpp ../../simplifielcabview.cpp
HEADERS += ../../bindingmanager.h ../../simplifielcabview.h
SOURCES += ../../readranet.cpp ../../common/ModelCommonHeader.cpp
HEADERS += ../../readranet.h
