# qt_cabViewer

Для сборки под Windows используйте Qt 6.11.0 и MinGW 13.1. Откройте `qt_cab.pro` в Qt Creator.

Проект использует общие исходники конструктора и QML из WorkspaceLibrary. Соседние каталоги могут быть ссылками на рабочие копии:

```text
workspace/
├── qt_cabViewer/
├── shared/                         # Constructor/shared
├── ControlPanelConstructor_new/     # Constructor/ControlPanelConstructor
└── WorkSpaceLibGit/
    └── WorkspaceLibrary/
```

Файлы развёртывания создаются командой `windeployqt` для собранного приложения.
