#include <QtTest>
#include <QTemporaryDir>
#include <QUuid>
#include <QThread>
#include <cstring>
#include "readranet.h"
#include "modeldatabridge.h"

class Mapping
{
public:
    QString name = "RanetBoundaryTest_" + QUuid::createUuid().toString(QUuid::Id128);
    // A second model slot is a sentinel: selecting slot 1 must not read slot 0.
    HANDLE handle = CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE,
                                      0, 131072, name.toLatin1().constData());
    char* bytes = handle ? static_cast<char*>(MapViewOfFile(
        handle, FILE_MAP_ALL_ACCESS, 0, 0, 131072)) : nullptr;
    Mapping() { if (bytes) std::memset(bytes, 0, 131072); }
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
    void readsPackedIndicatorFields();
    void packedIndicatorsReachIndependentBindings();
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
    const auto original = qEnvironmentVariable("INDICATOR_SCENE_INPUT", QFINDTESTDATA("../../../WorkSpaceLibGit/WorkspaceLibrary/confJson/Su27.json"));
    QVERIFY(!original.isEmpty());
    QFile file(original);
    QVERIFY(file.open(QIODevice::ReadOnly));
    const auto groups = QJsonDocument::fromJson(file.readAll()).object();
    QJsonArray indicators;
    const QStringList weaponStates{"A-G", "STP", "LRM", "MRM", "B", "R", "SRM"};
    const QStringList gunStates{"1/2", "30", "RDS", "40", "RL", "10", "3/4"};
    for (const auto &type : {"DiscreteTextIndicator", "RectangularIndicator"}) {
        for (const auto &record : groups[type].toArray()) {
            auto object = record.toObject();
            indicators.append(object);
        }
    }
    QCOMPARE(indicators.size(), 5);
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const auto scene = dir.filePath("scene.json");
    QFile savedScene(scene);
    QVERIFY(savedScene.open(QIODevice::WriteOnly));
    savedScene.write(QJsonDocument(indicators).toJson());
    savedScene.close();
    QVERIFY(QFile::copy(QFileInfo(original).absoluteDir().filePath("Su27.bindings.json"),
                       dir.filePath("scene.bindings.json")));
    const auto rmp = writeRmp(dir,
        "Bit field;blk_pi_mode;opern;464;4;3\n"
        "Bit field;blk_pi_reserve1;stby1;464;7;3\n"
        "Bit field;blk_pi_reserve2;stby2;465;2;3\n"
        "Bit field;blk_pi_bloks_empty;empty;465;5;1\n"
        "Bit field;blk_pi_vpu;gun;466;0;4\n");
    Mapping memory;
    QVERIFY(memory.bytes);
    ReadRanet reader;
    QVERIFY(reader.loadSourcesFromRmp(rmp));
    reader.connectToRanet(memory.name, 0);
    SimplifiedCabView view;
    view.setComponentLibraryPath(QFileInfo(original).absoluteDir().absoluteFilePath("../ComponentLibrary"));
    BindingManager bindings;
    QVERIFY2(view.loadJsonScene(scene, &bindings), qPrintable(view.restorationErrors().join('\n')));
    QCOMPARE(bindings.bindings().size(), 5);
    ModelDataBridge bridge(&reader, &view, &bindings);
    QVERIFY(bindings.validate(&view, poll(reader)).isEmpty());
    for (int value = 0; value < 7; ++value) {
        const quint16 packed = (value << 4) | ((6-value) << 7) | (2 << 10) | ((value%2) << 13);
        memory.bytes[464] = char(packed & 255);
        memory.bytes[465] = char(packed >> 8);
        memory.bytes[466] = char(value);
        bridge.onNewData(poll(reader));
        QCOMPARE(view.objectById("WeaponOpern")->property("displayText").toString(), weaponStates[value]);
        QCOMPARE(view.objectById("WeaponStbyUpper")->property("displayText").toString(), weaponStates[6-value]);
        QCOMPARE(view.objectById("WeaponStbyLower")->property("displayText").toString(), QString("LRM"));
        QCOMPARE(view.objectById("GunReserve")->property("displayText").toString(), gunStates[value]);
        QCOMPARE(view.objectById("PodsEmpty")->property("value").toInt(), value%2);
    }
    QVERIFY(bindings.save());
    QVERIFY(view.loadJsonScene(scene, &bindings));
    QCOMPARE(bindings.bindings().size(), 5);
    QCOMPARE(view.objectById("WeaponOpern")->property("displayText").toString(), QString("SRM"));
    QCOMPARE(view.objectById("GunReserve")->property("displayText").toString(), QString("3/4"));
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
    QVERIFY(reader.writeBit("bit", true));
    QCOMPARE(static_cast<unsigned char>(memory.bytes[100]), 0xa5);
    QVERIFY(!reader.writeBit("bit", false));
    QCOMPARE(static_cast<unsigned char>(memory.bytes[100]), 0xa5);
    reinterpret_cast<TModelHeader*>(memory.bytes)->WriteSize = 0;
    QVERIFY(reader.writeBit("bit", false));
    QCOMPARE(static_cast<unsigned char>(memory.bytes[100]), 0xa1);
    QCOMPARE(reinterpret_cast<TModelHeader*>(memory.bytes)->FrameCount, 2u);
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
    QVERIFY(!reader.writeFloat("f", 1));
    QVERIFY(!reader.writeBit("b", true));
    QCOMPARE(header->WriteSize, 0u);
    QCOMPARE(header->FrameCount, 0u);
    QCOMPARE(QByteArray(memory.bytes + 100, 5), QByteArray(5, '\0'));
}

void RanetBoundaryTest::queuedSnapshotSurvivesDisconnectAndUpdatesBinding()
{
    QTemporaryDir dir;
    const auto path = writeRmp(dir, "Bit field;lamp;sample;100;0;1\n");
    QVERIFY(!path.isEmpty());
    // Resolve a specific asset, not a directory name that may also exist near
    // the shadow build (for example a deployment copy in the user's profile).
    const QString lampFile = QFINDTESTDATA(
        "../../../ComponentLibrary/elements/Controls/simple/Lamps/Red_lb/Red_lb.qml");
    QVERIFY(!lampFile.isEmpty());
    QDir libraryDir = QFileInfo(lampFile).absoluteDir();
    for (int i = 0; i < 5; ++i)
        QVERIFY(libraryDir.cdUp());
    const QString library = libraryDir.canonicalPath();
    QFile scene(dir.filePath("scene.json"));
    QVERIFY(scene.open(QIODevice::WriteOnly));
    scene.write(R"({"Lamp":[{"type":"Lamp","subtype":"Red_lb","name":"lamp_1",
        "componentPath":"elements/Controls/simple/Lamps/Red_lb/Red_lb.qml",
        "width":50,"height":50,"customProperties":{"oN":0}}]})");
    scene.close();
    SimplifiedCabView view;
    view.setComponentLibraryPath(library);
    view.loadJsonScene(scene.fileName());
    QVERIFY(view.objectById("lamp_1"));
    BindingManager bindings;
    bindings.addBinding({"lamp", "lamp_1", "oN"});
    Mapping memory;
    QVERIFY(memory.bytes);
    memory.bytes[100] = 1;
    Worker worker;
    ModelDataBridge bridge(worker.reader, &view, &bindings);
    QObject receiver;
    int applied = 0;
    bool valueAfterDisconnect = false;
    connect(worker.reader, &ReadRanet::newData, &receiver,
        [&](const ReadRanet::Snapshot& snapshot) {
            bridge.onNewData(snapshot);
            if (snapshot.hasData()) {
                ++applied;
                valueAfterDisconnect = view.objectById("lamp_1")->property("oN").toBool();
                QCOMPARE(bridge.inspectorRowsForView(&view).first().toMap()["value"].toBool(), true);
                QVERIFY(bindings.validate(&view, snapshot).isEmpty());
            }
        }, Qt::QueuedConnection);
    worker.run([&]() {
        worker.reader->loadSourcesFromRmp(path);
        worker.reader->connectToRanet(memory.name, 0);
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
    QCOMPARE(poll(reader).readValue("f").toFloat(), 4.0f);
    reader.disconnectFromRanet();
    QVERIFY(!reader.isConnected());
    QVERIFY(!reader.writeFloat("f", 10));
    reader.connectToRanet(memory.name, 1);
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
