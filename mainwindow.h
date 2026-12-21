#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include "componentlibrarysettings.h"
#include <QMainWindow>
#include <QLabel>
#include <QCloseEvent>
#include <QPushButton>
#include "QThread"
#include "readranet.h"
#include "modeldatabridge.h"
#include "scenewindow.h"

class SimplifiedCabView;
class BindingEditorWidget;
class QThread;
class QLineEdit;
class QSpinBox;
class QComboBox;
class QCheckBox;

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr, const QString& simulationRmp = {});
    ~MainWindow();
    bool loadScene(const QString& filePath);

protected:
    void closeEvent(QCloseEvent* event) override;

private slots:
    void onLoadJson();
    void onObjectSelected(QObject* obj);
    void openBindingEditor();
    void toggleRanetConnection();

private:
    const QString m_simulationRmp;
    QCheckBox* m_signalsOnly = nullptr;
    SimplifiedCabView* m_cabView;
    ReadRanet* m_readRanet = nullptr;
    QThread* m_ranetThread = nullptr;
    ModelDataBridge* m_bridge = nullptr;
    BindingManager* m_bindingManager = nullptr;
    BindingEditorWidget* m_bindingEditor = nullptr;

    QObject* m_selectedObject = nullptr;
    ComponentLibrarySettings m_library;
    QStringList m_loadedRmpPaths;
    QLabel* m_scenePathLabel = nullptr;
    QLabel* m_bindingsPathLabel = nullptr;
    QLabel* m_rmpPathLabel = nullptr;
    QLabel* m_ranetStatusLabel = nullptr;
    QLineEdit* m_ranetMemoryNameEdit = nullptr;
    QSpinBox* m_ranetModelIndexSpinBox = nullptr;
    QComboBox* m_operatingModeCombo = nullptr;
    QComboBox* m_cockpitLanguage = nullptr;
    QLabel* m_operatingModeStatusLabel = nullptr;

    bool m_ranetConnected = false;

    QPushButton* m_btnLoadRmp = nullptr;
    QPushButton* m_btnLoadScene = nullptr;
    QPushButton* m_btnEditBindings = nullptr;
    QPushButton* m_btnOpenPanel = nullptr;
    QPushButton* m_btnExportBindings = nullptr;
    QPushButton* m_btnLoadBindings = nullptr;
    QPushButton* m_btnSelectLibrary = nullptr;
    QPushButton* m_ranetConnectionButton = nullptr;

    int m_externalSceneCounter = 0;


    SceneWindow* createPanelWindow(const QString& scenePath);
    BindingEditorWidget* createBindingEditor();
    void saveSession();
    void restoreSession();
    void saveRanetConnectionSettings();
    void restoreRanetConnectionSettings();
    void setupUi();
    void setupRanet();
    void setupMainView();
    void bindViewSettings(SimplifiedCabView* view);
    void setupWorkflowConnections();
    void updateOperatingModeUi(ModelDataBridge::OperatingMode mode);
    void loadRmpFiles();
    void loadBindingsManually();
    void exportBindingsAs();
    void saveBindings();
    void updateBindingsPathLabel();
    void showBindingsError(const QString& action, const QString& filePath);
    void openCurrentSceneAsPanelWindow();
    void refreshBindingEditor(BindingEditorWidget* editor);
    void updateBindingEditorStatuses(BindingEditorWidget* editor);
    void setupBindingEditorConnections(BindingEditorWidget* editor);

    void selectComponentLibrary();
};

#endif // MAINWINDOW_H
