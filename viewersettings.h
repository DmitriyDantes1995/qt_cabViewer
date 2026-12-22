#pragma once

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QSettings>

// The portable pair shares its local INI. Never restore an installed Viewer
// session (including the stand profile) into a portable copy or vice versa.
inline QSettings viewerSettings()
{
    const auto path = QDir(QCoreApplication::applicationDirPath()).filePath("portable.ini");
    if (QFileInfo(path).isFile())
        return QSettings(path, QSettings::IniFormat);
    return QSettings("qt_cab", "CabinaViewer");
}
