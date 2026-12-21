# Shared by the viewer and the scene tests. Paths are relative to this .pri.
isEmpty(CONSTRUCTOR_ROOT): CONSTRUCTOR_ROOT = $$clean_path($$PWD/../../Constructor/Constructor)
isEmpty(WORKSPACE_ROOT): WORKSPACE_ROOT = $$clean_path($$PWD/../../WorkSpaceLibGit/WorkspaceLibrary)
sharedDir = $$CONSTRUCTOR_ROOT/shared
editorDir = $$CONSTRUCTOR_ROOT/ControlPanelConstructor
commonQml = $$WORKSPACE_ROOT/ComponentLibrary/common_qml
!exists($$sharedDir/panelshapegeometry.cpp): error("Set CONSTRUCTOR_ROOT to the Constructor checkout")
!exists($$commonQml/BaseSceneComponent.qml): error("Set WORKSPACE_ROOT to the WorkspaceLibrary checkout")

INCLUDEPATH += $$sharedDir
HEADERS += $$sharedDir/panelshapegeometry.h
SOURCES += $$sharedDir/panelshapegeometry.cpp
include($$sharedDir/third_party/clipper2/clipper2.pri)

panelQml.prefix = /
panelQml.base = $$editorDir
panelQml.files = $$editorDir/BackgroundShapeInstance.qml \
                 $$editorDir/BackgroundShapeRenderer.qml \
                 $$editorDir/BackgroundShapeDocument.js
libraryQml.prefix = /common_qml
libraryQml.base = $$commonQml
libraryQml.files = $$commonQml/BaseSceneComponent.qml $$commonQml/AdaptiveSvgImage.qml
RESOURCES += $$PWD/qml.qrc panelQml libraryQml
testcase: DEFINES += TEST_WORKSPACE_ROOT=\\\"$$WORKSPACE_ROOT\\\"
