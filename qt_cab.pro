QT += network svg core gui qml quick quickwidgets widgets multimedia
CONFIG += c++17
DEFINES += QT_DEPRECATED_WARNINGS

include(constructor.pri)
CONFIG += lrelease embed_translations
TRANSLATIONS += $$editorDir/translation/ru.ts
QM_FILES_RESOURCE_PREFIX = /translation

SOURCES += \
    bindingeditorwidget.cpp \
    bindingmanager.cpp \
    main.cpp \
    mainwindow.cpp panelscenario.cpp scenarioeditor.cpp \
    mainwindow_project.cpp mainwindow_ui.cpp \
    modeldatabridge.cpp \
    commandlogmodel.cpp \
    panelinspectormodel.cpp \
    panelinspectorwidget.cpp panelcheck.cpp panelcheckreport.cpp selfcheckwidget.cpp \
    scenewindow.cpp \
    simplifielcabview.cpp \
    $$sharedDir/componentlibrarysettings.cpp

HEADERS += \
    $$sharedDir/componentlibraryimports.h \
    bindingeditorwidget.h \
    bindingmanager.h \
    viewersettings.h mainwindow.h panelscenario.h scenarioeditor.h \
    modeldatabridge.h \
    commandlogmodel.h \
    panelinspectormodel.h \
    panelinspectorwidget.h panelcheck.h selfcheckwidget.h \
    ranetintegerreader.h \
    scenewindow.h \
    simplifielcabview.h \
    $$sharedDir/componentlibrarysettings.h

# Default rules for deployment.
qnx: target.path = /tmp/$${TARGET}/bin
else: unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target

include(testmodel.pri)
