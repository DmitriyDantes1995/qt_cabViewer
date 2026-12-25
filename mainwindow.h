#pragma once
#include "uitexts.h"
#include "componentlibrarysettings.h"
#include "modeldatabridge.h"
#include "scenewindow.h"
#include <QMainWindow>
#include <QTranslator>
#include <QPointer>

class BindingEditorWidget;
class SelfCheckWidget;
class PanelScenario;
class ScenarioEditor;
class QLabel;
class QActionGroup;
class QMenu;
class QHBoxLayout;
class QPushButton;
class QLineEdit;
class QSpinBox;
class QComboBox;
class QCheckBox;
class QStackedWidget;
class QTableWidget;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    struct Simulation {
        QString scene;
        QString library;
        QString map;
        QString session = {};
    };
    explicit MainWindow(QWidget* parent = nullptr) : MainWindow(parent, Simulation{}) {}
    MainWindow(QWidget* parent, const Simulation& simulation);
    ~MainWindow();
    bool loadScene(const QString& filePath);
    SceneWindow* openPanel(const QString& filePath);
    QString saveCabinProject(const QString& path);
    QString loadCabinProject(const QString& path);

protected:
    void closeEvent(QCloseEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;
private slots:
    void openBindingEditor();
    void reloadAppearance();

private:
    UiTexts m_texts{staticMetaObject};
    using Mode = ModelDataBridge::OperatingMode;
    enum Page { Files, Panel, Bindings, Diagnostics, Network, Home };
    const bool m_isolatedLaunch;
    const QString m_previewScene;
    const QString m_constructorSession;
    QByteArray m_appliedBindings;
    QString m_applyMessage;
    bool m_applying = false;
    QLabel* m_constructorStatus;
    QPushButton* m_applyToConstructor;
    bool previewPending() const;
    bool mayLeavePreview();
    void updateConstructorBar();
    void applyToConstructor();
    QVariantMap m_colors;
    ComponentLibrarySettings m_library;
    ReadRanet* m_readRanet;
    QThread* m_ranetThread;
    ModelDataBridge* m_bridge;
    BindingManager* activeBindings() const { return m_bridge->bindingsForView(activeView()); }
    QPushButton* m_exportBindings;
    SimplifiedCabView* m_cabView;
    // Owned top-level windows. A QWidget parent would keep them above the controls.
    QList<SceneWindow*> m_panels;
    int m_externalSceneCounter = 0;
    QStringList m_loadedRmpPaths;
    QString m_catalogError, m_connectionError, m_viewName = "Main View", m_id, m_key;
    int m_issues = 0, m_writable = 0, m_linked = 0, m_matched = 0;
    Mode m_target = Mode::Read;
    bool m_connected = false, m_connecting = false, m_loading = false;

    QStackedWidget* m_pages;
    QList<QAction*> m_nav, m_modes;
    void reloadLanguage();
    QString m_language;
    QTranslator m_componentsTranslator, m_viewerTranslator, m_qtTranslator;
    QActionGroup* m_languages = nullptr;
    QAction *m_cabins, *m_openScenario, *m_showPanel, *m_interrupt;
    QMenu* m_views;
    QPushButton *m_modeButton, *m_viewButton;
    QPushButton *m_sections, *m_settings, *m_panelsButton, *m_disconnect, *m_openCabin, *m_demo;
    QList<QPushButton*> m_recent;
    QLabel *m_recentEmpty, *m_homeHint;
    QWidget *m_connectionOptions, *m_connectionInputs, *m_standConfig, *m_modelFields, *m_liveModes;
    QComboBox* m_standModels;
    QCheckBox* m_manualStand;
    QLabel* m_iniLabel;
    QTimer* m_retry;
    QString m_iniPath, m_iniMemory;
    int m_modelCount = 0;
    QWidget *m_projectBody, *m_projectStart, *m_projectOverview;
    QPushButton *m_chooseScene, *m_saveCabin, *m_filesToggle, *m_setupExchange;
    QAction *m_addPanel, *m_panelButton, *m_focus, *m_mark;
    QString m_projectFile;
    QLabel *m_signal, *m_activeSource, *m_connectionNote, *m_connectionMap;
    QLabel *m_title, *m_status, *m_count, *m_filename, *m_total;
    struct ProjectFile {
        QWidget* container;
        QLabel *state, *name, *path;
        QPushButton *browse;
        void display(const QStringList& paths, bool showPaths, bool ready, const QString& emptyText);
    };
    ProjectFile m_libraryFile, m_sceneFile, m_mapFile, m_bindingFile;
    QLabel *m_catalogStatus, *m_projectTitle, *m_exchangeHint, *m_preview, *m_previewTitle, *m_aircraft;
    QWidget* m_footer;
    QCheckBox* m_showPaths;
    QList<QPushButton*> m_launch;
    QList<QLabel*> m_launchHint;
    void updateProject();
    void updatePreview();
    QLabel *m_ranetStatusLabel, *m_value, *m_selection, *m_feedback;
    QLineEdit *m_ranetMemoryNameEdit, *m_search;
    QSpinBox* m_ranetModelIndexSpinBox;
    QPushButton *m_testSource, *m_standSource, *m_fixConnection, *m_reviewBindings, *m_connectionPanel;
    bool testSource() const;
    QCheckBox* m_separateModel;
    QComboBox *m_speed, *m_property;
    QPushButton *m_pause, *m_step, *m_ranetConnectionButton, *m_return;
    QWidget *m_cycle, *m_side;
    PanelScenario* m_scenario;
    ScenarioEditor* m_scenarioEditor;
    int m_followedStep = 0;
    QPushButton *m_pauseScenario, *m_stepScenario, *m_stopScenario;
    QLabel *m_noResults, *m_action, *m_purpose;
    QCheckBox* m_commandsOnly;
    QPushButton* m_toggle;
    void filterComponents();
    void updateZoomLabel();
    QTableWidget* m_components;
    BindingEditorWidget* m_bindingEditor;
    PanelInspectorWidget* m_inspector;
    SelfCheckWidget* m_selfCheck;

    static void styleFlag(QWidget* widget, const char* property, bool enabled);
    void setupUi();
    QWidget* homePage();
    void updateHome();
    void openCabin(const QString& path);
    void rememberCabin(const QString& path);
    void saveCabinAs();
    SceneWindow* preparePanel(const QString& scene, const QString& library, const QString& bindings,
                              bool transfer = false);
    void attachPanel(SceneWindow* panel);
    QString demoScene() const;
    QWidget* panelPage(QHBoxLayout* header);
    QWidget* filesPage();
    QWidget* networkPage();
    void showPage(Page page);
    void setupRanet();
    void requestMode(Mode mode);
    void changeConnection();
    void openStand();
    void refreshStand(const QString& path = {});
    bool configuredStand() const;
    int selectedModelIndex() const;
    QString selectedMemory() const;
    QString standMap() const;
    void updateAccess();
    void updateStatus();
    void updateConnectionSummary(Mode startMode);
    QString writeRestriction() const;
    void rebuildComponents();
    void selectComponent(const QString& id, const QString& property = {});
    SimplifiedCabView* activeView() const;
    void refreshValues();
    void refreshInstrumentList(SimplifiedCabView* view);
    void bindViewSettings(SimplifiedCabView* view);
    SceneWindow* createPanelWindow(const QString& scenePath, bool transfer = false);
    void openCurrentSceneAsPanelWindow();
    void choosePanels();
    void returnPanel(SceneWindow* window);
    void saveSession();
    void restoreSession();
    void restoreRanetConnectionSettings();
    void chooseMaps();
    void loadMaps(const QStringList& paths, bool newProject = false);
    void onLoadJson();
    void openSelectedFile(const QString& path);
    void loadBindingsManually();
    void exportBindingsAs();
    void saveBindings();
    void showBindingsError(const QString& action, const QString& filePath);
    void selectComponentLibrary();
};
