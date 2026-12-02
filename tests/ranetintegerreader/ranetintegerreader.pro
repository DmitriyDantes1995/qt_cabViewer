QT += core testlib

CONFIG += console c++17 testcase

TEMPLATE = app
TARGET = tst_ranetintegerreader

INCLUDEPATH += ../..

SOURCES += tst_ranetintegerreader.cpp

HEADERS += ../../ranetintegerreader.h
