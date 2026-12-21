#include <QComboBox>
#include <QCheckBox>
#include <QtTest>
#include <QTemporaryDir>
#include <QMessageBox>
#include <QTimer>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSettings>
#include <QCryptographicHash>
#include <cstring>
#include <QScopeGuard>
#include "bindingmanager.h"
#include "bindingeditorwidget.h"
#include "mainwindow.h"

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
    QString name = "QtCabSceneTest_" + QUuid::createUuid().toString(QUuid::Id128);
    HANDLE handle = CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE,
                                      0, 131072, name.toLatin1().constData());
    char* bytes = handle ? static_cast<char*>(MapViewOfFile(
        handle, FILE_MAP_ALL_ACCESS, 0, 0, 131072)) : nullptr;
    SceneFrame()
    {
        if (bytes) {
            std::memset(bytes, 0, 131072);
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
    void constantSignalReplaysToNewRecipients();
    void failedDeliveryRetriesWithoutUpdatingOtherViews();
    void removedViewDoesNotReceiveOrRetainDelivery();
    void rejectedPropertyWriteIsNotSuccessfulDelivery();
    void portableLibraryOverridesSharedSettings();
    void simulationStartsInIsolationAndRestarts();
};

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
    MainWindow window(nullptr, QStringLiteral(TEST_MODEL_KAB));
    window.show();
    auto* view = window.findChild<SimplifiedCabView*>();
    auto* bridge = window.findChild<ModelDataBridge*>();
    auto* button = window.findChild<QPushButton*>("ranetConnection");
    QVERIFY(view && bridge && button);
    auto* mode = window.findChild<QComboBox*>("operatingMode");
    QVERIFY(mode);
    QTRY_VERIFY(bridge->latestSnapshot().automaticTimeMs() >= 0 && mode->isEnabled());
    QCOMPARE(bridge->operatingMode(), ModelDataBridge::OperatingMode::Read);
    auto* filter = window.findChild<QCheckBox*>("signalsOnly");
    QVERIFY(filter && filter->isEnabled());
    filter->click();
    QVERIFY(view->signalsOnly());
    mode->setCurrentIndex(1);
    QTRY_COMPARE(bridge->operatingMode(), ModelDataBridge::OperatingMode::Write);
    QVERIFY(!filter->isChecked() && !filter->isEnabled());
    QVERIFY(!view->signalsOnly());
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
    button->click();
    QTRY_VERIFY(!bridge->latestSnapshot().hasData() && button->isEnabled());
    QCOMPARE(bridge->operatingMode(), ModelDataBridge::OperatingMode::Read);
    button->click();
    QTRY_VERIFY(bridge->latestSnapshot().automaticTimeMs() >= 0 && mode->isEnabled());
    QCOMPARE(bridge->operatingMode(), ModelDataBridge::OperatingMode::Read);
    QVERIFY(bridge->latestSnapshot().hasData());
    QVERIFY(filter->isEnabled());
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
    QTest::addColumn<bool>("invalidJson");
    QTest::newRow("missing") << false;
    QTest::newRow("invalid-json") << true;
}

void BindingsTest::failedOpenPreservesDataAndBlocksOldPath()
{
    QFETCH(bool, invalidJson);
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const auto a = dir.filePath("a.json");
    const auto b = dir.filePath("b.json");
    QVERIFY(writeFile(a, original));
    if (invalidJson) QVERIFY(writeFile(b, "{broken"));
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
    BindingEditorWidget* editor = nullptr;
    for (auto widget : QApplication::topLevelWidgets())
        if (auto candidate = qobject_cast<BindingEditorWidget*>(widget)) editor = candidate;
    QVERIFY(editor);
    QScopedPointer<BindingEditorWidget> editorOwner(editor);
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
    editor->addOrUpdateRequested("unsaved", "lamp", "on");
    QCoreApplication::processEvents();
    dismiss.stop();
    QVERIFY2(errorText.contains(QDir::toNativeSeparators(path)), qPrintable(errorText));
    QCOMPARE(readFile(path), original);
    QCOMPARE(manager->bindings().first().sourceName, "unsaved");
    QVERIFY(manager->hasUnsavedChanges());
    bool unsavedLabel = false;
    for (auto label : window.findChildren<QLabel*>())
        unsavedLabel |= label->text().contains(QString::fromUtf8("не сохран"));
    QVERIFY(unsavedLabel);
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
                QString("nested-structure"), QString("invalid-record"),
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
        const QString expected = "Scene: " + (succeeds ? b : a);
        bool correctLabel = false;
        for (auto label : main->findChildren<QLabel*>()) correctLabel |= label->text() == expected;
        QVERIFY(correctLabel);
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
    QPushButton* transfer = nullptr;
    for (auto button : main.findChildren<QPushButton*>())
        if (button->text().startsWith("4. ")) transfer = button;
    QVERIFY(transfer);
    transfer->click();
    SceneWindow* panel = nullptr;
    for (auto widget : QApplication::topLevelWidgets())
        if (auto candidate = qobject_cast<SceneWindow*>(widget)) panel = candidate;
    QVERIFY(panel);
    QScopedPointer<SceneWindow> panelOwner(panel);
    QCOMPARE(panel->scenePath(), a);
    QVERIFY(view->scenePath().isEmpty());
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
    // Preserve the drawing's relative location in the temporary copy too.
    const auto groups = QJsonDocument::fromJson(originalBytes).object();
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
    bridge.addCabView(panel.cabView(), panel.viewName(), panel.scenePath());
    auto second = panel.cabView()->objectById("lamp");
    QCOMPARE(second->property("value").toInt(), 7);
    QCOMPARE(second->property("deliveries").toInt(), 1);
    QCOMPARE(lamp->property("deliveries").toInt(), 1);
    for (int i = 0; i < 3; ++i) bridge.onNewData(source.snapshot);
    QCOMPARE(lamp->property("deliveries").toInt(), 1);
    QCOMPARE(second->property("deliveries").toInt(), 1);
    bridge.onNewData(source.setValue(11));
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
    bridge.addCabView(&pending, "pending", "");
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
    bridge.addCabView(panel->cabView(), panel->viewName(), scene);
    bridge.onNewData(source.snapshot);
    QCOMPARE(working.objectById("lamp")->property("deliveries").toInt(), 1);
    bridge.removeCabView(panel->cabView());
    QVERIFY(panel->loadScene(scene));
    auto lamp = panel->cabView()->objectById("lamp");
    QCOMPARE(lamp->property("deliveries").toInt(), 0);
    bridge.onNewData(source.snapshot);
    QCOMPARE(lamp->property("value").toInt(), 1);
    QCOMPARE(working.objectById("lamp")->property("deliveries").toInt(), 1);
    bridge.addCabView(panel->cabView(), panel->viewName(), scene);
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
