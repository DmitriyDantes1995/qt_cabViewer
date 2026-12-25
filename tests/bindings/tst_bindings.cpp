#include <QLabel>
#include <QTextEdit>
#include <QMenu>
#include <QQmlEngine>
#include <QFrame>
#include <QDragEnterEvent>
#include <QMimeData>
#include <QFileDialog>
#include <QButtonGroup>
#include <QJSValue>
#include <QtMath>
#include <QLineEdit>
#include "panelinspectorwidget.h"
#include "panelinspectormodel.h"
#include <QTableView>
#include <QToolBar>
#include <QAbstractItemModelTester>
#include <QPushButton>
#include <QToolButton>
#include <QSpinBox>
#include <QTableWidget>
#include "simplifielcabview.h"
#include <QComboBox>
#include <QCheckBox>
#include <QtTest>
#include <QTemporaryDir>
#include <QLocalServer>
#include <QLocalSocket>
#include <QMessageBox>
#include <QTimer>
#include <QWindow>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSettings>
#include <QCryptographicHash>
#include <cstring>
#include <QScopeGuard>
#include "bindingmanager.h"
#include "bindingeditorwidget.h"
#include "mainwindow.h"
#include "interfaceappearance.h"
#include "panelscenario.h"
#include "selfcheckwidget.h"

namespace {
bool writeFile(const QString& path, const QByteArray& bytes)
{
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size();
}

QByteArray readFile(const QString& path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

const QByteArray original = R"([{"source":"original","objectId":"lamp","property":"on"}])";

// Allow writes but deny replacement: QFile truncates this file; QSaveFile must
// report a failed commit and leave the original bytes intact.
class DenyReplacement
{
public:
    explicit DenyReplacement(const QString& path)
        : handle(CreateFileW(reinterpret_cast<LPCWSTR>(path.utf16()), GENERIC_READ,
                             FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                             OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr)) {}
    ~DenyReplacement() { if (valid()) CloseHandle(handle); }
    bool valid() const { return handle != INVALID_HANDLE_VALUE; }
private:
    HANDLE handle;
};

// The application's explicit organization/application QSettings constructors
// use NativeFormat on Windows. Redirect HKCU in this test process only.
class IsolatedSettings
{
public:
    IsolatedSettings()
        : keyName(L"Software\\QtCabBindingsTests\\"
                  + QUuid::createUuid().toString(QUuid::Id128).toStdWString())
    {
        if (RegCreateKeyExW(HKEY_CURRENT_USER, keyName.c_str(), 0, nullptr, 0,
                            KEY_ALL_ACCESS, nullptr, &key, nullptr) == ERROR_SUCCESS)
            redirected = RegOverridePredefKey(HKEY_CURRENT_USER, key) == ERROR_SUCCESS;
    }
    ~IsolatedSettings()
    {
        if (redirected) RegOverridePredefKey(HKEY_CURRENT_USER, nullptr);
        if (key) {
            RegCloseKey(key);
            RegDeleteTreeW(HKEY_CURRENT_USER, keyName.c_str());
        }
    }
    bool valid() const { return redirected; }
private:
    std::wstring keyName;
    HKEY key = nullptr;
    bool redirected = false;
};

class DismissSceneErrors
{
public:
    DismissSceneErrors()
    {
        QObject::connect(&timer, &QTimer::timeout, [&] {
            if (auto box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
                messages.append(box->text());
                box->accept();
            }
        });
        timer.start(0);
    }
    QStringList messages;
private:
    QTimer timer;
};

void copySceneDrawing(const QTemporaryDir& dir, const QString& source, const QString& copy)
{
    // Preserve the drawing's relative location in the temporary copy too.
    const auto groups = QJsonDocument::fromJson(readFile(source)).object();
    for (const auto& group : groups) {
        for (const auto& value : group.toArray()) {
            const auto record = value.toObject();
            if (record["type"].toString() != "__sceneSettings") continue;
            const QString drawing = record["customProperties"].toObject()["backgroundPath"].toString();
            if (drawing.isEmpty() || QDir::isAbsolutePath(drawing) || drawing.startsWith("file:")) continue;
            const QString target = QDir::cleanPath(QFileInfo(copy).absoluteDir().absoluteFilePath(drawing));
            QVERIFY(target.startsWith(dir.path() + "/"));
            QVERIFY(QDir().mkpath(QFileInfo(target).absolutePath()));
            QVERIFY(QFile::copy(QFileInfo(source).absoluteDir().absoluteFilePath(drawing), target));
        }
    }
}

bool writeSceneFixture(const QTemporaryDir& dir, const QString& name, int value,
                       const QString& component = "Fixture.qml")
{
    const QJsonArray records{
        QJsonObject{{"type", "__sceneSettings"}, {"customProperties", QJsonObject{
            {"documentWidth", 800 + value}, {"documentHeight", 600}}}},
        QJsonObject{{"type", "Fixture"}, {"name", "lamp"},
                    {"componentPath", component}, {"x", value * 10},
                    {"customProperties", QJsonObject{{"value", value}}}}
    };
    return writeFile(dir.filePath(name), QJsonDocument(records).toJson());
}

bool writeFixtureComponent(const QTemporaryDir& dir)
{
    return writeFile(dir.filePath("Fixture.qml"), R"(
import QtQuick
Item {
    width: 30; height: 40
    property real value: 0
    property int deliveries: 0
    property var customProperties: ({"value": 0})
    signal userPropertyChanged(string propertyName, var value)
    function setCustomProperty(name, v) {
        deliveries++
        value = v
        customProperties = {"value": v}
    }
})");
}

class SceneFrame
{
public:
    static constexpr DWORD size = (MODEL_INDEX_KAB + 1) * sizeof(TCommonModel);
    QString name = "QtCabSceneTest_" + QUuid::createUuid().toString(QUuid::Id128);
    HANDLE handle = CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE,
                                      0, size, name.toLatin1().constData());
    char* bytes = handle ? static_cast<char*>(MapViewOfFile(
        handle, FILE_MAP_ALL_ACCESS, 0, 0, size)) : nullptr;
    SceneFrame()
    {
        if (bytes) {
            std::memset(bytes, 0, size);
            const float one = 7, two = 9;
            std::memcpy(bytes + 100, &one, sizeof(one));
            std::memcpy(bytes + 104, &two, sizeof(two));
        }
    }
    ~SceneFrame() { if (bytes) UnmapViewOfFile(bytes); if (handle) CloseHandle(handle); }
};

class SimulatedSignals
{
public:
    ReadRanet::Snapshot snapshot;
    SceneFrame frame;
    ReadRanet reader;
    bool start(const QTemporaryDir& dir)
    {
        const auto path = dir.filePath("cache.rmp");
        if (!frame.bytes || !writeFile(path, "Float;one;sample;100;0;32\nFloat;two;sample;104;0;32\n")
            || !reader.loadSourcesFromRmp(path)) return false;
        QObject::connect(&reader, &ReadRanet::newData, &reader,
                         [this](const ReadRanet::Snapshot& data) { snapshot = data; });
        reader.connectToRanet(frame.name, 0);
        ++reinterpret_cast<TModelHeader*>(frame.bytes)->FrameCount;
        poll();
        return snapshot.hasData();
    }
    ReadRanet::Snapshot poll()
    {
        QMetaObject::invokeMethod(&reader, "readNextFrame", Qt::DirectConnection);
        return snapshot;
    }
    ReadRanet::Snapshot setValue(float value)
    {
        std::memcpy(frame.bytes + 100, &value, sizeof(value));
        return poll();
    }
};
}

class BindingsTest : public QObject
{
    Q_OBJECT
private slots:
    void initTestCase()
    {
        QApplication::setStyle("Fusion");
        static QTemporaryDir preferences;
        QVERIFY(preferences.isValid());
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, preferences.path());
    }
    void init()
    {
        CabinaUi::settings().remove("uiLanguage");
    }
    void successfulWrite();
    void failedReplacementPreservesFile();
    void saveAsThenSwitchFiles();
    void clearDetachesPath();
    void newFileCreationIsTransactional();
    void failedSaveAsKeepsWorkingState();
    void failedOpenPreservesDataAndBlocksOldPath_data();
    void failedOpenPreservesDataAndBlocksOldPath();
    void editorReportsFailedSave();
    void sceneLoadIsTransactional_data();
    void sceneLoadIsTransactional();
    void sceneAndBindingsStayConsistent_data();
    void sceneAndBindingsStayConsistent();
    void panelTransferKeepsWorkingBindings();
    void su27CopyReportsRestorationResult();
    void newLibraryComponentAcrossModes();
    void inspectorUpdatesOnlyChangedCells();
    void diagnosticsSeparateMissingMapsAndInvalidValues();
    void commandHistoryTracksQueueAndFinalResult();
    void commandsDoNotFollowAReplacedAddress();
    void commandHistoryKeepsOnlyRecentRequests();
    void diagnosticsOpenAndRepairBrokenBinding();
    void documentsIsolateIdenticalComponentIds();
    void constantSignalReplaysToNewRecipients();
    void failedDeliveryRetriesWithoutUpdatingOtherViews();
    void removedViewDoesNotReceiveOrRetainDelivery();
    void rejectedPropertyWriteIsNotSuccessfulDelivery();
    void portableLibraryOverridesSharedSettings();
    void componentNavigation();
    void bindingsLoadMapInPlace();
    void projectGuidesFirstRun();
    void mapErrorExpandsFilesSidebar();
    void operatorModes();
    void simpleInterface();
    void connectionAndDiagnostics();
    void startScreenAndRecentCabins();
    void regressionReplaysFilesAndComparesReports();
    void regressionCombinesModelAndEditor();
    void regressionKeepsLastCompleteRun();
    void selfCheckExercisesFullPanel();
    void selfCheckCoversCabin();
    void selfCheckDistinguishesPanels();
    void selfCheckTracksFeedbackAcrossPanels();
    void selfCheckHandlesMissingSignals();
    void selfCheckRejectsWrongFeedback();
    void separateModelCoversUnmappedChannels();
    void sustainedPanelExchange();
    void sidePanelCoverage_data();
    void sidePanelCoverage();
    void commonCabinMode();
    void su27CabinProject();
    void operatorMustRearmAfterLostHeartbeat();
    void standModelSelectionAndLateStart();
    void operatorPicksFrontInstrumentWhenGaugesOverlap();
    void simulationUsesGaugeCalibrationWhenSchemaHasNoLimits();
    void constructorPreviewUsesItsOwnSceneAndLibrary();
    void constructorAppliesOnlySavedValidPreview();
    void scenarioEditorAndFiles();
    void scenarioOperatorRoundTrip();
    void simulationStartsInIsolationAndRestarts();
};

void BindingsTest::operatorPicksFrontInstrumentWhenGaugesOverlap()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const auto scene = dir.filePath("overlap.json");
    QVERIFY(writeFile(scene, R"([
        {"type":"AirspeedMachIndicator","name":"front","stackingOrder":2,"width":300,"height":300,
         "componentPath":"elements/Controls/simple/Indicators/AirspeedMachIndicator/AirspeedMachIndicator.qml"},
        {"type":"AirspeedMachIndicator","name":"back","stackingOrder":1,"width":100,"height":100,"x":100,"y":100,
         "componentPath":"elements/Controls/simple/Indicators/AirspeedMachIndicator/AirspeedMachIndicator.qml"}
    ])"));
    SimplifiedCabView view;
    view.setOperatorView(true);
    view.setComponentLibraryPath(QStringLiteral(TEST_WORKSPACE_ROOT "/ComponentLibrary"));
    QVERIFY(view.loadJsonScene(scene));
    view.show();
    auto *quick = view.findChild<QQuickWidget*>();
    auto *front = qobject_cast<QQuickItem *>(view.objectById("front"));
    auto *back = qobject_cast<QQuickItem *>(view.objectById("back"));
    QVERIFY(quick && front && back);
    QObject *selected = nullptr;
    connect(&view, &SimplifiedCabView::objectSelected, &view, [&](QObject *item) { selected = item; });
    const auto center = front->mapToScene(front->boundingRect().center()).toPoint();
    QTest::mouseClick(quick, Qt::LeftButton, {}, center);
    QCOMPARE(selected, front);
    back->setZ(front->z() + 1);
    QTest::mouseClick(quick, Qt::LeftButton, {}, center);
    QCOMPARE(selected, back);
}

void BindingsTest::simulationUsesGaugeCalibrationWhenSchemaHasNoLimits()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const auto scene = dir.filePath("gauges.json");
    QVERIFY(writeFile(scene, R"([
        {"type":"AirspeedMachIndicator","name":"speed",
         "componentPath":"elements/Controls/simple/Indicators/AirspeedMachIndicator/AirspeedMachIndicator.qml"},
        {"type":"AltimeterIndicator","name":"height","gaugeInstanceOverride":true,
         "componentPath":"elements/Controls/simple/Indicators/AltimeterIndicator/AltimeterIndicator.qml",
         "customProperties":{"largeNeedleInputMin":-30,"largeNeedleInputMax":240,
                             "smallNeedleMappingMode":"ByPoints","smallNeedleMappingPoints":[
                                 {"input":80,"output":130},{"input":20,"output":40}]}}
    ])"));
    SimplifiedCabView view;
    view.setComponentLibraryPath(QStringLiteral(TEST_WORKSPACE_ROOT "/ComponentLibrary"));
    QVERIFY2(view.loadJsonScene(scene), qPrintable(view.restorationErrors().join("\n")));
    const auto &channels = view.channels();
    const auto *speed = channels.find("speed", "value");
    QVERIFY(speed);
    QCOMPARE(speed->sample(0).toDouble(), 0.0);
    QCOMPARE(speed->sample(5000).toDouble(), 360.0);
    const auto *large = channels.find("height", "largeNeedleValue");
    const auto *small = channels.find("height", "smallNeedleValue");
    QVERIFY(large && small);
    QCOMPARE(large->minimum, -30.0);
    QCOMPARE(large->maximum, 240.0);
    QCOMPARE(small->minimum, 20.0);
    QCOMPARE(small->maximum, 80.0);
}

void BindingsTest::constructorPreviewUsesItsOwnSceneAndLibrary()
{
    IsolatedSettings isolated;
    QVERIFY(isolated.valid());
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QSettings shared("CabinaTools", "Shared");
    shared.setValue("componentLibraryPath", "keep-existing-library");
    QSettings profile("qt_cab", "CabinaViewer");
    profile.setValue("session/mainScenePath", "keep-existing-scene");
    const auto scene = dir.filePath("Моя панель.2.json");
    const auto companion = dir.filePath("Моя панель.2.bindings.json");
    QVERIFY(writeSceneFixture(dir, QFileInfo(scene).fileName(), 1,
                              "elements/Controls/Su30/Su30LandingGear/Su30LandingGear.qml"));
    QVERIFY(writeFile(companion, R"([{"objectId":"lamp","property":"value","source":"tbl_gears"}])"));
    const QString library = QStringLiteral(TEST_WORKSPACE_ROOT "/ComponentLibrary");
    DismissSceneErrors errors;
    {
        MainWindow window(nullptr, {scene, library, ":/debug/import/ModelKab.rmp"});
        QVERIFY(!window.findChild<QLabel*>("scenePreview"));
        window.show();
        auto *view = window.findChild<SimplifiedCabView*>();
        auto *bridge = window.findChild<ModelDataBridge*>();
        QVERIFY(view && bridge);
        QVERIFY2(errors.messages.isEmpty(), qPrintable(errors.messages.join("\n")));
        QCOMPARE(view->scenePath(), scene);
        QVERIFY(view->objectById("lamp"));
        QCOMPARE(bridge->bindingsForView(view)->currentFilePath(), companion);
        QCOMPARE(bridge->bindingsForView(view)->bindings().size(), 1);
        QCOMPARE(bridge->operatingMode(), ModelDataBridge::OperatingMode::Simulation);
        QTRY_VERIFY(bridge->latestSnapshot().sourceCount() > 0);
        QVERIFY(bridge->simulationPaused());
        QCOMPARE(bridge->simulationMs(), 0);
        window.findChild<QPushButton*>("pauseSimulation")->click();
        QTRY_VERIFY(bridge->simulationMs() > 0);
        QVERIFY(!bridge->latestSnapshot().hasData());
        auto *lock = window.findChild<QPushButton*>("sourceTest");
        QVERIFY(lock && lock->isChecked() && !window.findChild<QPushButton*>("sourceStand")->isEnabled());
        QVERIFY(window.windowTitle().contains("Моя панель.2"));
        window.close();
    }
    QCOMPARE(shared.value("componentLibraryPath").toString(), "keep-existing-library");
    QCOMPARE(profile.value("session/mainScenePath").toString(), "keep-existing-scene");
}

void BindingsTest::constructorAppliesOnlySavedValidPreview()
{
    IsolatedSettings isolated;
    QTemporaryDir dir;
    QVERIFY(isolated.valid() && dir.isValid());
    const auto scene = dir.filePath("Панель.2.json");
    const auto companion = dir.filePath("Панель.2.bindings.json");
    QVERIFY(writeSceneFixture(dir, QFileInfo(scene).fileName(), 1,
                              "elements/Controls/Su30/Su30LandingGear/Su30LandingGear.qml"));
    QVERIFY(writeFile(companion, "[]"));
    QLocalServer server;
    QVERIFY(server.listen(QUuid::createUuid().toString(QUuid::Id128)));
    MainWindow window(nullptr, {scene, QStringLiteral(TEST_WORKSPACE_ROOT "/ComponentLibrary"),
                                ":/debug/import/ModelKab.rmp", server.serverName()});
    window.resize(1360, 850);
    window.show();
    auto* bridge = window.findChild<ModelDataBridge*>();
    auto* links = bridge->bindingsForView(window.findChild<SimplifiedCabView*>());
    auto* apply = window.findChild<QPushButton*>("applyToConstructor");
    auto* state = window.findChild<QLabel*>("constructorStatus");
    QVERIFY(apply && state);
    QVERIFY(!apply->isVisible());
    window.findChild<QAction*>("navBindings")->trigger();
    QVERIFY(apply->isVisible());
    QTRY_VERIFY(bridge->latestSnapshot().hasSource("tbl_gears"));
    QVERIFY(!apply->isEnabled());
    QVERIFY(links->addOrUpdateBinding("tbl_gears", "gone", "value"));
    QVERIFY(links->save());
    QVERIFY(!apply->isEnabled());
    QVERIFY(links->removeBinding("gone", "value"));
    QVERIFY(links->addOrUpdateBinding("tbl_gears", "lamp", "value"));
    QVERIFY(!apply->isEnabled());
    QVERIFY(links->save());
    QTRY_VERIFY(apply->isEnabled());
    window.findChild<QAction*>("navPanel")->trigger();
    QVERIFY(apply->isVisible() && apply->isEnabled());
    const auto capture = [&](const QString& name) {
        const auto out = qEnvironmentVariable("PANEL_TEST_OUTPUT");
        if (!out.isEmpty()) QVERIFY(window.grab().save(out + "/" + name + ".png"));
    };
    window.findChild<QAction*>("navBindings")->trigger();
    QTest::qWait(150);
    capture("preview-pending");
    const auto send = [&](const QByteArray& response) {
        apply->click();
        QVERIFY(!apply->isEnabled());
        QTRY_VERIFY(server.hasPendingConnections());
        auto* socket = server.nextPendingConnection();
        QTRY_VERIFY(socket->canReadLine());
        QCOMPARE(socket->readLine().trimmed(), QCryptographicHash::hash(readFile(companion), QCryptographicHash::Sha256).toHex());
        socket->write(response + '\n');
        socket->disconnectFromServer();
    };
    send(R"({"error":"Conflict"})");
    QTRY_VERIFY(state->text().contains("Conflict"));
    QVERIFY(apply->isEnabled());
    const auto exported = dir.filePath("export.bindings.json");
    QVERIFY(links->exportCopy(exported));
    QCOMPARE(readFile(exported), readFile(companion));
    QCOMPARE(links->currentFilePath(), companion);
    QTimer::singleShot(0, [] {
        if (auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget()))
            box->reject();
    });
    QVERIFY(!window.close());
    send(R"({"error":""})");
    QTRY_VERIFY(state->text().contains("Применено"));
    QVERIFY(!apply->isEnabled());
    capture("preview-applied");
    QVERIFY(links->removeBinding("lamp","value"));
    QVERIFY(links->save());
    QTRY_VERIFY(apply->isEnabled());
    send(R"({"error":""})");
    QTRY_VERIFY(state->text().contains("Применено"));
    QVERIFY(!apply->isEnabled());
    QCOMPARE(links->currentFilePath(), companion);
    QVERIFY(!bridge->latestSnapshot().hasData());
}

void BindingsTest::bindingsLoadMapInPlace()
{
    IsolatedSettings isolated;
    QVERIFY(isolated.valid());
    QTemporaryDir dir;
    const auto invalid = dir.filePath("Broken.rmp");
    QVERIFY(writeFile(invalid, "broken"));
    const QString scene = QStringLiteral(TEST_WORKSPACE_ROOT "/confJson/Su27.json");
    MainWindow window(nullptr, {scene, QStringLiteral(TEST_WORKSPACE_ROOT "/ComponentLibrary"), {}});
    window.resize(1378, 795);
    window.show();
    const auto out = qEnvironmentVariable("PANEL_TEST_OUTPUT");
    const auto capture = [&](const QString& name) {
        QTest::qWait(100);
        if (!out.isEmpty()) QVERIFY(window.grab().save(out + "/" + name + ".png"));
    };
    const auto button = [&](const char* name) { return window.findChild<QPushButton*>(name); };
    auto* nav = window.findChild<QAction*>("navBindings");
    nav->trigger();
    auto* file = button("bindingMap");
    auto* signal = window.findChild<QLabel*>("bindingSource");
    auto* status = window.findChild<QLabel*>("bindingStatus");
    auto* states = window.findChild<QLineEdit*>("bindingStates");
    QVERIFY(file && signal && status && states && file->isVisible() && file->isEnabled());
    QCOMPARE(signal->text(), QString("tbl_gears"));
    QVERIFY(!window.findChild<QComboBox*>("bindingScene")->isVisible());
    QVERIFY(!states->isVisible() && !button("saveBinding")->isVisible());
    QVERIFY(!status->text().contains("Не найден"));
    capture("binding-no-map");

    const bool nativeDisabled = QCoreApplication::testAttribute(Qt::AA_DontUseNativeDialogs);
    QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
    const auto restore = qScopeGuard([&] { QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs, nativeDisabled); });
    const auto pickMap = [&](const QString& path) {
        bool seen = false;
        QTimer timer;
        connect(&timer, &QTimer::timeout, &window, [&] {
            auto* dialog = qobject_cast<QFileDialog*>(QApplication::activeModalWidget());
            if (!dialog) return;
            if (seen) {
                dialog->reject();
                return;
            }
            seen = true;
            dialog->setFocus();
            dialog->selectFile(path);
            QCOMPARE(dialog->selectedFiles(), QStringList{path});
            QMetaObject::invokeMethod(dialog, "accept");
        });
        timer.start(100);
        QTest::mouseClick(file, Qt::LeftButton);
        QVERIFY(seen);
    };
    pickMap(invalid);
    QTRY_VERIFY(status->text().contains("Broken.rmp"));
    QVERIFY(nav->isChecked() && file->isVisible());
    capture("binding-map-error");
    pickMap(QStringLiteral(TEST_MODEL_KAB));
    QTRY_VERIFY(button("chooseSignal")->isVisible());
    QCOMPARE(signal->text(), QString("tbl_gears"));
    QVERIFY(nav->isChecked() && !file->isVisible() && !states->isVisible());
    QVERIFY(!button("saveBinding")->isVisible());
    capture("binding-ready");

    window.activateWindow();
    QTRY_VERIFY(window.isActiveWindow());
    QTest::keyClick(&window, Qt::Key_F, Qt::ControlModifier);
    QTRY_VERIFY(QApplication::activeModalWidget());
    auto* dialog = QApplication::activeModalWidget();
    auto* search = dialog->findChild<QLineEdit*>("sourceSearch");
    auto* table = dialog->findChild<QTableWidget*>("sourceResults");
    QVERIFY(search && table && search->isVisible());
    QVERIFY(!dialog->findChild<QComboBox*>("sourceFile")->isVisible());
    search->setText("no_such_signal");
    QVERIFY(!button("pickSource")->isEnabled());
    search->setText("139.7");
    QTRY_VERIFY(button("pickSource")->isEnabled());
    QCOMPARE(table->item(table->currentRow(), 0)->text(), QString("tbl_gears"));
    search->setText("шасси");
    QTest::qWait(80);
    if (!out.isEmpty()) QVERIFY(dialog->grab().save(out + "/binding-picker.png"));
    search->setText("rst_psrpowertp");
    QCOMPARE(signal->text(), QString("tbl_gears"));
    QTest::keyClick(dialog, Qt::Key_Escape);
    QTRY_VERIFY(!QApplication::activeModalWidget());
    QCOMPARE(signal->text(), QString("tbl_gears"));
    QVERIFY(!button("saveBinding")->isVisible());
    window.resize(1024, 710);
    QTest::mouseClick(button("bindingDetails"), Qt::LeftButton);
    QVERIFY(states->isVisible());
    QTest::qWait(100);
    const auto position = states->mapTo(&window, QPoint());
    states->setFocus();
    QTest::keyClick(states, Qt::Key_End);
    QTest::keyClicks(states, ",1");
    QVERIFY(button("resetBinding")->isVisible() && !button("saveBinding")->isEnabled());
    QTest::keyClick(states, Qt::Key_Backspace);
    QTest::keyClick(states, Qt::Key_Backspace);
    QVERIFY(!button("resetBinding")->isVisible() && !button("saveBinding")->isVisible());
    states->selectAll();
    QTest::keyClicks(states, "0, 1");
    QVERIFY(button("saveBinding")->isVisible() && button("saveBinding")->isEnabled());
    capture("binding-edited");
    QCOMPARE(states->mapTo(&window, QPoint()), position);
    QTest::mouseClick(button("resetBinding"), Qt::LeftButton);
    QCOMPARE(states->text(), QString("1, 0"));
    QVERIFY(!button("saveBinding")->isVisible());
}

void BindingsTest::componentNavigation()
{
    IsolatedSettings isolated;
    QVERIFY(isolated.valid());
    QSettings("CabinaTools", "Shared").setValue("componentLibraryPath", QStringLiteral(TEST_WORKSPACE_ROOT "/ComponentLibrary"));
    MainWindow window(nullptr, {{}, {}, QStringLiteral(TEST_MODEL_KAB)});
    window.resize(1280, 800);
    window.show();
    const auto button = [&](const char* name) { return window.findChild<QPushButton*>(name); };
    const auto capture = [&](const QString& name) {
        QTest::qWait(150);
        const auto dir = qEnvironmentVariable("PANEL_TEST_OUTPUT");
        if (!dir.isEmpty())
            QVERIFY(window.grab().save(dir + "/viewer-" + name + ".png"));
    };
    auto* bridge = window.findChild<ModelDataBridge*>();
    auto* view = window.findChild<SimplifiedCabView*>();
    QTRY_VERIFY(bridge->latestSnapshot().sourceCount() > 0);
    QVERIFY(bridge->simulationPaused());
    window.findChild<QAction*>("navBindings")->trigger();
    auto* object = window.findChild<QComboBox*>("bindingObject");
    auto* property = window.findChild<QComboBox*>("bindingProperty");
    auto* overview = window.findChild<QLabel*>("bindingImage");
    auto* value = window.findChild<QLabel*>("bindingActual");
    QVERIFY(object && property && overview && value);
    QSignalSpy writes(view, &SimplifiedCabView::userPropertyChanged);
    // Locate the actual painted ring, including any padding around the fitted document.
    const auto ring = [overview] {
        const auto image = overview->grab().toImage();
        QRect rect;
        for (int y = 0; y < image.height(); ++y)
            for (int x = 0; x < image.width(); ++x)
                if (image.pixelColor(x, y) == QColor("#ffea35"))
                    rect |= QRect(x, y, 1, 1);
        return QRect(rect.topLeft() / image.devicePixelRatio(), rect.size() / image.devicePixelRatio());
    };
    capture("overview-gear");
    QVERIFY(overview->width() > 500 && overview->height() > 300);
    QCOMPARE(object->currentData().toString(), QString("Su30LandingGear_1"));
    const auto gear = ring();
    QVERIFY(gear.height() > 30 && gear.height() > gear.width());
    QVERIFY(gear.center().x() < overview->width() / 3);
    // Hover another instrument without changing the property, the working view or the draft.
    auto* states = window.findChild<QLineEdit*>("bindingStates");
    states->setText("0, 1");
    const auto key = property->currentData();
    window.findChild<QAction*>("language_en")->trigger();
    QCOMPARE(CabinaUi::settings().value("uiLanguage").toString(), "en");
    QCOMPARE(object->currentText(), "Landing gear");
    QCOMPARE(property->currentText(), "Gear position");
    QCOMPARE(property->currentData(), key);
    QCOMPARE(states->text(), "0, 1");
    QVERIFY(writes.isEmpty());
    capture("gear-en");
    window.findChild<QAction*>("language_ru")->trigger();
    QCOMPARE(object->currentText(), "Шасси");
    QCOMPARE(property->currentText(), "Положение шасси");
    QCOMPARE(states->text(), "0, 1");
    auto* list = object->view();
    const auto target = object->model()->index(object->findData("FaultAnnunciator_14"), 0);
    const auto hoverLamp = [&] {
        object->showPopup();
        QTRY_VERIFY(list->isVisible());
        list->scrollTo(target, QAbstractItemView::PositionAtCenter);
        const auto point = list->visualRect(target).center();
        QTRY_COMPARE(list->indexAt(point), target);
        QTest::mouseMove(list->viewport(), point - QPoint(0, list->visualRect(target).height()));
        QTest::mouseMove(list->viewport(), point);
        QTRY_COMPARE(list->currentIndex(), target);
    };
    hoverLamp();
    const auto preview = ring();
    QVERIFY(!preview.isEmpty() && !preview.intersects(gear));
    QCOMPARE(object->currentData().toString(), "Su30LandingGear_1");
    QCOMPARE(view->highlightedObjectId(), "Su30LandingGear_1");
    QCOMPARE(states->text(), "0, 1");
    capture("hover-lamp");
    QTest::keyClick(list, Qt::Key_Escape);
    QTRY_VERIFY(!list->isVisible());
    QCOMPARE(ring(), gear);
    QCOMPARE(states->text(), "0, 1");
    hoverLamp();
    QTest::mouseClick(list->viewport(), Qt::LeftButton, {}, list->visualRect(target).center());
    QTRY_VERIFY(!list->isVisible());
    QCOMPARE(ring(), preview);
    QCOMPARE(property->currentData().toString(), QString("m_value"));
    QVERIFY(object->currentText().contains("LIMIT"));
    QVERIFY(!value->text().isEmpty());
    QCOMPARE(view->highlightedObjectId(), QString("FaultAnnunciator_14"));
    capture("limit");
    const auto lamp = ring();
    QVERIFY(!lamp.isEmpty() && !lamp.intersects(gear) && lamp.width() < 90);
    // The marker alone can be in the right place while a stale framebuffer
    // draws the zoomed scene at a different scale. Check the lamp inside it.
    const auto containsLamp = [&] {
        const auto pixels = overview->grab(lamp.adjusted(7, 7, -7, -7)).toImage();
        int red = 0;
        for (int y = 0; y < pixels.height(); ++y)
            for (int x = 0; x < pixels.width(); ++x) {
                const auto color = pixels.pixelColor(x, y);
                red += color.red() > color.green() + 18;
            }
        return red > pixels.width();
    };
    QVERIFY(containsLamp());
    QTest::mouseClick(overview, Qt::LeftButton, Qt::NoModifier, gear.center());
    QCOMPARE(object->currentData().toString(), QString("Su30LandingGear_1"));
    QCOMPARE(view->highlightedObjectId(), QString("Su30LandingGear_1"));
    QCOMPARE(window.findChild<QLabel*>("bindingSource")->text(), QString("tbl_gears"));
    QTest::mouseClick(overview, Qt::LeftButton, Qt::NoModifier, lamp.center());
    QCOMPARE(object->currentData().toString(), QString("FaultAnnunciator_14"));
    QCOMPARE(writes.count(), 0);
    property->setCurrentIndex(property->findData("m_text"));
    property->activated(property->currentIndex());
    QVERIFY(value->text().contains("LIMIT"));
    QVERIFY(!button("saveBinding")->isEnabled());
    QVERIFY(!button("removeBinding")->isEnabled());
    capture("label");
    window.findChild<QAction*>("navInspector")->trigger();
    QTest::keyClick(&window, Qt::Key_F, Qt::ControlModifier);
    QVERIFY(button("inspectSignals")->isChecked());
    auto* inspectorTable = window.findChild<QTableView*>("signalTable");
    QVERIFY(inspectorTable);
    auto* table = inspectorTable->model();
    auto* search = window.findChild<QLineEdit*>("inspectSearch");
    search->setText("FaultAnnunciator_14");
    QCOMPARE(table->rowCount(), 1);
    QCOMPARE(table->index(0, 1).data(Qt::UserRole).toString(), QString("m_value"));
    QVERIFY(button("inspectPanel"));
    button("inspectPanel")->click();
    QCOMPARE(view->highlightedObjectId(), QString("FaultAnnunciator_14"));
    QVERIFY(window.findChild<QAction*>("navPanel")->isChecked());
    QVERIFY(view->zoomPercent() > 100);
    auto* hint = window.findChild<QLabel*>("componentAction");
    QVERIFY(hint && hint->isVisible() && hint->text().contains("пауз", Qt::CaseInsensitive));
    capture("selected-lamp");
    view->changeZoom(2);
    const auto zoom = view->zoomPercent();
    const auto canvas = view->findChild<QQuickWidget*>()->size();
    window.findChild<QAction*>("navBindings")->trigger();
    capture("overview-zoom");
    QCOMPARE(view->zoomPercent(), zoom);
    QCOMPARE(view->findChild<QQuickWidget*>()->size(), canvas);
    QCOMPARE(ring(), lamp);
    QVERIFY(containsLamp());
    QCOMPARE(property->currentData().toString(), QString("m_value"));
    QCOMPARE(object->currentData().toString(), QString("FaultAnnunciator_14"));
    QVERIFY(!bridge->latestSnapshot().hasData());
}

void BindingsTest::projectGuidesFirstRun()
{
    IsolatedSettings isolated;
    QVERIFY(isolated.valid());
    QSettings("CabinaTools","Shared").setValue("componentLibraryPath", QStringLiteral(TEST_WORKSPACE_ROOT "/ComponentLibrary"));
    MainWindow window;
    window.resize(1024, 710);
    window.show();
    const auto action = [&](const char* id) { return window.findChild<QPushButton*>(id); };
    auto* bridge = window.findChild<ModelDataBridge*>();
    auto* title = window.findChild<QLabel*>("sceneName");
    auto* paths = window.findChild<QCheckBox*>("showPaths");
    auto* hint = window.findChild<QLabel*>("projectHint");
    auto* files = window.findChild<QAbstractButton*>("projectFiles");
    auto* instruments = window.findChild<QAbstractButton*>("instrumentsHeader");
    auto* view = window.findChild<SimplifiedCabView*>();
    auto* search = window.findChild<QLineEdit*>("componentSearch");
    QVERIFY(bridge && title && hint && paths && files && instruments && view && search);
    QVERIFY(!window.findChild<QAction*>("navFiles"));
    QVERIFY(!action("toggleSidebar") && !action("projectPanel"));
    QVERIFY(action("sectionsButton") && action("sectionsButton")->isVisible());
    window.findChild<QAction*>("navPanel")->trigger();
    QVERIFY(title->mapTo(&window, QPoint()).x() < action("sectionsButton")->mapTo(&window, QPoint()).x());
    QVERIFY(window.findChild<QAction*>("navPanel")->isChecked());
    QVERIFY(!action("cabinMode")->isVisible());
    QVERIFY(!instruments->isVisible());
    auto* dropZone = window.findChild<QFrame*>("projectStart");
    QVERIFY(dropZone && dropZone->isVisible() && files->isChecked());
    QVERIFY(action("chooseScene")->isEnabled() && action("chooseScene")->isVisible());
    QVERIFY(!action("saveCabin")->isVisible());
    QVERIFY(action("chooseMaps")->isVisible() && paths->isVisible());
    QVERIFY(hint->text().contains("сцен", Qt::CaseInsensitive));
    const auto dir = qEnvironmentVariable("PANEL_TEST_OUTPUT");
    QTest::qWait(100);
    if (!dir.isEmpty()) QVERIFY(window.grab().save(dir + "/viewer-empty.png"));
    QCOMPARE(window.width(), 1024);
    QVERIFY(action("chooseLibrary")->isVisible() && action("chooseMaps")->isVisible());
    QVERIFY(!action("chooseBindings")->isVisible() && !action("exportBindings")->isVisible());
    QTest::mouseClick(files, Qt::LeftButton);
    QVERIFY(!paths->isVisible());
    window.resize(1366, 768);
    QTest::qWait(100);
    if (!dir.isEmpty()) QVERIFY(window.grab().save(dir + "/viewer-empty-wide.png"));
    window.findChild<QAction*>("navNetwork")->trigger();
    QVERIFY(!action("cabinMode")->isVisible());
    QVERIFY(!action("ranetConnection")->isEnabled());
    QTest::mouseClick(action("connectionProject"), Qt::LeftButton);
    QVERIFY(window.findChild<QAction*>("navPanel")->isChecked() && files->isChecked());
    const auto scene = QUrl::fromLocalFile(QStringLiteral(TEST_WORKSPACE_ROOT "/confJson/Su27.json"));
    QMimeData data;
    const auto enter = [&](const QList<QUrl>& files) {
        data.setUrls(files);
        QDragEnterEvent event(dropZone->rect().center(), Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(dropZone, &event);
        return event.isAccepted();
    };
    QVERIFY(!enter({scene, scene}));
    QVERIFY(!enter({QUrl::fromLocalFile(QStringLiteral(TEST_WORKSPACE_ROOT "/confJson/Su27.bindings.json"))}));
    QVERIFY(enter({scene}));
    QVERIFY(dropZone->property("dragging").toBool());
    QDropEvent drop(dropZone->rect().center(), Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(dropZone, &drop);
    QVERIFY(drop.isAccepted());
    QCOMPARE(title->text(), QString("Су-27УБ"));
    QVERIFY(!dropZone->isVisible() && view->isVisible());
    QVERIFY(action("cabinMode")->isVisible() && !window.findChild<QToolButton*>("panelWrite")->isVisible());
    QVERIFY(action("panelsButton")->isVisible() && action("saveCabin")->isVisible());
    QVERIFY(files->isChecked() && action("chooseMaps")->isVisible());
    QTest::qWait(100);
    if (!dir.isEmpty()) QVERIFY(window.grab().save(dir + "/viewer-project-wide.png"));
    window.resize(1024, 710);
    QVERIFY(search->isVisible() && instruments->isChecked());
    QVERIFY(!window.findChild<QAction*>("modeWrite")->isEnabled());
    QTest::qWait(100);
    if (!dir.isEmpty()) QVERIFY(window.grab().save(dir + "/viewer-scene-picked.png"));
    auto* header = window.findChild<QFrame*>("header");
    QVERIFY(!header->isAncestorOf(instruments) && !header->isAncestorOf(files));
    QVERIFY(files->mapTo(&window, files->rect().topRight()).x() < view->mapTo(&window, QPoint()).x());
    QVERIFY(instruments->mapTo(&window, QPoint()).x() > view->mapTo(&window, view->rect().topRight()).x());
    const auto image = view->scenePreview();
    QVERIFY(!image.isNull());
    QVERIFY(qAbs(double(image.width()) / image.height() - 1327.0 / 926) < 0.02);
    const int y = qRound(image.height() * 0.77);
    const auto panel = image.pixelColor(qRound(image.width() * 0.45), y);
    const auto cutout = image.pixelColor(qRound(image.width() * 0.53), y);
    QVERIFY(qAbs(panel.lightness() - cutout.lightness()) > 60);
    auto* path = window.findChild<QTextEdit*>("scenePath");
    QVERIFY(path && !path->isVisible());
    QVERIFY(paths->isVisible() && action("chooseBindings")->isVisible() && action("chooseMaps")->isVisible());
    QTest::mouseClick(paths, Qt::LeftButton);
    QVERIFY(path->isVisible() && path->toPlainText().endsWith("Su27.json"));
    QTest::qWait(100);
    if (!dir.isEmpty()) QVERIFY(window.grab().save(dir + "/viewer-paths-small.png"));
    QVERIFY(path->width() <= files->width());
    QVERIFY(path->document()->size().width() <= path->viewport()->width());
    QVERIFY(path->document()->size().height() <= path->viewport()->height());
    const auto width = view->width();
    QTest::mouseClick(paths, Qt::LeftButton);
    QTest::mouseClick(files, Qt::LeftButton);
    QVERIFY(!action("chooseMaps")->isVisible());
    QTRY_VERIFY(view->width() > width && search->isVisible());
    const auto wider = view->width();
    QTest::mouseClick(instruments, Qt::LeftButton);
    QTRY_VERIFY(view->width() > wider && !search->isVisible());
    QTRY_VERIFY(window.findChild<QAction*>("navPanel")->isChecked());
    QVERIFY(action("cabinMode")->isVisible());
    QCOMPARE(bridge->operatingMode(), ModelDataBridge::OperatingMode::Read);
    QVERIFY(!window.findChild<QToolButton*>("panelRead")->isVisible());
    QVERIFY(!window.findChild<QToolButton*>("panelWrite")->isVisible());
    if (!dir.isEmpty()) QVERIFY(window.grab().save(dir + "/viewer-panel-offline.png"));
    window.findChild<QAction*>("modeSimulation")->trigger();
    QCOMPARE(bridge->operatingMode(), ModelDataBridge::OperatingMode::Simulation);
    QVERIFY(!bridge->latestSnapshot().hasData());
    QTest::keyClick(&window, Qt::Key_F, Qt::ControlModifier);
    QTRY_VERIFY(search->hasFocus());
    QVERIFY(!files->isChecked() && instruments->isChecked());
    QTest::mouseClick(files, Qt::LeftButton);
    QTest::qWait(100);
    if (!dir.isEmpty()) QVERIFY(window.grab().save(dir + "/viewer-files-small.png"));
    QCOMPARE(window.width(), 1024);
    QVERIFY(files->isChecked() && action("cabinMode")->isVisible());
    window.findChild<QAction*>("navInspector")->trigger();
    auto* status = window.findChild<QLabel*>("overviewStatus");
    QVERIFY(status && status->isVisible());
    QVERIFY(status->text().contains("RMP"));
    QVERIFY(action("overviewMap")->isVisible() && action("overviewMap")->isEnabled());
    QVERIFY(action("overviewCheck")->isEnabled());
    if (!dir.isEmpty()) QVERIFY(window.grab().save(dir + "/overview-no-map.png"));
    action("inspectAudit")->click();
    QCOMPARE(window.findChild<QFrame*>("auditBanner")->property("tone").toString(), "warning");
    QVERIFY(action("auditMap")->isVisible() && action("auditMap")->isEnabled());
    if (!dir.isEmpty()) QVERIFY(window.grab().save(dir + "/audit-no-map.png"));
    action("inspectSignals")->click();
    auto* filters = window.findChild<QButtonGroup*>("inspectFilters");
    QVERIFY(filters && filters->button(4)->text().endsWith(" 0"));
    filters->button(4)->click();
    QVERIFY(!action("inspectPanel")->isEnabled());
    QVERIFY(window.findChild<QLabel*>("emptyInspector")->isVisible());
}

void BindingsTest::mapErrorExpandsFilesSidebar()
{
    IsolatedSettings isolated;
    QVERIFY(isolated.valid());
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const auto path = dir.filePath("MissingModelKab.rmp");
    MainWindow window(nullptr, {QStringLiteral(TEST_WORKSPACE_ROOT "/confJson/Su27.json"),
                                QStringLiteral(TEST_WORKSPACE_ROOT "/ComponentLibrary"), path});
    window.resize(1024, 710);
    window.show();
    auto* status = window.findChild<QLabel*>("catalogStatus");
    auto* files = window.findChild<QAbstractButton*>("projectFiles");
    QVERIFY(status && files);
    files->setChecked(false);
    QTRY_VERIFY(status->isVisible() && status->text().contains("MissingModelKab.rmp"));
    QVERIFY(files->isChecked() && status->property("invalid").toBool());
    QVERIFY(window.findChild<SimplifiedCabView*>()->isVisible());
    QTest::qWait(100);
    if (const auto out = qEnvironmentVariable("PANEL_TEST_OUTPUT"); !out.isEmpty())
        QVERIFY(window.grab().save(out + "/project-map-error.png"));
    QVERIFY(status->height() >= status->heightForWidth(status->width()));
}

void BindingsTest::regressionReplaysFilesAndComparesReports()
{
    IsolatedSettings isolated;
    QVERIFY(isolated.valid());
    QTemporaryDir dir;
    QVERIFY(writeSceneFixture(dir, "Check.json", 1,
        "elements/Controls/Su30/Su30LandingGear/Su30LandingGear.qml"));
    MainWindow window(nullptr, {dir.filePath("Check.json"), QStringLiteral(TEST_WORKSPACE_ROOT "/ComponentLibrary"), {}});
    window.resize(1024, 710);
    window.show();
    const auto button = [&](const char* name) { return window.findChild<QPushButton*>(name); };
    auto* check = window.findChild<SelfCheckWidget*>();
    auto* bridge = window.findChild<ModelDataBridge*>();
    auto* view = window.findChild<SimplifiedCabView*>();
    QVERIFY(check && bridge && view);
    bridge->setSimulationPaused(true);
    const auto original = view->objectById("lamp")->property("value");
    PanelScenario editor(view, bridge, &window);
    const auto first = dir.filePath("01 A&B.scenario.json");
    const auto second = dir.filePath("02 Шасси.scenario.json");
    QVERIFY(editor.setStep(0, {"lamp", "value", 0, 0}).isEmpty());
    QVERIFY(editor.setStep(1, {"lamp", "value", 1, 120}).isEmpty());
    QVERIFY(editor.save(first).isEmpty());
    QVERIFY(editor.save(second).isEmpty());
    const auto valid = readFile(first);
    const auto json = dir.filePath("result.check.json");
    const auto html = dir.filePath("result.html");
    auto* table = window.findChild<QTableWidget*>("checkReport");
    window.findChild<QAction*>("navInspector")->trigger();
    button("navSelfCheck")->click();
    check->setScenarioFiles({first, second});
    auto* run = button("runSelfCheck");
    auto* save = button("checkExport");
    const auto execute = [&] {
        run->click();
        QTRY_VERIFY_WITH_TIMEOUT(save->isEnabled(), 6000);
        QCOMPARE(table->rowCount(), 3);
        QCOMPARE(check->saveReport(json), QString());
    };
    execute();
    const auto baseline = readFile(json);
    const auto root = QJsonDocument::fromJson(baseline).object();
    QCOMPARE(root["format"].toString(), "cabina.check");
    QCOMPARE(root["scene"].toString(), "Check.json");
    const auto results = root["rows"].toArray();
    QCOMPARE(results.size(), 3);
    const auto row = [](const QJsonArray& rows, const QString& file) {
        for (const auto& entry : rows)
            if (entry.toObject()["file"].toString() == file)
                return entry.toObject();
        return QJsonObject{};
    };
    auto replay = row(results, QFileInfo(second).fileName());
    QCOMPARE(replay["status"].toString(), "passed");
    const auto observed = replay["observations"].toArray();
    QCOMPARE(observed.size(), 2);
    QCOMPARE(observed.first().toObject()["actual"].toInt(-1), 0);
    QCOMPARE(observed.last().toObject()["expected"].toInt(-1), 1);
    QCOMPARE(observed.last().toObject()["actual"].toInt(-1), 1);
    QCOMPARE(observed.last().toObject()["delayMs"].toInt(), 120);
    QCOMPARE(check->saveReport(html), QString());
    QVERIFY(readFile(html).contains("01 A&amp;B.scenario.json"));
    QVERIFY(!readFile(html).contains("01 A&B.scenario.json"));
    QVERIFY(!check->saveReport(first).isEmpty());
    QCOMPARE(readFile(first), valid);
    // Cancel with an active delay. A late timer must neither publish results nor replace the baseline.
    QVERIFY(editor.setStep(0, {"lamp", "value", 1, 2000}).isEmpty());
    QCOMPARE(editor.save(first), QString());
    run->click();
    QTRY_VERIFY(window.findChild<QLabel*>("checkCoverage")->text().contains("01 A&B"));
    QVERIFY(!button("checkFiles")->isEnabled());
    run->click();
    QVERIFY(!save->isEnabled());
    QVERIFY(!check->saveReport(json).isEmpty());
    QCOMPARE(readFile(json), baseline);
    QVERIFY(editor.setStep(0, {"lamp", "value", 1, 0}).isEmpty());
    QCOMPARE(editor.save(first), QString());
    execute();
    const auto edited = QJsonDocument::fromJson(readFile(json)).object()["rows"].toArray();
    QCOMPARE(row(edited, QFileInfo(first).fileName())["change"].toString(), "changed");
    QCOMPARE(row(edited, QFileInfo(second).fileName())["change"].toString(), QString());
    QVERIFY(writeFile(first, "bad"));
    execute();
    const auto broken = readFile(json);
    const auto badRows = QJsonDocument::fromJson(broken).object()["rows"].toArray();
    QCOMPARE(row(badRows, QFileInfo(first).fileName())["change"].toString(), "regression");
    QCOMPARE(row(badRows, QFileInfo(second).fileName())["status"].toString(), "passed");
    button("checkChanges")->click();
    QCOMPARE(table->item(table->currentRow(), 0)->text(), "Ошибка");
    QVERIFY(!button("checkPanel")->isEnabled());
    QVERIFY(writeFile(first, valid));
    execute();
    const auto fixed = QJsonDocument::fromJson(readFile(json)).object()["rows"].toArray();
    QCOMPARE(row(fixed, QFileInfo(first).fileName())["change"].toString(), "fixed");
    const auto ref = dir.filePath("old.check.json");
    QVERIFY(writeFile(ref, baseline));
    QCOMPARE(check->compareWith(ref), QString());
    auto* delta = window.findChild<QLabel*>("checkDelta");
    QVERIFY(delta->text().contains("Без изменений"));
    auto other = root;
    other["scene"] = "Other.json";
    QVERIFY(writeFile(ref, QJsonDocument(other).toJson()));
    QVERIFY(!check->compareWith(ref).isEmpty());
    QVERIFY(!check->compareWith(second).isEmpty());
    QVERIFY(delta->text().contains("Без изменений"));
    QVERIFY(writeFile(ref, broken));
    QCOMPARE(check->compareWith(ref), QString());
    button("checkChanges")->click();
    QVERIFY(button("checkPanel")->isEnabled());
    const auto out = qEnvironmentVariable("PANEL_TEST_OUTPUT");
    if (!out.isEmpty()) {
        QTest::qWait(100);
        QVERIFY(window.grab().save(out + "/fixed.png"));
    }
    QCOMPARE(view->objectById("lamp")->property("value"), original);
    QCOMPARE(bridge->commandLog()->rowCount(), 0);
    QVERIFY(bridge->simulationPaused());
    button("checkPanel")->click();
    QCOMPARE(view->highlightedObjectId(), QString("lamp"));
    window.findChild<QAction*>("navInspector")->trigger();
    button("navSelfCheck")->click();
    button("checkClearFiles")->click();
    run->click();
    QTRY_VERIFY(save->isEnabled());
    QCOMPARE(table->rowCount(), 1);
    QCOMPARE(check->saveReport(json), QString());
    QCOMPARE(QJsonDocument::fromJson(readFile(json)).object()["removed"].toArray().size(), 2);
}

void BindingsTest::regressionCombinesModelAndEditor()
{
    IsolatedSettings isolated;
    QVERIFY(isolated.valid());
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString scene = QStringLiteral(TEST_WORKSPACE_ROOT "/confJson/Su27.json");
    MainWindow window(nullptr, {scene, QStringLiteral(TEST_WORKSPACE_ROOT "/ComponentLibrary"),
                                ":/debug/import/ModelKab.rmp"});
    window.resize(1360, 850);
    window.show();
    const auto button = [&](const char* name) { return window.findChild<QPushButton*>(name); };
    auto* check = window.findChild<SelfCheckWidget*>();
    auto* bridge = window.findChild<ModelDataBridge*>();
    auto* view = window.findChild<SimplifiedCabView*>();
    QVERIFY(check && bridge && view);
    QTRY_VERIFY(bridge->latestSnapshot().hasSource("tbl_gears"));
    bridge->setSimulationPaused(true);
    const auto elapsed = bridge->simulationMs();
    QSignalSpy writes(view, &SimplifiedCabView::userPropertyChanged);
    PanelScenario editor(view, bridge, &window);
    const auto sweep = dir.filePath("Все приборы.scenario.json");
    const auto gear = dir.filePath("Рычаг шасси.scenario.json");
    for (const auto& ch : view->channels().dynamic()) {
        const auto value = ch.positions.isEmpty() ? QVariant(ch.maximum) : ch.positions.last().value;
        const auto error = editor.setStep(editor.steps().size(), {ch.id, ch.key, value, 0});
        QVERIFY2(error.isEmpty(), qPrintable(error));
    }
    QCOMPARE(editor.save(sweep), QString());
    editor.reset();
    QCOMPARE(editor.setStep(0, {"Su30LandingGear_1", "value", 0, 100}), QString());
    QCOMPARE(editor.setStep(1, {"Su30LandingGear_1", "value", 1, 150}), QString());
    QCOMPARE(editor.save(gear), QString());
    window.findChild<QAction*>("navInspector")->trigger();
    button("navSelfCheck")->click();
    check->setScenarioFiles({sweep, gear});
    button("runSelfCheck")->click();
    QTRY_VERIFY_WITH_TIMEOUT(button("checkExport")->isEnabled(), 24000);
    auto* table = window.findChild<QTableWidget*>("checkReport");
    QCOMPARE(table->rowCount(), 155);
    const auto qa = qEnvironmentVariable("PANEL_TEST_OUTPUT");
    const auto output = qa.isEmpty() ? dir.path() : qa;
    const auto report = output + "/Su27-batch.check.json";
    QCOMPARE(check->saveReport(report), QString());
    QCOMPARE(check->saveReport(output + "/Su27-batch.html"), QString());
    const auto rows = QJsonDocument::fromJson(readFile(report)).object()["rows"].toArray();
    int feedback = 0, local = 0, steps = 0, commands = 0;
    for (const auto& value : rows) {
        const auto row = value.toObject();
        QVERIFY2(row["status"] != "failed", qPrintable(row["result"].toString()));
        if (row["kind"] == "file") {
            ++local;
            steps += row["observations"].toArray().size();
            QCOMPARE(row["verifiedWrites"].toInt(), 0);
        } else if (row["kind"] == "model")
            ++feedback;
        else if (row["verifiedWrites"].toInt() > 0)
            ++commands;
    }
    QCOMPARE(feedback, 6);
    QCOMPARE(local, 2);
    QCOMPARE(steps, 149);
    QCOMPARE(commands, 20);
    QCOMPARE(writes.count(), 0);
    QCOMPARE(bridge->commandLog()->rowCount(), 0);
    QVERIFY(!bridge->latestSnapshot().hasData());
    QCOMPARE(bridge->simulationMs(), elapsed);
    QVERIFY(bridge->simulationPaused());
    button("checkScenarios")->click();
    QTest::qWait(100);
    if (!qa.isEmpty())
        QVERIFY(window.grab().save(qa + "/batch.png"));
}

void BindingsTest::regressionKeepsLastCompleteRun()
{
    IsolatedSettings isolated;
    QVERIFY(isolated.valid());
    QTemporaryDir dir;
    QVERIFY(writeSceneFixture(dir, "Check.json", 1,
        "elements/Controls/Su30/Su30LandingGear/Su30LandingGear.qml"));
    MainWindow window(nullptr, {dir.filePath("Check.json"), QStringLiteral(TEST_WORKSPACE_ROOT "/ComponentLibrary"), {}});
    window.show();
    const auto button = [&](const char* name) { return window.findChild<QPushButton*>(name); };
    window.findChild<QAction*>("navInspector")->trigger();
    button("navSelfCheck")->click();
    auto* pick = button("checkFiles");
    auto* save = button("checkExport");
    auto* run = button("runSelfCheck");
    QVERIFY(pick && pick->isEnabled() && save && !save->isEnabled());
    run->click();
    QTRY_VERIFY(save->isEnabled());
    run->click();
    QVERIFY(!save->isEnabled());
    run->click();
    QVERIFY(!save->isEnabled());
    run->click();
    QTRY_VERIFY(save->isEnabled());
    auto* delta = window.findChild<QLabel*>("checkDelta");
    QVERIFY(delta && delta->isVisible() && delta->text().contains("Без изменений"));
}

void BindingsTest::selfCheckExercisesFullPanel()
{
    IsolatedSettings isolated;
    QVERIFY(isolated.valid());
    const QString scene = QStringLiteral(TEST_WORKSPACE_ROOT "/confJson/Su27.json");
    const auto json = readFile(scene);
    const QString path = QStringLiteral(TEST_WORKSPACE_ROOT "/confJson/Su27.bindings.json");
    const auto originalBindings = readFile(path);
    MainWindow window(nullptr, {scene, QStringLiteral(TEST_WORKSPACE_ROOT "/ComponentLibrary"),
                                ":/debug/import/ModelKab.rmp"});
    window.resize(1024, 710);
    window.show();
    auto* bridge = window.findChild<ModelDataBridge*>();
    auto* view = window.findChild<SimplifiedCabView*>();
    auto* document = bridge->bindingsForView(view);
    QTRY_VERIFY(bridge->latestSnapshot().hasSource("tbl_gears"));
    bridge->setSimulationPaused(true);
    const auto elapsed = bridge->simulationMs();
    QSignalSpy writes(view, &SimplifiedCabView::userPropertyChanged);
    QMap<QPair<QString, QString>, QVariant> before;
    for (const auto& ch : view->channels().dynamic())
        before[{ch.id, ch.key}] = view->objectById(ch.id)->property(ch.key.toUtf8());
    const auto button = [&](const char* name) { return window.findChild<QPushButton*>(name); };
    auto* nav = button("navSelfCheck");
    auto* run = button("runSelfCheck");
    auto* report = window.findChild<QTableWidget*>("checkReport");
    auto* summary = window.findChild<QLabel*>("checkSummary");
    QVERIFY(nav && run && report && summary);
    const auto capture = [&](const QString& name) {
        const auto out = qEnvironmentVariable("PANEL_TEST_OUTPUT");
        if (out.isEmpty()) return;
        QTest::qWait(100);
        QVERIFY(window.grab().save(out + "/viewer-check-" + name + ".png"));
    };
    window.findChild<QAction*>("navInspector")->trigger();
    auto* overview = button("inspectOverview");
    auto* start = button("overviewCheck");
    QVERIFY(overview && overview->isChecked() && start && start->isVisible() && start->isEnabled());
    QVERIFY(!window.findChild<QTableView*>("signalTable")->isVisible());
    QCOMPARE(window.findChild<QLabel*>("overviewLinked")->text(), "82");
    QCOMPARE(window.findChild<QLabel*>("overviewUnlinked")->text(), "65");
    QVERIFY(window.findChild<QLabel*>("overviewStatus")->text().contains("Ошибок в привязках нет"));
    capture("overview");
    QTest::mouseClick(button("overviewShowUnlinked"), Qt::LeftButton);
    auto* table = window.findChild<QTableView*>("signalTable");
    QVERIFY(table->isVisible());
    QCOMPARE(table->model()->rowCount(), 65);
    window.findChild<QLineEdit*>("inspectSearch")->setText("no match");
    QCOMPARE(table->model()->rowCount(), 0);
    overview->click();
    QCOMPARE(window.findChild<QLabel*>("overviewLinked")->text(), "82");
    QTest::mouseClick(start, Qt::LeftButton);
    QVERIFY(nav->isChecked() && run->isVisible() && run->text().contains("Остановить"));
    run->click();
    QVERIFY(run->isEnabled());
    capture("ready");
    QCOMPARE(window.width(), 1024);
    run->click();
    QTRY_VERIFY(run->text().contains("Остановить"));
    QTest::qWait(140);
    run->click();
    QVERIFY(summary->text().contains("Остановлено"));
    QCOMPARE(report->rowCount(), 0);
    run->click();
    window.findChild<QAction*>("navPanel")->trigger();
    window.findChild<QAction*>("navInspector")->trigger();
    nav->click();
    QVERIFY(summary->text().contains("Остановлено"));
    run->click();
    QTRY_VERIFY_WITH_TIMEOUT(run->text().contains("Повторить"), 20000);
    qInfo() << "Self-check" << summary->text();
    capture("compact");
    window.resize(1390, 880);
    capture("complete");
    for (int i = 0; i < report->rowCount(); ++i)
        if (report->item(i, 0)->text() == "Ошибка")
            qWarning() << "Check failed" << report->item(i, 1)->text() << report->item(i, 2)->text()
                       << report->item(i, 3)->text() << report->item(i, 0)->toolTip();
    QCOMPARE(report->rowCount(), 147 + 6);
    overview->click();
    QVERIFY(button("overviewReport")->isVisible());
    capture("overview-complete");
    button("overviewReport")->click();
    QVERIFY(nav->isChecked());
    auto* check = window.findChild<SelfCheckWidget*>();
    QTemporaryDir dest;
    const auto jsonReport = dest.filePath("Su27.check.json");
    QVERIFY(check && dest.isValid());
    QCOMPARE(check->saveReport(jsonReport), QString());
    const auto complete = QJsonDocument::fromJson(readFile(jsonReport)).object();
    QCOMPARE(complete["properties"].toInt(), 147);
    QCOMPARE(complete["rows"].toArray().size(), 153);
    bool sawWire = false, sawResponse = false, sawLamp = false;
    for (const auto& entry : complete["rows"].toArray()) {
        const auto row = entry.toObject();
        if (row["kind"] != "model" || row["source"] != "tbl_gears")
            continue;
        for (const auto& value : row["observations"].toArray()) {
            const auto o = value.toObject();
            if (o["stage"] == "cell" && o["source"] == "tbl_gears") sawWire = true;
            if (o["stage"] == "response" && o["source"] == "lmp_ip_gear_lh") sawResponse = true;
            if (o["stage"] == "indicator" && o["source"] == "lmp_ip_gear_lh") sawLamp = true;
            QVERIFY(o.contains("expected") && o.contains("actual"));
        }
    }
    QVERIFY(sawWire && sawResponse && sawLamp);
    const auto qa = qEnvironmentVariable("PANEL_TEST_OUTPUT");
    if (!qa.isEmpty()) {
        QCOMPARE(check->saveReport(qa + "/Su27.check.json"), QString());
        QCOMPARE(check->saveReport(qa + "/Su27.html"), QString());
    }

    QCOMPARE(summary->text(), "Ошибок 0   ·   Сценарии 6/6   ·   Без привязки 65   ·   Не проверено 0");
    auto* coverage = window.findChild<QLabel*>("checkCoverage");
    QVERIFY(coverage);
    QVERIFY(coverage->text().contains("Объектов 170"));
    QVERIFY(coverage->text().contains("Приборов 64"));
    QVERIFY(coverage->text().contains("Свойств 147"));
    QVERIFY(coverage->text().contains("Привязок 82"));
    QVERIFY(coverage->text().contains("Проверено команд 20"));
    QCOMPARE(writes.count(), 0);
    QCOMPARE(bridge->commandLog()->rowCount(), 0);
    QVERIFY(!bridge->latestSnapshot().hasData());
    QCOMPARE(bridge->simulationMs(), elapsed);
    QCOMPARE(bridge->operatingMode(), ModelDataBridge::OperatingMode::Simulation);
    QVERIFY(bridge->simulationPaused());
    for (auto it = before.cbegin(); it != before.cend(); ++it)
        QCOMPARE(view->objectById(it.key().first)->property(it.key().second.toUtf8()), it.value());
    QCOMPARE(readFile(path), originalBindings);
    QCOMPARE(readFile(scene), json);
    QVERIFY(!document->hasUnsavedChanges());
    auto visible = [&] {
        int n = 0;
        for (int i = 0; i < report->rowCount(); ++i)
            n += !report->isRowHidden(i);
        return n;
    };
    button("checkErrors")->click();
    QCOMPARE(visible(), 0);
    button("checkMissing")->click();
    QCOMPARE(visible(), 65);
    button("checkScenarios")->click();
    QCOMPARE(visible(), 6);
    capture("scenarios");
    QSet<QString> sources;
    for (int i = 0; i < report->rowCount(); ++i) {
        if (report->isRowHidden(i)) continue;
        QCOMPARE(report->item(i, 0)->text(), "Пройдено");
        sources.insert(report->item(i, 2)->text());
    }
    QCOMPARE(sources, QSet<QString>({"tbl_gears", "tbl_trimrp", "tbl_leading_edge",
        "btn_hydro_akk_test", "btn_timesec", "btn_timeflight"}));
    auto* search = window.findChild<QLineEdit*>("checkSearch");
    QVERIFY(search);
    search->setText("lmp_ip_gear_rh");
    QCOMPARE(visible(), 1);
    QCOMPARE(report->item(report->currentRow(), 2)->text(), "tbl_gears");
    search->clear();
    button("checkPanel")->click();
    QVERIFY(window.findChild<QAction*>("navPanel")->isChecked());
    window.findChild<QAction*>("navInspector")->trigger();
    nav->click();
    QCOMPARE(report->rowCount(), 153);
    QVERIFY(document->removeBinding("Su30LandingGear_1", "value"));
    QTRY_COMPARE(report->rowCount(), 0);
    window.findChild<QAction*>("navPanel")->trigger();
    window.findChild<QAction*>("navNetwork")->trigger();
    QTRY_VERIFY(button("ranetConnection")->isEnabled());
    button("ranetConnection")->click();
    QTRY_VERIFY(bridge->latestSnapshot().hasData());
    window.findChild<QAction*>("navInspector")->trigger();
    nav->click();
    QVERIFY(!run->isEnabled());
}

void BindingsTest::selfCheckCoversCabin()
{
    IsolatedSettings isolated;
    QVERIFY(isolated.valid());
    MainWindow window(nullptr, {QStringLiteral(TEST_WORKSPACE_ROOT "/confJson/Su27UB.cabin"),
                                QStringLiteral(TEST_WORKSPACE_ROOT "/ComponentLibrary"), {}});
    window.resize(1152, 760);
    window.show();
    const auto button = [&](const char* id){ return window.findChild<QPushButton*>(id); };
    auto* bridge = window.findChild<ModelDataBridge*>();
    auto* views = window.findChild<QMenu*>("activePanel");
    auto* check = window.findChild<SelfCheckWidget*>();
    auto* table = window.findChild<QTableWidget*>("checkReport");
    QCOMPARE(views->actions().size(), 3);
    QTRY_VERIFY(bridge->latestSnapshot().hasSource("tbl_gears"));
    bridge->setSimulationPaused(true);
    const auto elapsed = bridge->simulationMs();
    views->actions().last()->trigger();
    window.findChild<QAction*>("navInspector")->trigger();
    const auto capture = [&](const QString& name) {
        QTest::qWait(100);
        if (const auto out = qEnvironmentVariable("PANEL_TEST_OUTPUT"); !out.isEmpty())
            QVERIFY(window.grab().save(out + "/cabin-check-" + name + ".png"));
    };
    capture("start");
    QTest::mouseClick(button("overviewCheck"), Qt::LeftButton);
    QTRY_VERIFY_WITH_TIMEOUT(button("checkExport")->isEnabled(), 60000);
    const auto& report = check->report();
    QCOMPARE(report.properties, 462);
    QCOMPARE(report.bindings, 264);
    QCOMPARE(table->rowCount(), report.properties + 6);
    capture("report");
    QSet<QString> panels;
    for (const auto& entry : report.json()["rows"].toArray()) {
        const auto row = entry.toObject();
        panels.insert(row["panel"].toString());
        if (row["status"] == "failed")
            qWarning() << row["panel"] << row["id"] << row["source"] << row["result"];
    }
    QCOMPARE(panels.size(), 3);
    QVERIFY(panels.contains("Su27.json"));
    QCOMPARE(report.failureCount(), 0);
    auto* search = window.findChild<QLineEdit*>("checkSearch");
    search->setText("Правый борт");
    QTRY_VERIFY(table->isVisible() && table->currentRow() >= 0);
    QCOMPARE(table->item(table->currentRow(), 5)->text(), "Правый борт");
    capture("right");
    search->clear();
    QCOMPARE(bridge->commandLog()->rowCount(), 0);
    QVERIFY(bridge->simulationPaused() && !bridge->latestSnapshot().hasData());
    QCOMPARE(bridge->simulationMs(), elapsed);
    button("inspectOverview")->click();
    QVERIFY(button("overviewReport")->isVisible());
    capture("done");
}

void BindingsTest::selfCheckDistinguishesPanels()
{
    IsolatedSettings isolated;
    QVERIFY(isolated.valid());
    QTemporaryDir tmp;
    const auto gear = "elements/Controls/Su30/Su30LandingGear/Su30LandingGear.qml";
    QVERIFY(writeSceneFixture(tmp, "Left.json", 1, gear));
    QVERIFY(writeSceneFixture(tmp, "Right.json", 0, gear));
    MainWindow window(nullptr, {tmp.filePath("Left.json"), QStringLiteral(TEST_WORKSPACE_ROOT "/ComponentLibrary"), {}});
    window.show();
    auto* right = window.openPanel(tmp.filePath("Right.json"));
    QVERIFY(right);
    auto* bridge = window.findChild<ModelDataBridge*>();
    auto* check = window.findChild<SelfCheckWidget*>();
    auto* table = window.findChild<QTableWidget*>("checkReport");
    auto* views = window.findChild<QMenu*>("activePanel");
    const auto button = [&](const char* name){ return window.findChild<QPushButton*>(name); };
    const auto open = [&] {
        window.findChild<QAction*>("navInspector")->trigger();
        button("navSelfCheck")->click();
    };
    open();
    PanelScenario editor(right->cabView(), bridge, &window);
    const auto file = tmp.filePath("right.scenario.json");
    QCOMPARE(editor.setStep(0, {"lamp", "value", 1, 0}), QString());
    QCOMPARE(editor.save(file), QString());
    views->actions().last()->trigger();
    check->setScenarioFiles({file});
    views->actions().first()->trigger();
    button("runSelfCheck")->click();
    QTRY_VERIFY(button("checkExport")->isEnabled());
    QCOMPARE(table->rowCount(), 3);
    const auto json = tmp.filePath("cabin.check.json");
    QCOMPARE(check->saveReport(json), QString());
    const auto saved = QJsonDocument::fromJson(readFile(json)).object();
    for (const auto& value : saved["rows"].toArray()) {
        const auto row = value.toObject();
        if (row["kind"] == "file")
            QCOMPARE(row["panel"].toString(), "Right.json");
    }
    QCOMPARE(check->compareWith(json), QString());
    QVERIFY(check->report().differences().contains("Без изменений"));
    window.findChild<QAction*>("language_en")->trigger();
    QCOMPARE(table->rowCount(), 3);
    QCOMPARE(table->horizontalHeaderItem(0)->text(), "Status");
    button("runSelfCheck")->click();
    QTRY_VERIFY(button("checkExport")->isEnabled());
    QCOMPARE(check->compareWith(json), QString());
    QVERIFY2(check->report().differences().contains("No changes"), qPrintable(check->report().differences()));
    QVERIFY(check->report().html().contains("<title>Cockpit self-test</title>"));
    window.findChild<QAction*>("language_ru")->trigger();
    window.findChild<QLineEdit*>("checkSearch")->setText("Right.json");
    button("checkMissing")->click();
    QVERIFY(button("checkPanel")->isEnabled());
    button("checkPanel")->click();
    QCOMPARE(right->cabView()->highlightedObjectId(), "lamp");
    open();
    QCOMPARE(table->rowCount(), 3);
    views->actions().first()->trigger();
    button("checkEdit")->click();
    QCOMPARE(window.findChild<QComboBox*>("bindingScene")->currentData().toString(), right->viewName());
    open();
    views->actions().first()->trigger();
    QVERIFY(right->bindingManager()->addOrUpdateBinding("missing", "gone", "value"));
    QTRY_COMPARE(table->rowCount(), 0);
    button("runSelfCheck")->click();
    QTRY_VERIFY(button("checkExport")->isEnabled());
    QCOMPARE(check->report().failureCount(), 1);
    button("checkErrors")->click();
    QVERIFY(!button("checkPanel")->isEnabled());
    button("runSelfCheck")->click();
    right->close();
    QTRY_COMPARE(views->actions().size(), 1);
    QTRY_VERIFY(!button("checkExport")->isEnabled() && button("runSelfCheck")->isEnabled());
    button("runSelfCheck")->click();
    QTRY_VERIFY(button("checkExport")->isEnabled());
    QCOMPARE(table->rowCount(), 1);
    QVERIFY(!check->compareWith(json).isEmpty());
}

void BindingsTest::selfCheckTracksFeedbackAcrossPanels()
{
    IsolatedSettings isolated;
    QVERIFY(isolated.valid());
    QTemporaryDir tmp;
    const auto base = QStringLiteral(TEST_WORKSPACE_ROOT "/confJson/Su27");
    const auto scene = QJsonDocument::fromJson(readFile(base + ".json")).object();
    const auto left = tmp.filePath("Left.json"), right = tmp.filePath("Right.json");
    QVERIFY(writeFile(left, QJsonDocument(scene["Su30RetractExtend"].toArray()).toJson()));
    QVERIFY(writeFile(right, QJsonDocument(scene["WingConfigurationFace"].toArray()).toJson()));
    MainWindow window(nullptr, {left, QStringLiteral(TEST_WORKSPACE_ROOT "/ComponentLibrary"),
                                ":/debug/import/ModelKab.rmp"});
    window.show();
    auto* bridge = window.findChild<ModelDataBridge*>();
    auto* check = window.findChild<SelfCheckWidget*>();
    auto* board = window.openPanel(right);
    QVERIFY(board);
    QTRY_VERIFY(bridge->latestSnapshot().hasSource("tbl_leading_edge"));
    BindingManager bindings;
    QVERIFY(bindings.loadFromJson(base + ".bindings.json"));
    auto* control = bridge->bindingsForView(bridge->cabViewByName("Main View"));
    QVERIFY(control->addOrUpdateBinding(bindings.lookup("Su30RetractExtend_1", "value")));
    auto* lamps = board->bindingManager();
    auto lamp = bindings.lookup("WingConfigurationFace_2", "leftUpperFlapOn");
    QVERIFY(lamps->addOrUpdateBinding(lamp));
    QVERIFY(lamps->addOrUpdateBinding(bindings.lookup("WingConfigurationFace_2", "rightUpperFlapOn")));
    window.findChild<QAction*>("navInspector")->trigger();
    const auto button = [&](const char* id){ return window.findChild<QPushButton*>(id); };
    button("overviewCheck")->click();
    QTRY_VERIFY(button("checkExport")->isEnabled());
    QCOMPARE(check->report().failureCount(), 0);
    QCOMPARE(check->report().rows.first().verifiedWrites, 3);
    lamp.states = {1, 0};
    QVERIFY(lamps->addOrUpdateBinding(lamp));
    button("runSelfCheck")->click();
    QTRY_VERIFY(button("checkExport")->isEnabled());
    QCOMPARE(check->report().failureCount(), 1);
    QCOMPARE(check->report().rows.first().panel, "Right.json");
    QCOMPARE(check->report().rows.first().change, "regression");
    button("checkErrors")->click();
    if (const auto out = qEnvironmentVariable("PANEL_TEST_OUTPUT"); !out.isEmpty())
        QVERIFY(window.grab().save(out + "/cabin-check-feedback.png"));
    button("checkPanel")->click();
    QCOMPARE(board->cabView()->highlightedObjectId(), "WingConfigurationFace_2");
    QCOMPARE(bridge->commandLog()->rowCount(), 0);
}

void BindingsTest::selfCheckHandlesMissingSignals()
{
    IsolatedSettings isolated;
    QVERIFY(isolated.valid());
    QTemporaryDir dir;
    const auto scene = dir.filePath("Check.json");
    QVERIFY(writeSceneFixture(dir, "Check.json", 1,
        "elements/Controls/Su30/Su30LandingGear/Su30LandingGear.qml"));
    // The check must leave an existing document byte-for-byte unchanged.
    const QByteArray originalFile("[  ]\n");
    QVERIFY(writeFile(dir.filePath("Check.bindings.json"), originalFile));
    MainWindow window(nullptr, {scene, QStringLiteral(TEST_WORKSPACE_ROOT "/ComponentLibrary"), {}});
    window.show();
    const auto button = [&](const char* name) { return window.findChild<QPushButton*>(name); };
    auto* nav = button("navSelfCheck");
    auto* run = button("runSelfCheck");
    auto* report = window.findChild<QTableWidget*>("checkReport");
    QVERIFY(nav && run && report);
    QCOMPARE(readFile(dir.filePath("Check.bindings.json")), originalFile);
    // Changing the file on disk must not replace the scene currently being tested.
    QVERIFY(writeFile(scene, "invalid scene"));
    window.findChild<QAction*>("navInspector")->trigger();
    nav->click();
    QVERIFY(window.findChild<QLabel*>("checkCoverage")->text().contains("RMP"));
    run->click();
    QTRY_VERIFY(run->text().contains("Повторить"));
    QCOMPARE(report->rowCount(), 1);
    QCOMPARE(report->item(0, 0)->text(), "Без привязки");
    QVERIFY(report->item(0, 3)->text().contains("2/2"));
    auto* doc = window.findChild<BindingManager*>();
    QVERIFY(doc->addOrUpdateBinding("one", "lamp", "value"));
    QVERIFY(doc->addOrUpdateBinding("missing", "gone", "value"));
    QTRY_COMPARE(report->rowCount(), 0);
    run->click();
    QTRY_VERIFY(run->text().contains("Повторить"));
    QCOMPARE(report->rowCount(), 2);
    button("checkMissing")->click();
    QCOMPARE(report->item(report->currentRow(), 0)->text(), "Не проверено");
    button("checkErrors")->click();
    QVERIFY(report->currentItem());
    QCOMPARE(report->item(report->currentRow(), 0)->text(), "Ошибка");
    QVERIFY(!button("checkPanel")->isEnabled());
    button("checkEdit")->click();
    QCOMPARE(window.findChild<QComboBox*>("bindingObject")->currentData().toString(), "gone");
    QVERIFY(doc->hasUnsavedChanges());
    QCOMPARE(readFile(dir.filePath("Check.bindings.json")), originalFile);
}

void BindingsTest::selfCheckRejectsWrongFeedback()
{
    IsolatedSettings isolated;
    QVERIFY(isolated.valid());
    const QString scene = QStringLiteral(TEST_WORKSPACE_ROOT "/confJson/Su27.json");
    MainWindow window(nullptr, {scene, QStringLiteral(TEST_WORKSPACE_ROOT "/ComponentLibrary"),
                                ":/debug/import/ModelKab.rmp"});
    window.show();
    auto* bridge = window.findChild<ModelDataBridge*>();
    QTRY_VERIFY(bridge->latestSnapshot().hasSource("tbl_gears"));
    auto* doc = bridge->bindingsForView(window.findChild<SimplifiedCabView*>());
    auto gear = doc->lookup("Su30LandingGear_1", "value");
    gear.states = {0, 1}; // Legal mapping, but the cockpit uses the opposite switch direction.
    QVERIFY(doc->addOrUpdateBinding(gear));
    QVERIFY(doc->removeBinding("VerticalScaleIndicator_3", "value"));
    auto lamp = doc->lookup("WingConfigurationFace_2", "leftUpperFlapOn");
    lamp.states = {1, 0}; // Raw signal is correct, the indicator now shows its opposite.
    QVERIFY(doc->addOrUpdateBinding(lamp));
    const auto button = [&](const char* name) { return window.findChild<QPushButton*>(name); };
    auto* nav = button("navSelfCheck");
    auto* run = button("runSelfCheck");
    auto* report = window.findChild<QTableWidget*>("checkReport");
    QVERIFY(nav && run && report);
    window.findChild<QAction*>("navInspector")->trigger();
    nav->click();
    run->click();
    QTRY_VERIFY_WITH_TIMEOUT(run->text().contains("Повторить"), 20000);
    button("checkScenarios")->click();
    int found = 0;
    for (int i = 0; i < report->rowCount(); ++i) {
        if (report->isRowHidden(i)) continue;
        const auto name = report->item(i, 2)->text();
        if (name == "tbl_gears" || name == "btn_hydro_akk_test" || name == "tbl_leading_edge") {
            ++found;
            QCOMPARE(report->item(i, 0)->text(), "Ошибка");
            if (name == "tbl_leading_edge")
                QVERIFY(report->item(i, 3)->text().contains("lmp_ip_le_flap_lh"));
        }
    }
    QCOMPARE(found, 3);
    const auto out = qEnvironmentVariable("PANEL_TEST_OUTPUT");
    if (!out.isEmpty()) QVERIFY(window.grab().save(out + "/viewer-check-failures.png"));
    button("inspectOverview")->click();
    QVERIFY(window.findChild<QLabel*>("overviewResult")->text().contains("Ошибок 3"));
    QVERIFY(window.findChild<QLabel*>("overviewStatus")->text().contains("Самопроверка"));
    QCOMPARE(window.findChild<QFrame*>("overviewBanner")->property("tone").toString(), "error");
    if (!out.isEmpty()) QVERIFY(window.grab().save(out + "/overview-feedback.png"));
    button("overviewReport")->click();
    QVERIFY(nav->isChecked() && button("checkErrors")->isChecked());
    QCOMPARE(report->item(report->currentRow(), 0)->text(), "Ошибка");
    QVERIFY(doc->hasUnsavedChanges());
    QCOMPARE(bridge->commandLog()->rowCount(), 0);
    if (!out.isEmpty())
        QCOMPARE(window.findChild<SelfCheckWidget*>()->saveReport(out + "/faults.html"), QString());
    window.findChild<QLineEdit*>("checkSearch")->setText("lmp_ip_le_flap_lh");
    button("checkPanel")->click();
    QCOMPARE(window.findChild<SimplifiedCabView*>()->highlightedObjectId(), QString("WingConfigurationFace_2"));
}

void BindingsTest::separateModelCoversUnmappedChannels()
{
    IsolatedSettings isolated;
    QVERIFY(isolated.valid());
    const QString scene = QStringLiteral(TEST_WORKSPACE_ROOT "/confJson/Su27.json");
    const auto path = QStringLiteral(TEST_WORKSPACE_ROOT "/confJson/Su27.bindings.json");
    const auto original = readFile(path);
    MainWindow window(nullptr, {scene, QStringLiteral(TEST_WORKSPACE_ROOT "/ComponentLibrary"),
                                ":/debug/import/ModelKab.rmp"});
    window.resize(1360, 850);
    window.show();
    const auto button = [&](const char* id) { return window.findChild<QPushButton*>(id); };
    auto* bridge = window.findChild<ModelDataBridge*>();
    auto* view = window.findChild<SimplifiedCabView*>();
    auto* doc = bridge->bindingsForView(view);
    auto* quick = view->findChild<QQuickWidget*>();
    auto* partner = window.findChild<QCheckBox*>("separateModel");
    QVERIFY(partner);
    BindingManager copy;
    QVERIFY(copy.loadFromJson(path));
    QVERIFY(copy.removeBinding("AngleOfAttackLoadFactorIndicator_1", "alphaValue"));
    QCOMPARE(copy.testChannels(*view).size(), 65); // Do not conceal a missing ModelKab binding.
    QCOMPARE(doc->testChannels(*view).size(), 65);
    const auto& frame = bridge->latestSnapshot();
    QTRY_VERIFY(frame.hasSource("tbl_gears"));
    const auto count = frame.sourceCount();
    window.findChild<QAction*>("navNetwork")->trigger();
    QVERIFY(partner->isEnabled() && !partner->isChecked());
    partner->click();
    auto capture = [&](const QString& name) {
        const auto out = qEnvironmentVariable("PANEL_TEST_OUTPUT");
        if (out.isEmpty()) return;
        QTest::qWait(120);
        QVERIFY(window.grab().save(out + "/viewer-peer-" + name + ".png"));
    };
    capture("network");
    button("ranetConnection")->click();
    QTRY_VERIFY_WITH_TIMEOUT(frame.simulated() && frame.automaticTimeMs() >= 0, 6500);
    QVERIFY(!partner->isEnabled());
    QCOMPARE(frame.sourceCount(), count + 65);
    QVERIFY(frame.modelPid() > 0 && frame.modelPid() != QCoreApplication::applicationPid());
    QVERIFY(!view->signalsOnly());
    QCOMPARE(frame.sourcesForUi().size(), count);
    QCOMPARE(doc->bindings().size(), 82);
    // Keep the partner running while a saved binding temporarily replaces a
    // test channel. A separate document leaves the user's scene untouched.
    {
        SimplifiedCabView other;
        other.setComponentLibraryPath(QStringLiteral(TEST_WORKSPACE_ROOT "/ComponentLibrary"));
        BindingManager links;
        QVERIFY(other.loadJsonScene(scene, &links));
        ModelDataBridge receiver(nullptr, &other, &links);
        const auto snapshot = frame;
        const auto key = QStringLiteral("top1");
        const auto display = QStringLiteral("Su30Mfd_1");
        const bool simulated = snapshot.readValue("SIM/Su30Mfd_1/top1").toBool();
        receiver.onNewData(snapshot);
        auto* mfd = other.objectById(display);
        QVERIFY(mfd);
        QCOMPARE(mfd->property("top1").toBool(), simulated);
        const auto alternate = snapshot.readValue("tbl_gears").toBool() == simulated
            ? QList<int>{1,0} : QList<int>{0,1};
        QVERIFY(links.addOrUpdateBinding({"tbl_gears", display, key, true, 1, alternate}));
        QCOMPARE(mfd->property("top1").toBool(), !simulated);
        QVERIFY(links.removeBinding(display, key));
        QCOMPARE(mfd->property("top1").toBool(), simulated);
    }
    QSignalSpy writes(view, &SimplifiedCabView::userPropertyChanged);
    const auto point = [view](const QString& id, const QString& key) {
        auto* item = qobject_cast<QQuickItem*>(view->objectById(id));
        if (!key.isEmpty()) item = item->findChild<QQuickItem*>(key);
        return item ? item->mapToScene(item->boundingRect().center()).toPoint() : QPoint();
    };
    auto* property = window.findChild<QComboBox*>("panelProperty");
    QVERIFY(property);
    QTest::mouseClick(quick, Qt::LeftButton, {}, point("Su30Mfd_1", "top1"));
    QCOMPARE(property->currentData().toString(), "top1");
    QCOMPARE(writes.count(), 0);
    QSet<QString> changed;
    QMap<QString, QVariant> initial;
    const auto sample = [&] {
        for (const auto& ch : view->channels().dynamic()) {
            if (!doc->lookup(ch.id, ch.key).sourceName.isEmpty()) continue;
            const auto name = "SIM/" + ch.id + "/" + ch.key;
            const auto raw = frame.readValue(name);
            if (!raw.isValid() || raw.toDouble() != view->objectById(ch.id)->property(ch.key.toUtf8()).toDouble())
                return false;
            if (!initial.contains(name)) initial.insert(name, raw);
            if (initial.value(name) != raw) changed.insert(name);
        }
        return changed.size() == 65;
    };
    QTRY_VERIFY_WITH_TIMEOUT(sample(), 15000);
    capture("read");
    window.findChild<QAction*>("modeWrite")->trigger();
    QTRY_COMPARE(bridge->operatingMode(), ModelDataBridge::OperatingMode::Write);
    int keys = 0, knobs = 0;
    for (const auto& ch : view->channels().dynamic()) {
        if (!doc->lookup(ch.id, ch.key).sourceName.isEmpty()) continue;
        const auto name = "SIM/" + ch.id + "/" + ch.key;
        if (ch.pulse < 0 && !ch.positions.isEmpty()) {
            QVERIFY(!doc->frameBinding(*view, frame, ch.id, ch.key).canWrite(true));
            continue;
        }
        const auto pos = point(ch.id, ch.key);
        QVERIFY2(!pos.isNull(), qPrintable(name));
        if (ch.positions.isEmpty()) {
            QWheelEvent wheel(pos, quick->mapToGlobal(pos), {}, QPoint(0, 120), Qt::NoButton,
                              Qt::NoModifier, Qt::NoScrollPhase, false);
            // Qt Quick suppresses wheel events with an already dispatched timestamp.
            wheel.setTimestamp(QDateTime::currentMSecsSinceEpoch());
            const int previous = writes.count();
            QVERIFY(view->writable(ch.id));
            QVERIFY(view->objectById(ch.id)->findChild<QQuickItem*>(ch.key)->property("acceptsInput").toBool());
            QCoreApplication::sendEvent(quick, &wheel);
            QCOMPARE(writes.count(), previous + 1);
            QCOMPARE(writes.last().at(1).toString(), ch.key);
            QCOMPARE(writes.last().at(2).toDouble(), 5.);
            auto* log = bridge->commandLog();
            QTRY_COMPARE(log->index(0, CommandLogModel::Status).data().toString(), "Записано");
            QCOMPARE(log->index(0, CommandLogModel::Signal).data().toString(), name);
            QTRY_COMPARE(frame.readValue(name).toDouble(), 5.);
            // A burst arrives before the partner acknowledges the first detent.
            auto* dial = view->objectById(ch.id)->findChild<QQuickItem*>(ch.key);
            for (int tick = 1; tick <= 4; ++tick)
                QVERIFY(QMetaObject::invokeMethod(dial, "commitFromUser", Qt::DirectConnection,
                                                  Q_ARG(QVariant, QVariant(5. * (tick + 1)))));
            QCOMPARE(writes.count(), previous + 5);
            QTRY_COMPARE_WITH_TIMEOUT(frame.readValue(name).toDouble(), 25., 1800);
            QCOMPARE(bridge->operatingMode(), ModelDataBridge::OperatingMode::Write);
            QCOMPARE(frame.readValue(name).toDouble(), view->objectById(ch.id)->property(ch.key.toUtf8()).toDouble());
            ++knobs;
        } else {
            QTest::mousePress(quick, Qt::LeftButton, {}, pos);
            QTRY_VERIFY2(frame.readValue(name).toBool(), qPrintable(name));
            if (ch.key == "feButton")
                QTRY_VERIFY(frame.readValue("SIM/Su30HdgBaroDisplay_1/indicator").toBool());
            QTest::mouseRelease(quick, Qt::LeftButton, {}, pos);
            QTRY_VERIFY2(!frame.readValue(name).toBool(), qPrintable(name));
            if (ch.key == "feButton")
                QTRY_VERIFY(!frame.readValue("SIM/Su30HdgBaroDisplay_1/indicator").toBool());
            ++keys;
        }
        QCOMPARE(property->currentData().toString(), ch.key);
    }
    QCOMPARE(keys, 59);
    QCOMPARE(knobs, 2);
    QCOMPARE(writes.count(), keys * 2 + 5 * knobs);
    capture("write");
    QTest::mouseClick(quick, Qt::LeftButton, {}, point("Su30LandingGear_1", {}));
    QTRY_VERIFY(frame.readValue("tbl_gears").toBool());
    QTRY_VERIFY(view->objectById("WingConfigurationFace_2")->property("leftGearOn").toBool());
    window.findChild<QAction*>("navInspector")->trigger();
    QTRY_VERIFY(frame.automaticTimeMs() >= 0);
    auto* inspector = window.findChild<PanelInspectorModel*>();
    QVERIFY(inspector);
    QTRY_COMPARE(inspector->rowCount(), 147);
    QTRY_COMPARE(inspector->count(PanelInspectorModel::Writable), 81);
    QCOMPARE(inspector->testCount(), 65);
    QCOMPARE(inspector->count(PanelInspectorModel::Unlinked), 0);
    QCOMPARE(inspector->count(PanelInspectorModel::Errors), 0);
    capture("inspector");
    auto* audit = button("inspectAudit");
    QVERIFY(audit);
    audit->click();
    QCOMPARE(inspector->rowCount(), 147);
    QCOMPARE(inspector->count(PanelInspectorModel::Linked), 82);
    QCOMPARE(inspector->uniqueAddresses(), 79);
    QCOMPARE(inspector->count(PanelInspectorModel::TestWrite), 13);
    QCOMPARE(inspector->count(PanelInspectorModel::Writable), 7);
    QCOMPARE(inspector->count(PanelInspectorModel::Unlinked), 65);
    QCOMPARE(inspector->count(PanelInspectorModel::Errors), 0);
    const int key = inspector->rowFor("Su30Mfd_1", "top1");
    QVERIFY(key >= 0);
    QVERIFY(!inspector->index(key, PanelInspectorModel::Signal).data().toString().contains("SIM/"));
    const int gear = inspector->rowFor("Su30LandingGear_1", "value");
    QCOMPARE(inspector->index(gear, PanelInspectorModel::Address).data().toString(), "139.7");
    QVERIFY(inspector->index(gear, 0).data(PanelInspectorModel::AdviceRole).toString().contains("ModelKab"));
    QVERIFY(inspector->index(gear, PanelInspectorModel::Signal).data(Qt::ToolTipRole).toString().contains("Шасси"));
    const int chute = inspector->rowFor("FaultAnnunciator_22", "m_value");
    QVERIFY(inspector->index(chute, 0).data(PanelInspectorModel::AdviceRole).toString().contains("FaultAnnunciator_23"));
    capture("audit");
    button("inspectSignals")->click();
    QCOMPARE(inspector->count(PanelInspectorModel::Writable), 81);
    window.findChild<QAction*>("navPanel")->trigger();
    window.findChild<QAction*>("modeWrite")->trigger();
    QTRY_COMPARE(bridge->operatingMode(), ModelDataBridge::OperatingMode::Write);
    auto* interrupt = window.findChild<QAction*>("interruptTestFrames");
    QVERIFY(interrupt && interrupt->isVisible());
    interrupt->trigger();
    QTRY_VERIFY(!frame.writable() && !frame.hasData());
    QCOMPARE(bridge->operatingMode(), ModelDataBridge::OperatingMode::Read);
    QVERIFY(!window.findChild<QAction*>("modeWrite")->isEnabled());
    QVERIFY(interrupt->isEnabled());
    QTRY_VERIFY(window.findChild<QLabel*>("connectionHint")->text().contains("прерван"));
    capture("lost");
    interrupt->trigger();
    QTRY_VERIFY(frame.hasData() && frame.writable() && frame.automaticTimeMs() >= 0);
    QCOMPARE(bridge->operatingMode(), ModelDataBridge::OperatingMode::Read);
    QVERIFY(window.findChild<QAction*>("modeWrite")->isEnabled());
    capture("resumed");
    window.findChild<QAction*>("modeSimulation")->trigger();
    QTRY_VERIFY(!frame.hasData());
    QCOMPARE(frame.sourceCount(), count);
    QVERIFY(!frame.hasSource("SIM/Su30Mfd_1/top1"));
    QVERIFY(!doc->hasUnsavedChanges());
    QCOMPARE(readFile(path), original);
    window.findChild<QAction*>("navNetwork")->trigger();
    QTRY_VERIFY(partner->isEnabled());
    partner->click();
    button("ranetConnection")->click();
    QTRY_VERIFY(frame.simulated());
    QCOMPARE(frame.sourceCount(), count);
    QVERIFY(!frame.hasSource("SIM/Su30Mfd_1/top1"));
}

void BindingsTest::sidePanelCoverage_data()
{
    QTest::addColumn<QString>("scene");
    QTest::newRow("left") << QStringLiteral("Su27UBK__Left_Draft101");
    QTest::newRow("right") << QStringLiteral("Su27UBK__right_Draft101");
}

void BindingsTest::sidePanelCoverage()
{
    QFETCH(QString, scene);
    IsolatedSettings isolated;
    QVERIFY(isolated.valid());
    SimplifiedCabView view;
    view.setOperatorView(true);
    view.setComponentLibraryPath(QStringLiteral(TEST_WORKSPACE_ROOT "/ComponentLibrary"));
    view.resize(1380, 620);
    view.show();
    QVERIFY2(view.loadJsonScene(QStringLiteral(TEST_WORKSPACE_ROOT "/confJson/") + scene + ".json"),
             qPrintable(view.restorationErrors().join('\n')));
    BindingManager bindings;
    ModelDataBridge bridge(nullptr, &view, &bindings);
    bridge.setOperatingMode(ModelDataBridge::OperatingMode::Simulation);
    bridge.setSimulationPaused(true);
    view.fitPanel();
    // A fitted scene must also include controls placed left of the document in Constructor.
    if (scene == "Su27UBK__right_Draft101") {
        const auto bounds = view.componentBounds("UpperPowerToggle_1");
        QVERIFY(!bounds.isEmpty() && QRectF(QPointF(), view.sceneSize()).contains(bounds));
        QCOMPARE(view.componentIdAt(bounds.center()), "UpperPowerToggle_1");
        QVERIFY(view.findChild<QQuickWidget*>()->rect().contains(
            qobject_cast<QQuickItem*>(view.objectById("UpperPowerToggle_1"))->mapToScene(
                QPointF(bounds.width() / 2, bounds.height() / 2)).toPoint()));
    }
    QMap<QString, int> instruments;
    QStringList problems;
    int commands = 0;
    for (const auto& id : view.objectIds()) {
        const auto* obj = view.objectById(id);
        const auto type = obj->property("my_type").toString();
        if (type == "Visual" || type == "Substrate" || type == "BoltHead")
            continue;
        ++instruments[type];
        const auto fields = view.channels().fields(id);
        if (fields.isEmpty())
            problems << id + " (no channels)";
        for (auto it = fields.cbegin(); it != fields.cend(); ++it) {
            if (!view.channels().find(id, it.key()))
                problems << id + "." + it.key() + " (no range)";
            if (it->access == "readwrite" || it->access == "write")
                ++commands;
        }
    }
    QMap<QString, QSet<QString>> seen;
    int steps = 11;
    for (const auto& ch : view.channels().dynamic())
        steps = qMax(steps, int(ch.positions.size()) * ch.intervalMs / 1000 + 1);
    for (int i = 0; i < steps; ++i) {
        bridge.stepSimulation();
        if (i < 2) {
            QTest::qWait(150);
            const auto dir = qEnvironmentVariable("PANEL_TEST_OUTPUT");
            if (!dir.isEmpty())
                QVERIFY(view.grab().save(dir + "/" + scene + QString::number(i) + ".png"));
        }
        for (const auto& ch : view.channels().dynamic()) {
            const auto value = view.objectById(ch.id)->property(ch.key.toUtf8());
            seen[ch.id + "." + ch.key].insert(value.toString());
        }
    }
    for (const auto& ch : view.channels().dynamic()) {
        const auto target = ch.id + "." + ch.key;
        if (seen.value(target).size() < qMax(2, int(ch.positions.size())))
            problems << target + " (stuck or skipped positions)";
    }
    qInfo() << "Side panel" << instruments << "properties" << seen.size() << "commands" << commands;
    QVERIFY2(problems.isEmpty(), qPrintable(problems.join(", ")));
    QVERIFY(!seen.isEmpty());
}

void BindingsTest::commonCabinMode()
{
    IsolatedSettings isolated;
    QVERIFY(isolated.valid());
    const auto scenes = QStringLiteral(TEST_WORKSPACE_ROOT "/confJson/");
    const auto library = QStringLiteral(TEST_WORKSPACE_ROOT "/ComponentLibrary");
    // Keep commands and sidecar checks local even if a future board ships bindings.
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const auto left = tmp.filePath("Left.json"), right = tmp.filePath("Right.json");
    QVERIFY(QFile::copy(scenes + "Su27UBK__Left_Draft101.json", left));
    QVERIFY(QFile::copy(scenes + "Su27UBK__right_Draft101.json", right));
    copySceneDrawing(tmp, scenes + "Su27UBK__Left_Draft101.json", left);
    copySceneDrawing(tmp, scenes + "Su27UBK__right_Draft101.json", right);
    DismissSceneErrors errors;
    MainWindow window(nullptr, {scenes + "Su27.json", library, ":/debug/import/ModelKab.rmp"});
    window.resize(1152, 760);
    window.show();
    auto* bridge = window.findChild<ModelDataBridge*>();
    auto* center = bridge->cabViewByName("Main View");
    auto* a = window.openPanel(left);
    auto* b = window.openPanel(right);
    QVERIFY2(a && b, qPrintable(errors.messages.join('\n')));
    QCOMPARE(window.openPanel(left), a);
    QCOMPARE(bridge->cabViewsForUi().size(), 3);
    for (auto *panel : {a, b}) {
        QVERIFY(panel->isVisible());
        QVERIFY(!panel->parentWidget());
        QVERIFY(!panel->windowHandle()->transientParent());
    }
    auto* views = window.findChild<QMenu*>("activePanel");
    QVERIFY(views && views->menuAction()->isVisible());
    const auto selectedView = [views] {
        for (auto* entry : views->actions())
            if (entry->isChecked())
                return entry->data().toString();
        return QString();
    };
    QCOMPARE(views->actions().size(), 3);
    const auto button = [&](const char* id){ return window.findChild<QPushButton*>(id); };
    const auto capture = [&](QWidget* w, const QString& name) {
        QTest::qWait(180);
        const auto dir = qEnvironmentVariable("PANEL_TEST_OUTPUT");
        if (!dir.isEmpty()) QVERIFY(w->grab().save(dir + "/" + name + ".png"));
    };
    using Mode = ModelDataBridge::OperatingMode;
    const auto& frame = bridge->latestSnapshot();
    QTRY_VERIFY(frame.hasSource("tbl_gears"));
    const auto original = frame.sourceCount();
    const auto tests = bridge->testChannels();
    QCOMPARE(tests.size(), 65 + a->cabView()->channels().dynamic().size() + b->cabView()->channels().dynamic().size());
    bridge->setSimulationPaused(true);
    const QString id = "RoundButton_1", key = "value";
    const auto value = [&](SceneWindow* w){ return w->cabView()->objectById(id)->property("value").toInt(); };
    const int first = value(a), second = value(b);
    bridge->stepSimulation();
    QVERIFY(value(a) != first && value(b) != second);
    capture(&window, "cabin");
    window.findChild<QAction*>("navNetwork")->trigger();
    QVERIFY(window.findChild<QCheckBox*>("separateModel")->isChecked());
    QVERIFY(button("ranetConnection")->isEnabled());
    capture(&window, "cabin-connect");
    button("ranetConnection")->click();
    QTRY_VERIFY_WITH_TIMEOUT(frame.modelPid() > 0 && frame.hasData(), 7000);
    QCOMPARE(bridge->operatingMode(), Mode::Read);
    QCOMPARE(frame.sourceCount(), original + tests.size());
    const auto source = [&](SceneWindow* w){
        return w->bindingManager()->frameBinding(*w->cabView(), frame, id, key).sourceName;
    };
    const auto sa = source(a), sb = source(b);
    QVERIFY(!sa.isEmpty() && !sb.isEmpty() && sa != sb);
    QSet<QString> sources;
    for (const auto& test : tests) {
        QVERIFY(!sources.contains(test.name()));
        sources.insert(test.name());
        QVERIFY(frame.hasSource(test.name()));
        QCOMPARE(frame.readValue(test.name()).toFloat(), test.domain.sample(frame.automaticTimeMs()).toFloat());
    }
    const auto click = [&](SceneWindow* w, bool down) {
        auto* view = w->cabView();
        auto* quick = view->findChild<QQuickWidget*>();
        auto* item = qobject_cast<QQuickItem*>(view->objectById(id));
        const auto point = item->mapToScene(item->boundingRect().center()).toPoint();
        QVERIFY(quick->rect().contains(point));
        if (down) QTest::mousePress(quick, Qt::LeftButton, {}, point);
        else QTest::mouseRelease(quick, Qt::LeftButton, {}, point);
    };
    for (auto* panel : {a, b}) {
        panel->cabView()->fitPanel();
        QVERIFY(!panel->cabView()->writable(id));
        click(panel, true);
        click(panel, false);
    }
    QCOMPARE(bridge->commandLog()->rowCount(), 0);
    QCOMPARE(selectedView(), b->viewName());
    window.findChild<QAction*>("modeWrite")->trigger();
    QTRY_COMPARE(bridge->operatingMode(), Mode::Write);
    QVERIFY(center->writable("Su30LandingGear_1"));
    for (auto* panel : {a, b}) {
        QVERIFY(panel->cabView()->writable(id));
        click(panel, true);
        QTRY_VERIFY(frame.readValue(source(panel)).toBool());
        QVERIFY(!frame.readValue(panel == a ? sb : sa).toBool());
        click(panel, false);
        QTRY_VERIFY(!frame.readValue(source(panel)).toBool());
        capture(panel, panel == a ? "left-write" : "right-write");
        QVERIFY(panel->findChild<QLabel*>("panelDetail")->text().contains(source(panel)));
    }
    QCOMPARE(bridge->commandLog()->rowCount(), 4);
    window.findChild<QAction*>("interruptTestFrames")->trigger();
    QTRY_COMPARE(frame.link(), ReadRanet::Link::Interrupted);
    QVERIFY(!frame.hasData());
    QTRY_COMPARE(bridge->operatingMode(), Mode::Read);
    for (auto* panel : {a, b}) QVERIFY(!panel->cabView()->writable(id));
    QVERIFY(!center->writable("Su30LandingGear_1"));
    window.findChild<QAction*>("interruptTestFrames")->trigger();
    QTRY_VERIFY(frame.hasData() && frame.writable() && frame.automaticTimeMs() >= 0);
    QCOMPARE(bridge->operatingMode(), Mode::Read);
    window.findChild<QAction*>("navInspector")->trigger();
    QVERIFY(button("inspectOverview")->isChecked());
    QCOMPARE(window.findChild<QLabel*>("overviewTemporary")->text().toInt(), tests.size());
    capture(&window, "overview-cabin");
    button("inspectSignals")->click();
    capture(&window, "cabin-inspect");
    auto* table = window.findChild<QTableView*>("signalTable");
    using Model = PanelInspectorModel;
    auto* model = qobject_cast<Model*>(table->model());
    auto* search = window.findChild<QLineEdit*>("inspectSearch");
    const int total = center->channels().dynamic().size() + a->cabView()->channels().dynamic().size()
        + b->cabView()->channels().dynamic().size();
    QCOMPARE(model->rowCount(), total);
    QCOMPARE(model->testCount(), tests.size());
    QCOMPARE(model->count(Model::Linked), 82);
    QCOMPARE(model->count(Model::Unlinked), 0);
    auto* filters = window.findChild<QButtonGroup*>("inspectFilters");
    auto* more = button("inspectMore");
    QVERIFY(more && more->isVisible() && more->menu());
    const auto choices = more->menu()->actions();
    QCOMPARE(choices.size(), 3);
    auto* sim = choices.last();
    QVERIFY(sim->isVisible() && sim->text().contains("SIM"));
    sim->trigger();
    QCOMPARE(filters->checkedId(), int(Model::Temporary));
    QCOMPARE(model->rowCount(), tests.size());
    filters->button(Model::All)->click();
    const auto selectedSignal = [&] { return table->currentIndex().siblingAtColumn(Model::Signal).data().toString(); };
    QCOMPARE(selectedSignal(), sb);
    search->setText(id + "/");
    QCOMPARE(model->rowCount(), 2);
    QCOMPARE(selectedSignal(), sb);
    capture(&window, "same-buttons");
    search->setText("Left.json");
    QCOMPARE(model->rowCount(), a->cabView()->channels().dynamic().size());
    search->setText(sa);
    QCOMPARE(model->rowCount(), 1);
    button("inspectEdit")->click();
    QCOMPARE(window.findChild<QComboBox*>("bindingScene")->currentData().toString(), a->viewName());
    QCOMPARE(window.findChild<QComboBox*>("bindingObject")->currentData().toString(), id);
    window.findChild<QAction*>("navInspector")->trigger();
    search->clear();
    button("inspectAudit")->click();
    QCOMPARE(model->rowCount(), total);
    QCOMPARE(model->count(Model::Unlinked), tests.size());
    QCOMPARE(model->uniqueAddresses(), 79);
    QCOMPARE(model->count(Model::Writable), 7);
    QCOMPARE(model->testCount(), 0);
    capture(&window, "cabin-audit");
    button("inspectSignals")->click();
    search->setText(sb);
    QCOMPARE(model->rowCount(), 1);
    button("inspectPanel")->click();
    QCOMPARE(selectedView(), b->viewName());
    window.findChild<QAction*>("navInspector")->trigger();
    button("inspectSignals")->click();
    search->clear();
    views->actions().at(1)->trigger();
    QCOMPARE(table->model()->rowCount(), a->cabView()->channels().dynamic().size());
    auto* scope = window.findChild<QComboBox*>("inspectCabin");
    QVERIFY(scope && scope->isVisible());
    QCOMPARE(scope->count(), 4);
    QCOMPARE(scope->currentData().toString(), a->viewName());
    const int rightIndex = scope->findData(b->viewName());
    QVERIFY(rightIndex > 0);
    scope->setCurrentIndex(rightIndex);
    scope->activated(rightIndex);
    QCOMPARE(selectedView(), b->viewName());
    QCOMPARE(model->rowCount(), b->cabView()->channels().dynamic().size());
    QCOMPARE(model->index(0, 0).data(Model::ViewRole).toString(), b->viewName());
    scope->setCurrentIndex(0);
    scope->activated(0);
    QCOMPARE(model->rowCount(), total);
    const int leftIndex = scope->findData(a->viewName());
    scope->setCurrentIndex(leftIndex);
    scope->activated(leftIndex);
    QCOMPARE(scope->currentData().toString(), a->viewName());
    QCOMPARE(model->rowCount(), a->cabView()->channels().dynamic().size());
    capture(&window, "signals-left");
    scope->setCurrentIndex(0);
    scope->activated(0);
    QCOMPARE(model->rowCount(), total);
    window.findChild<QAction*>("navPanel")->trigger();
    window.findChild<QAction*>("modeSimulation")->trigger();
    QTRY_VERIFY(!frame.hasData() && !frame.modelPid());
    QCOMPARE(frame.sourceCount(), original);
    QVERIFY(!frame.hasSource(sa) && !frame.hasSource(sb));
    window.findChild<QAction*>("navInspector")->trigger();
    QTRY_COMPARE(model->count(Model::Unlinked), tests.size());
    a->close();
    QTRY_COMPARE(views->actions().size(), 2);
    QTRY_COMPARE(model->rowCount(), center->channels().dynamic().size() + b->cabView()->channels().dynamic().size());
    b->close();
    QTRY_COMPARE(views->actions().size(), 1);
    QTRY_COMPARE(model->rowCount(), center->channels().dynamic().size());
    QVERIFY(!scope->isVisible());
    QVERIFY(!views->menuAction()->isVisible());
    QVERIFY(!QFile::exists(tmp.filePath("Left.bindings.json")));
    QVERIFY(!QFile::exists(tmp.filePath("Right.bindings.json")));
    QVERIFY(errors.messages.isEmpty());
}

void BindingsTest::su27CabinProject()
{
    IsolatedSettings isolated;
    QVERIFY(isolated.valid());
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const auto path = QStringLiteral(TEST_WORKSPACE_ROOT "/confJson/Su27UB.cabin");
    const auto saved = tmp.filePath("Кабина 1.cabin");
    const auto library = QStringLiteral(TEST_WORKSPACE_ROOT "/ComponentLibrary");
    DismissSceneErrors errors;
    MainWindow window(nullptr, {path, library, {}});
    window.show();
    auto* bridge = window.findChild<ModelDataBridge*>();
    auto* views = window.findChild<QMenu*>("activePanel");
    auto button = [&](const char* id){ return window.findChild<QPushButton*>(id); };
    using Mode = ModelDataBridge::OperatingMode;
    const auto& frame = bridge->latestSnapshot();
    QCOMPARE(views->actions().size(), 3);
    window.findChild<QAction*>("language_en")->trigger();
    for (auto* item : views->actions()) {
        auto* panel = bridge->cabViewByName(item->data().toString());
        QCOMPARE(panel->findChild<QQuickWidget*>()->engine()->uiLanguage(), QString("en"));
        if (auto* detached = qobject_cast<SceneWindow*>(panel->window()))
            QCOMPARE(detached->findChild<QPushButton*>("viewButton")->text(), "View");
    }
    window.findChild<QAction*>("language_ru")->trigger();
    QTRY_VERIFY(frame.hasSource("tbl_gears"));
    QCOMPARE(bridge->operatingMode(), Mode::Simulation);
    QVERIFY(!frame.hasData());
    auto view = [&](int row){ return bridge->cabViewByName(views->actions().at(row)->data().toString()); };
    int total = 0, assigned = 0;
    QStringList issues;
    for (int i = 0; i < 3; ++i) {
        auto* panel = view(i);
        auto* links = bridge->bindingsForView(panel);
        total += panel->channels().dynamic().size();
        assigned += links->bindings().size();
        int commands = 0;
        for (const auto& b : links->bindings()) {
            commands += b.canWrite(false);
            const auto issue = links->issue(b, panel, frame);
            if (!issue.isEmpty()) issues << b.objectId + "." + b.propertyName + " " + b.sourceName + " " + issue;
            if (i) {
                const auto* field = panel->channels().field(b.objectId, b.propertyName);
                QVERIFY(field);
                // A lamp button has separate input and indication properties.
                const bool indicator = b.sourceName.startsWith("lmp_") || b.sourceName.startsWith("arr_");
                QCOMPARE(b.canWrite(false), !indicator);
                if (!indicator)
                    QVERIFY(field->access == "readwrite" || field->access == "write");
                QVERIFY(!b.testWrite);
                QVERIFY(panel->channels().find(b.objectId, b.propertyName));
            }
        }
        QCOMPARE(commands, i == 0 ? 7 : i == 1 ? 62 : 78);
    }
    qInfo() << "Cabin" << total << "bound" << assigned << "SIM" << bridge->testChannels().size();
    QVERIFY2(issues.isEmpty(), qPrintable(issues.join('\n')));
    QCOMPARE(total, 462);
    QCOMPARE(assigned, 264);
    const auto volume = bridge->bindingsForView(view(2))->lookup("KnurledKnob_2", "value");
    QCOMPARE(volume.toSource(1.0, true).toDouble(), 65535.0);
    QCOMPARE(volume.toSource(1.0, false).toDouble(), 65535.0);
    QCOMPARE(assigned + bridge->testChannels().size(), total);
    auto* leftLinks = bridge->bindingsForView(view(1));
    QCOMPARE(leftLinks->bindings().size(), 81);
    QCOMPARE(leftLinks->lookup("RoundButton_15", "value").sourceName, "btn_aim_change_end");
    QCOMPARE(leftLinks->lookup("RoundButton_14", "value").sourceName, "btn_aim_alm");
    QVERIFY(leftLinks->lookup("RoundButton_8", "value").sourceName.isEmpty());
    auto* rightLinks = bridge->bindingsForView(view(2));
    QCOMPARE(rightLinks->bindings().size(), 101);
    QCOMPARE(view(2)->componentTitle("UpperDcVoltmeter"), "Вольтметр постоянного тока");
    QCOMPARE(rightLinks->lookup("UpperDcVoltmeter", "value").sourceName, "arr_volt_dc");
    QCOMPARE(rightLinks->lookup("UpperStabilizerIndicator_2", "value").sourceName, "arr_stab_rh");
    const auto interval = rightLinks->lookup("UpperIntervalSelector", "value");
    QCOMPARE(interval.sourceName, "tbl_aso_reg");
    QCOMPARE(interval.toComponent(8).toInt(), 8);
    QVERIFY(interval.canWrite(false));
    view(1)->window()->resize(710, 584);
    const auto boardSize = view(1)->window()->size();
    const auto result = window.saveCabinProject(saved);
    QVERIFY2(result.isEmpty(), qPrintable(result));
    const auto bytes = readFile(saved);
    QVERIFY(!bytes.contains("C:/Projects"));
    QVERIFY(!bytes.contains("SIM/"));
    auto invalid = bytes;
    invalid.replace("right_Draft101.json", "absent.json");
    const auto bad = tmp.filePath("bad.cabin");
    QVERIFY(writeFile(bad, invalid));
    auto* before = view(1);
    QVERIFY(!window.loadCabinProject(bad).isEmpty());
    QCOMPARE(view(1), before);
    view(1)->window()->resize(745, 520);
    const auto reloaded = window.loadCabinProject(saved);
    QVERIFY2(reloaded.isEmpty(), qPrintable(reloaded));
    QCOMPARE(views->actions().size(), 3);
    QCOMPARE(view(1)->window()->size(), boardSize);
    window.findChild<QAction*>("navNetwork")->trigger();
    QVERIFY(window.findChild<QCheckBox*>("separateModel")->isChecked());
    QTRY_VERIFY(button("ranetConnection")->isEnabled());
    QVERIFY(frame.hasSource("tbl_gears"));
    button("ranetConnection")->click();
    QTRY_VERIFY_WITH_TIMEOUT(frame.modelPid() > 0 && frame.hasData(), 7000);
    const auto read = [&]{ return view(2)->objectById("RoundButton_2")->property("value").toInt(); };
    const int first = read();
    QTRY_VERIFY_WITH_TIMEOUT(read() != first, 3500);
    QCOMPARE(read(), frame.readValue("btn_lamptest").toInt());
    const auto voltage = [&] { return view(2)->objectById("UpperDcVoltmeter")->property("value").toDouble(); };
    const auto initialVoltage = voltage();
    QTRY_VERIFY_WITH_TIMEOUT(voltage() != initialVoltage, 3500);
    QCOMPARE(voltage(), frame.readValue("arr_volt_dc").toDouble());
    window.findChild<QAction*>("modeWrite")->trigger();
    QTRY_COMPARE(bridge->operatingMode(), Mode::Write);
    for (int row : {1, 2}) {
        auto* panel = view(row);
        const auto id = row == 1 ? "RoundButton_1" : "RoundButton_2";
        const auto source = row == 1 ? "btn_saureset" : "btn_lamptest";
        panel->fitPanel();
        QVERIFY(panel->writable(id));
        auto* item = qobject_cast<QQuickItem*>(panel->objectById(id));
        const auto point = item->mapToScene(item->boundingRect().center()).toPoint();
        auto* quick = panel->findChild<QQuickWidget*>();
        QTest::mousePress(quick, Qt::LeftButton, {}, point);
        QTRY_VERIFY(frame.readValue(source).toBool());
        QTest::mouseRelease(quick, Qt::LeftButton, {}, point);
        QTRY_VERIFY(!frame.readValue(source).toBool());
    }
    QCOMPARE(bridge->commandLog()->rowCount(), 4);
    window.findChild<QAction*>("navInspector")->trigger();
    auto* model = window.findChild<PanelInspectorModel*>();
    QTRY_COMPARE(model->rowCount(), total);
    QCOMPARE(model->count(PanelInspectorModel::Errors), 0);
    QCOMPARE(model->count(PanelInspectorModel::Linked), assigned);
    button("inspectAudit")->click();
    QCOMPARE(model->count(PanelInspectorModel::Writable), 147);
    QCOMPARE(model->count(PanelInspectorModel::Unlinked), total - assigned);
    QCOMPARE(model->count(PanelInspectorModel::TestWrite), 13);
    QCOMPARE(model->count(PanelInspectorModel::Errors), 0);
    window.findChild<QButtonGroup*>("inspectFilters")->button(PanelInspectorModel::Writable)->click();
    window.findChild<QLineEdit*>("inspectSearch")->setText("tbl_aso_reg");
    QCOMPARE(model->rowCount(), 1);
    QCOMPARE(model->index(0, 0).data(Qt::UserRole).toString(), "UpperIntervalSelector");
    QCOMPARE(model->index(0, 0).data(PanelInspectorModel::ViewRole).toString(), views->actions().at(2)->data().toString());
    if (const auto dir = qEnvironmentVariable("PANEL_TEST_OUTPUT"); !dir.isEmpty()) {
        QTest::qWait(100);
        QVERIFY(window.grab().save(dir + "/audit-right.png"));
    }
    QVERIFY(errors.messages.isEmpty());
}

void BindingsTest::sustainedPanelExchange()
{
    IsolatedSettings isolated;
    QVERIFY(isolated.valid());
    const auto scene = QStringLiteral(TEST_WORKSPACE_ROOT "/confJson/Su27.json");
    const auto path = QStringLiteral(TEST_WORKSPACE_ROOT "/confJson/Su27.bindings.json");
    const auto original = readFile(path);
    MainWindow window(nullptr, {scene, QStringLiteral(TEST_WORKSPACE_ROOT "/ComponentLibrary"),
                                ":/debug/import/ModelKab.rmp"});
    window.setAttribute(Qt::WA_ShowWithoutActivating);
    window.resize(1360, 850);
    window.show();
    const auto button = [&](const char* id) { return window.findChild<QPushButton*>(id); };
    auto* bridge = window.findChild<ModelDataBridge*>();
    auto* view = window.findChild<SimplifiedCabView*>();
    auto* quick = view->findChild<QQuickWidget*>();
    auto* peer = window.findChild<QCheckBox*>("separateModel");
    auto* inspector = window.findChild<PanelInspectorModel*>();
    auto* log = bridge->commandLog();
    using Mode = ModelDataBridge::OperatingMode;
    const auto& frame = bridge->latestSnapshot();
    QTRY_VERIFY(frame.hasSource("tbl_gears"));
    const auto sources = frame.sourceCount();
    const auto duration = qint64(qEnvironmentVariableIntValue("CABINA_SOAK_SECONDS")) * 1000;
    const auto gear = QStringLiteral("Su30LandingGear_1");
    auto* lever = qobject_cast<QQuickItem*>(view->objectById(gear));
    QVERIFY(lever && quick && peer && inspector);
    int rounds = 0, commands = 0, starts = 0;
    QElapsedTimer elapsed;
    elapsed.start();
    do {
        window.findChild<QAction*>("navNetwork")->trigger();
        peer->setChecked(true);
        button("ranetConnection")->click();
        QTRY_VERIFY_WITH_TIMEOUT(frame.modelPid() > 0 && frame.automaticTimeMs() >= 0, 6500);
        const auto pid = frame.modelPid();
        ++starts;
        const int cycles = duration > 0 ? 5 : 1;
        for (int cycle = 0; cycle < cycles; ++cycle) {
            QCOMPARE(frame.modelPid(), pid);
            QCOMPARE(frame.sourceCount(), sources + 65);
            const auto before = frame.automaticTimeMs();
            const auto initial = frame.readValue("Alpha");
            QTRY_VERIFY_WITH_TIMEOUT(frame.automaticTimeMs() >= before + 500 && initial != frame.readValue("Alpha"), 3000);
            QCOMPARE(bridge->operatingMode(), Mode::Read);
            window.findChild<QAction*>("modeWrite")->trigger();
            QTRY_COMPARE(bridge->operatingMode(), Mode::Write);
            const auto point = lever->mapToScene(lever->boundingRect().center()).toPoint();
            for (int i = 0; i < 8; ++i) {
                const bool down = !(i % 2);
                QTest::mouseClick(quick, Qt::LeftButton, {}, point);
                QTRY_COMPARE_WITH_TIMEOUT(frame.readValue("tbl_gears").toBool(), down, 2000);
                QTRY_COMPARE_WITH_TIMEOUT(view->objectById("WingConfigurationFace_2")->property("leftGearOn").toBool(), down, 2000);
                ++commands;
                QCOMPARE(log->rowCount(), qMin(commands, CommandLogModel::Capacity));
                QCOMPARE(log->index(0, CommandLogModel::Status).data().toString(), "Записано");
            }
            window.findChild<QAction*>("interruptTestFrames")->trigger();
            QTRY_COMPARE(frame.link(), ReadRanet::Link::Interrupted);
            QCOMPARE(bridge->operatingMode(), Mode::Read);
            QVERIFY(!window.findChild<QAction*>("modeWrite")->isEnabled());
            window.findChild<QAction*>("interruptTestFrames")->trigger();
            QTRY_VERIFY(frame.writable() && frame.automaticTimeMs() >= 0);
            QCOMPARE(bridge->operatingMode(), Mode::Read);
            window.findChild<QAction*>("navInspector")->trigger();
            QTRY_COMPARE(inspector->testCount(), 65);
            button("inspectAudit")->click();
            QCOMPARE(inspector->count(PanelInspectorModel::Unlinked), 65);
            QCOMPARE(inspector->count(PanelInspectorModel::Writable), 7);
            button("inspectSignals")->click();
            QCOMPARE(inspector->count(PanelInspectorModel::Writable), 81);
            QCOMPARE(inspector->rowCount(), 147);
            QCOMPARE(inspector->count(PanelInspectorModel::Errors), 0);
            window.findChild<QAction*>("navPanel")->trigger();
            ++rounds;
        }
        window.findChild<QAction*>("modeSimulation")->trigger();
        QTRY_VERIFY(!frame.hasData() && !frame.modelPid() && frame.sourceCount() == sources);
        QVERIFY(bridge->simulationPaused());
        button("pauseSimulation")->click();
        QTRY_VERIFY(bridge->simulationMs() >= 200);
        QCOMPARE(bridge->operatingMode(), Mode::Simulation);
        qInfo() << "Panel soak ms" << elapsed.elapsed() << "starts" << starts
                << "interruptions" << rounds << "commands" << commands;
    } while (starts < 2 || elapsed.elapsed() < duration);
    QCOMPARE(readFile(path), original);
}

void BindingsTest::standModelSelectionAndLateStart()
{
    IsolatedSettings isolated;
    QVERIFY(isolated.valid());
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QSettings("CabinaTools","Shared").setValue("componentLibraryPath", QStringLiteral(TEST_WORKSPACE_ROOT "/ComponentLibrary"));
    const auto name = "ViewerLate_" + QUuid::createUuid().toString(QUuid::Id128);
    const auto ini = dir.filePath("RaNET.ini");
    QVERIFY(writeFile(ini, "[Identification]\n  CommonMemoryName=" + name.toLatin1()
        + "\n[Models]\n ModelCount=4\n Model0=Other\n Model3=\"Instruments\"\n Model15=Spare\n[Run]\n Model1=Ignore\n"));
    const auto map = dir.filePath("Instruments.rmp");
    QVERIFY(writeFile(map, "Model index=3\nFloat;Temperature;Test;100;0;32\n"));
    QSettings settings("qt_cab", "CabinaViewer");
    settings.setValue("ranet/iniPath", ini);
    settings.setValue("ranet/commonMemoryName", "stale");
    settings.setValue("ranet/modelIndex", 15);
    settings.setValue("session/rmpPaths", QStringList{":/debug/import/ModelKab.rmp"});
    MainWindow window;
    window.resize(1024, 710);
    window.show();
    QVERIFY(window.loadScene(QStringLiteral(TEST_WORKSPACE_ROOT "/confJson/Su27.json")));
    const auto button = [&](const char* id) { return window.findChild<QPushButton*>(id); };
    auto* bridge = window.findChild<ModelDataBridge*>();
    const auto& frame = bridge->latestSnapshot();
    QTRY_VERIFY(frame.hasSource("tbl_gears"));
    window.findChild<QAction*>("navNetwork")->trigger();
    button("sourceStand")->click();
    auto* models = window.findChild<QComboBox*>("ranetModels");
    auto* go = button("ranetConnection");
    auto* hint = window.findChild<QLabel*>("connectionHint");
    QVERIFY(models && models->isVisible() && go && hint);
    QCOMPARE(models->count(), 3);
    QVERIFY(!window.findChild<QSpinBox*>("modelIndex")->isVisible());
    models->setCurrentIndex(2);
    QVERIFY(!go->isEnabled() && hint->text().contains("ModelCount=4"));
    models->setCurrentIndex(0);
    QVERIFY(!go->isEnabled() && hint->text().contains("Other.rmp"));
    models->setCurrentIndex(1);
    QCOMPARE(models->currentText(), QString("Instruments"));
    QVERIFY(go->isEnabled());
    go->click();
    QTRY_VERIFY(hint->text().contains("Ждём"));
    go->click();
    QVERIFY(models->isEnabled());
    go->click();
    QTRY_VERIFY(hint->text().contains("Ждём"));
    const auto mapping = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE,
        0, 4 * sizeof(TCommonModel), name.toStdWString().c_str());
    QVERIFY(mapping);
    auto* memory = static_cast<TCommonModel*>(MapViewOfFile(mapping, FILE_MAP_WRITE, 0, 0, 0));
    const auto cleanup = qScopeGuard([&] { UnmapViewOfFile(memory); CloseHandle(mapping); });
    QVERIFY(memory);
    auto& h = memory[3].ModelHeader;
    h.ReadOnly = 1;
    QTRY_COMPARE(frame.link(), ReadRanet::Link::WaitingReadOnly);
    QVERIFY(frame.hasSource("Temperature") && !frame.hasSource("tbl_gears"));
    QVERIFY(!frame.hasData() && !frame.writable());
    h.ModelIndex = 3;
    std::strcpy(h.Name, "Other");
    ++h.FrameCount;
    QTRY_COMPARE(frame.link(), ReadRanet::Link::WrongModel);
    std::strcpy(h.Name, "Instruments");
    ++h.FrameCount;
    QTRY_COMPARE(frame.link(), ReadRanet::Link::ReadOnly);
    QVERIFY(frame.hasData());
    h.ReadOnly = 0;
    ++h.FrameCount;
    QTRY_VERIFY(frame.writable());
    QVERIFY(!window.findChild<QToolButton*>("panelWrite")->isEnabled());
    QVERIFY(window.findChild<QLabel*>("panelFeedback")->text().contains("привязок"));
    QCOMPARE(bridge->operatingMode(), ModelDataBridge::OperatingMode::Read);
    button("disconnectPanel")->click();
    QTRY_VERIFY(frame.link() == ReadRanet::Link::Offline && frame.hasSource("tbl_gears"));
    QVERIFY(!frame.hasSource("Temperature"));
    window.findChild<QAction*>("navNetwork")->trigger();
    QCOMPARE(models->currentText(), QString("Instruments"));
    QVERIFY(writeFile(map, "Model index=1\nFloat;Wrong;Test;100;0;32\n"));
    go->click();
    QTRY_VERIFY(hint->text().contains("RaNET.ini"));
    QVERIFY(!frame.hasSource("Wrong") && frame.hasSource("tbl_gears"));
    QCOMPARE(h.WriteSize, 0u);
}

void BindingsTest::operatorMustRearmAfterLostHeartbeat()
{
    IsolatedSettings isolated;
    QVERIFY(isolated.valid());
    SceneFrame memory;
    QVERIFY(memory.bytes);
    auto& h = reinterpret_cast<TCommonModel*>(memory.bytes)[MODEL_INDEX_KAB].ModelHeader;
    h.ModelIndex = MODEL_INDEX_KAB;
    std::strcpy(h.Name, "ModelKab");
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const auto ini = dir.filePath("RaNET.ini");
    QVERIFY(writeFile(ini, "[Identification]\nCommonMemoryName=" + memory.name.toLatin1()
        + "\n[Models]\nModelCount=9\nModel8=ModelKab\n"));
    QVERIFY(QFile::copy(":/debug/import/ModelKab.rmp", dir.filePath("ModelKab.rmp")));
    QSettings("CabinaTools","Shared").setValue("componentLibraryPath", QStringLiteral(TEST_WORKSPACE_ROOT "/ComponentLibrary"));
    QSettings settings("qt_cab", "CabinaViewer");
    settings.setValue("session/rmpPaths", QStringList{":/debug/import/ModelKab.rmp"});
    settings.setValue("ranet/commonMemoryName", memory.name);
    settings.setValue("ranet/iniPath", ini);
    MainWindow window;
    window.show();
    QVERIFY(window.loadScene(QStringLiteral(TEST_WORKSPACE_ROOT "/confJson/Su27.json")));
    auto* bridge = window.findChild<ModelDataBridge*>();
    auto* view = window.findChild<SimplifiedCabView*>();
    const auto button = [&](const char* id) { return window.findChild<QPushButton*>(id); };
    const auto& frame = bridge->latestSnapshot();
    QTRY_VERIFY(frame.hasSource("tbl_gears"));
    window.resize(1024, 710);
    const auto capture = [&](const QString& name) {
        if (const auto dir = qEnvironmentVariable("PANEL_TEST_OUTPUT"); !dir.isEmpty()) {
            QTest::qWait(100);
            QVERIFY(window.grab().save(dir + "/" + name + ".png"));
        }
    };
    window.findChild<QAction*>("navNetwork")->trigger();
    auto* read = window.findChild<QToolButton*>("panelRead");
    auto* write = window.findChild<QToolButton*>("panelWrite");
    QVERIFY(read && write && !read->isVisible() && !write->isVisible());
    auto* stand = button("sourceStand");
    QVERIFY(stand && stand->isEnabled());
    QTest::mouseClick(stand, Qt::LeftButton);
    QVERIFY(stand->isChecked());
    auto* manual = window.findChild<QCheckBox*>("manualStand");
    QVERIFY(manual);
    manual->setChecked(true);
    QVERIFY(!read->isChecked() && !write->isEnabled());
    QVERIFY(!window.findChild<QCheckBox*>("separateModel")->isVisible());
    QVERIFY(window.findChild<QLabel*>("connectionHint")->text().contains("Запись"));
    QCOMPARE(button("ranetConnection")->text(), QString("Подключить стенд"));
    capture("connection-stand");
    QTest::mouseClick(button("sourceTest"), Qt::LeftButton);
    QVERIFY(!write->isEnabled() && !write->isChecked());
    QVERIFY(!window.findChild<QLineEdit*>("ranetMemoryName")->isVisible());
    capture("connection-test");
    QTest::mouseClick(stand, Qt::LeftButton);
    QVERIFY(!read->isChecked() && !write->isEnabled());
    // This exercises the ordinary consumer, but only on a fresh, test-owned mapping.
    auto* name = window.findChild<QLineEdit*>("ranetMemoryName");
    QVERIFY(name && name->isEnabled());
    QCOMPARE(name->text(), memory.name);
    name->clear();
    QVERIFY(!button("ranetConnection")->isEnabled());
    QVERIFY(window.findChild<QLabel*>("connectionHint")->text().contains("имя"));
    auto* hint = window.findChild<QLabel*>("connectionHint");
    const auto missing = memory.name + "_missing";
    name->setText(missing);
    QTest::mouseClick(button("ranetConnection"), Qt::LeftButton);
    QTRY_VERIFY(hint->text().contains(missing));
    QVERIFY(hint->text().contains("не найдена"));
    QVERIFY(hint->text().contains("RaNET"));
    QVERIFY(hint->isVisible() && !read->isChecked() && !write->isEnabled());
    capture("connection-failed");
    manual->setChecked(false);
    QCOMPARE(window.findChild<QComboBox*>("ranetModels")->currentText(), QString("ModelKab"));
    QVERIFY(!hint->text().contains(missing));
    QVERIFY(button("ranetConnection")->isEnabled());
    button("ranetConnection")->click();
    QTRY_COMPARE(frame.link(), ReadRanet::Link::Waiting);
    QTRY_VERIFY(window.windowTitle().contains("RaNET"));
    QVERIFY(!window.findChild<QAction*>("modeWrite")->isEnabled());
    QVERIFY(!window.findChild<QAction*>("interruptTestFrames")->isVisible());
    ++h.FrameCount;
    QTRY_VERIFY(frame.writable());
    using Mode = ModelDataBridge::OperatingMode;
    const auto confirm = [&](QMessageBox::StandardButton answer) {
        bool seen = false;
        QTimer timer;
        connect(&timer, &QTimer::timeout, &window, [&] {
            if (auto* message = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
                seen = message->windowTitle().contains("RaNET") && message->text().contains(memory.name)
                    && message->defaultButton() == message->button(QMessageBox::Cancel);
                message->button(answer)->click();
            }
        });
        timer.start(10);
        QTest::mouseClick(window.findChild<QToolButton*>("panelWrite"), Qt::LeftButton);
        return seen;
    };
    auto* panelRead = window.findChild<QToolButton*>("panelRead");
    auto* panelWrite = window.findChild<QToolButton*>("panelWrite");
    QVERIFY(panelRead && panelRead->isVisible() && panelRead->isChecked());
    QVERIFY(panelWrite && panelWrite->isVisible() && panelWrite->isEnabled());
    QVERIFY(confirm(QMessageBox::Cancel));
    QCOMPARE(bridge->operatingMode(), Mode::Read);
    QVERIFY(confirm(QMessageBox::Yes));
    QCOMPARE(bridge->operatingMode(), Mode::Write);
    QVERIFY(panelWrite->isChecked() && !panelRead->isChecked());
    capture("stand-write");
    const auto session = frame.session();
    QTest::mouseClick(panelRead, Qt::LeftButton);
    QCOMPARE(bridge->operatingMode(), Mode::Read);
    QVERIFY(panelRead->isChecked() && !panelWrite->isChecked());
    QCOMPARE(frame.session(), session);
    ++h.FrameCount;
    QVERIFY(confirm(QMessageBox::Yes));
    ++h.FrameCount;
    QTRY_COMPARE_WITH_TIMEOUT(frame.link(), ReadRanet::Link::Stale, 3500);
    QVERIFY(!window.findChild<QAction*>("modeWrite")->isEnabled());
    QCOMPARE(bridge->operatingMode(), Mode::Read);
    ++h.FrameCount;
    QTRY_VERIFY(frame.writable());
    QCOMPARE(bridge->operatingMode(), Mode::Read);
    emit view->userPropertyChanged("Su30LandingGear_1", "value", 1);
    QTest::qWait(100);
    QCOMPARE(h.WriteSize, 0u);
    QVERIFY(confirm(QMessageBox::Yes));
    emit view->userPropertyChanged("Su30LandingGear_1", "value", 1);
    QTRY_VERIFY(h.WriteSize > 0);
    h.ReadOnly = 1;
    ++h.FrameCount;
    QTRY_COMPARE(frame.link(), ReadRanet::Link::ReadOnly);
    QCOMPARE(bridge->operatingMode(), Mode::Read);
}

void BindingsTest::startScreenAndRecentCabins()
{
    IsolatedSettings isolated;
    DismissSceneErrors errors;
    QTemporaryDir dir;
    QVERIFY(isolated.valid() && dir.isValid());
    const QString library = QStringLiteral(TEST_WORKSPACE_ROOT "/ComponentLibrary");
    const QString demo = QStringLiteral(TEST_WORKSPACE_ROOT "/confJson/Su27.json");
    QSettings("CabinaTools","Shared").setValue("componentLibraryPath", library);
    QVERIFY(QDir().mkdir(dir.filePath("scene")));
    const auto scene = dir.filePath("scene/Кабина.1.json");
    const auto localMap = dir.filePath("scene/Кабина.1.rmp");
    QVERIFY(QFile::copy(demo, scene));
    copySceneDrawing(dir, demo, scene);
    QVERIFY(QFile::copy(QStringLiteral(TEST_WORKSPACE_ROOT "/confJson/Su27.bindings.json"),
                        dir.filePath("scene/Кабина.1.bindings.json")));
    QVERIFY(QFile::copy(QStringLiteral(TEST_MODEL_KAB), localMap));
    const auto plain = dir.filePath("local/Другая.json");
    const auto nearby = dir.filePath("local/ComponentLibrary");
    QVERIFY(QDir().mkpath(nearby + "/elements"));
    QVERIFY(QDir().mkpath(nearby + "/common_qml"));
    QVERIFY(writeFixtureComponent(dir));
    QVERIFY(QFile::rename(dir.filePath("Fixture.qml"), nearby + "/Fixture.qml"));
    QVERIFY(writeSceneFixture(dir, "local/Другая.json", 1));
    QSettings prefs("qt_cab", "CabinaViewer");
    prefs.setValue("session/recentScenes", QStringList{scene, plain, dir.filePath("gone.json")});
    prefs.sync();
    {
        MainWindow window;
        window.resize(1024, 710);
        window.show();
        const auto button = [&](const char* name) { return window.findChild<QPushButton*>(name); };
        auto* bridge = window.findChild<ModelDataBridge*>();
        auto* view = window.findChild<SimplifiedCabView*>();
        QVERIFY(bridge && view && button("openCabin") && button("demoCabin") && button("recentCabin0"));
        QVERIFY(button("openCabin")->isVisible() && button("demoCabin")->isEnabled());
        QVERIFY(button("sectionsButton")->isVisible() && !button("cabinMode")->isVisible());
        QVERIFY(button("recentCabin0")->text().contains("Кабина.1"));
        QVERIFY(!button("recentCabin0")->text().contains(QDir::toNativeSeparators(dir.path()), Qt::CaseInsensitive));
        QVERIFY(button("recentCabin1")->isVisible() && !button("recentCabin2")->isVisible());
        const auto out = qEnvironmentVariable("PANEL_TEST_OUTPUT");
        QTest::qWait(150);
        if (!out.isEmpty()) QVERIFY(window.grab().save(out + "/welcome.png"));
        QTest::mouseClick(button("demoCabin"), Qt::LeftButton);
        const auto& frame = bridge->latestSnapshot();
        QTRY_VERIFY(frame.hasSource("tbl_gears"));
        QCOMPARE(QFileInfo(view->scenePath()), QFileInfo(demo));
        window.findChild<QAction*>("language_en")->trigger();
        QCOMPARE(view->findChild<QQuickWidget*>()->engine()->uiLanguage(), QString("en"));
        QCOMPARE(bridge->operatingMode(), ModelDataBridge::OperatingMode::Simulation);
        QVERIFY(!frame.hasData());
        QVERIFY(window.findChild<QAction*>("cabins")->isVisible());
        button("stepSimulation")->click();
        QCOMPARE(bridge->simulationMs(), 1000);
        button("pauseSimulation")->click();
        QVERIFY(!bridge->simulationPaused());
        window.findChild<QAction*>("cabins")->trigger();
        QVERIFY(button("recentCabin1")->text().contains("Кабина.1"));
        button("recentCabin1")->click();
        QTRY_VERIFY(frame.loadedRmpFileNames().contains(QFileInfo(localMap).fileName()));
        QCOMPARE(bridge->simulationMs(), 0);
        QVERIFY(bridge->simulationPaused());
        QVERIFY(button("pauseSimulation")->text().contains("Start"));
        QCOMPARE(QFileInfo(view->scenePath()), QFileInfo(scene));
        QCOMPARE(bridge->bindingsForView(view)->bindings().size(), 82);
        window.findChild<QAction*>("cabins")->trigger();
        button("recentCabin2")->click();
        QCOMPARE(QFileInfo(view->scenePath()), QFileInfo(plain));
        QCOMPARE(QFileInfo(view->componentLibraryPath()), QFileInfo(nearby));
        QVERIFY(view->objectById("lamp"));
        QTRY_COMPARE(frame.sourceCount(), 0);
        QVERIFY(bridge->bindingsForView(view)->bindings().isEmpty());
        QVERIFY(!frame.hasData());
        QTRY_VERIFY(window.findChild<QAction*>("cabins")->isEnabled());
        window.findChild<QAction*>("cabins")->trigger();
        button("recentCabin1")->click();
        QTRY_VERIFY(frame.hasSource("tbl_gears"));
        QCOMPARE(QFileInfo(view->componentLibraryPath()), QFileInfo(library));
        QCOMPARE(QFileInfo(view->scenePath()), QFileInfo(scene));
        QCOMPARE(window.width(), 1024);
        QVERIFY(window.close());
    }
    MainWindow restored;
    restored.show();
    QVERIFY(restored.findChild<QAction*>("language_en")->isChecked());
    QCOMPARE(restored.findChild<QPushButton*>("sectionsButton")->text(), "Sections");
    auto* bridge = restored.findChild<ModelDataBridge*>();
    QTRY_VERIFY(bridge->latestSnapshot().hasSource("tbl_gears"));
    QVERIFY(!bridge->latestSnapshot().hasData());
    auto* recent = restored.findChild<QPushButton*>("recentCabin0");
    restored.findChild<QAction*>("cabins")->trigger();
    QVERIFY(recent->isVisible() && recent->text().contains("Кабина.1"));
    restored.findChild<QPushButton*>("recentCabin1")->click();
    QTRY_COMPARE(bridge->latestSnapshot().sourceCount(), 0);
    restored.findChild<QAction*>("openPanel")->trigger();
    QCOMPARE(bridge->cabViewsForUi().size(), 2);
    auto* restoredPanel = bridge->cabViewByName("External View 1");
    QVERIFY(restoredPanel && qobject_cast<SceneWindow*>(restoredPanel->window()));
    QVERIFY(restored.close());
    // A detached cabin is still the restored project. Keep its own library on return.
    MainWindow detached;
    detached.show();
    auto* back = detached.findChild<QPushButton*>("returnPanel");
    QVERIFY2(errors.messages.isEmpty(), qPrintable(errors.messages.join('\n')));
    QVERIFY(back && back->isVisible());
    back->click();
    auto* main = detached.findChild<ModelDataBridge*>()->cabViewByName("Main View");
    QVERIFY(main && main->objectById("lamp"));
    QCOMPARE(QFileInfo(main->componentLibraryPath()), QFileInfo(nearby));
    QVERIFY2(errors.messages.isEmpty(), qPrintable(errors.messages.join('\n')));
    QCOMPARE(QSettings("CabinaTools","Shared").value("componentLibraryPath").toString(), library);
}

void BindingsTest::connectionAndDiagnostics()
{
    IsolatedSettings isolated;
    QVERIFY(isolated.valid());
    using Mode = ModelDataBridge::OperatingMode;
    MainWindow window(nullptr, {{}, QStringLiteral(TEST_WORKSPACE_ROOT "/ComponentLibrary"),
                                QStringLiteral(TEST_MODEL_KAB)});
    window.resize(1024, 710);
    window.show();
    const auto button = [&](const char* name) { return window.findChild<QPushButton*>(name); };
    const auto capture = [&](const QString& name) {
        const auto dir = qEnvironmentVariable("PANEL_TEST_OUTPUT");
        QTest::qWait(120);
        if (!dir.isEmpty()) QVERIFY(window.grab().save(dir + "/" + name + ".png"));
    };
    auto* bridge = window.findChild<ModelDataBridge*>();
    auto* index = window.findChild<QSpinBox*>("modelIndex");
    auto* hint = window.findChild<QLabel*>("connectionHint");
    QVERIFY(bridge && index && hint);
    QTRY_VERIFY(bridge->latestSnapshot().hasSource("tbl_gears"));
    window.findChild<QAction*>("navNetwork")->trigger();
    auto* test = button("sourceTest");
    auto* stand = button("sourceStand");
    auto* demo = window.findChild<QAction*>("modeSimulation");
    auto* go = button("ranetConnection");
    QVERIFY(test && stand && demo && go);
    QVERIFY(test->isChecked() && test->isVisible() && !stand->isEnabled());
    QVERIFY(go->isEnabled() && !bridge->latestSnapshot().hasData());
    QVERIFY(!window.findChild<QToolButton*>("connectionRead"));
    QVERIFY(!window.findChild<QToolButton*>("connectionWrite"));
    auto* read = window.findChild<QToolButton*>("panelRead");
    auto* write = window.findChild<QToolButton*>("panelWrite");
    QVERIFY(read && write && !read->isVisible() && !write->isVisible());
    QVERIFY(!button("cabinMode")->isVisible());
    QVERIFY(!write->isEnabled() && !write->isChecked());
    QCOMPARE(go->text(), QString("Запустить модель"));
    capture("sources");
    QCOMPARE(bridge->operatingMode(), Mode::Simulation);
    QVERIFY(!bridge->latestSnapshot().hasData());
    QTest::mouseClick(button("connectionPanel"), Qt::LeftButton);
    QCOMPARE(bridge->operatingMode(), Mode::Simulation);
    QVERIFY(window.findChild<QAction*>("modeSimulation")->isChecked() && !go->isVisible());
    window.findChild<QAction*>("navNetwork")->trigger();
    index->setValue(15);
    QVERIFY(!go->isEnabled() && hint->text().contains("8"));
    capture("source-issue");
    index->setValue(8);
    QVERIFY(go->isEnabled() && test->isChecked());
    go->click();
    QTRY_VERIFY(bridge->latestSnapshot().simulated() && bridge->latestSnapshot().writable());
    QVERIFY(!test->isEnabled() && !stand->isEnabled());
    QCOMPARE(bridge->operatingMode(), Mode::Read);
    QVERIFY(read->isVisible() && read->isChecked() && write->isVisible());
    QTest::mouseClick(write, Qt::LeftButton);
    QTRY_COMPARE(bridge->operatingMode(), Mode::Write);
    QVERIFY(write->isChecked());
    auto* files = window.findChild<QAbstractButton*>("projectFiles");
    const auto session = bridge->latestSnapshot().session();
    QVERIFY(!button("chooseBindings")->isEnabled());
    QTest::mouseClick(files, Qt::LeftButton);
    QVERIFY(write->isVisible() && write->isChecked() && !button("chooseMaps")->isVisible());
    QTest::mouseClick(files, Qt::LeftButton);
    QCOMPARE(bridge->latestSnapshot().session(), session);
    QCOMPARE(bridge->operatingMode(), Mode::Write);
    capture("project-connected");
    window.findChild<QAction*>("navNetwork")->trigger();
    QTRY_COMPARE(bridge->operatingMode(), Mode::Read);
    QTRY_VERIFY(button("connectionPanel")->isEnabled());
    QTest::mouseClick(button("connectionPanel"), Qt::LeftButton);
    QTRY_VERIFY(read->isVisible() && read->isChecked() && write->isEnabled());
    QVERIFY(button("chooseBindings")->isEnabled() && !button("chooseMaps")->isEnabled());
    QVERIFY(!write->isChecked());
    window.findChild<QAction*>("navNetwork")->trigger();
    QVERIFY(!read->isVisible() && !write->isVisible() && go->isVisible());
    QCOMPARE(go->text(), QString("Отключить"));
    capture("connection-active");
    QTest::mouseClick(button("connectionPanel"), Qt::LeftButton);
    QVERIFY(button("cabinMode")->isVisible() && bridge->latestSnapshot().writable());
    auto* diagnostics = window.findChild<QAction*>("navInspector");
    QVERIFY(diagnostics->text().contains("Диагностика"));
    diagnostics->trigger();
    QVERIFY(button("inspectOverview") && button("inspectOverview")->isChecked());
    QVERIFY(button("overviewCheck")->isVisible() && !button("overviewCheck")->isEnabled());
    capture("overview-connected");
    button("inspectSignals")->click();
    auto* checks = button("navSelfCheck");
    QVERIFY(checks->isVisible() && button("inspectCommands")->isVisible() && button("inspectAudit")->isVisible());
    button("inspectAudit")->click();
    auto* audit = window.findChild<PanelInspectorModel*>();
    QVERIFY(audit->audit());
    using Model = PanelInspectorModel;
    auto* banner = window.findChild<QFrame*>("auditBanner");
    auto* title = window.findChild<QLabel*>("auditTitle");
    auto* filters = window.findChild<QButtonGroup*>("inspectFilters");
    auto* table = window.findChild<QTableView*>("signalTable");
    QVERIFY(banner && banner->isVisible() && title);
    QCOMPARE(banner->property("tone").toString(), "ok");
    for (int col = 0; col < Model::ColumnCount; ++col)
        QCOMPARE(!table->isColumnHidden(col), col == Model::Component || col == Model::Signal
                 || col == Model::Address || col == Model::Access);
    for (int i = 0; i < Model::FilterCount; ++i)
        QCOMPARE(filters->button(i)->isVisible(), i != Model::Linked && i != Model::Temporary);
    for (const auto* language : {"language_en", "language_ru"}) {
        window.findChild<QAction*>(language)->trigger();
        const bool english = window.findChild<QAction*>("language_en")->isChecked();
        QCOMPARE(button("inspectAudit")->text(), english ? "RaNET audit" : "Аудит RaNET");
        QCOMPARE(audit->headerData(PanelInspectorModel::Component, Qt::Horizontal, Qt::DisplayRole).toString(),
                 english ? "Instrument" : "Прибор");
        QVERIFY(title->text().contains("82") && title->text().contains(english ? "No errors" : "Ошибок нет"));
        QVERIFY(filters->button(Model::TestWrite)->text().contains(english ? "Test writes only" : "Запись только в тесте"));
        if (english)
            capture("audit-en");
        for (int column : {PanelInspectorModel::Signal, PanelInspectorModel::Access})
            QVERIFY(audit->headerData(column, Qt::Horizontal, Qt::DisplayRole).toString().contains("RaNET"));
    }
    capture("audit");
    auto* details = window.findChild<QLabel*>("signalMetadata");
    QVERIFY(details->isVisible() && details->text().contains("139.7") && details->text().contains("0 →"));
    QVERIFY(window.findChild<QLabel*>("signalAdvice")->text().contains("ModelKab"));
    auto* preview = window.findChild<QLabel*>("signalPreview");
    QTRY_VERIFY(!preview->pixmap().isNull());
    QVERIFY(preview->geometry().bottom() < window.findChild<QLabel*>("signalSource")->y());
    filters->button(Model::Errors)->click();
    QCOMPARE(audit->rowCount(), 0);
    QVERIFY(!button("inspectEdit")->isVisible());
    filters->button(Model::Unlinked)->click();
    QCOMPARE(audit->rowCount(), 65);
    QCOMPARE(button("inspectEdit")->text(), "Создать привязку");
    QVERIFY(!details->isVisible());
    capture("audit-free");
    filters->button(Model::Writable)->click();
    QCOMPARE(audit->rowCount(), 7);
    filters->button(Model::TestWrite)->click();
    QCOMPARE(audit->rowCount(), 13);
    QVERIFY(window.findChild<QLabel*>("signalAdvice")->text().contains("только чтение"));
    capture("audit-test");
    button("inspectSignals")->click();
    QCOMPARE(filters->checkedId(), int(Model::All));
    QVERIFY(!banner->isVisible());
    checks->click();
    QVERIFY(!button("runSelfCheck")->isEnabled());
    QVERIFY(!window.findChild<QTableView*>("signalTable")->isVisible());
    button("inspectCommands")->click();
    window.activateWindow();
    QTRY_VERIFY(window.isActiveWindow());
    QTest::keyClick(&window, Qt::Key_F, Qt::ControlModifier);
    QTRY_VERIFY(window.findChild<QLineEdit*>("commandSearch")->hasFocus());
    button("inspectSignals")->click();
    QVERIFY(!window.findChild<PanelInspectorModel*>()->audit());
    window.findChild<QButtonGroup*>("inspectFilters")->button(PanelInspectorModel::Unlinked)->click();
    capture("issues");
    QCOMPARE(window.width(), 1024);
    QVERIFY(button("inspectPanel")->isEnabled());
    button("inspectPanel")->click();
    QVERIFY(window.findChild<QAction*>("navPanel")->isChecked());
    window.findChild<QAction*>("modeSimulation")->trigger();
    QTRY_VERIFY(!bridge->latestSnapshot().hasData());
    diagnostics->trigger();
    checks->click();
    QTRY_VERIFY(button("runSelfCheck")->isEnabled());
    capture("checks");

    window.findChild<QAction*>("language_en")->trigger();
    QCOMPARE(button("runSelfCheck")->text(), "Run test");
    capture("checks-en");
    for (auto tab : {"inspectOverview", "inspectSignals", "inspectCommands"}) {
        button(tab)->click();
        capture(QString(tab) + "-en");
    }
    for (auto page : {"navNetwork", "navPanel"}) {
        window.findChild<QAction*>(page)->trigger();
        capture(QString(page) + "-en");
    }
    QCOMPARE(files->text(), "Project files");
    QVERIFY(window.findChild<QAbstractButton*>("instrumentsHeader")->text().startsWith("Instruments"));
    QCOMPARE(go->text(), "Start model");
    QCOMPARE(button("sectionsButton")->text(), "Sections");
    QCOMPARE(window.width(), 1024);
    // A language change in Constructor is applied when Viewer regains focus.
    CabinaUi::settings().setValue("uiLanguage", "ru");
    qApp->applicationStateChanged(Qt::ApplicationActive);
    QCOMPARE(button("sectionsButton")->text(), "Разделы");
    QCOMPARE(bridge->operatingMode(), Mode::Simulation);
}

void BindingsTest::simpleInterface()
{
    IsolatedSettings isolated;
    QVERIFY(isolated.valid());
    MainWindow window(nullptr, {{}, QStringLiteral(TEST_WORKSPACE_ROOT "/ComponentLibrary"),
                                QStringLiteral(TEST_MODEL_KAB)});
    window.resize(1024, 710);
    window.show();
    const auto button = [&](const char* name) { return window.findChild<QPushButton*>(name); };
    const auto capture = [&](const QString& name) {
        const auto dir = qEnvironmentVariable("PANEL_TEST_OUTPUT");
        if (!dir.isEmpty()) {
            QTest::qWait(150);
            QVERIFY(window.grab().save(dir + "/" + name + ".png"));
        }
    };
    auto* bridge = window.findChild<ModelDataBridge*>();
    auto* view = window.findChild<SimplifiedCabView*>();
    QVERIFY(bridge && view);
    using Mode = ModelDataBridge::OperatingMode;
    QTRY_VERIFY(bridge->latestSnapshot().sourceCount() > 0);
    QCOMPARE(bridge->operatingMode(), Mode::Simulation);
    auto* settings = button("settingsButton");
    QVERIFY(settings && settings->isVisible() && settings->menu());
    QStringList languages;
    for (auto* item : settings->menu()->actions())
        if (!item->text().isEmpty())
            languages << item->text();
    QCOMPARE(languages, QStringList({"Русский", "English"}));
    QVERIFY(!button("navSelfCheck")->isVisible());
    for (auto name : {"navPanel", "navBindings", "navInspector", "navNetwork"})
        QVERIFY2(button("sectionsButton")->menu()->actions().contains(window.findChild<QAction*>(name)), name);
    for (auto name : {"cabinMode", "viewButton", "panelsButton", "pauseSimulation", "stepSimulation"})
        QVERIFY2(button(name) && button(name)->isVisible(), name);
    QCOMPARE(window.findChild<QAction*>("modeWrite")->text(), QString("Запись"));
    QCOMPARE(window.findChild<QAction*>("modeRead")->text(), QString("Чтение"));
    QCOMPARE(window.findChild<QAction*>("modeSimulation")->text(), QString("Имитация"));
    auto* signal = window.findChild<QLabel*>("instrumentSignal");
    auto* status = window.findChild<QLabel*>("state");
    auto* action = window.findChild<QLabel*>("componentAction");
    auto* purpose = window.findChild<QLabel*>("instrumentPurpose");
    QVERIFY(signal && status && action && purpose);
    QVERIFY(window.windowTitle().contains("ИМИТАЦИЯ"));
    QVERIFY(status->text().isEmpty());
    auto* instrumentsHeader = window.findChild<QAbstractButton*>("instrumentsHeader");
    QVERIFY(instrumentsHeader && window.findChild<QLineEdit*>("componentSearch")->isVisible());
    QCOMPARE(window.width(), 1024);
    QVERIFY(bridge->simulationPaused());
    auto* gear = qobject_cast<QQuickItem*>(view->objectById("Su30LandingGear_1"));
    auto* quick = view->findChild<QQuickWidget*>();
    auto* readout = window.findChild<QLabel*>("instrumentReadout");
    QVERIFY(gear && quick && readout);
    const auto clickGear = [&] {
        QTest::mouseClick(quick, Qt::LeftButton, {}, gear->mapToScene(gear->boundingRect().center()).toPoint());
    };
    QSignalSpy writes(view, &SimplifiedCabView::userPropertyChanged);
    QTest::qWait(180);
    clickGear();
    QCOMPARE(writes.count(), 0);
    QTRY_COMPARE(view->highlightedObjectId(), QString("Su30LandingGear_1"));
    QVERIFY(readout->isVisible() && readout->text().contains(view->componentTitle("Su30LandingGear_1")));
    QVERIFY(signal->isVisible() && signal->text().contains("стенда"));
    QVERIFY(purpose->isVisible() && purpose->text().contains("шасси"));
    QVERIFY(action->isVisible() && action->text().contains("Шаг"));
    capture("simple");
    button("stepSimulation")->click();
    capture("simple-step");
    const auto elapsed = bridge->simulationMs();
    QTest::keyClick(&window, Qt::Key_F, Qt::ControlModifier);
    QTRY_VERIFY(window.findChild<QLineEdit*>("componentSearch")->hasFocus());
    QVERIFY(readout->isVisible());
    QTRY_VERIFY(readout->mapTo(&window, QPoint()).y() >= view->mapTo(&window, QPoint(0, view->height())).y());
    const auto* instruments = window.findChild<QTableWidget*>("components");
    QVERIFY(instruments && !instruments->item(0, 0)->toolTip().contains("tbl_gears"));
    capture("simple-list");
    QTest::mouseClick(instrumentsHeader, Qt::LeftButton);
    QVERIFY(!instruments->isVisible() && readout->isVisible());
    QCOMPARE(window.width(), 1024);
    window.findChild<QAction*>("navInspector")->trigger();
    QVERIFY(window.findChild<QAction*>("navInspector")->isChecked());
    QVERIFY(!button("cabinMode")->isVisible());
    window.findChild<QAction*>("navPanel")->trigger();
    QVERIFY(button("cabinMode")->isVisible());
    QTest::qWait(100);
    QCOMPARE(window.width(), 1024);
    QCOMPARE(bridge->simulationMs(), elapsed);
    QCOMPARE(view->highlightedObjectId(), QString("Su30LandingGear_1"));
    QVERIFY(!readout->toolTip().contains("Su30LandingGear_1"));
    window.resize(1390, 880);
    window.findChild<QAction*>("navNetwork")->trigger();
    QVERIFY(button("ranetConnection")->isVisible());
    QVERIFY(window.findChild<QPushButton*>("sourceTest")->isChecked());
    capture("simple-connect");
    QCOMPARE(window.width(), 1390);
    window.findChild<QAction*>("navPanel")->trigger();
    QVERIFY(window.findChild<QAction*>("modeSimulation")->isChecked());
    QCOMPARE(bridge->simulationMs(), elapsed);
    window.findChild<QAction*>("navNetwork")->trigger();
    button("ranetConnection")->click();
    QTRY_VERIFY(bridge->latestSnapshot().simulated() && bridge->latestSnapshot().writable());
    QCOMPARE(bridge->operatingMode(), Mode::Read);
    QVERIFY(window.findChild<QAction*>("interruptTestFrames")->isVisible());
    capture("simple-read");
    QTRY_VERIFY(signal->text().contains("Сигнал получен"));
    QVERIFY(status->text().contains("Тестовая память"));
    QVERIFY(!window.findChild<QAction*>("cabins")->isVisible());
    clickGear();
    QCOMPARE(writes.count(), 0);
    QTRY_VERIFY(window.findChild<QAction*>("modeWrite")->isEnabled());
    window.findChild<QAction*>("modeWrite")->trigger();
    QTRY_COMPARE(bridge->operatingMode(), Mode::Write);
    const auto& frame = bridge->latestSnapshot();
    const bool before = frame.readValue("tbl_gears").toBool();
    clickGear();
    QTRY_COMPARE(writes.count(), 1);
    QTRY_COMPARE(frame.readValue("tbl_gears").toBool(), !before);
    QTRY_COMPARE(view->objectById("WingConfigurationFace_2")->property("leftGearOn").toBool(), !before);
    capture("simple-write");
    QVERIFY(action->isVisible() && !action->text().isEmpty());
    QVERIFY(!action->text().contains("tbl_gears"));
    QVERIFY(signal->text().contains("Сигнал получен"));
    // The clock dial is read-only, but both pushbuttons on that instrument work.
    auto* clock = qobject_cast<QQuickItem*>(view->objectById("Su30Clock_1"));
    QVERIFY(clock);
    QTest::mouseClick(quick, Qt::LeftButton, {}, clock->mapToScene(clock->boundingRect().center()).toPoint());
    QTRY_COMPARE(view->highlightedObjectId(), QString("Su30Clock_1"));
    QCOMPARE(writes.count(), 1);
    auto* property = window.findChild<QComboBox*>("panelProperty");
    QVERIFY(property && property->isVisible());
    QCOMPARE(property->currentData().toString(), QString("timeSeconds"));
    QVERIFY(action->text().contains("секундомер"));
    QVERIFY(signal->text().contains("только чтение"));
    QVERIFY(!purpose->text().contains("60*60"));
    capture("simple-clock");
    property->setCurrentIndex(property->findData("flightButton"));
    property->activated(property->currentIndex());
    QVERIFY(action->text().contains("полёт") && !action->text().contains("секундомер"));
    QCOMPARE(writes.count(), 1);
    property->setCurrentIndex(property->findData("timeSeconds"));
    property->activated(property->currentIndex());
    window.findChild<QAction*>("language_en")->trigger();
    QCOMPARE(bridge->operatingMode(), Mode::Write);
    window.findChild<QAction*>("navBindings")->trigger();
    QTRY_COMPARE(bridge->operatingMode(), Mode::Read);
    capture("bindings-en");
    window.findChild<QAction*>("navPanel")->trigger();
    QVERIFY(window.findChild<QAction*>("interruptTestFrames")->isVisible());
    QTRY_VERIFY(window.findChild<QAction*>("interruptTestFrames")->isEnabled());
    window.findChild<QAction*>("interruptTestFrames")->trigger();
    QTRY_VERIFY(signal->text().contains("No recent data"));
    QVERIFY(!window.findChild<QAction*>("modeWrite")->isEnabled());
    QVERIFY(status->text().contains("connection lost"));
    QTRY_VERIFY(window.findChild<QAction*>("interruptTestFrames")->isEnabled());
    window.findChild<QAction*>("interruptTestFrames")->trigger();
    QTRY_VERIFY(signal->text().contains("Signal received"));
    QCOMPARE(bridge->operatingMode(), Mode::Read);
    auto* disconnect = button("disconnectPanel");
    QVERIFY(disconnect && disconnect->isVisible());
    QTRY_VERIFY(disconnect->isEnabled());
    disconnect->click();
    QTRY_VERIFY(!bridge->latestSnapshot().hasData() && window.findChild<QAction*>("modeSimulation")->isEnabled());
    window.findChild<QAction*>("modeSimulation")->trigger();
    QCOMPARE(bridge->operatingMode(), Mode::Simulation);
    capture("simple-running");
    QCOMPARE(window.width(), 1390);
}

void BindingsTest::operatorModes()
{
    IsolatedSettings isolated;
    QVERIFY(isolated.valid());
    QSettings("CabinaTools", "Shared")
        .setValue("componentLibraryPath", QStringLiteral(TEST_WORKSPACE_ROOT "/ComponentLibrary"));
    MainWindow window(nullptr, {{}, {}, QStringLiteral(TEST_MODEL_KAB)});
    window.show();
    auto* mode = window.findChild<QPushButton*>("cabinMode");
    auto* view = window.findChild<QPushButton*>("viewButton");
    auto* bridge = window.findChild<ModelDataBridge*>();
    auto* board = window.findChild<SimplifiedCabView*>();
    auto* play = window.findChild<QPushButton*>("pauseSimulation");
    auto* step = window.findChild<QPushButton*>("stepSimulation");
    QVERIFY(mode && mode->menu() && view && view->menu() && bridge && board && play && step);
    window.resize(1024, 710);
    const auto select = [&](QPushButton* button, const char* name) {
        auto* menu = button->menu();
        auto* action = window.findChild<QAction*>(name);
        QVERIFY(action && menu->actions().contains(action) && action->isEnabled());
        menu->popup(button->mapToGlobal(QPoint(0, button->height())));
        QTRY_VERIFY(menu->isVisible());
        if (const auto dir = qEnvironmentVariable("PANEL_TEST_OUTPUT"); !dir.isEmpty())
            QVERIFY(menu->grab().save(dir + "/" + menu->objectName() + ".png"));
        QTest::mouseClick(menu, Qt::LeftButton, {}, menu->actionGeometry(action).center());
        QTRY_VERIFY(!menu->isVisible());
    };
    auto* sections = window.findChild<QPushButton*>("sectionsButton");
    auto* settings = window.findChild<QPushButton*>("settingsButton");
    auto* header = window.findChild<QFrame*>("header");
    QVERIFY(header && settings && settings->menu() && sections && sections->menu());
    QTRY_VERIFY(bridge->latestSnapshot().sourceCount() > 0);
    QTest::qWait(100);
    QCOMPARE(window.width(), 1024);
    for (auto* b : {sections, view, mode, play, step, settings}) {
        QVERIFY(b->isVisible() && header->isAncestorOf(b));
        QVERIFY(b->mapTo(&window, QPoint()).x() + b->width() <= window.width());
        QCOMPARE(b->mapTo(header, b->rect().center()).y(), mode->mapTo(header, mode->rect().center()).y());
    }
    auto* engine = board->findChild<QQuickWidget*>()->engine();
    auto* clock = board->objectById("Su30Clock_1");
    QVERIFY(clock);
    QQuickItem* legend = nullptr;
    for (auto* item : clock->findChildren<QQuickItem*>())
        if (item->property("legendKey").toString() == "su27.clock.time")
            legend = item;
    QVERIFY(legend && legend->isVisible());
    board->focusObject("Su30Clock_1");
    const auto checkLanguage = [&](const QString& code, const QString& text) {
        QCOMPARE(engine->uiLanguage(), code);
        QCOMPARE(sections->text(), code == "en" ? "Sections" : "Разделы");
        QCOMPARE(window.findChild<QAction*>("navInspector")->text().section(" · ", 0, 0),
                 code == "en" ? "Diagnostics" : "Диагностика");
        QTRY_COMPARE(legend->property("text").toString(), text);
        if (const auto dir = qEnvironmentVariable("PANEL_TEST_OUTPUT"); !dir.isEmpty()) {
            QTest::qWait(100);
            QVERIFY(window.grab().save(dir + "/clock-" + code + ".png"));
        }
    };
    checkLanguage("ru", "ВРЕМЯ");
    select(settings, "language_en");
    checkLanguage("en", "TIME");
    QCOMPARE(board->componentTitle("Su30LandingGear_1"), "Landing gear");
    QVERIFY(window.windowTitle().contains("SIMULATION"));
    window.findChild<QAction*>("openScenario")->trigger();
    auto* editor = window.findChild<QDialog*>("scenarioEditor");
    QTRY_VERIFY(editor->isVisible());
    QCOMPARE(editor->windowTitle(), "Simulation scenarios");
    QCOMPARE(editor->findChild<QPushButton*>("newScenario")->text(), "New");
    if (const auto dir = qEnvironmentVariable("PANEL_TEST_OUTPUT"); !dir.isEmpty())
        QVERIFY(editor->grab().save(dir + "/scenario-en.png"));
    editor->findChild<QPushButton*>("scenarioBack")->click();
    QTRY_VERIFY(!editor->isVisible());
    QVERIFY(play->isVisible() && window.findChild<QAbstractButton*>("instrumentsHeader")->isChecked());
    select(settings, "language_ru");
    checkLanguage("ru", "ВРЕМЯ");
    board->fitPanel();
    for (auto name : {"navBindings", "navInspector", "navPanel"}) {
        select(sections, name);
        QVERIFY(window.findChild<QAction*>(name)->isChecked());
        QCOMPARE(mode->isVisible(), QByteArray(name) == "navPanel");
    }
    const auto choices = mode->menu()->actions();
    QCOMPARE(std::count_if(choices.cbegin(), choices.cend(),
        [](QAction* a) { return a->isVisible() && !a->isSeparator(); }), 2);
    QVERIFY(choices.contains(window.findChild<QAction*>("modeSimulation")));
    QVERIFY(choices.contains(window.findChild<QAction*>("navNetwork")));
    for (auto name : {"modeRead", "modeWrite"}) {
        auto* action = window.findChild<QAction*>(name);
        QVERIFY2(action && !choices.contains(action) && !action->isEnabled(), name);
    }
    for (auto name : {"fitPanel", "fullScreen", "zoomIn", "zoomOut"}) {
        auto* action = window.findChild<QAction*>(name);
        QVERIFY2(action && view->menu()->actions().contains(action) && !action->shortcut().isEmpty(), name);
    }
    QVERIFY(bridge->simulationPaused());
    QCOMPARE(mode->text(), QString("Имитация"));
    QVERIFY(play->text().contains("Запустить"));
    QTest::qWait(160);
    QCOMPARE(bridge->simulationMs(), 0);
    step->click();
    QCOMPARE(bridge->simulationMs(), 1000);
    QVERIFY(bridge->simulationPaused());
    play->click();
    QTRY_VERIFY(bridge->simulationMs() > 1000);
    play->click();
    QVERIFY(bridge->simulationPaused());
    const auto elapsed = bridge->simulationMs();
    QTest::qWait(120);
    QCOMPARE(bridge->simulationMs(), elapsed);
    QCOMPARE(board->zoomPercent(), 100);
    select(view, "zoomIn");
    QVERIFY(board->zoomPercent() > 100);
    window.activateWindow();
    QTRY_VERIFY(window.isActiveWindow());
    QTest::keyClick(&window, Qt::Key_Minus, Qt::ControlModifier);
    QCOMPARE(board->zoomPercent(), 100);
    QTest::keyClick(&window, Qt::Key_Equal, Qt::ControlModifier);
    QVERIFY(board->zoomPercent() > 100);
    QTest::keyClick(&window, Qt::Key_0, Qt::ControlModifier);
    QCOMPARE(board->zoomPercent(), 100);
    QTest::keyClick(&window, Qt::Key_F11);
    QTRY_VERIFY(window.isFullScreen());
    QTest::keyClick(&window, Qt::Key_F11);
    QTRY_VERIFY(!window.isFullScreen());
    select(mode, "navNetwork");
    QVERIFY(!mode->isVisible() && !play->isVisible() && !step->isVisible());
    auto* back = window.findChild<QPushButton*>("connectionPanel");
    QVERIFY(back && back->isVisible());
    QTest::mouseClick(back, Qt::LeftButton);
    QVERIFY(mode->isVisible() && bridge->simulationPaused());
    QCOMPARE(bridge->simulationMs(), elapsed);
    select(mode, "modeSimulation");
    QCOMPARE(mode->text(), QString("Имитация"));
    QVERIFY(play->isVisible() && step->isVisible() && bridge->simulationPaused());
}

void BindingsTest::scenarioEditorAndFiles()
{
    IsolatedSettings isolated;
    QVERIFY(isolated.valid());
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString scene = QStringLiteral(TEST_WORKSPACE_ROOT "/confJson/Su27.json");
    MainWindow window(nullptr, { scene, QStringLiteral(TEST_WORKSPACE_ROOT "/ComponentLibrary"), {} });
    window.show();
    const auto button = [&](const char* name) { return window.findChild<QPushButton*>(name); };
    auto* scenario = window.findChild<PanelScenario*>();
    auto* bridge = window.findChild<ModelDataBridge*>();
    auto* view = window.findChild<SimplifiedCabView*>();
    QVERIFY(bridge && view && scenario);
    button("pauseSimulation")->click();
    QVERIFY(!bridge->simulationPaused());
    window.findChild<QAction*>("openScenario")->trigger();
    auto* editor = window.findChild<QDialog*>("scenarioEditor");
    auto* table = window.findChild<QTableWidget*>("scenarioSteps");
    auto* objects = window.findChild<QComboBox*>("scenarioObject");
    auto* channels = window.findChild<QComboBox*>("scenarioChannel");
    auto* positions = window.findChild<QComboBox*>("scenarioPosition");
    auto* number = window.findChild<QDoubleSpinBox*>("scenarioNumber");
    auto* delay = window.findChild<QSpinBox*>("scenarioDelay");
    QVERIFY(editor && table && objects && channels && positions && number && delay);
    QVERIFY(!button("playScenario")->isEnabled());
    int total = 0;
    for (int i = 0; i < objects->count(); ++i) {
        objects->setCurrentIndex(i);
        total += channels->count();
    }
    QCOMPARE(total, view->channels().dynamic().size());
    const QString id = "FaultAnnunciator_14", key = "m_value";
    objects->setCurrentIndex(objects->findData(id));
    channels->setCurrentIndex(channels->findData(key));
    QCOMPARE(positions->count(), 2);
    positions->setCurrentIndex(1);
    delay->setValue(0);
    button("scenarioAdd")->click();
    QCOMPARE(table->rowCount(), 1);
    QCOMPARE(scenario->steps().first().id, id);
    QCOMPARE(scenario->steps().first().key, key);
    QVERIFY(scenario->steps().first().value.toBool());
    QVERIFY(scenario->dirty());
    const auto& catalog = view->channels().dynamic();
    auto dial = std::find_if(catalog.begin(), catalog.end(), [](const auto& ch){ return ch.positions.isEmpty(); });
    QVERIFY(dial != catalog.end());
    objects->setCurrentIndex(objects->findData(dial->id));
    channels->setCurrentIndex(channels->findData(dial->key));
    QVERIFY(number->isVisible());
    number->setValue(dial->maximum);
    delay->setValue(2500);
    button("scenarioAdd")->click();
    QCOMPARE(table->rowCount(), 2);
    button("scenarioUp")->click();
    QCOMPARE(scenario->steps().first().id, dial->id);
    button("scenarioDown")->click();
    button("scenarioAdd")->click();
    button("scenarioRemove")->click();
    QCOMPARE(table->rowCount(), 2);
    delay->setValue(3000);
    button("scenarioUpdate")->click();
    QCOMPARE(scenario->steps().last().delayMs, 3000);
    QTest::qWait(100);
    const auto out = qEnvironmentVariable("PANEL_TEST_OUTPUT");
    if (!out.isEmpty())
        QVERIFY(editor->grab().save(out + "/scenario-scale.png"));
    const QString good = dir.filePath("two.scenario.json");
    QVERIFY(!scenario->save(dir.filePath("scene.json")).isEmpty());
    QCOMPARE(scenario->save(good), QString());
    QVERIFY(!scenario->dirty());
    auto json = QJsonDocument::fromJson(readFile(good)).object();
    const auto steps = json["steps"].toArray();
    QCOMPARE(steps.size(), 2);
    scenario->reset();
    QCOMPARE(scenario->load(good), QString());
    QCOMPARE(scenario->steps().size(), 2);
    QCOMPARE(scenario->steps().last().value.toDouble(), dial->maximum);
    const auto bad = dir.filePath("bad.scenario.json");
    for (const auto& invalid : QList<QPair<QString, QJsonValue>>{
             {"delayMs", -1}, {"delayMs", 0.5}, {"delayMs", PanelScenario::MaxDelay + 1},
             {"id", "missing"}, {"key", "runtimeMode"}, {"value", dial->maximum + 1}, {"value", "1"}}) {
        auto wrong = steps.last().toObject();
        wrong[invalid.first] = invalid.second;
        json["steps"] = QJsonArray{steps.first(), wrong};
        QVERIFY(writeFile(bad, QJsonDocument(json).toJson()));
        QVERIFY(!scenario->load(bad).isEmpty());
        QCOMPARE(scenario->path(), good);
        QCOMPARE(scenario->steps().last().value.toDouble(), dial->maximum);
    }
    QVERIFY(writeFile(bad, "{"));
    QVERIFY(!scenario->load(bad).isEmpty());
    QVERIFY(!scenario->setStep(0, {id, key, 55, 10}).isEmpty());
    QVERIFY(!scenario->dirty());
    button("playScenario")->click();
    QTRY_COMPARE(scenario->played(), 1);
    QVERIFY(view->objectById(id)->property(key.toUtf8()).toBool());
    button("pauseScenario")->click();
    button("stepScenario")->click();
    QCOMPARE(scenario->state(), PanelScenario::Finished);
    QCOMPARE(view->objectById(dial->id)->property(dial->key.toUtf8()).toDouble(), dial->maximum);
    button("stopScenario")->click();
    editor->reject();
    QVERIFY(!bridge->simulationPaused());
    // Exercise every domain advertised by the actual scene through the same file format.
    scenario->reset();
    for (const auto& ch : catalog) {
        const auto value = ch.positions.isEmpty() ? QVariant(ch.maximum) : ch.positions.last().value;
        const auto error = scenario->setStep(scenario->steps().size(), {ch.id, ch.key, value, 0});
        QVERIFY2(error.isEmpty(), qPrintable(error));
    }
    QCOMPARE(scenario->steps().size(), 147);
    QCOMPARE(scenario->save(good), QString());
    scenario->reset();
    QCOMPARE(scenario->load(good), QString());
    QVERIFY(scenario->start(false));
    QTRY_COMPARE_WITH_TIMEOUT(scenario->state(), PanelScenario::Finished, 6000);
    QCOMPARE(scenario->played(), 147);
    for (const auto& step : scenario->steps()) {
        const auto actual = view->objectById(step.id)->property(step.key.toUtf8());
        QVERIFY2(actual == step.value, qPrintable(step.id + "." + step.key + " = " + actual.toString()
                                                 + " / " + step.value.toString()));
    }
    scenario->stop();
    bridge->setOperatingMode(ModelDataBridge::OperatingMode::Read);
    QVERIFY(!scenario->start(true));
    QCOMPARE(scenario->steps().size(), 147);
    QCOMPARE(bridge->commandLog()->rowCount(), 0);
}

void BindingsTest::scenarioOperatorRoundTrip()
{
    IsolatedSettings isolated;
    QVERIFY(isolated.valid());
    const QString scene = QStringLiteral(TEST_WORKSPACE_ROOT "/confJson/Su27.json");
    MainWindow window(nullptr, { scene, QStringLiteral(TEST_WORKSPACE_ROOT "/ComponentLibrary"), {} });
    window.resize(1360, 850);
    window.show();
    const auto button = [&](const char* name) { return window.findChild<QPushButton*>(name); };
    auto* bridge = window.findChild<ModelDataBridge*>();
    auto* view = window.findChild<SimplifiedCabView*>();
    QVERIFY(bridge && view);
    QTRY_VERIFY(window.findChild<QAction*>("openScenario") && window.findChild<QAction*>("openScenario")->isVisible());
    auto* quick = view->findChild<QQuickWidget*>();
    const QString gearId = "Su30LandingGear_1", trimId = "Su30RudderTrimToggle_1";
    auto* gear = qobject_cast<QQuickItem*>(view->objectById(gearId));
    auto* trim = qobject_cast<QQuickItem*>(view->objectById(trimId));
    QVERIFY(gear && trim && quick);
    const auto capture = [&](QWidget* target, const QString& name) {
        const auto dir = qEnvironmentVariable("PANEL_TEST_OUTPUT");
        if (!dir.isEmpty())
            QVERIFY(target->grab().save(dir + "/scenario-" + name + ".png"));
    };
    QVERIFY(bridge->simulationPaused());
    const auto before = bridge->simulationMs();
    window.findChild<QAction*>("openScenario")->trigger();
    auto* editor = window.findChild<QDialog*>("scenarioEditor");
    QVERIFY(editor && editor->isVisible());
    button("recordScenario")->click();
    QTRY_VERIFY(view->writable(gearId) && view->writable(trimId));
    QVERIFY(!view->writable("FaultAnnunciator_14"));
    QVERIFY(!window.findChild<QAction*>("modeWrite")->isEnabled());
    QCOMPARE(bridge->operatingMode(), ModelDataBridge::OperatingMode::Simulation);
    QTest::qWait(150);
    const int initial = gear->property("value").toInt();
    QTest::mouseClick(quick, Qt::LeftButton, {}, gear->mapToScene(gear->boundingRect().center()).toPoint());
    QCOMPARE(gear->property("value").toInt(), 1 - initial);
    const auto point = trim->mapToScene({trim->width() * .16, trim->height() * .5}).toPoint();
    QCOMPARE(trim->property("value").toInt(), 1);
    QTest::mousePress(quick, Qt::LeftButton, {}, point);
    QTest::qWait(480);
    QCOMPARE(trim->property("value").toInt(), 0);
    capture(&window, "record");
    QTest::mouseRelease(quick, Qt::LeftButton, {}, point);
    QCOMPARE(trim->property("value").toInt(), 1);
    // A held MFD key emits two edges. Analog drag can produce fractional values
    // even when one wheel tick corresponds to a whole unit.
    auto* display = view->objectById("Su30Mfd_1");
    auto* key = display->findChild<QQuickItem*>("top1");
    auto* dial = qobject_cast<QQuickItem*>(view->objectById("Su30HmtdsBright_2"));
    QVERIFY(dial && key);
    const auto keyPoint = key->mapToScene(key->boundingRect().center()).toPoint();
    QTest::mousePress(quick, Qt::LeftButton, {}, keyPoint);
    QTRY_VERIFY(display->property("top1").toBool());
    QTest::mouseRelease(quick, Qt::LeftButton, {}, keyPoint);
    QTRY_VERIFY(!display->property("top1").toBool());
    const auto at = [dial](double x, double y) {
        return dial->mapToScene({dial->width()*x, dial->height()*y}).toPoint();
    };
    const auto oldValue = dial->property("value").toDouble();
    QTest::mousePress(quick, Qt::LeftButton, {}, at(.4, .25));
    QTest::mouseMove(quick, at(.77, .6));
    QTest::mouseRelease(quick, Qt::LeftButton, {}, at(.77, .6));
    const auto finalValue = dial->property("value").toDouble();
    QVERIFY(oldValue != finalValue);
    auto* scenario = window.findChild<PanelScenario*>();
    QCOMPARE(scenario->state(), PanelScenario::Recording);
    QCOMPARE(scenario->steps().size(), 6);
    QCOMPARE(scenario->steps()[3].key, "top1");
    QVERIFY(scenario->steps()[3].value.toBool());
    QVERIFY(!scenario->steps()[4].value.toBool());
    QCOMPARE(scenario->steps().last().value.toDouble(), finalValue);
    QVERIFY(scenario->steps()[2].delayMs >= 450);
    QVERIFY(!window.findChild<QAction*>("openPanel")->isEnabled());
    button("stopScenario")->click();
    QTRY_VERIFY(editor->isVisible());
    auto* table = editor->findChild<QTableWidget*>("scenarioSteps");
    QVERIFY(table);
    QCOMPARE(table->rowCount(), 6);
    QVERIFY(!view->writable(gearId));
    QCOMPARE(bridge->simulationMs(), before);
    QVERIFY(bridge->simulationPaused());
    QTest::qWait(120);
    capture(editor, "editor");
    QTemporaryDir directory;
    const auto path = directory.filePath("operator.scenario.json");
    QCOMPARE(scenario->save(path), QString());
    scenario->reset();
    QCOMPARE(scenario->load(path), QString());
    button("playScenario")->click();
    auto* testDisplay = display->findChild<QQuickItem*>("displayKeyTest");
    QVERIFY(testDisplay);
    QCOMPARE(testDisplay->property("count").toInt(), 0);
    QTRY_COMPARE(trim->property("value").toInt(), 0);
    button("pauseScenario")->click();
    QTest::qWait(600);
    QCOMPARE(trim->property("value").toInt(), 0);
    QCOMPARE(view->highlightedObjectId(), trimId);
    QCOMPARE(gear->property("value").toInt(), 1 - initial);
    capture(&window, "held");
    button("pauseScenario")->click();
    QTRY_COMPARE(trim->property("value").toInt(), 1);
    QTest::qWait(160);
    QTRY_COMPARE(scenario->state(), PanelScenario::Finished);
    QCOMPARE(view->highlightedObjectId(), QString("Su30HmtdsBright_2"));
    QCOMPARE(testDisplay->property("count").toInt(), 1);
    QCOMPARE(dial->property("value").toDouble(), finalValue);
    capture(&window, "released");
    QVERIFY(!bridge->latestSnapshot().hasData());
    QCOMPARE(bridge->commandLog()->rowCount(), 0);
    button("stopScenario")->click();
    editor->reject();
    QVERIFY(bridge->simulationPaused());
    button("pauseSimulation")->click();
    QTRY_VERIFY(bridge->simulationMs() > before);
    QVERIFY(window.findChild<QAction*>("navNetwork")->isEnabled());
}

void BindingsTest::simulationStartsInIsolationAndRestarts()
{
    IsolatedSettings isolated;
    QVERIFY(isolated.valid());
    const QString library = QStringLiteral(TEST_WORKSPACE_ROOT "/ComponentLibrary");
    QSettings("CabinaTools","Shared").setValue("componentLibraryPath", library);
    QSettings settings("qt_cab", "CabinaViewer");
    settings.setValue("ranet/commonMemoryName", "KeepRealProfile");
    settings.setValue("ranet/modelIndex", 15);
    settings.setValue("session/mainScenePath", "another.json");
    settings.sync();
    MainWindow window(nullptr, {{}, {}, QStringLiteral(TEST_MODEL_KAB)});
    window.show();
    auto* view = window.findChild<SimplifiedCabView*>();
    auto* bridge = window.findChild<ModelDataBridge*>();
    auto* button = window.findChild<QPushButton*>("ranetConnection");
    QVERIFY(view && bridge && button);
    using Mode = ModelDataBridge::OperatingMode;
    const auto action = [&](const char* name) {
        return window.findChild<QPushButton*>(name);
    };
    const auto capture = [&](const QString& name) {
        const auto dir = qEnvironmentVariable("PANEL_TEST_OUTPUT");
        if (dir.isEmpty())
            return;
        QTest::qWait(120);
        QVERIFY(window.grab().save(dir + "/viewer-" + name + ".png"));
    };
    auto* isolatedOnly = window.findChild<QPushButton*>("sourceTest");
    QVERIFY(isolatedOnly && isolatedOnly->isChecked() && !action("sourceStand")->isEnabled());
    QTRY_VERIFY(bridge->latestSnapshot().sourceCount() > 0);
    QCOMPARE(bridge->latestSnapshot().ambiguousNames(),
             QSet<QString>({"rst_ctrl_press", "rk_startup_vc", "lmp_cso", "ekran_code"}));
    QCOMPARE(bridge->operatingMode(), Mode::Simulation);
    QVERIFY(!bridge->latestSnapshot().hasData());
    BindingManager fresh;
    const auto& catalog = bridge->latestSnapshot();
    auto gearBinding = fresh.bindingForSource(*view, catalog, "Su30LandingGear_1", "value", "tbl_gears");
    QVERIFY(gearBinding.canWrite(false));
    const auto testGain = fresh.bindingForSource(*view, catalog, "TpGain_1", "value", "rst_psrpowertp");
    QVERIFY(testGain.canWrite(true) && !testGain.canWrite(false));
    QVERIFY(!fresh.bindingForSource(*view, catalog, "FaultAnnunciator_1", "m_value", "lmp_marker").canWrite(true));
    gearBinding.readOnly = true;
    fresh.addBinding(gearBinding);
    QVERIFY(!fresh.bindingForSource(*view, catalog, gearBinding.objectId, gearBinding.propertyName, gearBinding.sourceName).canWrite(true));
    QCOMPARE(window.findChild<QTableWidget*>("components")->rowCount(), 64);
    QVERIFY(bridge->simulationPaused());
    const auto elapsed = bridge->simulationMs();
    QVERIFY(!view->signalsOnly());
    auto* testDisplay = view->objectById("Su30Mfd_1")->findChild<QQuickItem*>("displayKeyTest");
    QVERIFY(testDisplay && !testDisplay->property("signalsOnly").toBool());
    capture("sim");
    QSettings appearance(QSettings::IniFormat, QSettings::UserScope, "CabinaTools", "ControlPanelConstructor");
    appearance.setValue("uiDarkTheme", false);
    appearance.setValue("uiAccent", "teal");
    appearance.sync();
    QVERIFY(QMetaObject::invokeMethod(&window, "reloadAppearance"));
    QCOMPARE(window.palette().color(QPalette::Window), QColor("#e7ebf1"));
    QCOMPARE(window.findChild<QFrame*>("header")->palette().color(QPalette::Window), QColor("#f7f8fb"));
    QCOMPARE(window.palette().color(QPalette::Highlight), QColor("#116c63"));
    QCOMPARE(bridge->simulationMs(), elapsed);
    auto* componentSearch = window.findChild<QLineEdit*>("componentSearch");
    auto* list = window.findChild<QTableWidget*>("components");
    QVERIFY(componentSearch && list);
    QVERIFY(componentSearch->isVisible());
    window.findChild<QAbstractButton*>("instrumentsHeader")->click();
    QVERIFY(!componentSearch->isVisible());
    QTest::keyClick(&window, Qt::Key_F, Qt::ControlModifier);
    QTRY_VERIFY(componentSearch->hasFocus());
    componentSearch->setText("no match in the scene");
    QTest::keyClick(componentSearch, Qt::Key_Return);
    QCOMPARE(view->highlightedObjectId(), QString("Su30LandingGear_1"));
    componentSearch->setText("tbl_trimrp");
    QTest::keyClick(componentSearch, Qt::Key_Return);
    QCOMPARE(view->highlightedObjectId(), QString("Su30RudderTrimToggle_1"));
    auto* frame = view->findChild<QQuickWidget*>()->rootObject()->findChild<QQuickItem*>("selectionFrame");
    QVERIFY(frame && frame->isVisible());
    capture("light");
    auto* files = window.findChild<QAbstractButton*>("projectFiles");
    QTest::mouseClick(files, Qt::LeftButton);
    capture("files-light");
    QTest::mouseClick(files, Qt::LeftButton);
    QVERIFY(bridge->simulationPaused());
    componentSearch->clear();
    list->setCurrentCell(0, 0);
    QCOMPARE(view->highlightedObjectId(), QString("Su30LandingGear_1"));
    QCOMPARE(view->findChild<QQuickWidget*>()->rootObject()->findChild<QQuickItem*>("selectionFrame"), frame);
    window.findChild<QAction*>("fitPanel")->trigger();
    appearance.setValue("uiDarkTheme", true);
    appearance.setValue("uiAccent", "blue");
    appearance.sync();
    QVERIFY(QMetaObject::invokeMethod(&window, "reloadAppearance"));
    QCOMPARE(window.palette().color(QPalette::Highlight), QColor("#2767a8"));
    window.resize(1024, 710);
    QTest::qWait(100);
    capture("small");
    QCOMPARE(window.width(), 1024);
    QVERIFY(window.height() <= 710);
    window.resize(1390, 880);
    QTest::qWait(100);
    QCOMPARE(bridge->simulationMs(), elapsed);
    action("stepSimulation")->click();
    QVERIFY(bridge->simulationMs() > elapsed);
    capture("step");
    window.resize(1920, 805);
    capture("files");
    QVERIFY(files->isChecked() && files->isVisible());
    QVERIFY(action("pauseSimulation")->isVisible());
    QVERIFY(!window.findChild<QToolButton*>("panelWrite")->isVisible());
    QCOMPARE(bridge->operatingMode(), Mode::Simulation);
    QVERIFY(!bridge->latestSnapshot().hasData());
    auto* showPaths = window.findChild<QCheckBox*>("showPaths");
    QVERIFY(showPaths && showPaths->isVisible());
    showPaths->click();
    capture("files-paths");
    showPaths->click();
    QTest::mouseClick(files, Qt::LeftButton);
    window.resize(1390, 880);
    window.findChild<QAction*>("navBindings")->trigger();
    capture("bindings");
    auto* states = window.findChild<QLineEdit*>("bindingStates");
    auto* save = action("saveBinding");
    QVERIFY(states && save && !save->isVisible() && !states->isVisible());
    QTest::mouseClick(action("bindingDetails"), Qt::LeftButton);
    QVERIFY(states->isVisible());
    QCOMPARE(states->text(), QString("1, 0"));
    states->setText("1, 1");
    QVERIFY(save->isVisible() && !save->isEnabled());
    states->setText("0, 1");
    QVERIFY(save->isEnabled());
    states->setText("1, 0");
    QVERIFY(!save->isVisible());
    window.findChild<QAction*>("navInspector")->trigger();
    capture("overview");
    action("inspectSignals")->click();
    capture("inspector");
    auto* filter = window.findChild<QButtonGroup*>("inspectFilters");
    QVERIFY(filter);
    auto* inspectorTable = window.findChild<QTableView*>("signalTable");
    QVERIFY(inspectorTable);
    auto* table = inspectorTable->model();
    QCOMPARE(table->rowCount(), 147);
    using Model = PanelInspectorModel;
    for (int col = 0; col < Model::ColumnCount; ++col)
        QCOMPARE(inspectorTable->isColumnHidden(col), col != Model::Component && col != Model::Signal
            && col != Model::WireValue && col != Model::PanelValue);
    QCOMPARE(table->headerData(Model::WireValue, Qt::Horizontal).toString(), QString("Значение"));
    for (int i = 0; i < Model::FilterCount; ++i)
        QCOMPARE(filter->button(i)->isVisible(), i == Model::All || i == Model::Errors || i == Model::Unlinked);
    auto* preview = window.findChild<QLabel*>("signalPreview");
    QVERIFY(preview && preview->isVisible());
    QTRY_VERIFY(!preview->pixmap().isNull());
    const auto current = inspectorTable->currentIndex();
    const auto selectedImage = preview->pixmap().toImage();
    const auto next = table->index(1, Model::Component);
    // Send pointer events through the native window. QWidget's mouseMove overload
    // only warps the desktop cursor and can hit a different foreground window.
    const auto moveTo = [&](QWidget* target, const QPoint& point) {
        QTest::mouseMove(window.windowHandle(), target->mapTo(&window, point));
    };
    auto* viewport = inspectorTable->viewport();
    const auto point = inspectorTable->visualRect(next).center();
    QCOMPARE(inspectorTable->indexAt(point), next);
    moveTo(preview, preview->rect().center());
    QSignalSpy entered(inspectorTable, &QTableView::entered);
    moveTo(viewport, point);
    QTRY_VERIFY(!entered.isEmpty());
    QCOMPARE(entered.last().first().toModelIndex(), next);
    QTRY_VERIFY(preview->pixmap().toImage() != selectedImage);
    const auto hoveredImage = preview->pixmap().toImage();
    QCOMPARE(inspectorTable->currentIndex(), current);
    capture("signal-hover");
    moveTo(preview, preview->rect().center());
    QTRY_COMPARE(preview->pixmap().toImage(), selectedImage);
    moveTo(viewport, point);
    QTest::mouseClick(viewport, Qt::LeftButton, Qt::NoModifier, point);
    moveTo(preview, preview->rect().center());
    QCOMPARE(inspectorTable->currentIndex(), next);
    QCOMPARE(preview->pixmap().toImage(), hoveredImage);
    capture("signal-pinned");
    filter->button(Model::Unlinked)->click();
    QCOMPARE(table->rowCount(), 65);
    capture("diagnostics");
    filter->button(0)->click();
    QCOMPARE(table->rowCount(), 147);
    auto* inspector = qobject_cast<PanelInspectorModel*>(table);
    QVERIFY(inspector);
    QVERIFY(bridge->simulationPaused());
    inspectorTable->selectRow(42);
    const QPersistentModelIndex selected = inspectorTable->currentIndex();
    QCOMPARE(selected.row(), 42);
    QSignalSpy resets(inspector, &QAbstractItemModel::modelReset);
    QSignalSpy changes(inspector, &QAbstractItemModel::dataChanged);
    for (int i = 0; i < 10; ++i)
        inspector->refresh();
    QCOMPARE(changes.size(), 0);
    bridge->stepSimulation();
    inspector->refresh();
    QVERIFY(!changes.isEmpty());
    for (const auto& range : std::as_const(changes)) {
        const auto first = range.at(0).toModelIndex();
        QCOMPARE(first.column(), int(PanelInspectorModel::PanelValue));
        QCOMPARE(first, range.at(1).toModelIndex());
    }
    QCOMPARE(resets.size(), 0);
    QVERIFY(selected.isValid());
    QCOMPARE(inspectorTable->currentIndex(), QModelIndex(selected));
    qInfo() << "Changed panel cells on a single simulation step" << changes.size() << "of" << inspector->rowCount();
    const auto changed = changes.first().at(0).toModelIndex();
    inspectorTable->scrollTo(changed, QAbstractItemView::PositionAtCenter);
    QVERIFY(changed.data(Qt::BackgroundRole).isValid());
    capture("signal-step");
    QTRY_VERIFY(!changed.data(Qt::BackgroundRole).isValid());
    capture("signal-steady");
    filter->button(2)->click();
    QCOMPARE(table->rowCount(), 65);
    filter->button(3)->click();
    QCOMPARE(table->rowCount(), 20);
    capture("test-links");
    auto* inspectorPage = window.findChild<PanelInspectorWidget*>();
    QVERIFY(inspectorPage);
    inspectorPage->searchField()->setText("149");
    QCOMPARE(inspector->rowFor("Su30LandingGear_1", "value"), -1);
    inspectorPage->selectProperty("Su30LandingGear_1", "value");
    QCOMPARE(inspectorTable->currentIndex().data(Qt::UserRole).toString(), "Su30LandingGear_1");
    filter->button(PanelInspectorModel::All)->click();
    QCOMPARE(inspectorTable->currentIndex().data(Qt::UserRole).toString(), "Su30LandingGear_1");
    QVERIFY(inspectorTable->viewport()->rect().contains(
        inspectorTable->visualRect(inspectorTable->currentIndex()).center()));
    filter->button(PanelInspectorModel::Writable)->click();
    auto* search = window.findChild<QLineEdit*>("inspectSearch");
    QVERIFY(search);
    search->setText("139.7");
    QCOMPARE(table->rowCount(), 1);
    QCOMPARE(table->index(0, 2).data().toString(), QString("tbl_gears"));
    auto* metadata = window.findChild<QLabel*>("signalMetadata");
    QVERIFY(metadata && metadata->isVisible());
    QVERIFY(metadata->text().contains("139.7"));
    QVERIFY(metadata->text().contains("0 → Убраны"));
    QVERIFY(metadata->text().contains("1 → Выпущены"));
    capture("signal-gear");
    QTest::keyClick(search, Qt::Key_Return);
    QVERIFY(states->isVisible());
    QCOMPARE(states->text(), QString("1, 0"));
    window.findChild<QAction*>("navInspector")->trigger();
    action("inspectSignals")->click();
    search->setText("149");
    QCOMPARE(table->rowCount(), 1);
    QCOMPARE(table->index(0, 2).data().toString(), QString("rst_psrpowertp"));
    search->clear();
    filter->button(4)->click();
    QCOMPARE(table->rowCount(), 0);
    QVERIFY(!action("inspectEdit")->isEnabled());
    window.findChild<QAction*>("navPanel")->trigger();
    QVERIFY(window.findChild<QAction*>("navPanel")->isChecked());
    window.findChild<QAction*>("navNetwork")->trigger();
    QVERIFY(window.findChild<QAction*>("navNetwork")->isChecked());
    QCOMPARE(bridge->operatingMode(), Mode::Simulation);
    QVERIFY(!bridge->latestSnapshot().hasData());
    auto* index = window.findChild<QSpinBox*>("modelIndex");
    QVERIFY(index);
    index->setValue(15);
    QVERIFY(!button->isEnabled());
    index->setValue(8);
    capture("network");
    QVERIFY(button->isEnabled());
    button->click();
    QTRY_VERIFY(bridge->latestSnapshot().automaticTimeMs() >= 0 && window.findChild<QAction*>("modeWrite")->isEnabled());
    QCOMPARE(bridge->operatingMode(), Mode::Read);
    QVERIFY(bridge->latestSnapshot().simulated());
    auto* gear = qobject_cast<QQuickItem*>(view->objectById("Su30LandingGear_1"));
    auto* quick = view->findChild<QQuickWidget*>();
    QVERIFY(gear && quick);
    const auto clickGear = [&] {
        QTest::mouseClick(
            quick, Qt::LeftButton, {}, gear->mapToScene(gear->boundingRect().center()).toPoint());
    };
    const auto lever = gear->property("value").toInt();
    QSignalSpy writes(view, &SimplifiedCabView::userPropertyChanged);
    clickGear();
    QCOMPARE(gear->property("value").toInt(), lever);
    QCOMPARE(writes.count(), 0);
    capture("read");
    QTRY_COMPARE_WITH_TIMEOUT(gear->property("value").toInt(), 0, 5500);
    QVERIFY(bridge->latestSnapshot().readValue("tbl_gears").toBool());
    window.findChild<QAction*>("modeWrite")->trigger();
    QTRY_COMPARE(bridge->operatingMode(), Mode::Write);
    capture("write");
    auto* commands = window.findChild<QCheckBox*>("commandsOnly");
    QVERIFY(commands && commands->isVisible());
    commands->click();
    int visible = 0;
    for (int i = 0; i < list->rowCount(); ++i)
        visible += !list->isRowHidden(i);
    QCOMPARE(visible, 19); // The clock owns two of the twenty commands.
    QVERIFY(view->writable("Su30LandingGear_1"));
    QVERIFY(!view->writable("FaultAnnunciator_14"));
    QVERIFY(view->commandHint("Su30Clock_1").contains("секундомер"));
    QVERIFY(view->commandHint("Su30HmtdsBright_2").contains("поверните"));
    auto* lamp = qobject_cast<QQuickItem*>(view->objectById("FaultAnnunciator_14"));
    QVERIFY(lamp);
    QTest::mouseClick(quick, Qt::LeftButton, {}, lamp->mapToScene(lamp->boundingRect().center()).toPoint());
    QCOMPARE(writes.count(), 0);
    QVERIFY(!commands->isChecked());
    QCOMPARE(view->highlightedObjectId(), QString("FaultAnnunciator_14"));
    QVERIFY(window.findChild<QLabel*>("componentAction")->text().contains("недоступна"));
    clickGear();
    QTRY_VERIFY(bridge->latestSnapshot().readValue("tbl_gears").toBool());
    QTRY_VERIFY(view->objectById("WingConfigurationFace_2")->property("leftGearOn").toBool());
    QTRY_VERIFY(view->objectById("FaultAnnunciator_24")->property("m_value").toBool());
    capture("gear");
    const auto at = [view](const QString& id, double x = .5, double y = .5) {
        auto* item = qobject_cast<QQuickItem*>(view->objectById(id));
        return item->mapToScene({ item->width() * x, item->height() * y }).toPoint();
    };
    auto* activeBindings = window.findChild<BindingManager*>();
    auto raw = [bridge](const QString& name) {
        return bridge->latestSnapshot().readValue(name).toInt();
    };
    int checked = 0;
    for (const auto& link : activeBindings->bindings()) {
        if (!link.testWrite)
            continue;
        ++checked;
        const auto& id = link.objectId;
        const auto& src = link.sourceName;
        const auto point = at(id);
        auto* obj = view->objectById(id);
        if (src == "btn_pu_emptypodjet") {
            QTest::mousePress(quick, Qt::LeftButton, {}, point);
            QTRY_COMPARE(raw(src), 1);
            QTest::mouseRelease(quick, Qt::LeftButton, {}, point);
            QTRY_COMPARE(raw(src), 0);
        } else if (src == "tbl_leading_edge") {
            for (int expected : { 1, 2, 0 }) {
                QTest::mouseClick(quick, Qt::LeftButton, {}, point);
                QTRY_COMPARE(raw(src), expected);
                QTRY_COMPARE(
                    view->objectById("WingConfigurationFace_2")->property("leftUpperFlapOn").toBool(),
                    expected == 1);
            }
        } else if (src == "rst_nsc_bright") {
            const auto start = at(id, .4, .25), end = at(id, .77, .6);
            QTest::mousePress(quick, Qt::LeftButton, {}, start);
            QTest::mouseMove(quick, end);
            QTest::mouseRelease(quick, Qt::LeftButton, {}, end);
            QTRY_VERIFY(raw(src) > 1000);
            QVERIFY(qAbs(raw(src) * link.scale - obj->property("value").toDouble()) < .001);
        } else if (src == "tbl_psrkompl" || !link.rawCodes.isEmpty()) {
            auto* item = qobject_cast<QQuickItem*>(obj);
            const auto angles = obj->property("angles").value<QJSValue>().toVariant().toList();
            QCOMPARE(angles.size(), link.rawCodes.isEmpty() ? 5 : link.rawCodes.size());
            const QPointF center(
                obj->property("inputCenterX").toDouble(), obj->property("inputCenterY").toDouble());
            for (int k = 1; k <= angles.size(); ++k) {
                const int pos = k % angles.size();
                const auto angle = qDegreesToRadians(angles[pos].toDouble());
                const auto click
                    = item->mapToScene(center + QPointF(qSin(angle), -qCos(angle)) * (item->width() * .32));
                QTest::mouseClick(quick, Qt::LeftButton, {}, click.toPoint());
                const int code = link.rawCodes.isEmpty() ? pos : link.rawCodes[pos];
                QTRY_COMPARE(raw(src), code);
                QCOMPARE(obj->property("value").toInt(), pos);
                if (src == "rst_psrpowertp" && pos == 4)
                    capture("gain");
            }
        } else {
            for (int expected : { 1, 0 }) {
                QTest::mouseClick(quick, Qt::LeftButton, {}, point);
                QTRY_VERIFY2(raw(src) == expected, qPrintable(src));
                QCOMPARE(obj->property(link.propertyName.toUtf8()).toInt(), expected);
            }
        }
        QCOMPARE(bridge->operatingMode(), Mode::Write);
    }
    QCOMPARE(checked, 13);
    QCOMPARE(raw("tbl_gears"), 1);
    QCOMPARE(raw("rst_psrbase"), 0);
    QVERIFY(raw("rst_nsc_bright") > 1000);
    for (int side : { 1, 2 }) {
        const auto point = at("Su30RudderTrimToggle_1", side == 1 ? .16 : .84);
        QTest::mousePress(quick, Qt::LeftButton, {}, point);
        QTRY_COMPARE(bridge->latestSnapshot().readValue("tbl_trimrp").toInt(), side);
        QTRY_VERIFY(!view->objectById("FaultAnnunciator_21")->property("m_value").toBool());
        QTest::mouseRelease(quick, Qt::LeftButton, {}, point);
        QTRY_COMPARE(bridge->latestSnapshot().readValue("tbl_trimrp").toInt(), 0);
        QTRY_VERIFY(view->objectById("FaultAnnunciator_21")->property("m_value").toBool());
    }
    for (int pos : { 1, 2, 0 }) {
        const auto point = at("Su30YellowToggle3_1", .5, pos == 1 ? .84 : pos == 2 ? .5 : .16);
        QTest::mouseClick(quick, Qt::LeftButton, {}, point);
        QTRY_COMPARE(bridge->latestSnapshot().readValue("tbl_nearfarndb").toInt(), pos);
    }
    for (const auto& b : window.findChild<BindingManager*>()->bindings()) {
        if (b.sourceName != "btn_vk" && b.sourceName != "btn_hydro_akk_test"
            && b.sourceName != "btn_timeflight")
            continue;
        auto point = at(b.objectId);
        if (b.sourceName == "btn_timeflight") {
            auto* flight = view->objectById(b.objectId)->findChild<QQuickItem*>("flightButton");
            QVERIFY(flight);
            point = flight->mapToScene(flight->boundingRect().center()).toPoint();
        }
        QTest::mousePress(quick, Qt::LeftButton, {}, point);
        QTRY_VERIFY2(bridge->latestSnapshot().readValue(b.sourceName).toBool(), qPrintable(b.sourceName));
        if (b.sourceName == "btn_hydro_akk_test")
            QTRY_COMPARE(view->objectById("VerticalScaleIndicator_3")->property("value").toInt(), 300);
        QTest::mouseRelease(quick, Qt::LeftButton, {}, point);
        QTRY_VERIFY(!bridge->latestSnapshot().readValue(b.sourceName).toBool());
        if (b.sourceName == "btn_hydro_akk_test")
            QTRY_COMPARE(view->objectById("VerticalScaleIndicator_3")->property("value").toInt(), 100);
    }
    clickGear();
    QTRY_VERIFY(!bridge->latestSnapshot().readValue("tbl_gears").toBool());
    auto* journal = action("inspectCommands");
    auto* history = window.findChild<QTableView*>("commandTable");
    QVERIFY(journal && history);
    auto* records = history->model();
    QTRY_VERIFY(records->rowCount() > 20);
    QCOMPARE(records->index(0, 2).data().toString(), "tbl_gears");
    QCOMPARE(records->index(0, 3).data().toString(), "139.7");
    QCOMPARE(records->index(0, 5).data().toString(), "0");
    QCOMPARE(records->index(0, 6).data().toString(), "Записано");
    QCOMPARE(records->index(0, 7).data().toString(), "Тест");
    QCOMPARE(view->objectIds().size(), 170);
    QCOMPARE(view->objectById("Su30LandingGear_1")->property("value").toInt(), 1);
    auto* widget = view->findChild<QQuickWidget*>();
    auto* clock = view->objectById("Su30Clock_1");
    auto* key = clock->findChild<QQuickItem*>("stopwatchButton");
    QVERIFY(key && widget);
    const auto press = [&] {
        QTest::mouseClick(widget, Qt::LeftButton, {}, key->mapToScene(key->boundingRect().center()).toPoint());
    };
    press();
    QTRY_VERIFY(clock->property("stopwatchSeconds").toInt() > 0);
    press();
    QTest::qWait(250);
    const auto paused = clock->property("stopwatchSeconds");
    QTest::qWait(1050);
    QCOMPARE(clock->property("stopwatchSeconds"), paused);
    press();
    QTRY_COMPARE(clock->property("stopwatchSeconds").toInt(), 0);
    window.findChild<QAction*>("navNetwork")->trigger();
    QTRY_VERIFY(button->isEnabled());
    QCOMPARE(bridge->operatingMode(), Mode::Read);
    button->click();
    QTRY_VERIFY(!bridge->latestSnapshot().hasData() && button->isEnabled());
    button->click();
    QTRY_VERIFY(bridge->latestSnapshot().automaticTimeMs() >= 0 && window.findChild<QAction*>("modeRead")->isEnabled());
    QCOMPARE(bridge->operatingMode(), Mode::Read);
    window.findChild<QAction*>("modeSimulation")->trigger();
    QTRY_VERIFY(!bridge->latestSnapshot().hasData() && window.findChild<QAction*>("modeSimulation")->isEnabled());
    QCOMPARE(bridge->operatingMode(), Mode::Simulation);
    QVERIFY(bridge->simulationPaused());
    window.findChild<QAction*>("navNetwork")->trigger();
    QTRY_VERIFY(button->isEnabled());
    button->click();
    QTRY_VERIFY(bridge->latestSnapshot().automaticTimeMs() >= 0 && window.findChild<QToolButton*>("panelWrite")->isEnabled());
    QCOMPARE(bridge->operatingMode(), Mode::Read);
    QTest::mouseClick(window.findChild<QToolButton*>("panelWrite"), Qt::LeftButton);
    QTRY_COMPARE(bridge->operatingMode(), Mode::Write);
    QVERIFY(bridge->latestSnapshot().simulated());
    auto held = at("Simple_btn_3");
    QTest::mousePress(quick, Qt::LeftButton, {}, held);
    QTRY_VERIFY(bridge->latestSnapshot().readValue("btn_hydro_akk_test").toBool());
    window.findChild<QAction*>("modeRead")->trigger();
    QTest::mouseRelease(quick, Qt::LeftButton, {}, held);
    QTRY_VERIFY(bridge->latestSnapshot().automaticTimeMs() >= 0);
    QTRY_VERIFY(!bridge->latestSnapshot().readValue("btn_hydro_akk_test").toBool());
    QTRY_VERIFY(!view->objectById("Simple_btn_3")->property("oN").toBool());
    window.findChild<QAction*>("modeSimulation")->trigger();
    QTRY_VERIFY(!bridge->latestSnapshot().hasData());
    window.findChild<QAction*>("navInspector")->trigger();
    journal->click();
    QVERIFY(history->isVisible());
    capture("commands");
    auto* findCommand = window.findChild<QLineEdit*>("commandSearch");
    QVERIFY(findCommand);
    findCommand->setText("139.7");
    QCOMPARE(records->rowCount(), 2);
    findCommand->clear();
    auto* clearLog = action("clearCommands");
    QVERIFY(clearLog);
    clearLog->click();
    QCOMPARE(records->rowCount(), 0);
    action("inspectSignals")->click();
    window.findChild<QAction*>("navPanel")->trigger();
    window.findChild<QAction*>("openPanel")->trigger();
    QTRY_VERIFY(view->scenePath().isEmpty());
    QCOMPARE(bridge->cabViewsForUi().size(), 2);
    auto* panelView = bridge->cabViewByName("External View 1");
    QVERIFY(panelView);
    auto* external = qobject_cast<SceneWindow*>(panelView->window());
    QVERIFY(external);
    auto* toolbar = external->findChild<QToolBar*>();
    QVERIFY(toolbar);
    QAction* showInspector = nullptr;
    for (auto* item : toolbar->actions())
        if (item->text() == "Инспектор")
            showInspector = item;
    QVERIFY(showInspector);
    showInspector->trigger();
    QPointer<PanelInspectorWidget> detached = external->findChild<PanelInspectorWidget*>();
    QVERIFY(detached && detached->isVisible());
    auto* detachedTable = detached->findChild<QTableView*>("signalTable");
    QVERIFY(detachedTable);
    QCOMPARE(detachedTable->model()->rowCount(), 147);
    detached->searchField()->setText("tbl_gears");
    QCOMPARE(detachedTable->model()->rowCount(), 1);
    QCOMPARE(detachedTable->currentIndex().data(Qt::UserRole).toString(), "Su30LandingGear_1");
    QCOMPARE(table->rowCount(), 0); // Main inspector still has its own Errors filter.
    const auto output = qEnvironmentVariable("PANEL_TEST_OUTPUT");
    if (!output.isEmpty()) QVERIFY(detached->grab().save(output + "/signals-detached.png"));
    detached->close();
    QTRY_VERIFY(!detached);
    showInspector->trigger();
    detached = external->findChild<PanelInspectorWidget*>();
    QVERIFY(detached && detached->isVisible());
    QCOMPARE(detached->findChild<QTableView*>("signalTable")->model()->rowCount(), 147);
    window.findChild<QAction*>("zoomIn")->trigger();
    QVERIFY(external->cabView()->zoomPercent() > 100);
    window.findChild<QAction*>("fitPanel")->trigger();
    QCOMPARE(external->cabView()->zoomPercent(), 100);
    action("returnPanel")->click();
    QTRY_COMPARE(view->channels().dynamic().size(), 147);
    QTRY_VERIFY(!detached);
    QCOMPARE(bridge->cabViewsForUi().size(), 1);
    auto* manager = window.findChild<BindingManager*>();
    const auto originalPath = manager->currentFilePath();
    const auto originalBytes = readFile(originalPath);
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const auto copy = tmp.filePath("test.bindings.json");
    QVERIFY(manager->saveToJson(copy));
    window.findChild<QAction*>("navBindings")->trigger();
    QVERIFY(!window.findChild<QComboBox*>("bindingAccess"));
    auto* object = window.findChild<QComboBox*>("bindingObject");
    QVERIFY(object);
    object->setCurrentIndex(object->findData("Su30LandingGear_1"));
    object->activated(object->currentIndex());
    if (!action("bindingDetails")->isChecked())
        QTest::mouseClick(action("bindingDetails"), Qt::LeftButton);
    states->setText("0, 1");
    QVERIFY(save->isEnabled());
    save->click();
    QVERIFY(!save->isVisible());
    states->setText("1, 0");
    QVERIFY(save->isEnabled());
    save->click();
    BindingManager restored;
    QVERIFY(restored.loadFromJson(copy));
    const auto binding = restored.lookup("Su30LandingGear_1", "value");
    QVERIFY(!binding.readOnly && !binding.testWrite);
    QCOMPARE(binding.toComponent(1).toInt(), 0);
    object->setCurrentIndex(object->findData("TpGain_1"));
    object->activated(object->currentIndex());
    auto* adc = window.findChild<QLineEdit*>("bindingRawCodes");
    QCOMPARE(adc->text(), QString("0, 32768, 39321, 45875, 52428, 58982, 65535"));
    if (!action("bindingDetails")->isChecked())
        QTest::mouseClick(action("bindingDetails"), Qt::LeftButton);
    QVERIFY(adc->isVisible());
    capture("gain-config");
    auto* codes = window.findChild<QLabel*>("bindingPreview");
    QVERIFY(codes && codes->text().contains("65535"));
    QVERIFY(codes->height() >= codes->heightForWidth(codes->width()));
    const auto correct = adc->text();
    adc->setText("0, 100, 100");
    QVERIFY(!save->isEnabled());
    adc->setText(QString(correct).replace("32768", "32767"));
    QVERIFY(save->isEnabled());
    save->click();
    adc->setText(correct);
    QVERIFY(save->isEnabled());
    save->click();
    QVERIFY(restored.loadFromJson(copy));
    const auto gain = restored.lookup("TpGain_1", "value");
    QVERIFY(gain.testWrite && gain.readOnly && !gain.canWrite(false));
    QCOMPARE(gain.toSource(4, true).toInt(), 52428);
    QCOMPARE(readFile(originalPath), originalBytes);
    window.close();
    settings.sync();
    QCOMPARE(settings.value("ranet/commonMemoryName").toString(), "KeepRealProfile");
    QCOMPARE(settings.value("ranet/modelIndex").toInt(), 15);
    QCOMPARE(settings.value("session/mainScenePath").toString(), "another.json");
}

void BindingsTest::portableLibraryOverridesSharedSettings()
{
    IsolatedSettings isolated;
    QVERIFY(isolated.valid());
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString shared=dir.filePath("Shared");
    const QString portable=dir.filePath("Portable");
    for(const auto &path:{shared,portable}) {
        QVERIFY(QDir().mkpath(path+"/common_qml"));
        QVERIFY(QDir().mkpath(path+"/elements"));
    }
    QSettings("CabinaTools","Shared").setValue("componentLibraryPath",shared);
    QSettings installed("qt_cab", "CabinaViewer");
    installed.setValue("ranet/modelIndex", 15);
    installed.sync();
    const QString ini=QCoreApplication::applicationDirPath()+"/portable.ini";
    QVERIFY2(!QFile::exists(ini),"Run this test from a separate build directory");
    const auto cleanup=qScopeGuard([&]{QFile::remove(ini);});
    {
        QSettings settings(ini,QSettings::IniFormat);
        settings.setValue("componentLibraryPath",QDir(QCoreApplication::applicationDirPath()).relativeFilePath(portable));
        settings.sync();
    }
    MainWindow main;
    auto *view=main.findChild<SimplifiedCabView *>();
    QVERIFY(view);
    QCOMPARE(view->componentLibraryPath(),portable);
    auto* index = main.findChild<QSpinBox*>("modelIndex");
    QVERIFY(index);
    QCOMPARE(index->value(), 8);
    index->setValue(12);
    main.close();
    QCOMPARE(installed.value("ranet/modelIndex").toInt(), 15);
    MainWindow reopened;
    QCOMPARE(reopened.findChild<QSpinBox*>("modelIndex")->value(), 12);
    QCOMPARE(QSettings("CabinaTools","Shared").value("componentLibraryPath").toString(),shared);
}

void BindingsTest::successfulWrite()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const auto path = dir.filePath("bindings.json");
    BindingManager manager;
    QVERIFY(manager.addOrUpdateBinding("signal", "lamp", "on"));
    QVERIFY(manager.hasUnsavedChanges());
    QVERIFY(manager.saveToJson(path));
    QVERIFY(!manager.hasUnsavedChanges());
    BindingManager restored;
    QVERIFY(restored.loadFromJson(path));
    QCOMPARE(restored.bindingsForUi(), manager.bindingsForUi());
    QCOMPARE(QJsonDocument::fromJson(readFile(path)).array().size(), 1);
}

void BindingsTest::failedReplacementPreservesFile()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const auto path = dir.filePath("bindings.json");
    QVERIFY(writeFile(path, original));
    BindingManager manager;
    QVERIFY(manager.loadFromJson(path));
    QVERIFY(manager.addOrUpdateBinding("edited", "lamp", "on"));
    DenyReplacement lock(path);
    QVERIFY(lock.valid());
    const bool saved = manager.save();
    QCOMPARE(readFile(path), original);
    QVERIFY(!saved);
    QVERIFY(!manager.lastError().isEmpty());
    QVERIFY(manager.hasUnsavedChanges());
    QCOMPARE(manager.bindings().first().sourceName, "edited");
    QCOMPARE(manager.currentFilePath(), path);
}

void BindingsTest::saveAsThenSwitchFiles()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const auto a = dir.filePath("a.json");
    const auto b = dir.filePath("b.json");
    QVERIFY(writeFile(a, original));
    BindingManager manager;
    QVERIFY(manager.loadFromJson(a));
    QVERIFY(manager.addOrUpdateBinding("second", "lamp", "on"));
    QVERIFY(manager.saveToJson(b));
    QCOMPARE(manager.currentFilePath(), b);
    QVERIFY(manager.addOrUpdateBinding("third", "lamp", "on"));
    QVERIFY(manager.save());
    QCOMPARE(readFile(a), original);
    BindingManager restored;
    QVERIFY(restored.loadFromJson(b));
    QCOMPARE(restored.bindings().first().sourceName, "third");
    QVERIFY(manager.loadFromJson(a));
    QCOMPARE(manager.bindings().first().sourceName, "original");
    QVERIFY(manager.loadFromJson(b));
    QCOMPARE(manager.bindings().first().sourceName, "third");
}

void BindingsTest::clearDetachesPath()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const auto a = dir.filePath("a.json");
    QVERIFY(writeFile(a, original));
    BindingManager manager;
    QVERIFY(manager.loadFromJson(a));
    manager.clear();
    QVERIFY(manager.currentFilePath().isEmpty());
    QVERIFY(manager.bindings().isEmpty());
    QVERIFY(manager.addOrUpdateBinding("new", "lamp", "on"));
    QVERIFY(!manager.save());
    QCOMPARE(readFile(a), original);
}

void BindingsTest::newFileCreationIsTransactional()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const auto a = dir.filePath("a.json");
    const auto b = dir.filePath("b.json");
    QVERIFY(writeFile(a, original));
    BindingManager manager;
    QVERIFY(manager.loadFromJson(a));
    QVERIFY(manager.addOrUpdateBinding("unsaved", "lamp", "on"));
    const auto working = manager.bindingsForUi();
    QVERIFY(!manager.createEmptyFile(dir.filePath("missing/b.json")));
    QCOMPARE(manager.bindingsForUi(), working);
    QVERIFY(manager.hasUnsavedChanges());
    QVERIFY(manager.currentFilePath().isEmpty());
    QVERIFY(!manager.save());
    QCOMPARE(readFile(a), original);
    QVERIFY(manager.createEmptyFile(b));
    QCOMPARE(manager.currentFilePath(), b);
    QVERIFY(manager.bindings().isEmpty());
    QVERIFY(!manager.hasUnsavedChanges());
    QCOMPARE(QJsonDocument::fromJson(readFile(b)), QJsonDocument(QJsonArray()));
    QVERIFY(manager.addOrUpdateBinding("new", "lamp", "on"));
    QVERIFY(manager.save());
    QCOMPARE(readFile(a), original);
}

void BindingsTest::failedSaveAsKeepsWorkingState()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const auto a = dir.filePath("a.json");
    const auto b = dir.filePath("b.json");
    QVERIFY(writeFile(a, original));
    QVERIFY(writeFile(b, original));
    BindingManager manager;
    QVERIFY(manager.loadFromJson(a));
    QVERIFY(manager.addOrUpdateBinding("unsaved", "lamp", "on"));
    const auto working = manager.bindingsForUi();
    DenyReplacement lock(b);
    QVERIFY(lock.valid());
    QVERIFY(!manager.saveToJson(b));
    QCOMPARE(manager.currentFilePath(), a);
    QCOMPARE(manager.bindingsForUi(), working);
    QVERIFY(manager.hasUnsavedChanges());
    QCOMPARE(readFile(a), original);
    QCOMPARE(readFile(b), original);
    QVERIFY(!manager.saveToJson(dir.filePath("missing/b.json")));
    QCOMPARE(manager.currentFilePath(), a);
    QCOMPARE(manager.bindingsForUi(), working);
    QVERIFY(manager.hasUnsavedChanges());
}

void BindingsTest::failedOpenPreservesDataAndBlocksOldPath_data()
{
    QTest::addColumn<QByteArray>("invalidJson");
    QTest::newRow("missing") << QByteArray();
    QTest::newRow("invalid-json") << QByteArray("{broken");
    const auto withOptions = [](QByteArray options) {
        return QByteArray(original).replace("}", "," + options + "}");
    };
    QTest::newRow("test-write-without-readonly") << withOptions(R"("testWrite":true)");
    QTest::newRow("duplicate-destination") << QByteArray(R"([
        {"source":"one","objectId":"lamp","property":"value"},
        {"source":"two","objectId":"lamp","property":"value"}])");
    QTest::newRow("duplicate-codes") << withOptions(R"("rawCodes":[0,0])");
    QTest::newRow("bad-word") << withOptions(R"("rawCodes":[0,65536])");
    QTest::newRow("codes-with-scale") << withOptions(R"("rawCodes":[0,1],"scale":2)");
}

void BindingsTest::failedOpenPreservesDataAndBlocksOldPath()
{
    QFETCH(QByteArray, invalidJson);
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const auto a = dir.filePath("a.json");
    const auto b = dir.filePath("b.json");
    QVERIFY(writeFile(a, original));
    if (!invalidJson.isNull())
        QVERIFY(writeFile(b, invalidJson));
    BindingManager manager;
    QVERIFY(manager.loadFromJson(a));
    QVERIFY(manager.addOrUpdateBinding("unsaved", "lamp", "on"));
    const auto working = manager.bindingsForUi();
    QVERIFY(!manager.loadFromJson(b));
    QCOMPARE(manager.bindingsForUi(), working);
    QVERIFY(manager.hasUnsavedChanges());
    QVERIFY(manager.currentFilePath().isEmpty());
    QVERIFY(manager.addOrUpdateBinding("new-after-failed-open", "lamp", "on"));
    QVERIFY(!manager.save());
    QCOMPARE(readFile(a), original);
    QVERIFY(manager.saveToJson(dir.filePath("recovered.json")));
    QVERIFY(!manager.hasUnsavedChanges());
}

void BindingsTest::editorReportsFailedSave()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    IsolatedSettings settings;
    QVERIFY(settings.valid());
    MainWindow window;
    auto manager = window.findChild<BindingManager*>();
    QVERIFY(manager);
    const auto path = dir.filePath("bindings.json");
    QVERIFY(writeFile(path, original));
    QVERIFY(manager->loadFromJson(path));
    QVERIFY(QMetaObject::invokeMethod(&window, "openBindingEditor"));
    auto* editor = window.findChild<BindingEditorWidget*>();
    QVERIFY(editor);
    DenyReplacement lock(path);
    QVERIFY(lock.valid());
    QString errorText;
    QTimer dismiss;
    connect(&dismiss, &QTimer::timeout, &window, [&] {
        if (auto box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
            errorText = box->text();
            box->accept();
        }
    });
    dismiss.start(0);
    editor->saveRequested(manager, { "unsaved", "lamp", "on" });
    QCoreApplication::processEvents();
    dismiss.stop();
    QVERIFY2(errorText.contains(QDir::toNativeSeparators(path)), qPrintable(errorText));
    QCOMPARE(readFile(path), original);
    QCOMPARE(manager->bindings().first().sourceName, "unsaved");
    QVERIFY(manager->hasUnsavedChanges());
    auto* status = window.findChild<QLabel*>("catalogStatus");
    QVERIFY(status && status->text().contains("Привязки не сохранены"));
}

void BindingsTest::sceneLoadIsTransactional_data()
{
    QTest::addColumn<bool>("external");
    QTest::addColumn<QString>("failure");
    for (bool external : {false, true}) {
        for (const QString& failure : {QString("missing"), QString("json"),
                                       QString("component"), QString("properties")}) {
            const auto name = (external ? "window-" : "view-") + failure;
            QTest::newRow(qPrintable(name)) << external << failure;
        }
    }
}

void BindingsTest::sceneLoadIsTransactional()
{
    QFETCH(bool, external);
    QFETCH(QString, failure);
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QVERIFY(writeFixtureComponent(dir));
    QVERIFY(writeSceneFixture(dir, "a.json", 1));
    const auto a = dir.filePath("a.json");
    const auto b = dir.filePath("b.json");
    if (failure == "json") QVERIFY(writeFile(b, "{broken"));
    if (failure == "component" || failure == "properties") {
        QVERIFY(writeSceneFixture(dir, "b.json", 2));
        auto records = QJsonDocument::fromJson(readFile(b)).array();
        auto bad = records.last().toObject();
        bad["name"] = "partially-created";
        if (failure == "component") bad["componentPath"] = "Missing.qml";
        else bad["customProperties"] = QJsonObject{{"unsupported", 42}};
        records.append(bad);
        QVERIFY(writeFile(b, QJsonDocument(records).toJson()));
    }
    DismissSceneErrors errors;
    SimplifiedCabView standalone;
    SceneWindow window("test external");
    auto view = external ? window.cabView() : &standalone;
    view->setComponentLibraryPath(dir.path());
    if (external) QVERIFY(window.loadScene(a));
    else view->loadJsonScene(a);
    QPointer<QObject> old = view->objectById("lamp");
    QVERIFY(old);
    QVERIFY(view->highlightObject("lamp"));
    bool result = false;
    if (external) result = window.loadScene(b);
    else view->loadJsonScene(b);
    QVERIFY(!result);
    QVERIFY(!view->restorationErrors().isEmpty());
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    QVERIFY(old);
    QCOMPARE(view->objectById("lamp"), old.data());
    QCOMPARE(view->getSceneItems().size(), 1);
    QVERIFY(!view->objectById("partially-created"));
    QCOMPARE(view->highlightedObjectId(), "lamp");
    QCOMPARE(old->property("value").toInt(), 1);
    QVERIFY(view->setObjectCustomProperty("lamp", "value", 7));
    QCOMPARE(old->property("value").toInt(), 7);
}

void BindingsTest::sceneAndBindingsStayConsistent_data()
{
    QTest::addColumn<bool>("external");
    QTest::addColumn<QString>("outcome");
    for (bool external : {false, true}) {
        for (const QString& outcome : {QString("missing"), QString("json"),
                QString("component"), QString("bindings"), QString("bindings-io"),
                QString("drawing"), QString("structure"), QString("mixed-structure"),
                QString("nested-structure"), QString("duplicate-group"), QString("invalid-record"),
                QString("bindings-record"), QString("bindings-fields"), QString("nested-success"),
                QString("success"), QString("same-source")}) {
            const auto name = (external ? "window-" : "main-") + outcome;
            QTest::newRow(qPrintable(name)) << external << outcome;
        }
    }
}

void BindingsTest::sceneAndBindingsStayConsistent()
{
    QFETCH(bool, external);
    QFETCH(QString, outcome);
    const bool succeeds = outcome == "success" || outcome == "same-source" || outcome == "nested-success";
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    IsolatedSettings settings;
    QVERIFY(settings.valid());
    QVERIFY(writeFixtureComponent(dir));
    const auto a = dir.filePath("a.json");
    const auto b = dir.filePath("b.json");
    const auto aBindings = dir.filePath("a.bindings.json");
    const auto bBindings = dir.filePath("b.bindings.json");
    const QByteArray bindingsA = R"([{"source":"one","objectId":"lamp","property":"value"}])";
    const QByteArray bindingsB = outcome == "same-source" ? bindingsA
        : QByteArray(R"([{"source":"two","objectId":"lamp","property":"value"}])");
    QVERIFY(writeSceneFixture(dir, "a.json", 1));
    QVERIFY(writeFile(aBindings, bindingsA));
    if (outcome != "missing") {
        QVERIFY(writeSceneFixture(dir, "b.json", 2,
                                  outcome == "component" ? "Missing.qml" : "Fixture.qml"));
        if (outcome == "bindings-io") QVERIFY(QDir().mkdir(bBindings));
        else QVERIFY(writeFile(bBindings, outcome == "bindings" ? QByteArray("broken") : bindingsB));
    }
    if (outcome == "json") QVERIFY(writeFile(b, "{broken"));
    if (outcome == "structure") QVERIFY(writeFile(b, R"({"objects":42})"));
    if (outcome == "nested-structure") QVERIFY(writeFile(b, R"({"legacy":{"objects":null}})"));
    if (outcome == "duplicate-group")
        QVERIFY(writeFile(b, R"({"Lamps":[],"legacy":{"Lamps":[]}})"));
    if (outcome == "invalid-record") QVERIFY(writeFile(b, R"([null])"));
    if (outcome == "bindings-record") QVERIFY(writeFile(bBindings, R"([42])"));
    if (outcome == "bindings-fields") QVERIFY(writeFile(bBindings, R"([{"source":"one","objectId":"lamp"}])"));
    if (outcome == "nested-success") {
        const auto records = QJsonDocument::fromJson(readFile(b)).array();
        QVERIFY(writeFile(b, QJsonDocument(QJsonObject{{"legacy",QJsonObject{{"objects",records}}}}).toJson()));
    }
    if (outcome == "mixed-structure") {
        const auto records = QJsonDocument::fromJson(readFile(b)).array();
        QVERIFY(writeFile(b, QJsonDocument(QJsonObject{{"objects",records},{"invalid",false}}).toJson()));
    }
    if (outcome == "drawing") {
        QVERIFY(writeFile(dir.filePath("drawing.png"), "invalid image"));
        auto records = QJsonDocument::fromJson(readFile(b)).array();
        auto record = records[0].toObject();
        auto props = record["customProperties"].toObject();
        props["backgroundPath"] = "drawing.png";
        props["backgroundGeometry"] = QJsonObject{{"x", 0}, {"y", 0}, {"width", 50}, {"height", 50}};
        record["customProperties"] = props;
        records[0] = record;
        QVERIFY(writeFile(b, QJsonDocument(records).toJson()));
    }
    const auto previousB = readFile(bBindings);
    DismissSceneErrors errors;
    std::unique_ptr<MainWindow> main;
    std::unique_ptr<SceneWindow> panel;
    SimplifiedCabView* view;
    BindingManager* bindings;
    if (external) {
        panel = std::make_unique<SceneWindow>("test external");
        view = panel->cabView();
        bindings = panel->bindingManager();
    } else {
        main = std::make_unique<MainWindow>();
        view = main->findChild<SimplifiedCabView*>();
        bindings = main->findChild<BindingManager*>();
    }
    QVERIFY(view);
    QVERIFY(bindings);
    view->setComponentLibraryPath(dir.path());
    const auto load = [&](const QString& path) {
        return external ? panel->loadScene(path) : main->loadScene(path);
    };
    QVERIFY(load(a));
    QCOMPARE(bindings->currentFilePath(), aBindings);
    QVERIFY(bindings->addOrUpdateBinding("one", "lamp", "value"));
    QVERIFY(bindings->hasUnsavedChanges());
    const auto working = bindings->bindingsForUi();
    QPointer<QObject> old = view->objectById("lamp");
    QVERIFY(old);

    SceneFrame frame;
    QVERIFY(frame.bytes);
    ReadRanet reader;
    QVERIFY(writeFile(dir.filePath("test.rmp"),
                      "Float;one;sample;100;0;32\nFloat;two;sample;104;0;32\n"));
    QVERIFY(reader.loadSourcesFromRmp(dir.filePath("test.rmp")));
    ReadRanet::Snapshot snapshot;
    connect(&reader, &ReadRanet::newData, &reader,
            [&](const ReadRanet::Snapshot& data) { snapshot = data; });
    reader.connectToRanet(frame.name, 0);
    ++reinterpret_cast<TModelHeader*>(frame.bytes)->FrameCount;
    QVERIFY(QMetaObject::invokeMethod(&reader, "readNextFrame", Qt::DirectConnection));
    QVERIFY(snapshot.hasData());
    std::unique_ptr<ModelDataBridge> panelBridge;
    ModelDataBridge* bridge;
    if (external) {
        panelBridge = std::make_unique<ModelDataBridge>(&reader, view, bindings);
        bridge = panelBridge.get();
        panel->setBridge(bridge);
    } else bridge = main->findChild<ModelDataBridge*>();
    QVERIFY(bridge);
    bridge->onNewData(snapshot);
    QCOMPARE(old->property("value").toInt(), 7);
    QSignalSpy commits(view, &SimplifiedCabView::sceneChanged);
    QCOMPARE(load(b), succeeds);
    QCOMPARE(commits.size(), succeeds ? 1 : 0);
    bridge->onNewData(snapshot);
    if (succeeds) {
        QVERIFY(old.isNull());
        QCOMPARE(view->scenePath(), b);
        QCOMPARE(bindings->currentFilePath(), bBindings);
        QVERIFY(!bindings->hasUnsavedChanges());
        QCOMPARE(bindings->bindings().first().sourceName, outcome == "same-source" ? "one" : "two");
        QCOMPARE(view->objectById("lamp")->property("value").toInt(), outcome == "same-source" ? 7 : 9);
        QCOMPARE(view->findChild<QQuickWidget*>()->rootObject()->property("documentWidth").toInt(), 802);
        QVERIFY(errors.messages.isEmpty());
    } else {
        QVERIFY(old);
        QCOMPARE(view->objectById("lamp"), old.data());
        QCOMPARE(view->scenePath(), a);
        QCOMPARE(bindings->currentFilePath(), aBindings);
        QCOMPARE(bindings->bindingsForUi(), working);
        QVERIFY(bindings->hasUnsavedChanges());
        QCOMPARE(old->property("value").toInt(), 7);
        QCOMPARE(old->property("deliveries").toInt(), 1);
        QCOMPARE(view->getSceneItems().size(), 1);
        QVERIFY(errors.messages.join('\n').contains(QDir::toNativeSeparators(b)));
        QCOMPARE(readFile(aBindings), bindingsA);
        QCOMPARE(readFile(bBindings), previousB);
        if (outcome == "missing") QVERIFY(!QFile::exists(bBindings));
    }
    if (external) QCOMPARE(panel->scenePath(), succeeds ? b : a);
    else {
        const QString expected = QDir::toNativeSeparators(succeeds ? b : a);
        auto* path = main->findChild<QTextEdit*>("scenePath");
        QVERIFY(path);
        QCOMPARE(path->toPlainText(), expected);
    }
    QCOMPARE(bridge->cabViewsForUi().first().toMap()["scenePath"].toString(), succeeds ? b : a);
}

void BindingsTest::panelTransferKeepsWorkingBindings()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    IsolatedSettings settings;
    QVERIFY(settings.valid());
    DismissSceneErrors errors;
    QVERIFY(writeFixtureComponent(dir));
    QVERIFY(writeSceneFixture(dir, "a.json", 1));
    QVERIFY(writeSceneFixture(dir, "b.json", 2));
    QVERIFY(QDir().mkpath(dir.filePath("common_qml")));
    QVERIFY(QDir().mkpath(dir.filePath("elements")));
    QSettings("CabinaTools", "Shared").setValue("componentLibraryPath", dir.path());
    MainWindow main;
    auto view = main.findChild<SimplifiedCabView*>();
    auto bindings = main.findChild<BindingManager*>();
    auto bridge = main.findChild<ModelDataBridge*>();
    QVERIFY(view && bindings && bridge);
    view->setComponentLibraryPath(dir.path());
    const auto a = dir.filePath("a.json");
    const auto b = dir.filePath("b.json");
    QVERIFY(main.loadScene(a));
    QVERIFY(bindings->addOrUpdateBinding("one", "lamp", "value"));
    const auto customPath = dir.filePath("custom.bindings.json");
    QVERIFY(bindings->saveToJson(customPath));
    QVERIFY(bindings->addOrUpdateBinding("unsaved", "lamp", "value"));
    const auto working = bindings->bindingsForUi();
    auto* transfer = main.findChild<QAction*>("openPanel");
    QVERIFY(transfer);
    transfer->trigger();
    SceneWindow* panel = nullptr;
    for (auto widget : QApplication::topLevelWidgets())
        if (auto candidate = qobject_cast<SceneWindow*>(widget)) panel = candidate;
    QVERIFY(panel);
    QScopedPointer<SceneWindow> panelOwner(panel);
    QCOMPARE(panel->scenePath(), a);
    QVERIFY(view->scenePath().isEmpty());
    QVERIFY(bindings->bindings().isEmpty());
    QVERIFY(bindings->currentFilePath().isEmpty());
    QVERIFY(panel->bindingManager() != bindings);
    bindings = panel->bindingManager();
    QCOMPARE(bindings->currentFilePath(), customPath);
    QCOMPARE(bindings->bindingsForUi(), working);
    QVERIFY(bindings->hasUnsavedChanges());
    QVERIFY(panel->loadScene(b));
    QCOMPARE(bindings->currentFilePath(), dir.filePath("b.bindings.json"));
    QCOMPARE(bridge->cabViewsForUi().last().toMap()["scenePath"].toString(), b);
    main.close(); // Only this test window; persist into the redirected settings.
    QSettings saved("qt_cab", "CabinaViewer");
    QCOMPARE(saved.value("session/panelScenePaths").toStringList(), QStringList{b});
    QVERIFY(errors.messages.isEmpty());
}

void BindingsTest::su27CopyReportsRestorationResult()
{
    const QString source = QStringLiteral(TEST_WORKSPACE_ROOT "/confJson/Su27.json");
    QVERIFY(!source.isEmpty());
    const auto originalBytes = readFile(source);
    QVERIFY(!originalBytes.isEmpty());
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QVERIFY(writeFixtureComponent(dir));
    QVERIFY(writeSceneFixture(dir, "a.json", 1));
    QVERIFY(QDir().mkdir(dir.filePath("scene")));
    const auto copy = dir.filePath("scene/Su27.json");
    QVERIFY(QFile::copy(source, copy));
    copySceneDrawing(dir, source, copy);
    SimplifiedCabView view;
    BindingManager bindings;
    view.setComponentLibraryPath(dir.path());
    const auto a = dir.filePath("a.json");
    QVERIFY(view.loadJsonScene(a, &bindings));
    QPointer<QObject> old = view.objectById("lamp");
    const auto oldBindings = bindings.bindingsForUi();
    const auto oldPath = bindings.currentFilePath();
    view.setComponentLibraryPath(QFileInfo(source).absoluteDir().absoluteFilePath("../ComponentLibrary"));
    const bool loaded = view.loadJsonScene(copy, &bindings);
    QCOMPARE(loaded, view.restorationErrors().isEmpty());
    if (loaded) {
        QVERIFY(old.isNull());
        QCOMPARE(view.scenePath(), copy);
        QCOMPARE(bindings.currentFilePath(), dir.filePath("scene/Su27.bindings.json"));
        qInfo() << "Su27 copy restored objects:" << view.getSceneItems().size();
    } else {
        QVERIFY(old);
        QCOMPARE(view.objectById("lamp"), old.data());
        QCOMPARE(view.getSceneItems().size(), 1);
        QCOMPARE(view.scenePath(), a);
        QCOMPARE(bindings.currentFilePath(), oldPath);
        QCOMPARE(bindings.bindingsForUi(), oldBindings);
        QVERIFY(!QFile::exists(dir.filePath("scene/Su27.bindings.json")));
        qInfo().noquote() << "Su27 copy rejected without replacing A:"
                          << view.restorationErrors().mid(0, 5).join('\n');
    }
    QCOMPARE(readFile(source), originalBytes);
    qInfo() << "Su27 original SHA256:"
            << QCryptographicHash::hash(originalBytes, QCryptographicHash::Sha256).toHex();
}

void BindingsTest::newLibraryComponentAcrossModes()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QVERIFY(QDir().mkpath(dir.filePath("common_qml")));
    QVERIFY(QDir().mkpath(dir.filePath("elements/Controls/Probe")));
    QVERIFY(QFile::copy(QStringLiteral(TEST_WORKSPACE_ROOT "/ComponentLibrary/common_qml/BaseSceneComponent.qml"),
                        dir.filePath("common_qml/BaseSceneComponent.qml")));
    QVERIFY(writeFile(dir.filePath("common_qml/qmldir"),
        "module common_qml\nBaseSceneComponent 1.0 BaseSceneComponent.qml\n"));
    QVERIFY(writeFile(dir.filePath("elements/Controls/Probe/Probe.qml"), R"QML(import QtQuick
import common_qml 1.0

BaseSceneComponent {
    id: control
    width: 320
    height: 140
    my_type: "Probe"
    my_subtype: "Probe"
    componentInfo: ({ title: "Селектор пробы", description: "Выбор канала измерения",
                      interaction: "Нажмите для смены канала" })
    property int detent: 2
    property bool lit: false
    property real reading: -3
    property string legend: "Канал"
    propertySchema: ({
        detent: { type: "enum", displayName: "Режим", bindable: true, access: "readWrite",
                  values: [{label:"Резерв",value:2}, {label:"Основной",value:7}, {label:"Тест",value:11}] },
        lit: { type: "bool", displayName: "Лампа", bindable: true, access: "readOnly" },
        reading: { type: "number", displayName: "Уровень", bindable: true, access: "readOnly",
                   min: -3, max: 3, step: 2 },
        legend: { type: "string", displayName: "Подпись", bindable: false }
    })
    Rectangle {
        anchors.fill: parent
        color: "#20374c"
        radius: 10
        Text {
            anchors.centerIn: parent
            color: control.lit ? "#71f4c1" : "white"
            font.pixelSize: 24
            text: control.legend + "  " + control.detent + "    /    " + control.reading
        }
        MouseArea {
            anchors.fill: parent
            onClicked: control.commitUserProperty("detent", control.detent === 2 ? 7 : control.detent === 7 ? 11 : 2)
        }
    }
}
)QML"));
    const auto scene = dir.filePath("probe.json");
    const auto exported = qEnvironmentVariable("PANEL_CONTRACT_SCENE");
    if (exported.isEmpty()) {
        QVERIFY(writeFile(scene, R"JSON({"Probe":[{"type":"Probe","subtype":"Probe","name":"unique_54",
          "componentPath":"elements/Controls/Probe/Probe.qml","x":80,"y":50,"width":320,"height":140,
          "customProperties":{"detent":7}}]})JSON"));
    } else {
        QVERIFY(QFile::copy(exported, scene));
    }
    SimulatedSignals source;
    QVERIFY(source.start(dir));
    SimplifiedCabView view;
    view.setOperatorView(true);
    view.setComponentLibraryPath(dir.path());
    BindingManager bindings;
    QVERIFY2(view.loadJsonScene(scene, &bindings), qPrintable(view.restorationErrors().join('\n')));
    const QString id = "unique_54";
    auto* item = qobject_cast<QQuickItem*>(view.objectById(id));
    QVERIFY(item);
    QCOMPARE(item->property("detent").toInt(), 7);
    QCOMPARE(view.componentTitle(id), "Селектор пробы");
    QCOMPARE(view.componentCaption(id), "Выбор канала измерения");
    QCOMPARE(view.channels().fields(id).size(), 3);
    QCOMPARE(view.channels().dynamic().size(), 3);
    const auto* detent = view.channels().find(id, "detent");
    QVERIFY(detent);
    QCOMPARE(detent->title, "Режим");
    QCOMPARE(detent->label(7), "Основной");
    QVERIFY(!view.channels().field(id, "legend"));
    const PropertyBinding control{"one", id, "detent"};
    QVERIFY(bindings.addOrUpdateBinding(control));
    QVERIFY(bindings.issue(control, &view, source.snapshot).isEmpty());
    QVERIFY(!bindings.issue({"two", id, "lit"}, &view, source.snapshot).isEmpty());
    ModelDataBridge bridge(&source.reader, &view, &bindings);
    QSignalSpy writes(&view, &SimplifiedCabView::userPropertyChanged);
    view.resize(640, 380);
    view.show();
    view.fitPanel();
    QTest::qWait(100);
    auto* quick = view.findChild<QQuickWidget*>();
    QVERIFY(quick);
    const auto center = item->mapToScene(item->boundingRect().center()).toPoint();
    QVERIFY(quick->rect().contains(center));
    bridge.setOperatingMode(ModelDataBridge::OperatingMode::Simulation);
    bridge.setSimulationPaused(true);
    QSet<int> modes, scale;
    QSet<bool> lights;
    for (int step = 0; step < 4; ++step) {
        modes.insert(item->property("detent").toInt());
        scale.insert(item->property("reading").toInt());
        lights.insert(item->property("lit").toBool());
        if (const auto output = qEnvironmentVariable("PANEL_TEST_OUTPUT"); !output.isEmpty() && step < 2) {
            QTest::qWait(50);
            QVERIFY(view.grab().save(output + "/probe-" + QString::number(step) + ".png"));
        }
        bridge.stepSimulation();
    }
    QCOMPARE(modes, QSet<int>({2, 7, 11}));
    QCOMPARE(scale, QSet<int>({-3, -1, 1, 3}));
    QCOMPARE(lights.size(), 2);
    bridge.setOperatingMode(ModelDataBridge::OperatingMode::Read);
    bridge.onNewData(source.snapshot);
    QCOMPARE(item->property("detent").toInt(), 7);
    QTest::mouseClick(quick, Qt::LeftButton, {}, center);
    QCOMPARE(writes.count(), 0);
    QCOMPARE(item->property("detent").toInt(), 7);
    bridge.setOperatingMode(ModelDataBridge::OperatingMode::Write);
    view.setWritableProperties({{id, {"detent"}}});
    QCOMPARE(view.commandHint(id), "Нажмите для смены канала");
    QTest::mouseClick(quick, Qt::LeftButton, {}, center);
    QCOMPARE(writes.count(), 1);
    QTRY_COMPARE(source.poll().readValue("one").toFloat(), 11.f);
    QCOMPARE(source.snapshot.readValue("two").toFloat(), 9.f);
}

void BindingsTest::diagnosticsSeparateMissingMapsAndInvalidValues()
{
    QTemporaryDir dir;
    QVERIFY(writeFixtureComponent(dir));
    QVERIFY(writeSceneFixture(dir, "a.json", 1));
    SimulatedSignals source;
    QVERIFY(source.start(dir));
    SimplifiedCabView view;
    view.setComponentLibraryPath(dir.path());
    BindingManager bindings;
    QVERIFY(view.loadJsonScene(dir.filePath("a.json"), &bindings));
    QVERIFY(bindings.addOrUpdateBinding("one", "lamp", "value"));
    QVERIFY(bindings.addOrUpdateBinding("two", "lamp", "gone"));
    ModelDataBridge bridge(&source.reader, &view, &bindings);
    using Model = PanelInspectorModel;
    Model model(&bridge);
    model.setView(&view);
    QCOMPARE(model.count(Model::Errors), 1); // Unknown property even without an RMP.
    model.setFilter(Model::Errors, "свойство");
    QCOMPARE(model.rowCount(), 1);
    QCOMPARE(model.index(0, Model::Property).data(Qt::UserRole).toString(), "gone");
    QVERIFY(bindings.removeBinding("lamp", "gone"));
    bridge.onNewData(source.snapshot);
    model.refresh();
    QCOMPARE(model.count(Model::Errors), 0);
    model.setFilter(Model::Errors, {});
    bridge.onNewData(source.setValue(qQNaN()));
    model.refresh();
    QCOMPARE(model.rowCount(), 1);
    QVERIFY(model.index(0, Model::Access).data().toString().contains("число"));
    QCOMPARE(view.objectById("lamp")->property("value").toDouble(), 7.);
    bridge.onNewData(source.setValue(9));
    model.refresh();
    QCOMPARE(model.rowCount(), 0);
    QCOMPARE(view.objectById("lamp")->property("value").toDouble(), 9.);
    QVERIFY(bindings.addOrUpdateBinding({"one", "lamp", "value", true, 1, {0, 1}}));
    model.refresh();
    QCOMPARE(model.rowCount(), 1);
    QVERIFY(model.index(0, Model::Access).data().toString().contains("9"));
    bridge.onNewData(source.setValue(1));
    model.refresh();
    QCOMPARE(model.rowCount(), 0);
    QVERIFY(bindings.addOrUpdateBinding("missing", "lamp", "value"));
    model.refresh();
    QCOMPARE(model.rowCount(), 1);
    QVERIFY(model.index(0, Model::Access).data().toString().contains("missing"));
}

void BindingsTest::commandHistoryTracksQueueAndFinalResult()
{
    QTemporaryDir dir;
    QVERIFY(writeFixtureComponent(dir));
    QVERIFY(writeSceneFixture(dir, "a.json", 1));
    SimulatedSignals source;
    QVERIFY(source.start(dir));
    const auto path = dir.filePath("bit.rmp");
    QVERIFY(writeFile(path, "Bit field;button;press;100;3;1\n"));
    QVERIFY(source.reader.loadSourcesFromRmp(path));
    SimplifiedCabView view;
    view.setComponentLibraryPath(dir.path());
    BindingManager bindings;
    QVERIFY(view.loadJsonScene(dir.filePath("a.json"), &bindings));
    QVERIFY(bindings.addOrUpdateBinding({"button", "lamp", "value", false, 1, {1, 0}}));
    ModelDataBridge bridge(&source.reader, &view, &bindings);
    bridge.onNewData(source.poll());
    PanelInspectorWidget page(&bridge);
    page.setView(&view);
    auto* history = page.findChild<QTableView*>("commandTable");
    QVERIFY(history);
    auto* log = history->model();
    QAbstractItemModelTester tester(log, QAbstractItemModelTester::FailureReportingMode::QtTest);
    auto send = [&](int position) {
        emit view.userPropertyChanged("lamp", "value", position);
        QCoreApplication::sendPostedEvents(&source.reader, QEvent::MetaCall);
    };
    const auto cell = [&](int row, int column) { return log->index(row, column).data().toString(); };
    using Mode = ModelDataBridge::OperatingMode;
    send(1);
    bridge.setOperatingMode(Mode::Simulation);
    send(0);
    QCOMPARE(log->rowCount(), 0);
    bridge.setOperatingMode(Mode::Write);
    send(0);
    QCOMPARE(log->rowCount(), 1);
    QCOMPARE(cell(0, 2), "button");
    QCOMPARE(cell(0, 3), "100.3");
    QCOMPARE(cell(0, 4), "0");
    QCOMPARE(cell(0, 5), "1");
    QCOMPARE(cell(0, 6), "Записано");
    QVERIFY(source.poll().readValue("button").toBool());
    send(1);
    QCOMPARE(cell(0, 6), "В очереди");
    auto* header = reinterpret_cast<TModelHeader*>(source.frame.bytes);
    header->WriteSize = 0;
    QVERIFY(!source.poll().readValue("button").toBool());
    QCOMPARE(cell(0, 6), "Записано");
    QCOMPARE(cell(0, 5), "0");
    send(0);
    bridge.setOperatingMode(Mode::Read);
    header->WriteSize = 0;
    QVERIFY(!source.poll().readValue("button").toBool());
    QVERIFY(cell(0, 6).startsWith("Отменено"));
    bridge.setOperatingMode(Mode::Write);
    send(20);
    QVERIFY(cell(0, 6).startsWith("Отклонено"));
    QCOMPARE(log->rowCount(), 4);
    send(0);
    send(1);
    source.reader.disconnectFromRanet();
    QVERIFY(cell(0, 6).startsWith("Отменено"));
    QCOMPARE(cell(1, 6), "Записано");
    QCOMPARE(log->rowCount(), 6);
    const auto dirPath = qEnvironmentVariable("PANEL_TEST_OUTPUT");
    if (!dirPath.isEmpty()) {
        page.resize(1260, 480);
        page.show();
        page.findChild<QPushButton*>("inspectCommands")->click();
        QTest::qWait(50);
        QVERIFY(page.grab().save(dirPath + "/viewer-command-results.png"));
    }
}

void BindingsTest::commandsDoNotFollowAReplacedAddress()
{
    QTemporaryDir dir;
    QVERIFY(writeFixtureComponent(dir));
    QVERIFY(writeSceneFixture(dir, "a.json", 1));
    SimulatedSignals source;
    QVERIFY(source.start(dir));
    SimplifiedCabView view;
    view.setComponentLibraryPath(dir.path());
    BindingManager bindings;
    QVERIFY(view.loadJsonScene(dir.filePath("a.json"), &bindings));
    QVERIFY(bindings.addOrUpdateBinding("one", "lamp", "value"));
    ModelDataBridge bridge(&source.reader, &view, &bindings);
    bridge.onNewData(source.poll());
    bridge.setOperatingMode(ModelDataBridge::OperatingMode::Write);
    emit view.userPropertyChanged("lamp", "value", 22);
    const auto path = dir.filePath("moved.rmp");
    QVERIFY(writeFile(path, "Float;one;moved;104;0;32\nFloat;two;moved;100;0;32\n"));
    QVERIFY(source.reader.loadSourcesFromRmp(path));
    QCoreApplication::sendPostedEvents(&source.reader, QEvent::MetaCall);
    QCOMPARE(source.poll().readValue("one").toDouble(), 9.);
    auto* log = bridge.commandLog();
    QCOMPARE(log->index(0, CommandLogModel::Address).data().toString(), "100");
    QVERIFY(log->index(0, CommandLogModel::Status).data().toString().startsWith("Отменено"));
    bridge.onNewData(source.poll());
    emit view.userPropertyChanged("lamp", "value", 23);
    QCoreApplication::sendPostedEvents(&source.reader, QEvent::MetaCall);
    QCOMPARE(source.poll().readValue("one").toDouble(), 23.);
    QCOMPARE(log->index(0, CommandLogModel::Address).data().toString(), "104");
    QCOMPARE(log->index(0, CommandLogModel::Status).data().toString(), "Записано");
}

void BindingsTest::commandHistoryKeepsOnlyRecentRequests()
{
    CommandLogModel model;
    const auto submit = [&](int n) {
        return model.start("scene", "lamp", "lamp.value", "light", {}, n, n);
    };
    const auto old = submit(0);
    for (int i = 1; i <= CommandLogModel::Capacity; ++i)
        submit(i);
    QCOMPARE(model.rowCount(), 500);
    QCOMPARE(model.index(0, CommandLogModel::Wire).data().toInt(), 500);
    QCOMPARE(model.index(499, CommandLogModel::Wire).data().toInt(), 1);
    model.finish(old, ReadRanet::WriteResult::Written);
    const auto beforeClear = submit(99);
    model.clear();
    const auto afterClear = submit(55);
    model.finish(beforeClear, ReadRanet::WriteResult::Written, 99);
    QCOMPARE(model.rowCount(), 1);
    QCOMPARE(model.index(0, CommandLogModel::Status).data().toString(), "В очереди");
    model.finish(afterClear, ReadRanet::WriteResult::Written, 55);
    QCOMPARE(model.index(0, CommandLogModel::Wire).data().toInt(), 55);
    QCOMPARE(model.index(0, CommandLogModel::Status).data().toString(), "Записано");
}

void BindingsTest::diagnosticsOpenAndRepairBrokenBinding()
{
    IsolatedSettings isolated;
    QVERIFY(isolated.valid());
    QTemporaryDir dir;
    const auto scene = dir.filePath("Test.json");
    const auto bindings = dir.filePath("Test.bindings.json");
    QVERIFY(writeSceneFixture(dir, "Test.json", 1,
        "elements/Controls/Su30/Su30LandingGear/Su30LandingGear.qml"));
    QVERIFY(writeFile(bindings, R"([
        {"objectId":"lamp","property":"value","source":"bad_signal","readOnly":true},
        {"objectId":"removed","property":"value","source":"tbl_gears","readOnly":true}])"));
    MainWindow window(nullptr, {scene, QStringLiteral(TEST_WORKSPACE_ROOT "/ComponentLibrary"),
                                ":/debug/import/ModelKab.rmp"});
    window.resize(1024, 720);
    window.show();
    auto* bridge = window.findChild<ModelDataBridge*>();
    QTRY_VERIFY(bridge->latestSnapshot().hasSource("tbl_gears"));
    const auto button = [&](const char* name) { return window.findChild<QPushButton*>(name); };
    window.findChild<QAction*>("navNetwork")->trigger();
    auto* review = button("connectionDiagnostics");
    QVERIFY(review && review->isVisible());
    review->click();
    QVERIFY(window.findChild<QAction*>("navInspector")->isChecked());
    auto* overview = button("inspectOverview");
    QVERIFY(overview && overview->isChecked());
    const auto out = qEnvironmentVariable("PANEL_TEST_OUTPUT");
    const auto problems = [&] { return window.findChildren<QLabel*>("overviewReason"); };
    QCOMPARE(problems().size(), 2);
    QVERIFY(problems().first()->text().contains("bad_signal"));
    const auto panels = window.findChildren<QPushButton*>("overviewPanel");
    QCOMPARE(panels.size(), 2);
    QVERIFY(panels.first()->isEnabled() && !panels.last()->isEnabled());
    QVERIFY(problems().first()->isVisible() && problems().last()->isVisible());
    QVERIFY(panels.first()->isVisible() && button("overviewEdit")->isVisible());
    QTRY_VERIFY(!problems().last()->visibleRegion().isEmpty());
    if (!out.isEmpty()) QVERIFY(window.grab().save(out + "/overview-broken.png"));
    QTest::mouseClick(panels.first(), Qt::LeftButton);
    QVERIFY(window.findChild<QAction*>("navPanel")->isChecked());
    QCOMPARE(window.findChild<SimplifiedCabView*>()->highlightedObjectId(), "lamp");
    window.findChild<QAction*>("navInspector")->trigger();
    QVERIFY(overview->isChecked());
    button("inspectSignals")->click();
    window.findChild<QButtonGroup*>("inspectFilters")->button(PanelInspectorModel::Errors)->click();
    auto* table = window.findChild<QTableView*>("signalTable");
    auto* model = table->model();
    QCOMPARE(model->rowCount(), 2);
    table->selectRow(1);
    QVERIFY(!button("inspectPanel")->isEnabled());
    table->selectRow(0);
    QVERIFY(button("inspectPanel")->isEnabled());
    if (!out.isEmpty()) {
        QTest::qWait(60);
        QVERIFY(window.grab().save(out + "/viewer-broken.png"));
    }
    QVERIFY(!table->isColumnHidden(PanelInspectorModel::WireValue));
    QVERIFY(!table->isColumnHidden(PanelInspectorModel::PanelValue));
    auto* reason = window.findChild<QLabel*>("signalAdvice");
    QVERIFY(reason && reason->isVisible());
    QVERIFY(reason->text().contains(model->index(0, PanelInspectorModel::Access).data().toString()));
    QTRY_VERIFY(!reason->visibleRegion().isEmpty());
    button("inspectAudit")->click();
    QCOMPARE(window.findChild<QFrame*>("auditBanner")->property("tone").toString(), "error");
    QCOMPARE(model->rowCount(), 2);
    QVERIFY(reason->text().contains("bad_signal"));
    QCOMPARE(button("inspectEdit")->text(), "Исправить привязку");
    if (!out.isEmpty()) QVERIFY(window.grab().save(out + "/audit-broken.png"));
    overview->click();
    QTest::mouseClick(button("overviewEdit"), Qt::LeftButton);
    auto* source = window.findChild<QLabel*>("bindingSource");
    QVERIFY(source);
    QCOMPARE(source->text(), QString("bad_signal"));
    QVERIFY(!button("saveBinding")->isEnabled());
    QTest::mouseClick(button("chooseSignal"), Qt::LeftButton);
    QTRY_VERIFY(QApplication::activeModalWidget());
    auto* search = QApplication::activeModalWidget()->findChild<QLineEdit*>("sourceSearch");
    QVERIFY(search);
    search->setText("tbl_gears");
    // tbl_gears_kab2 also matches. Select the intended row explicitly.
    QVERIFY(!button("pickSource")->isEnabled());
    auto* results = QApplication::activeModalWidget()->findChild<QTableWidget*>("sourceResults");
    QVERIFY(results);
    const auto matches = results->findItems("tbl_gears", Qt::MatchExactly);
    QCOMPARE(matches.size(), 1);
    auto* item = matches.first();
    QTRY_VERIFY(!results->visualItemRect(item).isEmpty());
    QTest::mouseClick(results->viewport(), Qt::LeftButton, Qt::NoModifier, results->visualItemRect(item).center());
    QVERIFY(button("pickSource")->isEnabled());
    QTest::mouseClick(button("pickSource"), Qt::LeftButton);
    QTRY_VERIFY(!QApplication::activeModalWidget());
    QCOMPARE(source->text(), QString("tbl_gears"));
    QVERIFY(button("saveBinding")->isEnabled());
    QVERIFY(readFile(bindings).contains("bad_signal"));
    button("saveBinding")->click();
    window.findChild<QAction*>("navInspector")->trigger();
    QVERIFY(overview->isChecked());
    QTRY_COMPARE(problems().size(), 1);
    QTRY_VERIFY(!problems().first()->visibleRegion().isEmpty());
    QVERIFY(!button("overviewPanel")->isEnabled());
    button("inspectSignals")->click();
    QTRY_COMPARE(model->rowCount(), 1);
    QCOMPARE(model->index(0, PanelInspectorModel::Component).data(Qt::UserRole).toString(), "removed");
    BindingManager saved;
    QVERIFY(saved.loadFromJson(bindings));
    QCOMPARE(saved.lookup("lamp", "value").sourceName, "tbl_gears");
    QVERIFY(!bridge->latestSnapshot().hasData());
}

void BindingsTest::inspectorUpdatesOnlyChangedCells()
{
    QTemporaryDir dir;
    QVERIFY(writeFixtureComponent(dir));
    QVERIFY(writeSceneFixture(dir, "a.json", 1));
    SimulatedSignals source;
    QVERIFY(source.start(dir));
    SimplifiedCabView view;
    view.setComponentLibraryPath(dir.path());
    BindingManager bindings;
    const auto scene = dir.filePath("a.json");
    QVERIFY(view.loadJsonScene(scene, &bindings));
    QVERIFY(view.channels().field("lamp", "value"));
    QVERIFY(!view.channels().find("lamp", "value"));
    QVERIFY(bindings.addOrUpdateBinding("one", "lamp", "value"));
    ModelDataBridge bridge(&source.reader, &view, &bindings);
    bridge.onNewData(source.snapshot);

    using Model = PanelInspectorModel;
    Model model(&bridge);
    QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
    model.setView(&view);
    QCOMPARE(model.rowCount(), 1);
    const auto cell = [&](int column) { return model.index(0, column).data().toString(); };
    QCOMPARE(cell(Model::Address), "100");
    QCOMPARE(cell(Model::WireValue), "7");
    QCOMPARE(cell(Model::PanelValue), "7");
    QVERIFY(!model.index(0, Model::WireValue).data(Qt::BackgroundRole).isValid());
    QPersistentModelIndex saved = model.index(0, Model::Component);
    QSignalSpy resets(&model, &QAbstractItemModel::modelReset);
    QSignalSpy changes(&model, &QAbstractItemModel::dataChanged);
    for (int i = 0; i < 10; ++i) {
        bridge.onNewData(source.poll());
        model.refresh();
    }
    QCOMPARE(changes.size(), 0);
    QCOMPARE(resets.size(), 0);

    bridge.onNewData(source.setValue(11));
    model.refresh();
    QCOMPARE(cell(Model::WireValue), "11");
    QCOMPARE(cell(Model::PanelValue), "11");
    QCOMPARE(changes.size(), 1);
    const auto both = changes.takeFirst();
    QCOMPARE(both.at(0).toModelIndex(), model.index(0, Model::WireValue));
    QCOMPARE(both.at(1).toModelIndex(), model.index(0, Model::PanelValue));
    QVERIFY(model.index(0, Model::WireValue).data(Qt::BackgroundRole).isValid());
    QVERIFY(model.index(0, Model::PanelValue).data(Qt::BackgroundRole).isValid());
    QTest::qWait(1000);
    model.refresh();
    QVERIFY(!model.index(0, Model::WireValue).data(Qt::BackgroundRole).isValid());
    QVERIFY(!model.index(0, Model::PanelValue).data(Qt::BackgroundRole).isValid());
    changes.clear();
    QVERIFY(view.setObjectCustomProperty("lamp", "value", 13));
    model.refresh();
    QCOMPARE(changes.size(), 1);
    const auto panel = changes.takeFirst();
    QCOMPARE(panel.at(0).toModelIndex(), model.index(0, Model::PanelValue));
    QCOMPARE(panel.at(1).toModelIndex(), model.index(0, Model::PanelValue));
    QCOMPARE(cell(Model::WireValue), "11");
    QCOMPARE(cell(Model::PanelValue), "13");
    QVERIFY(!model.index(0, Model::WireValue).data(Qt::BackgroundRole).isValid());
    QVERIFY(model.index(0, Model::PanelValue).data(Qt::BackgroundRole).isValid());
    QCOMPARE(resets.size(), 0);
    QVERIFY(saved.isValid());

    // Same names and count, different addresses. Cached metadata must be replaced.
    const auto moved = dir.filePath("moved.rmp");
    QVERIFY(writeFile(moved, "Float;one;moved;104;0;32\nFloat;two;sample;100;0;32\n"));
    QVERIFY(source.reader.loadSourcesFromRmp(moved));
    bridge.onNewData(source.poll());
    model.refresh();
    QCOMPARE(resets.size(), 1);
    QCOMPARE(cell(Model::Address), "104");
    QCOMPARE(cell(Model::WireValue), "9");
    QCOMPARE(cell(Model::PanelValue), "9");
    QVERIFY(bindings.addOrUpdateBinding("two", "lamp", "value"));
    model.refresh();
    QCOMPARE(cell(Model::Signal), "two");
    QCOMPARE(cell(Model::Address), "100");
    QCOMPARE(cell(Model::PanelValue), "11");
    view.clearScene();
    model.refresh();
    QCOMPARE(model.count(Model::Errors), 1);
    QCOMPARE(cell(Model::PanelValue), "—");
    QVERIFY(!model.index(0, 0).data(Model::OnPanelRole).toBool());
    QVERIFY(view.loadJsonScene(scene));
    model.refresh();
    QCOMPARE(model.count(Model::Errors), 0);
    QCOMPARE(cell(Model::PanelValue), "11");
    QVERIFY(model.index(0, 0).data(Model::OnPanelRole).toBool());
    bridge.removeCabView(&view);
    model.refresh();
    QCOMPARE(model.rowCount(), 0);
}

void BindingsTest::documentsIsolateIdenticalComponentIds()
{
    QTemporaryDir dir;
    QVERIFY(writeFixtureComponent(dir));
    QVERIFY(writeSceneFixture(dir, "a.json", 1));
    QVERIFY(writeSceneFixture(dir, "b.json", 2));
    SimulatedSignals source;
    QVERIFY(source.start(dir));
    SceneWindow a("a"), b("b");
    for (auto* panel : { &a, &b }) {
        panel->cabView()->setComponentLibraryPath(dir.path());
        QVERIFY(panel->loadScene(dir.filePath(panel->viewName() + ".json")));
        QVERIFY(panel->bindingManager()->addOrUpdateBinding(panel == &a ? "one" : "two", "lamp", "value"));
        QVERIFY(panel->bindingManager()->save());
    }
    const auto originalA = readFile(dir.filePath("a.bindings.json"));
    ModelDataBridge bridge(&source.reader, a.cabView(), a.bindingManager());
    bridge.addCabView(b.cabView(), b.viewName(), b.bindingManager());
    bridge.onNewData(source.snapshot);
    QCOMPARE(a.cabView()->objectById("lamp")->property("value").toInt(), 7);
    QCOMPARE(b.cabView()->objectById("lamp")->property("value").toInt(), 9);
    PanelInspectorModel inspector(&bridge);
    inspector.setView(a.cabView());
    QCOMPARE(inspector.index(0, PanelInspectorModel::Signal).data().toString(), "one");
    inspector.setView(b.cabView());
    QCOMPARE(inspector.index(0, PanelInspectorModel::Signal).data().toString(), "two");
    QSignalSpy resets(&inspector, &QAbstractItemModel::modelReset);
    QVERIFY(a.loadScene(dir.filePath("a.json")));
    inspector.refresh();
    QCOMPARE(resets.size(), 0);
    bridge.setOperatingMode(ModelDataBridge::OperatingMode::Write);
    b.cabView()->userPropertyChanged("lamp", "value", 42);
    QTRY_COMPARE(source.poll().readValue("two").toFloat(), 42.f);
    QCOMPARE(source.snapshot.readValue("one").toFloat(), 7.f);
    QVERIFY(b.bindingManager()->removeBinding("lamp", "value"));
    QVERIFY(b.bindingManager()->save());
    QCOMPARE(readFile(dir.filePath("a.bindings.json")), originalA);
    QCOMPARE(a.bindingManager()->lookup("lamp", "value").sourceName, "one");
}

void BindingsTest::constantSignalReplaysToNewRecipients()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QVERIFY(writeFixtureComponent(dir));
    QVERIFY(writeSceneFixture(dir, "a.json", 1));
    SimulatedSignals source;
    QVERIFY(source.start(dir));
    SimplifiedCabView view;
    view.setComponentLibraryPath(dir.path());
    BindingManager bindings;
    QVERIFY(bindings.addOrUpdateBinding("one", "lamp", "value"));
    ModelDataBridge bridge(&source.reader, &view, &bindings);
    bridge.onNewData(source.snapshot); // Signal is already 7 before any scene exists.
    const auto scene = dir.filePath("a.json");
    QVERIFY(view.loadJsonScene(scene));
    auto lamp = view.objectById("lamp");
    QVERIFY(lamp);
    QCOMPARE(lamp->property("value").toInt(), 7); // No new frame is sent here.
    QCOMPARE(lamp->property("deliveries").toInt(), 1);
    QPointer<QObject> previous = lamp;
    QVERIFY(view.loadJsonScene(scene));
    QVERIFY(previous.isNull());
    lamp = view.objectById("lamp");
    QCOMPARE(lamp->property("value").toInt(), 7);
    QCOMPARE(lamp->property("deliveries").toInt(), 1);

    SceneWindow panel("constant signal panel");
    panel.cabView()->setComponentLibraryPath(dir.path());
    QVERIFY(panel.loadScene(scene));
    bridge.addCabView(panel.cabView(), panel.viewName(), &bindings);
    auto second = panel.cabView()->objectById("lamp");
    QCOMPARE(second->property("value").toInt(), 7);
    QCOMPARE(second->property("deliveries").toInt(), 1);
    QCOMPARE(lamp->property("deliveries").toInt(), 1);
    for (int i = 0; i < 3; ++i) bridge.onNewData(source.snapshot);
    QCOMPARE(lamp->property("deliveries").toInt(), 1);
    QCOMPARE(second->property("deliveries").toInt(), 1);
    QSignalSpy updates(lamp, SIGNAL(customPropertiesChanged()));
    bridge.onNewData(source.setValue(11));
    QCOMPARE(updates.size(), 1); // The QML setter owns its property bag.
    QCOMPARE(lamp->property("customProperties").toMap().value("value").toInt(), 11);
    QCOMPARE(lamp->property("value").toInt(), 11);
    QCOMPARE(second->property("value").toInt(), 11);
    QCOMPARE(lamp->property("deliveries").toInt(), 2);
    QCOMPARE(second->property("deliveries").toInt(), 2);
    lamp->setProperty("value", 99);
    view.userPropertyChanged("lamp", "value", 99);
    bridge.onNewData(source.snapshot);
    QCOMPARE(lamp->property("value").toInt(), 11);
    QCOMPARE(lamp->property("deliveries").toInt(), 3);
    QCOMPARE(second->property("deliveries").toInt(), 2);
    bridge.onNewData(source.snapshot);
    QCOMPARE(lamp->property("deliveries").toInt(), 3);
    QCOMPARE(second->property("deliveries").toInt(), 2);
}

void BindingsTest::failedDeliveryRetriesWithoutUpdatingOtherViews()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QVERIFY(writeFixtureComponent(dir));
    QVERIFY(writeSceneFixture(dir, "a.json", 1));
    SimulatedSignals source;
    QVERIFY(source.start(dir));
    SimplifiedCabView working, pending;
    working.setComponentLibraryPath(dir.path());
    pending.setComponentLibraryPath(dir.path());
    const auto scene = dir.filePath("a.json");
    QVERIFY(working.loadJsonScene(scene));
    BindingManager bindings;
    QVERIFY(bindings.addOrUpdateBinding("one", "lamp", "value"));
    ModelDataBridge bridge(&source.reader, &working, &bindings);
    bridge.addCabView(&pending, "pending", &bindings);
    bridge.onNewData(source.snapshot);
    auto first = working.objectById("lamp");
    QCOMPARE(first->property("value").toInt(), 7);
    QCOMPARE(first->property("deliveries").toInt(), 1);
    QVERIFY(!pending.setObjectCustomProperty("lamp", "value", 7));
    {
        // Defer the scene notification to isolate retrying the failed delivery
        // on the next identical frame, without a scene-triggered cache reset.
        const QSignalBlocker deferSceneNotification(&pending);
        QVERIFY(pending.loadJsonScene(scene));
    }
    auto second = pending.objectById("lamp");
    QCOMPARE(second->property("value").toInt(), 1);
    bridge.onNewData(source.snapshot);
    QCOMPARE(second->property("value").toInt(), 7);
    QCOMPARE(second->property("deliveries").toInt(), 1);
    QCOMPARE(first->property("deliveries").toInt(), 1);
    bridge.onNewData(source.snapshot);
    QCOMPARE(second->property("deliveries").toInt(), 1);
    QCOMPARE(first->property("deliveries").toInt(), 1);
}

void BindingsTest::removedViewDoesNotReceiveOrRetainDelivery()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QVERIFY(writeFixtureComponent(dir));
    QVERIFY(writeSceneFixture(dir, "a.json", 1));
    SimulatedSignals source;
    QVERIFY(source.start(dir));
    SimplifiedCabView working;
    working.setComponentLibraryPath(dir.path());
    const auto scene = dir.filePath("a.json");
    QVERIFY(working.loadJsonScene(scene));
    BindingManager bindings;
    QVERIFY(bindings.addOrUpdateBinding("one", "lamp", "value"));
    ModelDataBridge bridge(&source.reader, &working, &bindings);
    bridge.onNewData(source.snapshot);
    auto panel = std::make_unique<SceneWindow>("lifecycle panel");
    panel->cabView()->setComponentLibraryPath(dir.path());
    QVERIFY(panel->loadScene(scene));
    bridge.addCabView(panel->cabView(), panel->viewName(), &bindings);
    bridge.onNewData(source.snapshot);
    QCOMPARE(working.objectById("lamp")->property("deliveries").toInt(), 1);
    bridge.removeCabView(panel->cabView());
    QVERIFY(panel->loadScene(scene));
    auto lamp = panel->cabView()->objectById("lamp");
    QCOMPARE(lamp->property("deliveries").toInt(), 0);
    bridge.onNewData(source.snapshot);
    QCOMPARE(lamp->property("value").toInt(), 1);
    QCOMPARE(working.objectById("lamp")->property("deliveries").toInt(), 1);
    bridge.addCabView(panel->cabView(), panel->viewName(), &bindings);
    QCOMPARE(lamp->property("value").toInt(), 7);
    QCOMPARE(lamp->property("deliveries").toInt(), 1);
    panel.reset();
    QCOMPARE(bridge.cabViewsForUi().size(), 1);
    bridge.onNewData(source.setValue(12));
    QCOMPARE(working.objectById("lamp")->property("value").toInt(), 12);
}

void BindingsTest::rejectedPropertyWriteIsNotSuccessfulDelivery()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QVERIFY(writeFile(dir.filePath("ReadOnly.qml"), R"(
import QtQuick
Item {
    readonly property real value: 1
    property var customProperties: ({"value": 1})
    signal userPropertyChanged(string propertyName, var value)
    function setCustomProperty(name, v) {}
})"));
    QVERIFY(writeSceneFixture(dir, "a.json", 1, "ReadOnly.qml"));
    SimplifiedCabView view;
    view.setComponentLibraryPath(dir.path());
    QVERIFY(view.loadJsonScene(dir.filePath("a.json")));
    auto lamp = view.objectById("lamp");
    QVERIFY(lamp);
    const auto properties = lamp->property("customProperties");
    QVERIFY(!view.setObjectCustomProperty("lamp", "value", 7));
    QCOMPARE(lamp->property("value").toInt(), 1);
    QCOMPARE(lamp->property("customProperties"), properties);
}

QTEST_MAIN(BindingsTest)
#include "tst_bindings.moc"
