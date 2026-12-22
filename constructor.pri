# Shared by the viewer and the scene tests. Paths are relative to this .pri.
isEmpty(CONSTRUCTOR_ROOT): CONSTRUCTOR_ROOT = $$clean_path($$PWD/../../Constructor/Constructor)
sharedDir = $$CONSTRUCTOR_ROOT/shared
editorDir = $$CONSTRUCTOR_ROOT/ControlPanelConstructor
!exists($$sharedDir/panelshapegeometry.cpp): error("Set CONSTRUCTOR_ROOT to the Constructor checkout")

INCLUDEPATH += $$sharedDir
HEADERS += $$PWD/scenechannels.h
SOURCES += $$PWD/scenechannels.cpp
HEADERS += $$sharedDir/panelshapegeometry.h $$sharedDir/interfaceappearance.h $$sharedDir/scenefile.h
SOURCES += $$sharedDir/panelshapegeometry.cpp $$sharedDir/scenefile.cpp
include($$sharedDir/third_party/clipper2/clipper2.pri)

panelQml.prefix = /
panelQml.base = $$editorDir
panelQml.files = $$editorDir/icons/topbar/folder.svg \
                 $$editorDir/icons/topbar/play.svg \
                 $$editorDir/BackgroundShapeInstance.qml \
                 $$editorDir/BackgroundShapeRenderer.qml \
                 $$editorDir/BackgroundShapeDocument.js
include($$sharedDir/componentlibrary.pri)
RESOURCES += $$PWD/qml.qrc panelQml
