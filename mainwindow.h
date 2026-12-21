#pragma once
#include "componentlibrarysettings.h"
#include "modeldatabridge.h"
#include "scenewindow.h"
#include <QMainWindow>
#include <QPointer>

class BindingEditorWidget;
class QLabel;
class QPushButton;
class QLineEdit;
class QSpinBox;
class QComboBox;
class QCheckBox;
class QStackedWidget;
class QTableWidget;
class QHBoxLayout;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr, const QString& simulationRmp = {});
    ~MainWindow();
    bool loadScene(const QString& filePath);

protected:
    void closeEvent(QCloseEvent* event) override;
private slots:
    void openBindingEditor();

private:
    using Mode = ModelDataBridge::OperatingMode;
    enum Page { Panel, Files, Bindings, Inspector, Network };
    const QString m_simulationRmp;
    ComponentLibrarySettings m_library;
    ReadRanet* m_readRanet;
    QThread* m_ranetThread;
    ModelDataBridge* m_bridge;
    BindingManager* m_bindingManager;
    SimplifiedCabView* m_cabView;
    QPointer<SceneWindow> m_external;
    int m_externalSceneCounter = 0;
    QStringList m_loadedRmpPaths;
    QString m_catalogError, m_connectionError, m_viewName = "Main View", m_id, m_key;
    int m_duplicates = 0, m_issues = 0, m_writable = 0;
    Mode m_target = Mode::Read;
    bool m_connected = false, m_connecting = false, m_loading = false;

    QStackedWidget* m_pages;
    QList<QPushButton*> m_nav, m_modes;
    QLabel *m_title, *m_caption, *m_help, *m_status, *m_count, *m_filename, *m_zoom, *m_total;
    QLabel *m_scenePathLabel, *m_bindingsPathLabel, *m_rmpPathLabel, *m_catalogStatus, *m_libraryPath;
    QLabel *m_check, *m_ranetStatusLabel, *m_details, *m_value, *m_source, *m_selection, *m_feedback;
    QLineEdit *m_ranetMemoryNameEdit, *m_search;
    QSpinBox* m_ranetModelIndexSpinBox;
    QCheckBox* m_isolated;
    QComboBox *m_cockpitLanguage, *m_speed, *m_property, *m_views;
    QPushButton *m_pause, *m_step, *m_ranetConnectionButton, *m_loadRmp, *m_panelButton, *m_return, *m_bind,
        *m_mark;
    QWidget* m_cycle;
    QTableWidget* m_components;
    BindingEditorWidget* m_bindingEditor;
    PanelInspectorWidget* m_inspector;

    void setupUi();
    QWidget* panelPage();
    QWidget* filesPage();
    QWidget* networkPage();
    void showPage(Page page);
    void setupRanet();
    void requestMode(Mode mode);
    void changeConnection();
    void updateAccess();
    void updateStatus();
    void rebuildComponents();
    void selectComponent(const QString& id, const QString& property = {});
    SimplifiedCabView* activeView() const;
    void refreshValues();
    void refreshInspector();
    void bindViewSettings(SimplifiedCabView* view);
    SceneWindow* createPanelWindow(const QString& scenePath);
    void openCurrentSceneAsPanelWindow();
    void returnPanel(SceneWindow* window);
    void saveSession();
    void restoreSession();
    void restoreRanetConnectionSettings();
    void loadMaps(const QStringList& paths);
    void onLoadJson();
    void loadBindingsManually();
    void exportBindingsAs();
    void saveBindings();
    void updateBindingsPathLabel();
    void showBindingsError(const QString& action, const QString& filePath);
    void selectComponentLibrary();
};
