# Shared by the viewer and the scene tests. Paths are relative to this .pri.
isEmpty(CONSTRUCTOR_ROOT): CONSTRUCTOR_ROOT = $$quote($$(CONSTRUCTOR_ROOT))
isEmpty(CONSTRUCTOR_ROOT) {
    # Git's default checkout name, a renamed sibling, or the nested development layout.
    constructorCandidates = ../Constructor-private ../Constructor ../Constructor/Constructor \
                            ../../Constructor/Constructor ../../Constructor-private ../../Constructor
    for(relativeDir, constructorCandidates) {
        candidate = $$absolute_path($$relativeDir, $$PWD)
        exists($$candidate/shared/componentlibrary.pri):exists($$candidate/ControlPanelConstructor/ControlPanelConstructor.pro) {
            CONSTRUCTOR_ROOT = $$candidate
            break()
        }
    }
}
isEmpty(CONSTRUCTOR_ROOT): error("Constructor sources not found. Clone Constructor-private next to qt_cabViewer or set CONSTRUCTOR_ROOT to its root directory in qmake.")
CONSTRUCTOR_ROOT = $$absolute_path($$CONSTRUCTOR_ROOT, $$PWD)
sharedDir = $$CONSTRUCTOR_ROOT/shared
editorDir = $$CONSTRUCTOR_ROOT/ControlPanelConstructor
!exists($$sharedDir/componentlibrary.pri)|!exists($$sharedDir/panelshapegeometry.cpp)|!exists($$editorDir/ControlPanelConstructor.pro) {
    error("Invalid CONSTRUCTOR_ROOT=$${CONSTRUCTOR_ROOT}. Update Constructor-private and select the directory containing shared and ControlPanelConstructor.")
}

INCLUDEPATH += $$sharedDir
HEADERS += $$sharedDir/scenebindings.h $$sharedDir/scenechannels.h $$PWD/readranet.h
SOURCES += $$sharedDir/scenebindings.cpp $$sharedDir/scenechannels.cpp $$PWD/readranet.cpp $$PWD/testmodel.cpp $$PWD/common/ModelCommonHeader.cpp
HEADERS += $$sharedDir/panelshapegeometry.h $$sharedDir/interfaceappearance.h $$sharedDir/scenefile.h
SOURCES += $$sharedDir/panelshapegeometry.cpp $$sharedDir/scenefile.cpp
include($$sharedDir/third_party/clipper2/clipper2.pri)

panelQml.prefix = /
panelQml.base = $$editorDir
panelQml.files = $$editorDir/icons/topbar/folder.svg \
                 $$editorDir/icons/topbar/gear.svg \
                 $$editorDir/icons/topbar/play.svg \
                 $$editorDir/debug/import/ModelKab.rmp \
                 $$editorDir/BackgroundShapeInstance.qml \
                 $$editorDir/BackgroundShapeRenderer.qml \
                 $$editorDir/BackgroundShapeDocument.js
include($$sharedDir/componentlibrary.pri)
RESOURCES += $$PWD/qml.qrc panelQml
