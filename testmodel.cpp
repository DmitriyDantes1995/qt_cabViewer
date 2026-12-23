#include "readranet.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDataStream>
#include <QProcess>
#include <QUuid>
#include <iostream>
#include <cstring>

namespace {
const QString testMap = ":/private-channels";

// Pipes carry the test plan and frame boundaries only. Commands, responses and
// their acknowledgements (WriteSize) travel through the two mapped views.
QByteArray exchange(QProcess& peer, const QByteArray& request, int timeout)
{
    if (peer.state() != QProcess::Running || peer.write(request + '\n') < 0)
        return {};
    QDeadlineTimer deadline(timeout);
    while (!peer.canReadLine()) {
        if (deadline.hasExpired() || !peer.waitForReadyRead(int(deadline.remainingTime())))
            return {};
    }
    return peer.readLine().trimmed();
}

QByteArray plan(const QList<ReadRanet::TestChannel>& tests)
{
    QByteArray data;
    QDataStream out(&data, QIODevice::WriteOnly);
    for (const auto& test : tests) {
        const auto& d = test.domain;
        out << test.prefix << d.id << d.key << test.writable << quint32(d.positions.size()) << d.pulse << d.pulseCount
            << d.minimum << d.maximum << d.step << d.reverse << d.intervalMs;
        for (const auto& position : d.positions)
            out << position.value.toDouble();
    }
    return data.toBase64();
}

bool readPlan(const QByteArray& data, QList<ReadRanet::TestChannel>& tests)
{
    QDataStream in(QByteArray::fromBase64(data));
    while (!in.atEnd()) {
        ReadRanet::TestChannel test;
        auto& d = test.domain;
        quint32 positions = 0;
        in >> test.prefix >> d.id >> d.key >> test.writable >> positions >> d.pulse >> d.pulseCount
           >> d.minimum >> d.maximum >> d.step >> d.reverse >> d.intervalMs;
        if (in.status() != QDataStream::Ok || d.intervalMs <= 0 || d.id.isEmpty() || d.key.isEmpty()
            || positions > in.device()->bytesAvailable() / qint64(sizeof(double))
            || (d.pulse >= 0 && (positions != 2 || d.pulseCount <= d.pulse || d.pulseCount > 10000)))
            return false;
        for (quint32 i = 0; i < positions; ++i) {
            double value;
            in >> value;
            if (in.status() != QDataStream::Ok || !qIsFinite(value))
                return false;
            d.positions.append(SceneChannel::Position{value, {}});
        }
        tests.append(test);
    }
    return true;
}
}

// Refuse a different revision or model even when its filename and index match.
QByteArray ReadRanet::layoutId() const
{
    QByteArray data;
    QDataStream out(&data, QIODevice::WriteOnly);
    for (auto it = m_sources.cbegin(); it != m_sources.cend(); ++it)
        out << it->qualifiedName(it.key());
    return QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex();
}

bool ReadRanet::addTestChannels(const QList<TestChannel>& tests)
{
    // One aligned slot per dynamic property after the last known RMP byte.
    int offset = int(sizeof(TModelHeader));
    for (int size : std::as_const(m_rmpModelSizes))
        offset = qMax(offset, size);
    offset = (offset + 3) & ~3;
    if (tests.size() > (qsizetype(sizeof(TCommonModel)) - offset) / 4)
        return false;
    for (const auto& test : tests) {
        const auto name = test.name();
        if (m_sources.contains(name))
            return false;
        SourceInfo info;
        info.type = test.binary() ? "bit" : "float";
        info.bitLength = info.type == "bit" ? 1 : 0;
        info.offset = offset;
        info.rmpPath = testMap;
        info.description = tr("Только для имитации · адрес стенда не назначен");
        m_sources.insert(name, info);
        m_tests.append(test);
        offset += 4;
    }
    m_rmpModelSizes.insert(testMap, offset);
    m_rmpLayoutsComplete.insert(testMap, true);
    return true;
}

void ReadRanet::connectTestModel(int index, bool automatic, const QList<TestChannel>& tests)
{
    if (!inWorkerThread())
        return;
    disconnectFromRanet();
    if (index != MODEL_INDEX_KAB || !matchesModel(index) || m_rmpModelSizes.size() != 1
        || !m_rmpLayoutsComplete.first()) {
        emit connectionFailed(tr("Для CabinaModel нужна одна полная карта ModelKab, индекс 8."));
        return;
    }
    auto peer = std::make_unique<QProcess>();
    peer->start(QCoreApplication::applicationDirPath() + "/CabinaModel.exe", {"--private-model"});
    if (!peer->waitForStarted(2500)) {
        emit connectionFailed(tr("Не удалось запустить CabinaModel.exe рядом с Viewer."));
        return;
    }
    const auto hello = exchange(*peer, layoutId() + ":2:" + plan(tests), 3000);
    const auto id = QUuid::fromRfc4122(QByteArray::fromHex(hello));
    if (id.isNull() || hello != id.toByteArray(QUuid::Id128)) {
        peer->closeWriteChannel();
        peer->waitForFinished(500);
        emit connectionFailed(hello == "MAP" ? tr("Карта отличается от встроенной ModelKab. Проверьте версию RMP.")
                                             : tr("Тестовая модель не подтвердила запуск."));
        return;
    }
    // Only the child creates a mapping. The user-configured name is never used.
    connectToRanet("CabinaSim_" + id.toString(QUuid::Id128), index);
    if (!m_connected)
        return;
    m_partner = peer.release();
    m_partner->setParent(this);
    if (!addTestChannels(tests)) {
        disconnectFromRanet();
        emit connectionFailed(tr("Невозможно выделить уникальные тестовые ячейки."));
        return;
    }
    m_simulationTime.start();
    setSimulationAutomatic(automatic);
}

bool ReadRanet::advancePartner(char command)
{
    // The worker is the sole writer until it requests the next model frame.
    bool ok = false;
    const auto time = exchange(*m_partner, QByteArray(1, command), 900).toLongLong(&ok);
    if (!ok || time < 0 || m_modelBuffer->ModelHeader.WriteSize) {
        disconnectFromRanet();
        emit connectionFailed(tr("CabinaModel не подтвердила кадр. Обмен остановлен."));
        return false;
    }
    m_frameTimeMs = time;
    return true;
}

void ReadRanet::stopTestModel()
{
    if (m_partner) {
        m_partner->closeWriteChannel();
        if (!m_partner->waitForFinished(500)) {
            m_partner->kill();
            m_partner->waitForFinished(500);
        }
        delete m_partner;
        m_partner = nullptr;
    }
    for (const auto& test : std::as_const(m_tests))
        m_sources.remove(test.name());
    m_tests.clear();
    m_rmpModelSizes.remove(testMap);
    m_rmpLayoutsComplete.remove(testMap);
}

int ReadRanet::serveTestModel()
{
    std::string line;
    if (!std::getline(std::cin, line))
        return 2;
    const auto message = QByteArray::fromStdString(line);
    if (!loadSourcesFromRmp(":/debug/import/ModelKab.rmp") || message.left(64) != layoutId()) {
        std::cout << "MAP" << std::endl;
        return 3;
    }
    QList<TestChannel> tests;
    if (message.mid(64, 3) != ":2:" || !readPlan(message.mid(67), tests))
        return 4;
    connectIsolated(MODEL_INDEX_KAB, false);
    if (!m_connected || !addTestChannels(tests))
        return 5;
    m_readTimer->stop();
    std::cout << m_commonMemoryName.mid(QStringLiteral("CabinaSim_").size()).toStdString() << std::endl;
    while (std::getline(std::cin, line)) {
        if (line == "T")
            updateSimulatedFrame();
        else if (line == "R" || line == "W")
            setSimulationAutomatic(line == "R");
        else
            return 6;
        std::cout << m_frameTimeMs << std::endl;
    }
    return 0; // Parent closed its pipe, including on an unexpected exit.
}

void ReadRanet::updateTestChannels(qint64 elapsed)
{
    auto* bytes = reinterpret_cast<unsigned char*>(m_modelBuffer);
    for (const auto& test : std::as_const(m_tests)) {
        if (!m_automatic && test.writable)
            continue;
        const auto& d = test.domain;
        auto sample = d.sample(elapsed);
        // Local FE lamp feedback only. This is not a claim about a stand address.
        if (!m_automatic && d.key == "indicator") {
            const auto button = m_sources.constFind("SIM/" + test.prefix + d.id + "/feButton");
            if (button != m_sources.cend() && button->rmpPath == testMap)
                sample = int(bytes[button->offset] & 1);
        }
        auto* slot = bytes + m_sources.value(test.name()).offset;
        if (!test.binary()) {
            const float value = sample.toFloat();
            std::memcpy(slot, &value, sizeof(value));
        } else {
            *slot = sample.toBool();
        }
    }
}
