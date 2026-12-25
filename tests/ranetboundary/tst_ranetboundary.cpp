#include <QtTest>
#include <QTemporaryDir>
#include <QProcess>
#include <QUuid>
#include <QThread>
#include <cstring>
#include "readranet.h"
#include "modeldatabridge.h"
#include "panelinspectormodel.h"

class Mapping
{
public:
    QString name = "RanetBoundaryTest_" + QUuid::createUuid().toString(QUuid::Id128);
    static constexpr DWORD size = 9 * sizeof(TCommonModel);
    HANDLE handle = CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE,
                                      0, size, name.toLatin1().constData());
    char* bytes = handle ? static_cast<char*>(MapViewOfFile(
        handle, FILE_MAP_ALL_ACCESS, 0, 0, size)) : nullptr;
    Mapping() { if (bytes) std::memset(bytes, 0, size); }
    void produce(int slot = 0)
    {
        auto* h = reinterpret_cast<TModelHeader*>(bytes + slot * sizeof(TCommonModel));
        h->ModelIndex = slot;
        ++h->FrameCount;
    }
    ~Mapping() { if (bytes) UnmapViewOfFile(bytes); if (handle) CloseHandle(handle); }
};

class Worker
{
public:
    QThread thread;
    ReadRanet* reader = new ReadRanet;
    Worker()
    {
        reader->moveToThread(&thread);
        QObject::connect(&thread, &QThread::finished, reader, &QObject::deleteLater);
        thread.start();
    }
    ~Worker()
    {
        QMetaObject::invokeMethod(reader, &ReadRanet::disconnectFromRanet,
                                  Qt::BlockingQueuedConnection);
        thread.quit();
        thread.wait();
    }
    template<typename F> void run(F function)
    {
        QMetaObject::invokeMethod(reader, function, Qt::BlockingQueuedConnection);
    }
};

static QString writeRmp(const QTemporaryDir& dir, const QByteArray& data,
                        const QString& name = "sources.rmp")
{
    QFile file(dir.filePath(name));
    if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size())
        return {};
    return file.fileName();
}

static ReadRanet::Snapshot poll(ReadRanet& reader)
{
    ReadRanet::Snapshot result;
    const auto connection = QObject::connect(&reader, &ReadRanet::newData,
        &reader, [&result](const ReadRanet::Snapshot& snapshot) { result = snapshot; });
    QMetaObject::invokeMethod(&reader, "readNextFrame", Qt::DirectConnection);
    QObject::disconnect(connection);
    return result;
}

class RanetBoundaryTest : public QObject
{
    Q_OBJECT
private slots:
    void offlineSimulationCoversScene();
    void rejectedBatchKeepsCatalog();
    void bitOffsetsRelativeToWord();
    void repeatedNamesRequireAddress();
    void cockpitSignalCompatibility();
    void sidePanelWireCodes();
    void readsPackedIndicatorFields();
    void packedIndicatorsReachIndependentBindings();
    void simulatedDisplaysAndFeedback();
    void separateModelDisconnectAndRestart();
    void lostFramesRevokeWritesUntilManualRearm();
    void commandsDoNotHideProducerFrames();
    void busyWriterDoesNotRecoverOldQueue();
    void sameMappingDoesNotReuseWritePermission();
    void modelKabAddressDriftAndOverlappingWriters();
    void automaticPanelReplaysThroughOrdinaryReader();
    void liveIndicatorSourcesWhenAvailable();
    void rejectsMalformedOffset();
    void rejectsMalformedOffset_data();
    void oversizedLayoutDoesNotPublish();
    void scalarBounds_data();
    void scalarBounds();
    void bitWritePreservesOtherBitsAndBusy();
    void flagsStillBlockWrites_data();
    void flagsStillBlockWrites();
    void queuedSnapshotSurvivesDisconnectAndUpdatesBinding();
    void reloadKeepsEachSnapshotsCatalog();
    void repeatedConnectUsesSelectedModel();
    void failedConnectAndDisconnectedWrites();
};

void RanetBoundaryTest::offlineSimulationCoversScene()
{
    SimplifiedCabView view;
    view.setComponentLibraryPath(QStringLiteral(TEST_WORKSPACE_ROOT "/ComponentLibrary"));
    QVERIFY(view.loadJsonScene(QStringLiteral(TEST_WORKSPACE_ROOT "/confJson/Su27.json")));
    ReadRanet worker;
    BindingManager bindings;
    ModelDataBridge bridge(&worker, &view, &bindings);
    QSignalSpy writes(&view, &SimplifiedCabView::userPropertyChanged);
    bridge.setOperatingMode(ModelDataBridge::OperatingMode::Simulation);
    bridge.setSimulationPaused(true);
    QSet<QString> active;
    QMap<QPair<QString, QString>, QSet<double>> seen;
    for (int step = 0; step < 40; ++step) {
        for (const auto& ch : view.channels().dynamic()) {
            active.insert(ch.id);
            auto* item = view.objectById(ch.id);
            seen[{ ch.id, ch.key }].insert(item->property(ch.key.toUtf8()).toDouble());
        }
        bridge.stepSimulation();
    }
    QStringList missed;
    for (const auto& ch : view.channels().dynamic()) {
        auto values = seen.value({ ch.id, ch.key });
        if (values.size() < 2)
            missed << ch.id + "." + ch.key;
        if (ch.positions.isEmpty() && (!values.contains(ch.minimum) || !values.contains(ch.maximum)))
            missed << ch.id + "." + ch.key + " endpoints";
        for (const auto& choice : ch.positions)
            if (!values.contains(choice.value.toDouble()))
                missed << ch.id + "." + ch.key + " " + choice.label;
    }
    qInfo() << "Offline cycle" << active.size() << seen.size() << "missing" << missed;
    QCOMPARE(active.size(), 64);
    QCOMPARE(seen.size(), 147);
    QVERIFY2(missed.isEmpty(), qPrintable(missed.join(", ")));
    QVERIFY(!worker.isConnected());
    QCOMPARE(writes.count(), 0);
    QCOMPARE(bridge.simulationMs(), 40000);
    bridge.setOperatingMode(ModelDataBridge::OperatingMode::Read);
}

void RanetBoundaryTest::rejectedBatchKeepsCatalog()
{
    QTemporaryDir tmp;
    ReadRanet reader;
    const auto first = writeRmp(tmp, "Float;old;sample;128;0;32\n", "a.rmp");
    const auto second = writeRmp(tmp, "Float;new;sample;128;0;32\n", "b.rmp");
    reader.loadSourcesFromRmpFiles({ first });
    QVERIFY(reader.hasSource("old"));
    const auto empty = writeRmp(tmp, "// no signals\n", "empty.rmp");
    const auto invalid = writeRmp(tmp, "Model index=8\nFloat;bad;sample;-1;0;32\n", "bad.rmp");
    const auto outside = writeRmp(tmp, "Bit field;lamp;sample;65535;8;1\n", "outside.rmp");
    const auto index = writeRmp(tmp, "Model index=abc\nFloat;value;sample;100;0;32\n", "index.rmp");
    QSignalSpy result(&reader, &ReadRanet::catalogResult);
    const QMap<QString, QString> errors {
        {tmp.filePath("missing.rmp"), "открыть"},
        {empty, "сигналов"},
        {invalid, "строка 2"},
        {outside, "65536"},
        {index, "индекс"},
        {writeRmp(tmp, "Float;x;sample;1\n", "short.rmp"), "полей"},
        {writeRmp(tmp, "Custom;x;sample;1;0;1\n", "unknown.rmp"), "Custom"},
        {writeRmp(tmp, "Bit field;x;sample;100;-1;1\n", "bit.rmp"), "битах"},
        {writeRmp(tmp, "Bit field;x;sample;100;0;33\n", "width.rmp"), "33"},
        {writeRmp(tmp, "Bit field;x;sample;100;2147483647;1\n", "huge.rmp"), "65536"}
    };
    for (const auto& [file, reason] : errors.asKeyValueRange()) {
        reader.loadSourcesFromRmpFiles({ second, file });
        QCOMPARE(result.size(), 1);
        const auto error = result.takeFirst().at(1).toString();
        QVERIFY2(error.contains(QFileInfo(file).fileName()), qPrintable(error));
        QVERIFY2(error.contains(reason, Qt::CaseInsensitive), qPrintable(error));
        QVERIFY(error.contains("Предыдущий набор сохранён"));
        QVERIFY(reader.hasSource("old"));
        QVERIFY(!reader.hasSource("new"));
    }
    reader.loadSourcesFromRmpFiles({ second, first });
    QCOMPARE(result.size(), 1);
    QVERIFY(result.takeFirst().at(1).toString().isEmpty());
    QVERIFY(reader.hasSource("new"));
    QVERIFY(reader.hasSource("old"));
    reader.loadSourcesFromRmpFiles({invalid}, true);
    const auto error = result.takeFirst().at(1).toString();
    QVERIFY(error.contains("строка 2") && error.contains("bad") && error.contains("-1"));
    QVERIFY(!error.contains("Предыдущий набор"));
    QVERIFY(!reader.hasSource("old"));
}

void RanetBoundaryTest::bitOffsetsRelativeToWord()
{
    QTemporaryDir tmp;
    const auto path = writeRmp(tmp,
        "Bit field;mode;mode;398;6;3\n"
        "Bit field;lock;lock;398;9;1\n"
        "Bit field;laser;laser;398;10;1\n"
        "Bit field;display;display;398;11;2\n"
        "Bit field;lock;lock;399;1;1\n");
    ReadRanet reader;
    QSignalSpy result(&reader, &ReadRanet::catalogResult);
    reader.loadSourcesFromRmpFiles({path});
    QCOMPARE(result.size(), 1);
    const auto error = result.takeFirst().at(1).toString();
    QVERIFY2(error.isEmpty(), qPrintable(error));
    Mapping memory;
    QVERIFY(memory.bytes);
    reader.connectToRanet(memory.name, 0);
    memory.bytes[398] = char(0x40);
    memory.bytes[399] = char(0x13);
    memory.produce();
    const auto snapshot = poll(reader);
    QCOMPARE(snapshot.sourceCount(), 4);
    QCOMPARE(snapshot.sourceInfo("lock").value("address").toString(), "399.1");
    QCOMPARE(snapshot.readValue("mode").toUInt(), 5u);
    QCOMPARE(snapshot.readValue("lock"), QVariant(true));
    QCOMPARE(snapshot.readValue("laser"), QVariant(false));
    QCOMPARE(snapshot.readValue("display").toUInt(), 2u);
    QVERIFY(reader.writeBit("laser", true));
    QCOMPARE(memory.bytes[398], char(0x40));
    QCOMPARE(memory.bytes[399], char(0x17));
    QCOMPARE(reinterpret_cast<TModelHeader*>(memory.bytes)->WriteSize, 400u);
}

void RanetBoundaryTest::sidePanelWireCodes()
{
    QTemporaryDir tmp;
    Mapping memory;
    QVERIFY(tmp.isValid() && memory.bytes);
    const auto data = QStringLiteral(
        "Model index=8\n"
        "Bit field;KAB1_tbl_rls_litera_rls;Переключатель Литера РЛС : [0-5];86;1;4\n"
        "Bit field;KAB1_tbl_tks_mode;Переключатель : ПАРА2-0, ПАРА1-1, ГД-2, ОТКЛ-3;154;2;3\n"
        "Unsigned short integer;KAB1_rst_instrplac;Потенциометр ОСВЕЩЕНИЕ ПРИБОРОВ: 0-min,...,10-Max;178;0;0\n"
        "Unsigned short integer;KAB1_rst_floodlight;Потенциометр ЗАЛИВАЮЩИЙ СВЕТ: 0..65535;184;0;0\n"
        "Unsigned short integer;KAB1_rst_dinstr_bright;Потенциометр ЯРКОСТЬ ЛАМП НА ДОСКЕ: 0..65535;176;0;0\n"
        "Unsigned short integer;KAB1_rst_rs2_volume;Потенциометр Громкость РС-КВ;77;0;0\n");
    ReadRanet reader;
    QVERIFY(reader.loadSourcesFromRmp(writeRmp(tmp, data.toLocal8Bit())));
    reader.connectToRanet(memory.name, 8);
    memory.produce(8);
    const auto frame = poll(reader);
    QVERIFY(frame.writable());
    for (const auto* key : {"tbl_rls_litera_rls", "tbl_tks_mode", "rst_instrplac", "rst_floodlight",
                            "rst_dinstr_bright", "rst_rs2_volume"})
        QVERIFY2(frame.addressIssue(key, true).isEmpty(), key);

    PropertyBinding selector;
    selector.sourceName = "tbl_tks_mode";
    // The face is ordered PAIR 2, PAIR 1, COOP, OFF. The project RMP starts at OFF.
    selector.states = {3, 2, 1, 0};
    auto mapped = BindingManager::forMap(selector, frame);
    for (int position = 0; position < 4; ++position) {
        QCOMPARE(mapped.toComponent(position).toInt(), position);
        QCOMPARE(mapped.toSource(position).toInt(), position);
        QCOMPARE(selector.toSource(position).toInt(), 3 - position);
    }
    PropertyBinding light;
    light.sourceName = "rst_instrplac";
    mapped = BindingManager::forMap(light, frame);
    QCOMPARE(mapped.toSource(65535).toDouble(), 10.);
    QCOMPARE(mapped.toComponent(5).toDouble(), 32767.5);
    light.sourceName = "rst_floodlight";
    QCOMPARE(BindingManager::forMap(light, frame).toSource(65535).toInt(), 65535);

    const auto enabled = std::make_shared<std::atomic_bool>(true);
    char* slot = memory.bytes + 8 * sizeof(TCommonModel);
    auto* h = reinterpret_cast<TModelHeader*>(slot);
    slot[76] = 15;
    slot[79] = 27;
    for (double code : {-1., 0.5, 65536.})
        QVERIFY(!reader.sendControl("rst_rs2_volume", code, enabled));
    QVERIFY(reader.sendControl("rst_rs2_volume", 0x1234, enabled));
    QCOMPARE(quint8(slot[77]), 0x34);
    QCOMPARE(quint8(slot[78]), 0x12);
    QCOMPARE(slot[76], char(15));
    QCOMPARE(slot[79], char(27));
    QVERIFY(h->WriteSize > 0);
    h->WriteSize = 0;
    h->ReadOnly = 1;
    QVERIFY(!reader.sendControl("rst_rs2_volume", 0, enabled));
    QCOMPARE(quint8(slot[77]), 0x34);
    reader.disconnectFromRanet();
    auto other = data;
    other.replace("10-Max", "12-Max");
    QVERIFY(reader.loadSourcesFromRmp(writeRmp(tmp, other.toLocal8Bit())));
    QVERIFY(!reader.hasSource("rst_instrplac"));
}

void RanetBoundaryTest::cockpitSignalCompatibility()
{
    QTemporaryDir tmp;
    Mapping memory;
    QVERIFY(tmp.isValid() && memory.bytes);
    QFile reference(":/debug/import/ModelKab.rmp");
    QVERIFY(reference.open(QIODevice::ReadOnly));
    QByteArray gear;
    while (!reference.atEnd()) {
        const auto line = reference.readLine();
        if (line.startsWith("Bit field;tbl_gears;")) {
            gear = line;
            break;
        }
    }
    QVERIFY(gear.contains(";139;7;1;"));
    const auto adapter = QByteArray(gear).replace(";tbl_gears;", ";MCA1_tbl_gears;");
    ReadRanet reader;
    const auto load = [&](const QByteArray& data) {
        const auto file = writeRmp(tmp, "Model index=1\n" + data);
        return !file.isEmpty() && reader.loadSourcesFromRmp(file);
    };
    QVERIFY(load(adapter));
    reader.connectToRanet(memory.name, 1);
    auto* model = memory.bytes + sizeof(TCommonModel);
    model[139] = char(0x82);
    memory.produce(1);
    const auto first = poll(reader);
    QCOMPARE(first.sourceCount(), 1);
    QCOMPARE(first.sourcesForUi().size(), 1);
    QCOMPARE(first.sourceInfo("tbl_gears").value("name").toString(), "MCA1_tbl_gears");
    QCOMPARE(first.bindingSource("MCA1_tbl_gears"), "tbl_gears");
    QCOMPARE(first.readValue("tbl_gears").toInt(), 1);
    QVERIFY(first.overlap("tbl_gears", "MCA1_tbl_gears"));
    QVERIFY(first.addressIssue("tbl_gears", true).isEmpty());
    QVERIFY(reader.writeBit("tbl_gears", false));
    QCOMPARE(model[139], char(2));
    QCOMPARE(memory.bytes[139], char(0));
    reinterpret_cast<TModelHeader*>(model)->WriteSize = 0;

    // Signals can move between model layouts. A relocated command must never be auto-written.
    const auto moved = QByteArray(adapter).replace(";139;7;", ";202;3;");
    QVERIFY(load(moved));
    model[202] = 8;
    memory.produce(1);
    const auto shifted = poll(reader);
    QVERIFY(shifted.addressIssue("tbl_gears", false).isEmpty());
    QCOMPARE(shifted.readValue("tbl_gears").toInt(), 1);
    QVERIFY(shifted.addressIssue("tbl_gears", true).contains("139.7"));
    QVERIFY(!reader.writeBit("tbl_gears", false));
    QCOMPARE(model[202], char(8));
    QVERIFY(!reader.matchesWriteTarget(first));
    QCOMPARE(first.sourceInfo("tbl_gears").value("address").toString(), "139.7");

    for (const auto& data : {QByteArray(adapter).replace(";7;1;", ";7;2;"),
                             QByteArray(adapter).replace("MCA1_", "MCA2_"),
                             QByteArray("Bit field;MCA1_tbl_gears;inverted;139;7;1\n"),
                             adapter + moved}) {
        QVERIFY(load(data));
        const auto rejected = poll(reader);
        QVERIFY(!rejected.hasSource("tbl_gears"));
        QVERIFY(!rejected.readValue("tbl_gears").isValid());
        QVERIFY(!reader.writeBit("tbl_gears", true));
    }
    QVERIFY(load(gear + moved));
    QCOMPARE(poll(reader).sourceInfo("tbl_gears").value("address").toString(), "139.7");
    reader.disconnectFromRanet();
    // A temporary stand catalog and its aliases live and die together.
    const auto stand = writeRmp(tmp, "Model index=8\n" + QByteArray(adapter).replace("MCA1_", "KAB1_"), "stand.rmp");
    reader.connectToRanet(memory.name, 8, "ModelKab", stand);
    memory.produce(8);
    QCOMPARE(poll(reader).sourceInfo("tbl_gears").value("name").toString(), "KAB1_tbl_gears");
    ReadRanet::Snapshot restored;
    connect(&reader, &ReadRanet::newData, this, [&](const auto& frame) { restored = frame; });
    reader.disconnectFromRanet();
    QCOMPARE(restored.sourceInfo("tbl_gears").value("name").toString(), "tbl_gears");
    QVERIFY(!restored.hasSource("KAB1_tbl_gears"));
}

void RanetBoundaryTest::repeatedNamesRequireAddress()
{
    QTemporaryDir tmp;
    const auto a = writeRmp(tmp, "Bit field;lamp;a;150;1;1\n", "a.rmp");
    const auto b = writeRmp(tmp, "Bit field;lamp;b;150;2;1\n", "b.rmp");
    Mapping memory;
    QVERIFY(memory.bytes);
    ReadRanet reader;
    reader.loadSourcesFromRmpFiles({a, a});
    QVERIFY(reader.hasSource("lamp"));
    reader.connectToRanet(memory.name, 0);
    QVERIFY(reader.isConnected());
    memory.produce();
    const auto first = poll(reader);
    for (const auto& paths : {QStringList{a, b}, QStringList{b, a, b}}) {
        reader.loadSourcesFromRmpFiles(paths);
        const auto snapshot = poll(reader);
        QVERIFY(snapshot.ambiguous("lamp"));
        QCOMPARE(snapshot.sourceCount(), 2);
        QVERIFY(!snapshot.readValue("lamp").isValid());
        QVERIFY(!reader.writeBit("lamp", true));
        QVERIFY(reader.writeBit("lamp;150:bit.1/1", true));
        QCOMPARE(memory.bytes[150], char(2));
        QVERIFY(poll(reader).readValue("lamp;150:bit.1/1").toBool());
        QVERIFY(!poll(reader).readValue("lamp;150:bit.2/1").toBool());
        reinterpret_cast<TModelHeader*>(memory.bytes)->WriteSize = 0;
        memory.bytes[150] = 0;
    }
    QVERIFY(first.hasSource("lamp"));
    QVERIFY(!first.ambiguous("lamp"));
    reader.loadSourcesFromRmpFiles({b});
    QVERIFY(poll(reader).hasSource("lamp"));
}

void RanetBoundaryTest::readsPackedIndicatorFields()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const auto path = writeRmp(dir,
        "Bit field;blk_pi_mode;opern;464;4;3\n"
        "Bit field;blk_pi_reserve1;stby1;464;7;3\n"
        "Bit field;blk_pi_reserve2;stby2;465;2;3\n"
        "Bit field;blk_pi_bloks_empty;empty;465;5;1\n"
        "Bit field;blk_pi_vpu;gun;466;0;4\n");
    Mapping memory;
    QVERIFY(memory.bytes);
    ReadRanet reader;
    QVERIFY(reader.loadSourcesFromRmp(path));
    reader.connectToRanet(memory.name, 0);
    QVERIFY(reader.isConnected());
    memory.produce();
    for (int value = 0; value < 8; ++value) {
        // Adjacent fields straddle byte 464/465, as in ModelKab.rmp.
        const quint16 packed = (value << 4) | ((7-value) << 7) | (5 << 10) | (1 << 13);
        memory.bytes[464] = char(packed & 255);
        memory.bytes[465] = char(packed >> 8);
        memory.bytes[466] = char(value + 2);
        const auto snapshot = poll(reader);
        QCOMPARE(snapshot.readValue("blk_pi_mode").toInt(), value);
        QCOMPARE(snapshot.readValue("blk_pi_reserve1").toInt(), 7-value);
        QCOMPARE(snapshot.readValue("blk_pi_reserve2").toInt(), 5);
        QCOMPARE(snapshot.readValue("blk_pi_vpu").toInt(), value+2);
        QCOMPARE(snapshot.readValue("blk_pi_bloks_empty").metaType(), QMetaType::fromType<bool>());
        QVERIFY(snapshot.readValue("blk_pi_bloks_empty").toBool());
    }
}

void RanetBoundaryTest::packedIndicatorsReachIndependentBindings()
{
    const auto original = qEnvironmentVariable("INDICATOR_SCENE_INPUT", QStringLiteral(TEST_WORKSPACE_ROOT "/confJson/Su27.json"));
    QVERIFY(!original.isEmpty());
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const auto scene = original;
    QVERIFY(QFileInfo::exists(QFileInfo(original).absoluteDir().filePath("Su27.bindings.json")));
    const auto rmp = qEnvironmentVariable("RANET_TEST_RMP", QStringLiteral(TEST_MODEL_KAB));
    Mapping memory;
    QVERIFY(memory.bytes);
    ReadRanet reader;
    QVERIFY(reader.loadSourcesFromRmp(rmp));
    QSignalSpy failure(&reader, &ReadRanet::connectionFailed);
    reader.connectToRanet(memory.name, 1);
    QVERIFY(!reader.isConnected());
    QCOMPARE(failure.size(), 1);
    reader.connectToRanet(memory.name, 8);
    QVERIFY(reader.isConnected());
    char* slot = memory.bytes + 8 * sizeof(TCommonModel);
    auto* header = reinterpret_cast<TModelHeader*>(slot);
    SimplifiedCabView view;
    view.resize(1400, 850);
    view.setComponentLibraryPath(QFileInfo(original).absoluteDir().absoluteFilePath("../ComponentLibrary"));
    BindingManager bindings;
    QVERIFY2(view.loadJsonScene(scene, &bindings), qPrintable(view.restorationErrors().join('\n')));
    QCOMPARE(view.objectIds().size(), 170);
    QCOMPARE(bindings.bindings().size(), 82);
    ModelDataBridge bridge(&reader, &view, &bindings);
    unsigned produced = 0;
    auto frame = [&] {
        if (reader.isConnected()) {
            memory.produce(8);
            ++produced;
        }
        bridge.onNewData(poll(reader));
    };
    frame();
    const auto gain = bindings.lookup("TpGain_1", "value");
    const auto target = bindings.lookup("Su30TargetType_2", "value");
    const auto bright = bindings.lookup("Su30HmtdsBright_2", "value");
    QCOMPARE(gain.toComponent(39321).toInt(), 2);
    QCOMPARE(gain.toComponent(65535).toInt(), 6);
    QCOMPARE(target.toComponent(32767).toInt(), 1);
    QCOMPARE(bright.toComponent(65535).toDouble(), 100.);
    QVERIFY(!gain.toSource(2).isValid());
    QCOMPARE(gain.toSource(2, true).toInt(), 39321);
    QCOMPARE(gain.toSource(6, true).toInt(), 65535);
    QVERIFY(!gain.toSource(7, true).isValid());
    int isolatedWrites = 0, ordinaryWrites = 0;
    for (const auto& b : bindings.bindings()) {
        isolatedWrites += b.canWrite(true);
        ordinaryWrites += b.canWrite(false);
        if (b.testWrite)
            QVERIFY(!b.toSource(1).isValid());
    }
    QCOMPARE(isolatedWrites, 20);
    QCOMPARE(ordinaryWrites, 7);
    const auto errors = bindings.validate(&view, bridge.latestSnapshot());
    QVERIFY2(errors.isEmpty(), qPrintable(errors.join('\n')));
    view.show();
    auto* widget = view.findChild<QQuickWidget*>();
    QVERIFY(widget);
    QTRY_VERIFY(widget->isVisible());
    auto capture = [&](const char* name) {
        const auto path = qEnvironmentVariable("PANEL_TEST_OUTPUT");
        if (path.isEmpty()) return;
        QTest::qWait(250);
        QVERIFY(widget->grabFramebuffer().save(QDir(path).filePath(name)));
    };
    auto prop = [&](const char* id, const char* property) {
        return view.objectById(id)->property(property);
    };
    auto point = [&](const char* id, double x = 0.5, double y = 0.5) {
        auto* item = qobject_cast<QQuickItem*>(view.objectById(id));
        return item->mapToScene({item->width()*x, item->height()*y}).toPoint();
    };
    auto checkBindings = [&] {
        for (const auto& b : bindings.bindings()) {
            const auto value = b.toComponent(bridge.latestSnapshot().readValue(b.sourceName));
            QVERIFY2(value.isValid(), qPrintable(b.sourceName));
            auto* item = qobject_cast<QQuickItem*>(view.objectById(b.objectId));
            QVERIFY2(item && item->isVisible() && item->opacity() > 0, qPrintable(b.objectId));
            const auto property = item->property(b.propertyName.toUtf8().constData());
            QCOMPARE_EQ(property.toDouble(), value.toDouble());
        }
    };
    checkBindings();
    capture("panel-off.png");
    // Pulse each new feedback bit separately, including the two bits in the same byte.
    struct Feedback {
        int offset, bit;
        const char *id, *key;
    };
    const Feedback feedback[] = {
        { 469, 0, "FaultAnnunciator_24", "m_value" },
        { 470, 3, "Su30FuelIndicator_1", "tankLS" },
        { 470, 4, "Su30FuelIndicator_1", "reserve" },
        { 114, 3, "RedSafetySwitchVisual_1", "visualVariant" },
        { 113, 4, "RedSafetySwitchVisual_2", "visualVariant" },
    };
    for (const auto& active : feedback) {
        slot[active.offset] = char(1 << active.bit);
        frame();
        for (const auto& item : feedback)
            QCOMPARE(prop(item.id, item.key).toInt(), int(&item == &active));
        slot[active.offset] = 0;
    }
    frame();
    checkBindings();
    for (int value = 0; value < 7; ++value) {
        const quint16 packed = (value << 4) | ((6-value) << 7) | (2 << 10)
                                | ((value%2) << 13) | ((1-value%2) << 14);
        slot[464] = char(packed & 255);
        slot[465] = char(packed >> 8);
        slot[466] = char(value);
        frame();
        QCOMPARE(prop("DiscreteTextIndicator_1","value").toInt(), value);
        QCOMPARE(prop("DiscreteTextIndicator_2","value").toInt(), 6-value);
        QCOMPARE(prop("DiscreteTextIndicator_3","value").toInt(), 2);
        QCOMPARE(prop("DiscreteTextIndicator_4","value").toInt(), value);
        QCOMPARE(prop("RectangularIndicator_1","value").toInt(), value%2);
        QCOMPARE(prop("RectangularIndicator_2","value").toInt(), 1-value%2);
    }
    const auto putFloat = [&](int offset, float f) { std::memcpy(slot + offset, &f, sizeof(f)); };
    putFloat(512, 10); putFloat(520, 4);
    putFloat(658, 55); putFloat(662, 110);
    putFloat(666, 625); putFloat(670, 1000);
    putFloat(642, 30); putFloat(646, 75);
    putFloat(674, 125); putFloat(678, 220); putFloat(682, 80);
    putFloat(686, 200); putFloat(690, 150);
    putFloat(694, 3500); putFloat(698, 7500);
    const quint16 times[] = {14400, 50, 1800};
    std::memcpy(slot + 564, times, sizeof(times));
    std::memset(slot + 467, 0xff, 9);
    slot[702] = char(0xff);
    slot[703] = 1;
    slot[126] = 0x1c;
    slot[139] = char(0xc0);
    slot[140] = 6;
    frame();
    checkBindings();
    QCOMPARE(prop("Su30LandingGear_1","value").toInt(), 0);
    QCOMPARE(prop("Su30RudderTrimToggle_1","value").toInt(), 0);
    QCOMPARE(prop("Su30YellowToggle3_1","value").toInt(), 1);
    QCOMPARE(prop("Su30FuelIndicator_1","rightQuantity").toDouble(), 3.5);
    QCOMPARE(prop("Su30FuelIndicator_1","leftQuantity").toDouble(), 7.5);
    QVERIFY(prop("FaultAnnunciator_1","alarmState").toBool());
    const auto angle = [&](const char* id, const char* needle) {
        const auto pivot = view.objectById(id)->findChild<QObject*>(needle);
        return pivot ? pivot->property("rotation").toDouble() : qQNaN();
    };
    QCOMPARE(angle("EngineRpmIndicator_1", "engineRpmN1Needle"), 220.);
    QCOMPARE(angle("EngineRpmIndicator_1", "engineRpmN2Needle"), 390.);
    QCOMPARE(angle("LeftEngineTemperatureIndicator_2", "leftTemperatureLargeNeedle"), 5.625);
    QCOMPARE(angle("LeftEngineTemperatureIndicator_2", "leftTemperatureSmallNeedle"), 2430.);
    QCOMPARE(angle("LeftEngineTemperatureIndicator_1", "leftTemperatureLargeNeedle"), 90.);
    QCOMPARE(angle("AngleOfAttackLoadFactorIndicator_1", "angleOfAttackNeedle"), -104.8);
    QCOMPARE(prop("DiscreteTextIndicator_1","displayText").toString(), QStringLiteral("КМГ"));
    QCOMPARE(prop("DiscreteTextIndicator_4","displayText").toString(), QStringLiteral("1/4"));
    capture("panel-on.png");

    slot[126] = 0x03;
    slot[140] = 0;
    frame();
    QTest::mouseClick(widget, Qt::LeftButton, {}, point("Su30LandingGear_1"));
    QCOMPARE(prop("Su30LandingGear_1","value").toInt(), 1);
    frame();
    QCOMPARE(prop("Su30LandingGear_1","value").toInt(), 0);
    QCOMPARE(header->FrameCount - produced, 0u);
    bridge.setOperatingMode(ModelDataBridge::OperatingMode::Write);
    // The central gain is still test-only even though side-panel dials use live uint16.
    emit view.userPropertyChanged(gain.objectId, gain.propertyName, 2);
    QCoreApplication::sendPostedEvents(&reader, QEvent::MetaCall);
    QCOMPARE(header->WriteSize, 0u);
    QCOMPARE(header->FrameCount, produced);
    slot[469] &= ~8;
    frame();
    QVERIFY(!prop("FaultAnnunciator_1","alarmState").toBool());
    QTest::mouseClick(widget, Qt::LeftButton, {}, point("Su30LandingGear_1"));
    QTRY_COMPARE(quint8(slot[139]), 0x40);
    QVERIFY(header->WriteSize > 0);
    header->WriteSize = 0;
    const auto trim = point("Su30RudderTrimToggle_1", 0.1);
    QTest::mousePress(widget, Qt::LeftButton, {}, trim);
    QTRY_COMPARE(slot[126], char(0x13));
    QTest::mouseRelease(widget, Qt::LeftButton, {}, trim);
    QCoreApplication::sendPostedEvents(&reader, QEvent::MetaCall);
    QCOMPARE(slot[126], char(0x13));
    header->WriteSize = 0;
    frame();
    QCOMPARE(slot[126], char(3));
    header->WriteSize = 0;
    const auto button = point("Simple_btn_2");
    QTest::mousePress(widget, Qt::LeftButton, {}, button);
    QTRY_COMPARE(slot[126], char(0x0b));
    header->WriteSize = 0;
    QTest::mouseRelease(widget, Qt::LeftButton, {}, button);
    QTRY_COMPARE(slot[126], char(3));
    const auto saved = dir.filePath("roundtrip.bindings.json");
    QVERIFY(bindings.saveToJson(saved));
    const auto click = [&](const char* id, double x, double y, int byte, int pressed, int released) {
        header->WriteSize = 0;
        const auto pos = point(id, x, y);
        QTest::mousePress(widget, Qt::LeftButton, {}, pos);
        QTRY_COMPARE(quint8(slot[byte]), pressed);
        header->WriteSize = 0;
        QTest::mouseRelease(widget, Qt::LeftButton, {}, pos);
        QTRY_COMPARE(quint8(slot[byte]), released);
    };
    click("Simple_btn_3", 0.5, 0.5, 126, 7, 3);
    click("Su30RudderTrimToggle_1", 0.9, 0.5, 126, 0x23, 3);
    click("Su30YellowToggle3_1", 0.5, 0.1, 139, 0, 0);
    click("Su30YellowToggle3_1", 0.5, 0.9, 139, 0x20, 0x20);
    click("Su30YellowToggle3_1", 0.5, 0.5, 139, 0x40, 0x40);
    click("Su30Clock_1", 0.245, 0.92, 140, 2, 0);
    click("Su30Clock_1", 0.735, 0.92, 140, 4, 0);
    QCOMPARE(header->FrameCount - produced, 16u);
    header->WriteSize = 0;
    QTest::mouseClick(widget, Qt::LeftButton, {}, point("StandardTumbler2Position_1"));
    QCoreApplication::sendPostedEvents(&reader, QEvent::MetaCall);
    QCOMPARE(header->FrameCount - produced, 16u);
    QCOMPARE(header->WriteSize, 0u);
    reader.disconnectFromRanet();
    frame();
    QCOMPARE(bridge.operatingMode(), ModelDataBridge::OperatingMode::Read);
    QVERIFY(view.loadJsonScene(scene));
    QVERIFY(bindings.loadFromJson(saved));
    reader.connectToRanet(memory.name, 8);
    frame();
    checkBindings();
    QCOMPARE(prop("Su30FuelIndicator_1","rightQuantity").toDouble(), 3.5);
    QCOMPARE(prop("Su30LandingGear_1","value").toInt(), 1);
    QCOMPARE(header->FrameCount - produced, 16u);
    QCOMPARE(memory.bytes[126], char(0));
}

void RanetBoundaryTest::lostFramesRevokeWritesUntilManualRearm()
{
    QTemporaryDir dir;
    Mapping memory;
    QVERIFY(memory.bytes);
    auto& h = *reinterpret_cast<TModelHeader*>(memory.bytes);
    ReadRanet reader;
    QVERIFY(reader.loadSourcesFromRmp(writeRmp(dir, "Model index=0\nBit field;gear;gear;100;2;1\n")));
    reader.connectToRanet(memory.name, 0);
    // An open mapping may outlive its producer. Its initial contents are not a heartbeat.
    QVERIFY(!poll(reader).writable());
    QVERIFY(!reader.writeBit("gear", true));
    ++h.FrameCount;
    const auto first = poll(reader);
    QVERIFY(first.writable());
    auto enabled = std::make_shared<std::atomic_bool>(true);
    QSignalSpy results(&reader, &ReadRanet::controlFinished);
    QVERIFY(reader.sendControl("gear", true, enabled, 1));
    QVERIFY(reader.sendControl("gear", false, enabled, 2));
    // No event loop: even before its next timer tick the worker must veto a stale command.
    QTest::qSleep(1600);
    h.WriteSize = 0;
    QVERIFY(!reader.sendControl("gear", false, enabled, 3));
    const auto lost = poll(reader);
    QVERIFY(!lost.hasData() && !lost.writable());
    QCOMPARE(results.count(), 2);
    QCOMPARE(results.last().last().value<ReadRanet::WriteResult>(), ReadRanet::WriteResult::Cancelled);
    QCOMPARE(memory.bytes[100], char(4));
    ++h.FrameCount;
    QVERIFY(poll(reader).writable());
    QVERIFY(!reader.matchesWriteTarget(first));
    QCOMPARE(memory.bytes[100], char(4));
    h.ModelIndex = 1;
    ++h.FrameCount;
    QVERIFY(!poll(reader).hasData());
    QVERIFY(!reader.writeBit("gear", false));
    h.ModelIndex = 0;
    ++h.FrameCount;
    const auto resumed = poll(reader);
    QVERIFY(resumed.writable());
    h.Pause = 1;
    QVERIFY(!poll(reader).writable());
    h.Pause = 0;
    ++h.FrameCount;
    QVERIFY(poll(reader).writable());
    QVERIFY(!reader.matchesWriteTarget(resumed));
}

void RanetBoundaryTest::commandsDoNotHideProducerFrames()
{
    QTemporaryDir dir;
    Mapping memory;
    QVERIFY(memory.bytes);
    ReadRanet reader;
    QVERIFY(reader.loadSourcesFromRmp(writeRmp(dir, "Model index=0\nBit field;button;button;78;0;1\n")));
    reader.connectToRanet(memory.name, 0);
    auto& h = *reinterpret_cast<TModelHeader*>(memory.bytes);
    memory.produce();
    QVERIFY(poll(reader).writable());
    // Each new producer frame arrives before our write, never between the write and poll.
    for (int i = 0; i < 4; ++i) {
        QTest::qSleep(410);
        memory.produce();
        QVERIFY(reader.writeBit("button", i % 2));
        h.WriteSize = 0;
        QVERIFY(poll(reader).writable());
    }
    // Local writes on their own must still time out.
    for (int i = 0; i < 3; ++i) {
        QTest::qSleep(390);
        QVERIFY(reader.writeBit("button", i % 2));
        h.WriteSize = 0;
        QVERIFY(poll(reader).writable());
    }
    QTest::qSleep(450);
    QCOMPARE(poll(reader).link(), ReadRanet::Link::Stale);
}

void RanetBoundaryTest::busyWriterDoesNotRecoverOldQueue()
{
    Mapping memory;
    QVERIFY(memory.bytes);
    auto& h = *reinterpret_cast<TModelHeader*>(memory.bytes);
    QTemporaryDir dir;
    ReadRanet reader;
    QVERIFY(reader.loadSourcesFromRmp(writeRmp(dir, "Bit field;gear;gear;100;2;1\n")));
    reader.connectToRanet(memory.name, 0);
    memory.produce();
    const auto initial = poll(reader);
    QVERIFY(initial.writable());
    const auto enabled = std::make_shared<std::atomic_bool>(true);
    QVERIFY(reader.sendControl("gear", true, enabled, 1));
    QVERIFY(reader.sendControl("gear", false, enabled, 2));
    QTest::qSleep(1050);
    memory.produce();
    const auto blocked = poll(reader);
    QCOMPARE(blocked.link(), ReadRanet::Link::WriteStalled);
    QVERIFY(blocked.hasData() && !blocked.writable());
    h.WriteSize = 0;
    memory.produce();
    QVERIFY(poll(reader).writable());
    QVERIFY(!reader.matchesWriteTarget(initial));
    QCOMPARE(memory.bytes[100], char(4));
}

void RanetBoundaryTest::modelKabAddressDriftAndOverlappingWriters()
{
    QTemporaryDir dir;
    Mapping memory;
    QVERIFY(memory.bytes);
    ReadRanet reader;
    const auto path = writeRmp(dir, "Model index=8\nBit field;tbl_gears;moved;139;6;1\n"
        "Bit field;gear;one;150;7;2\nBit field;alias;two;151;0;1\nBit field;next;three;151;1;1\n");
    QVERIFY(reader.loadSourcesFromRmp(path));
    reader.connectToRanet(memory.name, 8);
    memory.produce(8);
    const auto frame = poll(reader);
    QVERIFY(frame.writable());
    QVERIFY(!reader.writeBit("tbl_gears", true));
    QCOMPARE(reinterpret_cast<TCommonModel*>(memory.bytes)[8].ModelHeader.WriteSize, 0u);
    QVERIFY(frame.addressIssue("tbl_gears", true).contains("139.7"));
    QVERIFY(frame.overlap("gear", "alias"));
    QVERIFY(!frame.overlap("gear", "next"));
}

void RanetBoundaryTest::sameMappingDoesNotReuseWritePermission()
{
    Mapping memory;
    QVERIFY(memory.bytes);
    QTemporaryDir dir;
    ReadRanet reader;
    QVERIFY(reader.loadSourcesFromRmp(writeRmp(dir, "Bit field;gear;gear;100;2;1\n")));
    auto& h = *reinterpret_cast<TModelHeader*>(memory.bytes);
    reader.connectToRanet(memory.name, 0);
    ++h.FrameCount;
    const auto previous = poll(reader);
    QVERIFY(reader.matchesWriteTarget(previous));
    reader.disconnectFromRanet();
    reader.connectToRanet(memory.name, 0);
    ++h.FrameCount;
    QVERIFY(poll(reader).writable());
    QVERIFY(!reader.matchesWriteTarget(previous));
}

void RanetBoundaryTest::separateModelDisconnectAndRestart()
{
    ReadRanet reader;
    ReadRanet::Snapshot frame;
    connect(&reader, &ReadRanet::newData, &reader, [&](const auto& data) { frame = data; });
    QSignalSpy failures(&reader, &ReadRanet::connectionFailed);
    QTemporaryDir dir;
    QVERIFY(reader.loadSourcesFromRmp(writeRmp(dir, "Model index=8\nBit field;tbl_gears;gear;139;7;1\n")));
    reader.connectTestModel(8, true, {});
    QVERIFY(!reader.isConnected());
    QCOMPARE(failures.count(), 1);
    QVERIFY(reader.loadSourcesFromRmp(":/debug/import/ModelKab.rmp"));
    const auto count = frame.sourceCount();
    ReadRanet::TestChannel test;
    test.domain.id = "switch";
    test.domain.key = "key";
    test.domain.positions = {{0, {}}, {1, {}}};
    test.writable = true;
    reader.connectTestModel(8, false, {test});
    QVERIFY(reader.isConnected());
    const auto pid = frame.modelPid();
    QVERIFY(pid > 0 && pid != QCoreApplication::applicationPid());
    QVERIFY(frame.simulated() && frame.writable());
    auto* peer = reader.findChild<QProcess*>();
    QVERIFY(peer && peer->processId() == pid);
    QCOMPARE(frame.sourceCount(), count + 1);
    QVERIFY(reader.writeBit(test.name(), true));
    QTRY_VERIFY(frame.readValue(test.name()).toBool());
    QVERIFY(reader.writeBit("tbl_gears", true));
    QTRY_VERIFY(frame.readValue("lmp_ip_gear_lh").toBool());
    const auto old = frame;
    peer->kill();
    QTRY_VERIFY(!reader.isConnected());
    QCOMPARE(failures.count(), 2);
    QVERIFY(!frame.hasData() && !frame.simulated() && !frame.modelPid());
    QCOMPARE(frame.sourceCount(), count);
    QVERIFY(!reader.hasSource(test.name()));
    QVERIFY(!reader.writeBit("tbl_gears", false));
    reader.connectTestModel(8, false, {test});
    QVERIFY(reader.isConnected() && frame.modelPid());
    QVERIFY(!reader.matchesWriteTarget(old));
    QVERIFY(!frame.readValue(test.name()).toBool());
    QVERIFY(!frame.readValue("tbl_gears").toBool());
    reader.disconnectFromRanet();
    QCOMPARE(frame.sourceCount(), count);
    QVERIFY(!reader.findChild<QProcess*>());
    QVERIFY(old.readValue(test.name()).toBool());
}

void RanetBoundaryTest::simulatedDisplaysAndFeedback()
{
    ReadRanet reader;
    SimplifiedCabView view;
    view.resize(1400, 850);
    view.setDisplayTestEnabled(true);
    view.setComponentLibraryPath(QStringLiteral(TEST_WORKSPACE_ROOT "/ComponentLibrary"));
    BindingManager bindings;
    const auto scene = QStringLiteral(TEST_WORKSPACE_ROOT "/confJson/Su27.json");
    QVERIFY(QFileInfo::exists(QStringLiteral(TEST_WORKSPACE_ROOT "/confJson/Su27.bindings.json")));
    QVERIFY(view.loadJsonScene(scene, &bindings));
    ModelDataBridge bridge(&reader, &view, &bindings);
    connect(&reader, &ReadRanet::newData, &bridge, &ModelDataBridge::onNewData);
    QSignalSpy connected(&reader, &ReadRanet::connected);
    const auto rmp = qEnvironmentVariable("RANET_TEST_RMP", QStringLiteral(TEST_MODEL_KAB));
    reader.simulateSu27(rmp);
    QVERIFY(reader.isConnected());
    const auto memory = connected.first().first().toString();
    QVERIFY(memory.startsWith("CabinaSim_"));
    view.show();
    auto* widget = view.findChild<QQuickWidget*>();
    QTRY_VERIFY(widget && widget->isVisible());
    QSignalSpy changes(&view, &SimplifiedCabView::userPropertyChanged);
    for (const auto& id : {"Su30Mfd_1", "Su30Mfd_2", "Su30HdgBaroDisplay_1"}) {
        auto* panel = view.objectById(id);
        QVERIFY(panel);
        auto* screen = panel->findChild<QQuickItem*>("displayKeyTest");
        QVERIFY(screen && screen->isVisible());
        QCOMPARE(screen->property("count").toInt(), 0);
        QStringList keys;
        if (QString(id).startsWith("Su30Mfd")) {
            for (const auto& side : {"top", "bottom", "left", "right"})
                for (int i = 1; i <= 7; ++i)
                    keys << side + QString::number(i);
        } else {
            keys = {"brightnessMinus", "brightnessPlus", "feButton"};
        }
        for (const auto& name : keys) {
            auto* button = panel->findChild<QQuickItem*>(name);
            QVERIFY(button);
            const auto center = button->mapToScene(button->boundingRect().center()).toPoint();
            changes.clear();
            QTest::mouseClick(widget, Qt::LeftButton, {}, center);
            QCOMPARE(changes.size(), 2);
            QCOMPARE(changes.first().at(0).toString(), id);
            QCOMPARE(changes.first().at(1).toString(), name);
            QCOMPARE(changes.first().at(2).toDouble(), 1.);
            QCOMPARE(changes.last().at(2).toDouble(), 0.);
        }
        QCOMPARE(screen->property("count").toInt(), keys.size());
    }
    for (const auto id : {"hdg", "baro"}) {
        auto* panel = view.objectById("Su30HdgBaroDisplay_1");
        auto* knob = panel->findChild<QQuickItem*>(id);
        QVERIFY(knob);
        const auto start = knob->mapToScene({knob->width()/2, 5}).toPoint();
        const auto end = knob->mapToScene({knob->width()-5, knob->height()/2}).toPoint();
        QTest::mousePress(widget, Qt::LeftButton, {}, start);
        QTest::mouseMove(widget, end);
        QTest::mouseRelease(widget, Qt::LeftButton, {}, end);
        QVERIFY(panel->property(id).toDouble() > 70);
    }
    bridge.setOperatingMode(ModelDataBridge::OperatingMode::Write);
    auto* lever = qobject_cast<QQuickItem*>(view.objectById("Su30LandingGear_1"));
    auto* wing = view.objectById("WingConfigurationFace_2");
    QVERIFY(lever && wing);
    QVERIFY(!wing->property("noseGearOn").toBool());
    QTest::mouseClick(widget, Qt::LeftButton, {}, lever->mapToScene(lever->boundingRect().center()).toPoint());
    QTRY_VERIFY(wing->property("noseGearOn").toBool());
    QVERIFY(wing->property("rightGearOn").toBool());
    QVERIFY(wing->property("leftGearOn").toBool());
    const auto path = qEnvironmentVariable("PANEL_TEST_OUTPUT");
    if (!path.isEmpty()) {
        QTest::qWait(150);
        QVERIFY(widget->grabFramebuffer().save(QDir(path).filePath("panel-keys.png")));
    }
    reader.disconnectFromRanet();
    QCOMPARE(bridge.operatingMode(), ModelDataBridge::OperatingMode::Read);
    QVERIFY(!bridge.latestSnapshot().hasData());
    reader.simulateSu27(rmp);
    QVERIFY(reader.isConnected());
    QVERIFY(connected.last().first().toString() != memory);
    QVERIFY(!wing->property("noseGearOn").toBool());
}

void RanetBoundaryTest::automaticPanelReplaysThroughOrdinaryReader()
{
    const auto scene = QStringLiteral(TEST_WORKSPACE_ROOT "/confJson/Su27.json");
    const auto lib = QStringLiteral(TEST_WORKSPACE_ROOT "/ComponentLibrary");
    const auto rmp = qEnvironmentVariable("RANET_TEST_RMP", QStringLiteral(TEST_MODEL_KAB));
    QVERIFY(QFileInfo::exists(QStringLiteral(TEST_WORKSPACE_ROOT "/confJson/Su27.bindings.json")));
    ReadRanet generator, playback;
    BindingManager bindings;
    SimplifiedCabView demo, monitor;
    demo.setDisplayTestEnabled(true);
    demo.setComponentLibraryPath(lib);
    monitor.setComponentLibraryPath(lib);
    QVERIFY(demo.loadJsonScene(scene, &bindings));
    QVERIFY(monitor.loadJsonScene(scene));
    QCOMPARE(demo.objectIds().size(), 170);
    demo.resize(1400, 1000);
    demo.show();
    auto* widget = demo.findChild<QQuickWidget*>();
    QTRY_VERIFY(widget && widget->isVisible());
    QTest::qWait(300);
    ModelDataBridge bridge(&generator, &demo, &bindings);
    ModelDataBridge receiver(&playback, &monitor, &bindings);
    QSignalSpy userInput(&demo, &SimplifiedCabView::userPropertyChanged);
    QSignalSpy connected(&generator, &ReadRanet::connected);
    Mapping replay;
    QVERIFY(replay.bytes);
    QVERIFY(playback.loadSourcesFromRmp(rmp));
    playback.connectToRanet(replay.name, MODEL_INDEX_KAB);
    QVERIFY(playback.isConnected());
    generator.simulateSu27(rmp, true);
    QVERIFY(generator.isConnected());
    const auto name = connected.first().first().toString().toLatin1();
    QVERIFY(name.startsWith("CabinaSim_"));
    const HANDLE handle = OpenFileMappingA(FILE_MAP_READ, FALSE, name.constData());
    QVERIFY(handle);
    const auto close = qScopeGuard([&] { CloseHandle(handle); });
    constexpr DWORD offset = MODEL_INDEX_KAB * sizeof(TCommonModel);
    const auto* source = MapViewOfFile(handle, FILE_MAP_READ, 0, offset, sizeof(TCommonModel));
    QVERIFY(source);
    const auto unmap = qScopeGuard([&] { UnmapViewOfFile(source); });

    using Key = QPair<QString, QString>;
    QMap<Key, QSet<double>> observed;
    const auto links = bindings.bindings();
    for (const auto& b : links)
        observed.insert({b.objectId, b.propertyName}, {});
    QCOMPARE(observed.size(), 82);
    for (const auto& ch : demo.channels().dynamic())
        observed.insert({ ch.id, ch.key }, {});
    QCOMPARE(observed.size(), 147);
    const auto dir = qEnvironmentVariable("PANEL_TEST_OUTPUT");
    int capture = 0;
    int frames = 0;
    qint64 elapsed = 0;
    while (elapsed < 12100) {
        const auto snapshot = poll(generator);
        elapsed = snapshot.automaticTimeMs();
        QVERIFY(elapsed >= 0);
        std::memcpy(replay.bytes + offset, source, sizeof(TCommonModel));
        auto* incoming = reinterpret_cast<TModelHeader*>(replay.bytes + offset);
        incoming->ModelIndex = MODEL_INDEX_KAB;
        incoming->FrameCount = frames + 1;
        const auto frame = poll(playback);
        QVERIFY(!frame.simulated());
        QCOMPARE(frame.automaticTimeMs(), -1);
        bridge.onNewData(snapshot);
        receiver.onNewData(frame);
        for (const auto& b : links) {
            const auto v = b.toComponent(frame.readValue(b.sourceName));
            QVERIFY2(v.isValid(), qPrintable(b.sourceName));
            const auto key = b.propertyName.toUtf8();
            const auto actual = demo.objectById(b.objectId)->property(key);
            const auto other = monitor.objectById(b.objectId)->property(key);
            QCOMPARE(actual.toDouble(), v.toDouble());
            QCOMPARE(other.toDouble(), actual.toDouble());
        }
        for (auto it = observed.begin(); it != observed.end(); ++it) {
            auto* item = qobject_cast<QQuickItem*>(demo.objectById(it.key().first));
            QVERIFY2(item && item->isVisible() && item->opacity() > 0, qPrintable(it.key().first));
            const auto value = item->property(it.key().second.toUtf8());
            QVERIFY(value.isValid());
            it.value().insert(value.toDouble());
        }
        if (!dir.isEmpty() && capture < 3 && elapsed >= QList<int>{500, 4550, 11400}.at(capture)) {
            QVERIFY(widget->grabFramebuffer().save(QDir(dir).filePath("cycle-%1.png").arg(capture)));
            ++capture;
        }
        ++frames;
        QTest::qWait(50);
    }
    QStringList unchanged;
    QSet<QString> active;
    for (auto i = observed.cbegin(); i != observed.cend(); ++i) {
        if (i.value().size() < 2)
            unchanged << i.key().first + "." + i.key().second;
        else
            active.insert(i.key().first);
    }
    qInfo() << "Auto cycle:" << frames << "frames," << active.size() << "objects,"
            << observed.size() - unchanged.size() << "changing properties," << links.size() << "RMP bindings";
    QVERIFY2(unchanged.isEmpty(), qPrintable(unchanged.join(", ")));
    QCOMPARE(active.size(), 64);
    QCOMPARE(observed.value({"Su30RetractExtend_1", "value"}).size(), 3);
    QCOMPARE(observed.value({"Su30TrainSelector_1", "value"}).size(), 5);
    QCOMPARE(observed.value({"TpGain_1", "value"}).size(), 7);
    QCOMPARE(observed.value({ "Su30TargetType_2", "value" }).size(), 3);
    QCOMPARE(observed.value({"DiscreteTextIndicator_4", "value"}).size(), 10);
    QCOMPARE(userInput.size(), 0);
    QCOMPARE(static_cast<const TCommonModel*>(source)->ModelHeader.FrameCount, 0u);
    for (const auto id : {"Su30Mfd_1", "Su30Mfd_2", "Su30HdgBaroDisplay_1"}) {
        auto* screen = demo.objectById(id)->findChild<QQuickItem*>("displayKeyTest");
        QVERIFY(screen);
        QCOMPARE(screen->property("count").toInt(), QString(id).contains("Mfd") ? 28 : 3);
    }
    demo.setSignalsOnly(true);
    const auto singleFrame = poll(generator);
    std::memcpy(replay.bytes + offset, source, sizeof(TCommonModel));
    replay.produce(MODEL_INDEX_KAB);
    bridge.onNewData(singleFrame);
    receiver.onNewData(poll(playback));
    for (auto i = observed.cbegin(); i != observed.cend(); ++i) {
        const auto property = i.key().second.toUtf8();
        QCOMPARE(demo.objectById(i.key().first)->property(property).toDouble(),
                 monitor.objectById(i.key().first)->property(property).toDouble());
    }
    QTest::qWait(100);
    if (!dir.isEmpty())
        QVERIFY(widget->grabFramebuffer().save(QDir(dir).filePath("cycle-rmp.png")));
    demo.setSignalsOnly(false);
    bridge.onNewData(poll(generator));
    generator.setSimulationAutomatic(false);
    bridge.onNewData(poll(generator));
    QCOMPARE(demo.objectById("Su30Mfd_1")->property("top1").toInt(), 0);
    QCOMPARE(demo.objectById("Su30Mfd_1")->findChild<QQuickItem*>("displayKeyTest")->property("count").toInt(), 0);
    QVERIFY(demo.objectById("Su30LandingGear_1")->property("runtimeMode").toBool());
    // Local checks may not run on the ordinary reader or mutate even a single byte there.
    const QByteArray original(replay.bytes + offset, sizeof(TCommonModel));
    playback.setSimulationAutomatic(true);
    QCOMPARE(QByteArray(replay.bytes + offset, sizeof(TCommonModel)), original);
}

void RanetBoundaryTest::liveIndicatorSourcesWhenAvailable()
{
    const auto rmp = qEnvironmentVariable("RANET_LIVE_RMP");
    if (rmp.isEmpty()) QSKIP("Set RANET_LIVE_RMP for a real installed model");
    ReadRanet reader;
    QVERIFY(reader.loadSourcesFromRmp(rmp));
    for (const auto source : {"blk_pi_mode", "blk_pi_reserve1", "blk_pi_reserve2", "blk_pi_vpu", "blk_pi_bloks_empty"})
        QVERIFY(reader.hasSource(source));
    QCOMPARE(reader.sourceBitLength("blk_pi_mode"), 3);
    QCOMPARE(reader.sourceBitLength("blk_pi_reserve1"), 3);
    QCOMPARE(reader.sourceBitLength("blk_pi_reserve2"), 3);
    QCOMPARE(reader.sourceBitLength("blk_pi_vpu"), 4);
    QCOMPARE(reader.sourceBitLength("blk_pi_bloks_empty"), 1);
    const auto name = qEnvironmentVariable("RANET_LIVE_MEMORY", "RaNETFileMappingObject");
    const auto handle = OpenFileMappingA(FILE_MAP_READ, FALSE, name.toLocal8Bit().constData());
    if (!handle) QSKIP("Real RaNET shared memory is not running; simulation is tested separately");
    CloseHandle(handle);
    reader.connectToRanet(name, qEnvironmentVariableIntValue("RANET_LIVE_MODEL"));
    QVERIFY(reader.isConnected());
    QTRY_VERIFY(poll(reader).hasData());
    const auto snapshot = poll(reader);
    QVERIFY(snapshot.hasData());
    for (const auto source : {"blk_pi_mode", "blk_pi_reserve1", "blk_pi_reserve2", "blk_pi_vpu", "blk_pi_bloks_empty"})
        QVERIFY(snapshot.readValue(source).isValid());
}

void RanetBoundaryTest::rejectsMalformedOffset_data()
{
    QTest::addColumn<QByteArray>("fields");
    QTest::newRow("text-offset") << QByteArray("abc;0;32");
    QTest::newRow("negative-offset") << QByteArray("-1;0;32");
    QTest::newRow("int-overflow") << QByteArray("2147483648;0;32");
    QTest::newRow("huge-offset") << QByteArray("999999999999999999999;0;32");
    QTest::newRow("offset-plus-size-overflow") << QByteArray("2147483647;0;32");
    QTest::newRow("bad-bit-offset") << QByteArray("100;abc;32");
    QTest::newRow("negative-length") << QByteArray("100;0;-1");
    QTest::newRow("length-overflow") << QByteArray("100;0;99999999999999999999");
}

void RanetBoundaryTest::rejectsMalformedOffset()
{
    QFETCH(QByteArray, fields);
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QFile file(dir.filePath("invalid.rmp"));
    QVERIFY2(file.open(QIODevice::WriteOnly), qPrintable(file.errorString() + " " + file.fileName()));
    file.write("Float;bad;invalid;" + fields + "\n");
    file.close();
    ReadRanet reader;
    QVERIFY(!reader.loadSourcesFromRmp(file.fileName()));
    QVERIFY(!reader.hasSource("bad"));
    Mapping memory;
    QVERIFY(memory.bytes);
    reader.connectToRanet(memory.name, 0);
    QVERIFY(!poll(reader).readValue("bad").isValid());
    QVERIFY(!reader.writeFloat("bad", 1));
}

void RanetBoundaryTest::oversizedLayoutDoesNotPublish()
{
    QTemporaryDir dir;
    QFile file(dir.filePath("oversized.rmp"));
    QVERIFY2(file.open(QIODevice::WriteOnly), qPrintable(file.errorString() + " " + file.fileName()));
    file.write("Float;safe;sample;100;0;32\nFloat;beyond;sample;65536;0;32\n");
    file.close();
    Mapping memory;
    QVERIFY(memory.bytes);
    ReadRanet reader;
    QVERIFY(reader.loadSourcesFromRmp(file.fileName()));
    reader.connectToRanet(memory.name, 0);
    memory.produce();
    QVERIFY(poll(reader).hasData());
    QVERIFY(reader.isConnected());
    QVERIFY(!reader.writeFloat("safe", 7.0f));
    QCOMPARE(reinterpret_cast<TModelHeader*>(memory.bytes)->WriteSize, 0u);
    float value = -1;
    std::memcpy(&value, memory.bytes + 100, sizeof(value));
    QCOMPARE(value, 0.0f);
    QVERIFY(!reader.writeFloat("beyond", 1));
    QCOMPARE(memory.bytes[65536], char(0));
}

void RanetBoundaryTest::scalarBounds_data()
{
    QTest::addColumn<QByteArray>("type");
    QTest::addColumn<int>("offset");
    QTest::addColumn<bool>("valid");
    QTest::newRow("last-float") << QByteArray("Float") << 65532 << true;
    QTest::newRow("float-crosses-end") << QByteArray("Float") << 65533 << false;
    QTest::newRow("float-at-end") << QByteArray("Float") << 65536 << false;
    QTest::newRow("last-bit") << QByteArray("Bit field") << 65535 << true;
    QTest::newRow("bit-at-end") << QByteArray("Bit field") << 65536 << false;
    QTest::newRow("last-uint16") << QByteArray("Unsigned short integer") << 65534 << true;
    QTest::newRow("uint16-crosses-end") << QByteArray("Unsigned short integer") << 65535 << false;
    QTest::newRow("last-uint32") << QByteArray("DWORD") << 65532 << true;
    QTest::newRow("uint32-crosses-end") << QByteArray("DWORD") << 65533 << false;
}

void RanetBoundaryTest::scalarBounds()
{
    QFETCH(QByteArray, type);
    QFETCH(int, offset);
    QFETCH(bool, valid);
    QTemporaryDir dir;
    const bool bit = type == "Bit field";
    const QString path = writeRmp(dir, type + ";value;sample;" + QByteArray::number(offset)
        + (bit ? ";7;1\n" : ";0;32\n"));
    QVERIFY(!path.isEmpty());
    Mapping memory;
    QVERIFY(memory.bytes);
    const float number = 12.5f;
    const quint16 small = 65535;
    const quint32 large = 0xfedcba98u;
    if (valid) {
        if (type == "Float") std::memcpy(memory.bytes + offset, &number, 4);
        else if (type == "DWORD") std::memcpy(memory.bytes + offset, &large, 4);
        else if (bit) memory.bytes[offset] = char(0x80);
        else std::memcpy(memory.bytes + offset, &small, 2);
    }
    ReadRanet reader;
    QCOMPARE(reader.loadSourcesFromRmp(path), valid);
    reader.connectToRanet(memory.name, 0);
    memory.produce();
    QVERIFY(reader.isConnected());
    const auto snapshot = poll(reader);
    const QVariant value = snapshot.readValue("value");
    QCOMPARE(value.isValid(), valid);
    if (valid) {
        if (type == "Float") QCOMPARE(value.toFloat(), 12.5f);
        else if (type == "DWORD") QCOMPARE(value.toUInt(), 0xfedcba98u);
        else if (bit) QCOMPARE(value.toBool(), true);
        else QCOMPARE(value.toUInt(), 65535u);
    }
    if (type == "Float") {
        QCOMPARE(reader.writeFloat("value", 2.5f), valid);
        if (valid) {
            QVERIFY(!reader.writeFloat("value", 0)); // Busy policy unchanged.
            QCOMPARE(snapshot.readValue("value").toFloat(), 12.5f);
            QCOMPARE(poll(reader).readValue("value").toFloat(), 2.5f);
            QCOMPARE(reinterpret_cast<TModelHeader*>(memory.bytes)->WriteSize, 65536u);
        }
    } else if (bit) {
        QCOMPARE(reader.writeBit("value", false), valid);
        if (valid) QCOMPARE(memory.bytes[offset], char(0));
    }
    // Neither read nor write may touch the neighbouring model slot.
    QCOMPARE(QByteArray(memory.bytes + 65536, 65536), QByteArray(65536, '\0'));
}

void RanetBoundaryTest::bitWritePreservesOtherBitsAndBusy()
{
    QTemporaryDir dir;
    const auto path = writeRmp(dir, "Bit field;bit;sample;100;2;1\n");
    QVERIFY(!path.isEmpty());
    Mapping memory;
    QVERIFY(memory.bytes);
    memory.bytes[100] = char(0xa1);
    ReadRanet reader;
    QVERIFY(reader.loadSourcesFromRmp(path));
    reader.connectToRanet(memory.name, 0);
    memory.produce();
    QVERIFY(poll(reader).writable());
    QVERIFY(reader.writeBit("bit", true));
    QCOMPARE(static_cast<unsigned char>(memory.bytes[100]), 0xa5);
    QVERIFY(!reader.writeBit("bit", false));
    QCOMPARE(static_cast<unsigned char>(memory.bytes[100]), 0xa5);
    reinterpret_cast<TModelHeader*>(memory.bytes)->WriteSize = 0;
    QVERIFY(reader.writeBit("bit", false));
    QCOMPARE(static_cast<unsigned char>(memory.bytes[100]), 0xa1);
    QCOMPARE(reinterpret_cast<TModelHeader*>(memory.bytes)->FrameCount, 3u);
}

void RanetBoundaryTest::flagsStillBlockWrites_data()
{
    QTest::addColumn<int>("flag");
    QTest::newRow("StopModel") << 0;
    QTest::newRow("ReadOnly") << 1;
    QTest::newRow("Playing") << 2;
    QTest::newRow("Pause") << 3;
}

void RanetBoundaryTest::flagsStillBlockWrites()
{
    QFETCH(int, flag);
    QTemporaryDir dir;
    const auto path = writeRmp(dir, "Float;f;sample;100;0;32\nBit field;b;sample;104;1;1\n");
    QVERIFY(!path.isEmpty());
    Mapping memory;
    QVERIFY(memory.bytes);
    auto* header = reinterpret_cast<TModelHeader*>(memory.bytes);
    if (flag == 0) header->StopModel = 1;
    if (flag == 1) header->ReadOnly = 1;
    if (flag == 2) header->Playing = 1;
    if (flag == 3) header->Pause = 1;
    ReadRanet reader;
    QVERIFY(reader.loadSourcesFromRmp(path));
    reader.connectToRanet(memory.name, 0);
    memory.produce();
    QVERIFY(!poll(reader).writable());
    QVERIFY(!reader.writeFloat("f", 1));
    QVERIFY(!reader.writeBit("b", true));
    QCOMPARE(header->WriteSize, 0u);
    QCOMPARE(header->FrameCount, 1u);
    QCOMPARE(QByteArray(memory.bytes + 100, 5), QByteArray(5, '\0'));
}

void RanetBoundaryTest::queuedSnapshotSurvivesDisconnectAndUpdatesBinding()
{
    QTemporaryDir dir;
    const auto path = writeRmp(dir, "Bit field;lamp;sample;100;0;1\n");
    QVERIFY(!path.isEmpty());
    const auto library = QStringLiteral(TEST_WORKSPACE_ROOT "/ComponentLibrary");
    QFile scene(dir.filePath("scene.json"));
    QVERIFY(scene.open(QIODevice::WriteOnly));
    scene.write(R"({"Lamp":[{"type":"Lamp","subtype":"FaultAnnunciator","name":"lamp_1",
        "componentPath":"elements/Controls/simple/Indicators/FaultAnnunciator/FaultAnnunciator.qml",
        "width":50,"height":50,"customProperties":{"m_value":0}}]})");
    scene.close();
    SimplifiedCabView view;
    view.setComponentLibraryPath(library);
    QVERIFY(view.loadJsonScene(scene.fileName()));
    QVERIFY(view.objectById("lamp_1"));
    BindingManager bindings;
    bindings.addBinding({"lamp", "lamp_1", "m_value"});
    Mapping memory;
    QVERIFY(memory.bytes);
    memory.bytes[100] = 1;
    Worker worker;
    ModelDataBridge bridge(worker.reader, &view, &bindings);
    PanelInspectorModel inspector(&bridge);
    inspector.setView(&view);
    QObject receiver;
    int applied = 0;
    bool valueAfterDisconnect = false;
    connect(worker.reader, &ReadRanet::newData, &receiver,
        [&](const ReadRanet::Snapshot& snapshot) {
            bridge.onNewData(snapshot);
            if (snapshot.hasData()) {
                ++applied;
                valueAfterDisconnect = view.objectById("lamp_1")->property("m_value").toBool();
                inspector.refresh();
                QCOMPARE(inspector.rowCount(), 1);
                QCOMPARE(inspector.index(0, PanelInspectorModel::WireValue).data().toString(), "true");
                QVERIFY(bindings.validate(&view, snapshot).isEmpty());
            }
        }, Qt::QueuedConnection);
    worker.run([&]() {
        worker.reader->loadSourcesFromRmp(path);
        worker.reader->connectToRanet(memory.name, 0);
        memory.produce();
        QMetaObject::invokeMethod(worker.reader, "readNextFrame", Qt::DirectConnection);
        worker.reader->disconnectFromRanet();
    });
    // GUI has not dispatched any queued snapshot; the worker has unmapped.
    QCOMPARE(applied, 0);
    memory.bytes[100] = 0;
    QCoreApplication::sendPostedEvents(&receiver, QEvent::MetaCall);
    QCOMPARE(applied, 1);
    QVERIFY(valueAfterDisconnect);
    QVERIFY(!bridge.latestSnapshot().hasData());
    QVERIFY(!bridge.latestSnapshot().readValue("lamp").isValid());
    inspector.refresh();
    QCOMPARE(inspector.index(0, PanelInspectorModel::WireValue).data().toString(), "—");
}

void RanetBoundaryTest::reloadKeepsEachSnapshotsCatalog()
{
    QTemporaryDir dir;
    const auto oldPath = writeRmp(dir, "Float;value;old;100;0;32\n", "old.rmp");
    const auto newPath = writeRmp(dir, "Float;value;new;200;0;32\n", "new.rmp");
    const auto extraPath = writeRmp(dir, "DWORD;extra;extra;204;0;32\n", "extra.rmp");
    QVERIFY(!oldPath.isEmpty() && !newPath.isEmpty() && !extraPath.isEmpty());
    Mapping memory;
    QVERIFY(memory.bytes);
    const float oldValue = 3.5f, newValue = 9.25f;
    std::memcpy(memory.bytes + 100, &oldValue, 4);
    std::memcpy(memory.bytes + 200, &newValue, 4);
    Worker worker;
    QObject receiver;
    QList<ReadRanet::Snapshot> frames;
    connect(worker.reader, &ReadRanet::newData, &receiver,
        [&](const ReadRanet::Snapshot& frame) { if (frame.hasData()) frames.append(frame); },
        Qt::QueuedConnection);
    worker.run([&]() {
        worker.reader->loadSourcesFromRmp(oldPath);
        worker.reader->connectToRanet(memory.name, 0);
        memory.produce();
        QMetaObject::invokeMethod(worker.reader, "readNextFrame", Qt::DirectConnection);
        worker.reader->loadSourcesFromRmpFiles({newPath, extraPath});
        worker.reader->disconnectFromRanet();
    });
    QCoreApplication::sendPostedEvents(&receiver, QEvent::MetaCall);
    QCOMPARE(frames.size(), 2); // No partial catalog from the two-file reload.
    QCOMPARE(frames[0].readValue("value").toFloat(), 3.5f);
    QCOMPARE(frames[1].readValue("value").toFloat(), 9.25f);
    QVERIFY(!frames[0].hasSource("extra"));
    QVERIFY(frames[1].hasSource("extra"));
    QCOMPARE(frames[0].loadedRmpFileNames(), QStringList({"old.rmp"}));
    QCOMPARE(frames[1].loadedRmpFileNames(), QStringList({"extra.rmp", "new.rmp"}));
}

void RanetBoundaryTest::repeatedConnectUsesSelectedModel()
{
    QTemporaryDir dir;
    const auto path = writeRmp(dir, "Float;f;sample;2000;0;32\n");
    QVERIFY(!path.isEmpty());
    Mapping memory;
    QVERIFY(memory.bytes);
    const float first = 4, second = 8;
    std::memcpy(memory.bytes + 2000, &first, 4);
    std::memcpy(memory.bytes + 65536 + 2000, &second, 4);
    ReadRanet reader;
    QVERIFY(reader.loadSourcesFromRmp(path));
    reader.connectToRanet(memory.name, 0);
    memory.produce();
    QCOMPARE(poll(reader).readValue("f").toFloat(), 4.0f);
    reader.disconnectFromRanet();
    QVERIFY(!reader.isConnected());
    QVERIFY(!reader.writeFloat("f", 10));
    reader.connectToRanet(memory.name, 1);
    memory.produce(1);
    QCOMPARE(poll(reader).readValue("f").toFloat(), 8.0f);
    QVERIFY(reader.writeFloat("f", 16));
    float untouched = 0;
    std::memcpy(&untouched, memory.bytes + 2000, 4);
    QCOMPARE(untouched, 4.0f);
    QCOMPARE(poll(reader).readValue("f").toFloat(), 16.0f);
}

void RanetBoundaryTest::failedConnectAndDisconnectedWrites()
{
    ReadRanet reader;
    QSignalSpy failures(&reader, &ReadRanet::connectionFailed);
    reader.connectToRanet("NoSuchMapping_" + QUuid::createUuid().toString(), 0);
    QCOMPARE(failures.size(), 1);
    QVERIFY(!reader.isConnected());
    QVERIFY(!reader.writeFloat("f", 1));
    QVERIFY(!reader.writeBit("b", true));
}

QTEST_MAIN(RanetBoundaryTest)
#include "tst_ranetboundary.moc"
