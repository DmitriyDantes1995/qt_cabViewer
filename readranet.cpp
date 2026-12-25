#include "readranet.h"
#include "ranetintegerreader.h"

#include <QFileInfo>
#include <QProcess>
#include <QTextStream>
#include <QStringConverter>
#include <QThread>
#include <QUuid>
#include <cmath>

#include <cstring>
#include <limits>

namespace
{
constexpr qint64 FrameTimeoutMs = 1500;
constexpr qint64 WriteTimeoutMs = 1000;

// These identifiers and indices describe the two cockpit stations in ModelCommonHeader.
// Other models (including the Su-25 adapter) have independent signal contracts.
QString cockpitPrefix(int index)
{
    switch (index) {
    case MODEL_INDEX_KAB: return QStringLiteral("KAB1_");
    case MODEL_INDEX_KAB2: return QStringLiteral("KAB2_");
    case MODEL_INDEX_COCPITADAPT: return QStringLiteral("MCA1_");
    case MODEL_INDEX_COCPITADAPT2: return QStringLiteral("MCA2_");
    default: return {};
    }
}

QString signalDescription(QString text)
{
    // Keep units, signs and code tables intact. Ignore only typography.
    text = text.simplified().replace(" : ", " ").replace(": ", " ");
    if (text.endsWith('.'))
        text.chop(1);
    return text;
}

void setFieldBits(unsigned char* raw, int offset, int width, quint32 value)
{
    for (int i = 0; i < width; ++i) {
        const int pos = offset + i;
        const auto mask = 1u << (pos % 8);
        auto& byte = raw[pos / 8];
        byte = (value & (1u << i)) ? (byte | mask) : (byte & ~mask);
    }
}

qint64 rmpFieldSize(const QString& valueType, int bitOffset, int bitLength)
{
    const QString type = valueType.trimmed().toLower();

    if (type == QStringLiteral("bit field")) {
        if (bitOffset < 0 || bitLength <= 0) {
            return 0;
        }
        return (qint64(bitOffset) + bitLength + 7) / 8;
    }

    // These fields contribute to the layout but are not exposed as numeric controls.
    if (type == QStringLiteral("unicode string"))
        return bitLength > 0 ? 2LL * bitLength : 0;
    if (type == QStringLiteral("arinc"))
        return 4;

    if (type == QStringLiteral("string") ||
        type == QStringLiteral("ansi string")) {
        return bitLength > 0 ? bitLength : 0;
    }

    if (type == QStringLiteral("char") ||
        type == QStringLiteral("unsigned char")) {
        return 1;
    }

    if (type == QStringLiteral("short integer") ||
        type == QStringLiteral("unsigned short integer") ||
        type == QStringLiteral("word")) {
        return 2;
    }

    if (type == QStringLiteral("float") ||
        type == QStringLiteral("integer") ||
        type == QStringLiteral("unsigned") ||
        type == QStringLiteral("dword")) {
        return 4;
    }

    if (type == QStringLiteral("double") ||
        type == QStringLiteral("int64")) {
        return 8;
    }

    return -1; // Unknown type, distinct from a known field with zero length.
}
}

ReadRanet::ReadRanet(QObject* parent)
    : QObject(parent)
{
    qRegisterMetaType<ReadRanet::Snapshot>();
}

ReadRanet::ReadRanet(const Snapshot& catalog) : ReadRanet()
{
    setCatalog(catalog);
}

void ReadRanet::setCatalog(const Snapshot& catalog)
{
    // Only the implicitly shared RMP catalog. No frame, connection or write queue is inherited.
    m_sources = catalog.m_sources;
    m_aliases = catalog.m_aliases;
    m_ambiguous = catalog.m_ambiguous;
    m_rmpIndices = catalog.m_indices;
    m_rmpModelSizes = catalog.m_sizes;
    m_rmpLayoutsComplete = catalog.m_layouts;
}

bool ReadRanet::inWorkerThread() const
{
    if (QThread::currentThread() == thread())
        return true;
    qCritical() << "ReadRanet: worker-owned API called from another thread";
    return false;
}

ReadRanet::~ReadRanet()
{
    stopTestModel();
    if (m_readTimer) {
        m_readTimer->stop();
    }

    releaseMappedMemory();
}

void ReadRanet::connectToRanet(
    const QString& commonMemoryName,
    int modelIndex,
    const QString& modelName,
    const QString& modelMap)
{
    if (!inWorkerThread())
        return;
    disconnectFromRanet();

    const QString trimmedMemoryName = commonMemoryName.trimmed();

    if (trimmedMemoryName.isEmpty()) {
        emit connectionFailed(
            tr("Имя общей памяти не задано.")
            );
        return;
    }

    if (modelIndex < 0 || modelIndex >= MaxModelCount) {
        emit connectionFailed(
            tr("Недопустимый индекс модели: %1.")
                .arg(modelIndex)
            );
        return;
    }

    if (modelMap.isEmpty() && !matchesModel(modelIndex)) {
        emit connectionFailed(tr("Индекс модели %1 отсутствует в выбранной карте RMP.").arg(modelIndex));
        return;
    }
    // Map just the selected slot. A stand with a read-only ACL is still a valid data source.
    const auto name = trimmedMemoryName.toStdWString();
    DWORD access = FILE_MAP_READ | FILE_MAP_WRITE;
    HANDLE mapFile = OpenFileMappingW(access, FALSE, name.c_str());
    if (!mapFile && GetLastError() == ERROR_ACCESS_DENIED) {
        access = FILE_MAP_READ;
        mapFile = OpenFileMappingW(access, FALSE, name.c_str());
    }
    auto* modelBuffer = mapFile ? static_cast<TCommonModel*>(MapViewOfFile(
        mapFile, access, 0, modelIndex * sizeof(TCommonModel), sizeof(TCommonModel))) : nullptr;
    if (!modelBuffer) {
        const DWORD error = GetLastError();
        if (mapFile)
            CloseHandle(mapFile);
        if (!modelName.isEmpty() && error == ERROR_FILE_NOT_FOUND) {
            emit waitingForRanet();
            return;
        }
        const auto reason = error == ERROR_FILE_NOT_FOUND
            ? tr("Общая память «%1» не найдена. Проверьте имя и убедитесь, что RaNET запущен.").arg(trimmedMemoryName)
            : error == ERROR_ACCESS_DENIED
                ? tr("Нет доступа к общей памяти «%1». Проверьте права доступа.").arg(trimmedMemoryName)
                : tr("Не удалось открыть память «%1» для модели %2. Код ошибки Windows %3.")
                    .arg(trimmedMemoryName).arg(modelIndex).arg(error);
        emit connectionFailed(reason);
        return;
    }

    m_mapFile = mapFile;
    m_modelBuffer = modelBuffer;
    m_mappedSize = sizeof(TCommonModel);
    m_readOnlyMapping = access == FILE_MAP_READ;
    m_modelName = modelName;
    if (!modelMap.isEmpty()) {
        ReadRanet candidate;
        const auto result = candidate.loadRmpFile(modelMap, false);
        if (!result.error.isEmpty() || candidate.m_rmpIndices.size() != 1 || !candidate.matchesModel(modelIndex)) {
            releaseMappedMemory();
            emit connectionFailed(!result.error.isEmpty() ? result.error
                : tr("Карта %1 не подтверждает индекс %2 из RaNET.ini.").arg(QFileInfo(modelMap).fileName()).arg(modelIndex));
            return;
        }
        // A stand's map belongs to this connection, never to the user's saved cabin.
        m_projectCatalog = catalogSnapshot();
        candidate.rebuildAliases();
        setCatalog(candidate.catalogSnapshot());
    }
    m_commonMemoryName = trimmedMemoryName;
    m_modelIndex = modelIndex;
    m_connected = true;
    ++m_session;
    m_link = Link::Waiting;
    m_lastFrame = m_modelBuffer->ModelHeader.FrameCount;
    m_seenFrame = false;
    m_heartbeat.start();
    m_busy.invalidate();

    if (!m_readTimer) {
        m_readTimer = new QTimer(this);
        m_readTimer->setTimerType(Qt::PreciseTimer);
        m_readTimer->setInterval(50);

        connect(
            m_readTimer,
            &QTimer::timeout,
            this,
            &ReadRanet::readNextFrame
            );
    }

    m_readTimer->start();

    emit connected(
        m_commonMemoryName,
        m_modelIndex
        );
}

void ReadRanet::disconnectFromRanet()
{
    if (!inWorkerThread())
        return;
    stopTestModel();
    m_simulationTime.invalidate();
    m_automatic = false;
    cancelPending();
    const bool wasConnected = m_connected;

    if (m_readTimer) {
        m_readTimer->stop();
    }

    releaseMappedMemory();

    if (m_projectCatalog) {
        setCatalog(*m_projectCatalog);
        m_projectCatalog.reset();
    }
    if (wasConnected) {
        m_link = Link::Offline;
        publishSnapshot(); // Metadata remains available; live values are invalid.
        emit disconnected();
    }
}

void ReadRanet::cancelPending()
{
    while (!m_pending.isEmpty()) {
        const auto next = m_pending.dequeue();
        emit controlFinished(next.id, next.source, next.value, WriteResult::Cancelled);
    }
}

QString ReadRanet::Snapshot::linkMessage() const
{
    switch (m_link) {
    case Link::WaitingReadOnly: return tr("Нет кадров модели. RaNET разрешает только чтение.");
    case Link::Waiting: return tr("Ожидание нового кадра модели. Запись заблокирована.");
    case Link::Stale: return tr("Нет новых кадров 1,5 с. Показания устарели. Проверьте модель или переподключитесь.");
    case Link::WrongModel: return tr("Данные в памяти принадлежат другой модели. Проверьте подключение.");
    case Link::Stopped: return tr("Модель остановлена. Показания устарели.");
    case Link::Paused: return tr("Модель на паузе. Запись отключена.");
    case Link::ReadOnly: return tr("Доступ к модели только для чтения.");
    case Link::Playing: return tr("Модель воспроизводит запись. Отправка команд отключена.");
    case Link::WriteStalled: return tr("Модель не освобождает ячейку записи. Отложенные команды отменены.");
    case Link::Interrupted: return tr("Тестовый обмен прерван. Показания устарели. Возобновите чтение.");
    default: return {};
    }
}

bool ReadRanet::matchesHeader(const TModelHeader& header) const
{
    if (m_simulationTime.isValid())
        return true;
    if (header.ModelIndex != m_modelIndex)
        return false;
    if (m_modelName.isEmpty() || !header.Name[0])
        return true;
    const auto name = QString::fromLocal8Bit(header.Name, qstrnlen(header.Name, sizeof(header.Name)));
    return !name.compare(m_modelName, Qt::CaseInsensitive);
}

void ReadRanet::checkLink()
{
    const auto& h = m_modelBuffer->ModelHeader;
    const bool simulated = m_simulationTime.isValid();
    // The mapping can remain open after the producer exits. A timer tick is
    // evidence of life only for our own generator or an acknowledged IPC step.
    const bool emptySlot = !simulated && !h.FrameCount && !h.ModelIndex && !h.Name[0];
    const bool wrongModel = !matchesHeader(h);
    if (emptySlot || wrongModel || h.StopModel) {
        m_seenFrame = false;
    } else if (simulated || h.FrameCount != m_lastFrame) {
        m_seenFrame = true;
        m_heartbeat.restart();
    }
    m_lastFrame = h.FrameCount;
    if (!h.WriteSize)
        m_busy.invalidate();
    else if (!m_busy.isValid())
        m_busy.start();
    const bool readOnly = h.ReadOnly || m_readOnlyMapping;
    const Link next = h.StopModel ? Link::Stopped
        : emptySlot ? (readOnly ? Link::WaitingReadOnly : Link::Waiting)
        : wrongModel ? Link::WrongModel
        : m_heartbeat.elapsed() >= FrameTimeoutMs ? Link::Stale
        : !m_seenFrame ? Link::Waiting : h.Pause ? Link::Paused
        : readOnly ? Link::ReadOnly : h.Playing ? Link::Playing
        : m_busy.isValid() && m_busy.elapsed() >= WriteTimeoutMs ? Link::WriteStalled : Link::Ready;
    if (next != Link::Ready && m_link == Link::Ready) {
        ++m_session;
        cancelPending();
    }
    m_link = next;
}

bool ReadRanet::canWriteNow() const
{
    if (!m_connected || m_link != Link::Ready || m_heartbeat.elapsed() >= FrameTimeoutMs
        || (m_busy.isValid() && m_busy.elapsed() >= WriteTimeoutMs))
        return false;
    const auto& h = m_modelBuffer->ModelHeader;
    return !m_readOnlyMapping && matchesHeader(h)
        && !(h.StopModel || h.ReadOnly || h.Playing || h.Pause);
}

void ReadRanet::setTestInterrupted(bool interrupted)
{
    if (!inWorkerThread() || !m_connected || !m_simulationTime.isValid()
        || interrupted == (m_link == Link::Interrupted))
        return;
    if (interrupted) {
        ++m_session;
        m_link = Link::Interrupted;
        cancelPending();
        publishSnapshot();
    } else {
        m_link = Link::Waiting;
        setSimulationAutomatic(true);
    }
}

void ReadRanet::readNextFrame()
{
    if (!inWorkerThread() || !m_connected || m_link == Link::Interrupted) {
        return;
    }

    if (m_partner) {
        if (!advancePartner('T'))
            return;
    } else if (m_simulationTime.isValid()) {
        updateSimulatedFrame();
    }
    checkLink();
    const auto& header = m_modelBuffer->ModelHeader;
    if (m_link == Link::Ready) {
        while (!m_pending.isEmpty()) {
            const auto next = m_pending.head();
            const auto enabled = next.enabled.lock();
            const bool cancelled = !enabled || !enabled->load();
            if (cancelled || next.deadline.hasExpired()) {
                m_pending.dequeue();
                emit controlFinished(next.id, next.source, next.value,
                    cancelled ? WriteResult::Cancelled : WriteResult::Timeout);
                continue;
            }
            if (!header.WriteSize) {
                m_pending.dequeue();
                const auto result = tryWriteValue(next.source, next.value, sourceType(next.source) != "float", next.id);
                if (result == WriteResult::Pending)
                    m_pending.prepend(next);
                else if (result == WriteResult::Rejected)
                    emit controlFinished(next.id, next.source, next.value, result);
            }
            break;
        }
    }
    publishSnapshot();
}

void ReadRanet::simulateSu27(const QString& rmp, bool automatic)
{
    if (!inWorkerThread())
        return;
    disconnectFromRanet();
    if (!loadSourcesFromRmp(rmp) || !m_rmpIndices.values().contains(MODEL_INDEX_KAB)
        || !hasSource("tbl_gears") || !hasSource("PHydro1")) {
        emit connectionFailed(tr("Simulation requires ModelKab.rmp (index 8)."));
        return;
    }
    connectIsolated(MODEL_INDEX_KAB, automatic);
}

void ReadRanet::connectIsolated(int modelIndex, bool automatic)
{
    if (!inWorkerThread())
        return;
    if (modelIndex < 0 || modelIndex >= MaxModelCount || !matchesModel(modelIndex) || m_sources.isEmpty()) {
        emit connectionFailed(tr("Проверьте выбранную карту и индекс модели."));
        return;
    }
    // Never use a configured or pre-existing mapping for generated data.
    const auto name = "CabinaSim_" + QUuid::createUuid().toString(QUuid::Id128);
    HANDLE local = CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0,
        (modelIndex + 1) * sizeof(TCommonModel), name.toLatin1().constData());
    if (!local || GetLastError() == ERROR_ALREADY_EXISTS) {
        if (local) CloseHandle(local);
        emit connectionFailed(tr("Не удалось создать отдельную память для тестовой модели."));
        return;
    }
    connectToRanet(name, modelIndex);
    CloseHandle(local);
    if (m_connected) {
        m_simulationTime.start();
        setSimulationAutomatic(automatic);
    }
}

void ReadRanet::setSimulationAutomatic(bool automatic)
{
    if (!inWorkerThread() || !m_simulationTime.isValid() || !m_connected || m_link == Link::Interrupted)
        return;
    // The timer is valid only for the private mapping. Clear held inputs on mode changes.
    cancelPending();
    ++m_session;
    m_flightClock = {};
    m_stopwatch = {};
    m_automatic = automatic;
    m_simulationTime.restart();
    if (m_partner) {
        if (advancePartner(automatic ? 'R' : 'W')) {
            checkLink();
            publishSnapshot();
        }
    } else {
        std::memset(m_modelBuffer, 0, sizeof(TCommonModel));
        readNextFrame();
    }
}

void ReadRanet::updateSimulatedFrame()
{
    // Test stimuli only. Resolve offsets from the same RMP as the viewer.
    auto* bytes = reinterpret_cast<unsigned char*>(m_modelBuffer);
    auto signal = [&](const QString& name, double value) {
        const auto it = m_sources.constFind(m_aliases.value(name, name));
        if (it == m_sources.cend() || it->offset < int(sizeof(TModelHeader)))
            return;
        auto* destination = bytes + it->offset;
        if (it->type == "float") {
            const float f = float(value);
            std::memcpy(destination, &f, sizeof(f));
        } else if (it->type == "uint16") {
            const quint16 word = quint16(value);
            std::memcpy(destination, &word, sizeof(word));
        } else if (it->type == "bit" && it->bitLength > 0 && it->bitLength <= 32) {
            setFieldBits(destination, it->bitOffset, it->bitLength, quint32(value));
        }
    };
    auto controls = catalogSnapshot();
    controls.m_bytes = QByteArray::fromRawData(reinterpret_cast<const char*>(bytes), m_mappedSize);
    m_frameTimeMs = m_simulationTime.elapsed();
    const double seconds = m_frameTimeMs / 1000.0;
    const auto sweep = (1.0 - std::cos(seconds * 0.6)) / 2.0;
    const int tick = int(m_frameTimeMs / 1000);
    const int phase = tick % 12;
    const bool lit = (tick / 3) % 2;
    // The test generator classifies signals by kind but writes each real RMP field only once.
    const auto kind = [prefix = cockpitPrefix(m_modelIndex)](QStringView name) {
        return name.startsWith(prefix) ? name.sliced(prefix.size()) : name;
    };
    if (m_automatic) {
        // Generate inputs only during observation. In control mode the user's
        // button edges and detents must survive subsequent model frames.
        for (auto it = m_sources.cbegin(); it != m_sources.cend(); ++it) {
            const auto name = kind(it.key());
            if (name.endsWith(u"_kab2"))
                continue;
            if (it->type == "bit" && it->bitLength == 1
                && (name.startsWith(u"btn_") || name.startsWith(u"tbl_")))
                signal(it.key(), (tick + it->offset) % 2);
            else if (it->type == "uint16" && name.startsWith(u"rst_"))
                signal(it.key(), qRound(65535 * sweep));
        }
        signal("tbl_purdeltah", tick % 11);
        signal("tbl_purmode", tick % 7);
        signal("tbl_ilsindic", tick % 6);
        signal("tbl_sdumode", tick % 3);
        signal("tbl_rls_mode", tick % 4);
        signal("tbl_rls_litera_rls", tick % 6);
        signal("btn_nav_mode", tick % 7);
        signal("tbl_sau_m", tick % 4);
        signal("tbl_arkch", tick % 9);
        signal("tgl_spo_mode", tick % 11);
        signal("tbl_tks_mode", tick % 4);
        signal("tbl_tks_rang", tick % 3);
        signal("tbl_aso_reg", tick % 9);
        signal("tbl_srzo", tick % 4);
        signal("tbl_srorequest", tick % 4);
        signal("tbl_acdc_test", tick % 3);
        signal("tbl_sdu1_test", tick % 3);
        signal("tbl_gears", phase >= 3 && phase < 9);
        signal("tbl_trimrp", (tick / 2) % 3);
        signal("tbl_nearfarndb", (tick / 2 + 1) % 3);
        signal("tbl_leading_edge", (tick / 2 + 2) % 3);
        signal("tbl_psrkompl", tick % 5);
        signal("btn_puemergjet", phase == 7);
        signal("tbl_pu_reservlaunch", phase == 5);
        signal("btn_vk", phase == 1);
        signal("btn_hydro_akk_test", phase == 4);
        signal("btn_timeflight", phase == 6);
        signal("btn_timesec", phase == 8);
        signal("btn_pu_emptypodjet", phase == 10);
        int shift = 0;
        for (const auto name : {"tbl_psr_pr_auto", "tbl_pubrake", "tbl_pu_cut", "tbl_puair",
                                "tbl_psrmaster", "tbl_puexpl", "tbl_r73cool"})
            signal(name, ((tick + shift++) / 2) % 2);
    }
    signal("arr_ksh", 0.5 + 2.5 * sweep);
    signal("arr_volt_dc", 30 * sweep);
    signal("arr_volt_ac", 150 * (1 - sweep));
    signal("arr_stab_lh", -15 + 35 * sweep);
    signal("arr_stab_rh", 20 - 35 * sweep);
    signal("lmp_rs2ch", 1 + tick % 20);
    signal("lmp_rs1ch", 1 + tick % 20);
    signal("lmp_aimwave", 1 + tick % 40);
    signal("lmp_aimcode", 1 + tick % 20);
    signal("lmp_aimcarry", 1 + tick % 8);
    signal("lmp_navchk", 1 + tick % 176);
    signal("blk_pi_mode", tick % 7);
    signal("blk_pi_reserve1", (tick + 2) % 7);
    signal("blk_pi_reserve2", (tick + 4) % 7);
    signal("blk_pi_vpu", tick % 10);
    signal("blk_pi_bloks_empty", tick % 2);
    signal("blk_pi_expl", (tick / 2) % 2);

    const bool down = controls.readValue("tbl_gears").toBool();
    const bool transit = m_automatic && (phase == 3 || phase == 9);
    for (auto it = m_sources.cbegin(); it != m_sources.cend(); ++it)
        if (kind(it.key()).startsWith(u"lmp_") && !it.key().endsWith("_kab2") && it->bitLength == 1)
            signal(it.key(), lit);
    for (const auto name : {"lmp_ip_gear", "lmp_ip_gear_lh", "lmp_ip_gear_rh"})
        signal(name, down && !transit);
    signal("lmp_gears", down && !transit);
    signal("lmp_ip_half_gear", transit);
    signal("lmp_tbltrimrp", controls.readValue("tbl_trimrp").toInt() == 0);
    signal("lmp_ip_le_flap_lh", controls.readValue("tbl_leading_edge").toInt() == 1);
    signal("lmp_ip_le_flap_rh", controls.readValue("tbl_leading_edge").toInt() == 1);
    signal("lmp_ff1tank", sweep < 0.75);
    signal("lmp_ff3tank", sweep < 0.50);
    signal("lmp_ff4tank", sweep < 0.25);
    signal("lmp_str_remfuel1500", 5000 * sweep <= 1500);
    signal("lmp_str_remfuel06", 5000 * sweep <= 600);
    signal("PHydro1", 300 * sweep);
    signal("PHydro2", 300 * (1 - sweep));
    signal("PHydroAkk", controls.readValue("btn_hydro_akk_test").toBool() ? 300 : 100);
    signal("pressbrakelh", 240 * sweep);
    signal("pressbrakerh", 130 * sweep);
    signal("Klinlh", 100 * sweep);
    signal("Klinrh", 100 * (1 - sweep));
    signal("flow", 4000 + 6000 * sweep);
    signal("fuel", 5000 * sweep);
    signal("time_tek", std::fmod(seconds + 9000, 43200));
    // Local test cycle: start, freeze, clear. Nothing here runs on a live model.
    auto clockValue = [&](DemoClock& clock, const QString& button) {
        const bool pressed = controls.readValue(button).toBool();
        if (pressed && !clock.pressed) {
            clock.phase = (clock.phase + 1) % 3;
            if (clock.phase == 1) clock.start = seconds;
            if (clock.phase == 0) clock.elapsed = 0;
        }
        clock.pressed = pressed;
        if (clock.phase == 1)
            clock.elapsed = seconds - clock.start;
        return clock.elapsed;
    };
    signal("time_sec", std::fmod(m_automatic ? seconds * 20 : clockValue(m_stopwatch, "btn_timesec"), 3600));
    signal("time", std::fmod(m_automatic ? seconds * 600 : clockValue(m_flightClock, "btn_timeflight"), 43200));
    signal("Alpha", -10 + 50 * sweep);
    signal("Ny", -4 + 14 * sweep);
    signal("Nlh", 110 * sweep);
    signal("Nrh", 110 * (1 - sweep));
    signal("T4lh", 1200 * sweep);
    signal("T4rh", 1200 * (1 - sweep));
    updateTestChannels(m_frameTimeMs);
    m_modelBuffer->ModelHeader.WriteSize = 0;
}

ReadRanet::Snapshot ReadRanet::catalogSnapshot() const
{
    Snapshot snapshot;
    snapshot.m_sources = m_sources;
    snapshot.m_aliases = m_aliases;
    snapshot.m_ambiguous = m_ambiguous;
    snapshot.m_indices = m_rmpIndices;
    snapshot.m_sizes = m_rmpModelSizes;
    snapshot.m_layouts = m_rmpLayoutsComplete;
    return snapshot;
}

void ReadRanet::publishSnapshot()
{
    auto snapshot = catalogSnapshot();
    snapshot.m_link = m_link;
    snapshot.m_session = m_session;
    snapshot.m_simulated = m_simulationTime.isValid();
    if (m_partner) {
        snapshot.m_modelPid = m_partner->processId();
        snapshot.m_tests = m_tests;
    }
    if (snapshot.m_simulated && m_automatic)
        snapshot.m_automaticTimeMs = m_frameTimeMs;
    if (m_connected && (m_link == Link::Ready || m_link == Link::Paused || m_link == Link::ReadOnly
                        || m_link == Link::Playing || m_link == Link::WriteStalled)) {
        // Copy only the addressable prefix. The validated OS mapping remains
        // the hard limit, even for an incomplete RMP or appended private cells.
        qsizetype extent = sizeof(TModelHeader);
        for (int end : std::as_const(m_rmpModelSizes))
            extent = qMax(extent, qsizetype(end));
        snapshot.m_bytes = QByteArray(reinterpret_cast<const char*>(m_modelBuffer), qMin(extent, m_mappedSize));
    }
    emit newData(snapshot);
}

bool ReadRanet::matchesWriteTarget(const Snapshot& requested) const
{
    // A name can resolve to a different address between the GUI event and worker dispatch.
    return inWorkerThread() && canWriteNow() && requested.writable() && requested.session() == m_session
        && requested.simulated() == m_simulationTime.isValid()
        && requested.modelPid() == (m_partner ? m_partner->processId() : 0)
        && requested.m_sources.isSharedWith(m_sources);
}

bool ReadRanet::isConnected() const
{
    return inWorkerThread() && m_connected;
}

void ReadRanet::releaseMappedMemory()
{
    if (m_modelBuffer) {
        UnmapViewOfFile(m_modelBuffer);
        m_modelBuffer = nullptr;
    }

    if (m_mapFile &&
        m_mapFile != INVALID_HANDLE_VALUE) {
        CloseHandle(m_mapFile);
    }

    m_mapFile = nullptr;
    m_mappedSize = 0;

    m_commonMemoryName.clear();
    m_modelName.clear();
    m_readOnlyMapping = false;
    m_modelIndex = -1;
    m_connected = false;
}

QVariant ReadRanet::Snapshot::readValue(const QString& sourceName) const
{
    if (!hasData())
        return QVariant();
    const auto it = m_sources.constFind(m_aliases.value(sourceName, sourceName));
    // Missing bindings are reported by the audit and once by the bridge, not on every frame.
    if (it == m_sources.cend())
        return {};

    const auto& info = it.value();
    const qsizetype memorySize = m_bytes.size();
    if (info.type == "bit" && (info.bitOffset < 0 || info.bitOffset > 7
                              || info.bitLength < 1 || info.bitLength > 32)) {
        qWarning() << "RaNET bit source has invalid bit range:"
                   << sourceName << info.bitOffset << info.bitLength;
        return QVariant();
    }
    qsizetype requiredBytes = 0;
    if (info.type == "float")
        requiredBytes = sizeof(float);
    else if (info.type == "bool")
        requiredBytes = sizeof(bool);
    else if (info.type == "bit")
        requiredBytes = (info.bitOffset + info.bitLength + 7) / 8;
    else if (info.type == "uint16")
        requiredBytes = sizeof(quint16);
    else if (info.type == "uint32")
        requiredBytes = sizeof(quint32);

    if (requiredBytes > 0
        && !RanetIntegerReader::isReadable(
            m_bytes.constData(), memorySize, info.offset, requiredBytes)) {
        qWarning() << "RaNET source offset is outside mapped model:"
                   << sourceName << "type:" << info.type
                   << "offset:" << info.offset;
        return QVariant();
    }

    if (info.type == "float") {
        float value;
        std::memcpy(&value, m_bytes.constData() + info.offset, sizeof(value));
        return value;
    }

    if (info.type == "bool") {
        bool value;
        std::memcpy(&value, m_bytes.constData() + info.offset, sizeof(value));
        return value;
    }

    if (info.type == "bit") {
        const unsigned char* raw = reinterpret_cast<const unsigned char*>(m_bytes.constData());

        // RMP fields can span bytes (reserve1 starts at bit 7). Preserve the
        // existing bool contract for lamps; packed enums retain every bit.
        if (info.bitLength == 1)
            return ((raw[info.offset] >> info.bitOffset) & 1) != 0;
        quint32 value = 0;
        for (int bit = 0; bit < info.bitLength; ++bit) {
            const int sourceBit = info.bitOffset + bit;
            value |= quint32((raw[info.offset + sourceBit / 8]
                              >> (sourceBit % 8)) & 1) << bit;
        }
        return value;
    }

    if (info.type == "uint16" || info.type == "uint32") {
        return RanetIntegerReader::readValue(
            m_bytes.constData(),
            memorySize,
            info.offset,
            info.type
            );
    }

    qDebug() << "Unsupported RaNET source type:" << info.type;
    return QVariant();
}

bool ReadRanet::matchesModel(int index) const
{
    for (int declared : m_rmpIndices)
        if (declared != index)
            return false;
    return true;
}

bool ReadRanet::writeFloat(const QString& sourceName, float value, quint64 id)
{
    return qIsFinite(value) && tryWriteValue(sourceName, value, false, id) == WriteResult::Written;
}

bool ReadRanet::writeBit(const QString& sourceName, bool value)
{
    if (sourceBitLength(sourceName) != 1)
        return false;
    return tryWriteValue(sourceName, quint32(value), true) == WriteResult::Written;
}

bool ReadRanet::sendControl(const QString& source, const QVariant& value,
                            const std::shared_ptr<std::atomic_bool>& enabled, quint64 id)
{
    if (!inWorkerThread() || !canWriteNow() || !enabled->load())
        return false;
    const auto type = sourceType(source);
    const bool word = type == "uint16";
    const bool analog = type == "float";
    if (analog) {
        bool ok = false;
        const float input = value.toFloat(&ok);
        if (!ok || !qIsFinite(input))
            return false;
        // Only the private partner queues dial samples. Live writes retain
        // their original busy handling and never replay a delayed float.
        if (!m_partner)
            return writeFloat(source, input, id);
        if (m_automatic)
            return false;
    } else if (word) {
        bool ok = false;
        const double code = value.toDouble(&ok);
        if (m_automatic || !ok || !qIsFinite(code) || code < 0 || code > 65535 || code != quint32(code))
            return false;
    }
    if (m_pending.isEmpty()) {
        const auto result = tryWriteValue(source, value, !analog, id);
        if (result != WriteResult::Pending)
            return result == WriteResult::Written;
    }
    // Preserve button edges but coalesce consecutive samples of the same dial.
    if ((word || analog) && !m_pending.isEmpty() && m_pending.back().source == source
        && m_pending.back().enabled.lock() == enabled) {
        const auto previous = m_pending.back();
        m_pending.back().value = value;
        m_pending.back().id = id;
        emit controlFinished(previous.id, source, previous.value, WriteResult::Superseded);
        return true;
    }

    // Keep press/release order while the service owns the preceding frame.
    if (m_pending.size() >= 32)
        return false;
    m_pending.enqueue({source, value, enabled, QDeadlineTimer(WriteTimeoutMs), id});
    return true;
}

ReadRanet::WriteResult ReadRanet::tryWriteValue(const QString& source, const QVariant& value, bool integer, quint64 id)
{
    if (!inWorkerThread() || !canWriteNow())
        return WriteResult::Rejected;
    const auto it = m_sources.constFind(m_aliases.value(source, source));
    if (it == m_sources.cend())
        return WriteResult::Rejected;
    const auto& info = it.value();
    if (!info.issue(source, m_rmpIndices.value(info.rmpPath, -1), true, it.key() != source).isEmpty())
        return WriteResult::Rejected;
    const bool word = info.type == "uint16";
    const bool packed = info.type == "bit";
    if (integer ? !(packed || word) : info.type != "float")
        return WriteResult::Rejected;
    if (word && (m_automatic || value.toUInt() > 65535))
        return WriteResult::Rejected;
    if (packed && (info.bitOffset < 0 || info.bitOffset > 7 ||
                   info.bitLength < 1 || info.bitLength > 32 ||
                   (info.bitLength < 32 && (value.toUInt() >> info.bitLength) != 0)))
        return WriteResult::Rejected;

    const int size = m_rmpModelSizes.value(info.rmpPath);
    const int bytes = packed ? (info.bitOffset + info.bitLength + 7) / 8
        : word               ? int(sizeof(quint16))
                             : int(sizeof(float));
    if (!m_rmpLayoutsComplete.value(info.rmpPath) || size > m_mappedSize ||
        info.offset < int(sizeof(TModelHeader)) || info.offset > size - bytes ||
        !RanetIntegerReader::isReadable(m_modelBuffer, m_mappedSize, info.offset, bytes))
        return WriteResult::Rejected;

    // A producer can publish while we resolve the signal. Busy means retry
    // within the original timeout, not a rejected command or a lost link.
    auto& header = m_modelBuffer->ModelHeader;
    if (header.WriteSize)
        return WriteResult::Pending;
    auto* raw = reinterpret_cast<unsigned char*>(m_modelBuffer) + info.offset;
    if (packed) {
        setFieldBits(raw, info.bitOffset, info.bitLength, value.toUInt());
    } else if (word) {
        const quint16 code = quint16(value.toUInt());
        std::memcpy(raw, &code, sizeof(code));
    } else {
        const float number = value.toFloat();
        std::memcpy(raw, &number, sizeof(number));
    }
    // A producer frame can arrive between two polls, just before a command.
    // Count that frame before publishing ours, otherwise a burst of controls
    // can hide every producer update from checkLink().
    if (!m_simulationTime.isValid() && header.FrameCount != m_lastFrame)
        m_heartbeat.restart();
    m_lastFrame = ++header.FrameCount;
    header.WriteSize = size;
    m_busy.start();
    emit controlFinished(id, source, value, WriteResult::Written);
    return WriteResult::Written;
}

bool ReadRanet::loadSourcesFromRmp(const QString& filePath, bool append)
{
    if (!inWorkerThread() || m_partner)
        return false;
    const auto result = loadRmpFile(filePath, append);
    rebuildAliases();
    publishSnapshot();
    emit sourcesChanged();
    return result.hasSources;
}

void ReadRanet::loadSourcesFromRmpFiles(const QStringList& filePaths, bool newProject)
{
    if (!inWorkerThread())
        return;
    if (m_partner || (newProject && m_connected)) {
        emit catalogResult(filePaths, tr("Отключите тестовую модель перед сменой карт."), 0);
        return;
    }
    // A replacement in the same project is transactional. A different cabin
    // must never inherit the previous project's catalog, even on a parse error.
    if (newProject) {
        clearSources();
        publishSnapshot();
        emit sourcesChanged();
        if (filePaths.isEmpty()) {
            emit catalogResult({}, {}, 0);
            return;
        }
    }
    // Stage a batch on this thread. A broken second file must not replace the first catalog.
    const auto reject = [&](QString message) {
        if (newProject)
            message += tr(" Выберите карту вручную.");
        else if (!m_sources.isEmpty())
            message += tr(" Предыдущий набор сохранён.");
        emit catalogResult(filePaths, message, 0);
    };
    ReadRanet candidate;
    for (const auto& path : filePaths) {
        const auto result = candidate.loadRmpFile(path, true);
        if (!result.error.isEmpty())
            return reject(result.error);
        const int index = candidate.m_rmpIndices.value(QFileInfo(path).absoluteFilePath(), m_modelIndex);
        if (m_connected && index != m_modelIndex)
            return reject(tr("%1 — индекс модели %2, подключена модель %3.")
                .arg(QFileInfo(path).fileName()).arg(index).arg(m_modelIndex));
    }
    if (candidate.m_sources.isEmpty())
        return reject(tr("Не выбраны карты RMP."));
    cancelPending();
    m_sources.swap(candidate.m_sources);
    m_rmpIndices.swap(candidate.m_rmpIndices);
    m_rmpModelSizes.swap(candidate.m_rmpModelSizes);
    m_rmpLayoutsComplete.swap(candidate.m_rmpLayoutsComplete);
    m_ambiguous.swap(candidate.m_ambiguous);
    rebuildAliases();
    publishSnapshot();
    emit sourcesChanged();
    emit catalogResult(filePaths, {}, m_ambiguous.size());
}

QString ReadRanet::SourceInfo::qualifiedName(const QString& name) const
{
    // A semicolon cannot occur in an RMP name. The key survives reordering and moving files.
    QString key = name + ';' + QString::number(offset) + ':' + type;
    if (type == "bit")
        key += QStringLiteral(".%1/%2").arg(bitOffset).arg(bitLength);
    return key;
}

void ReadRanet::clearSources()
{
    m_aliases.clear();
    m_ambiguous.clear();
    m_rmpIndices.clear();
    m_sources.clear();
    m_rmpModelSizes.clear();
    m_rmpLayoutsComplete.clear();
}

ReadRanet::RmpLoadResult ReadRanet::loadRmpFile(const QString& filePath, bool append)
{
    QFile file(filePath);
    const QFileInfo fileInfo(filePath);
    const QString rmpFileName = fileInfo.fileName();
    const QString rmpPath = fileInfo.absoluteFilePath();

    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        qWarning() << "ReadRanet:" << filePath << file.errorString();
        return {false, tr("Не удалось открыть %1 — %2.").arg(rmpFileName, file.errorString())};
    }

    cancelPending();
    if (!append)
        clearSources();

    QTextStream in(&file);
    in.setEncoding(QStringConverter::System);

    int loaded = 0;
    int skippedDuplicates = 0;
    int rmpModelSize = 0;
    int lineNumber = 0;
    QString error;
    const auto report = [&](const QString& reason) {
        if (error.isEmpty())
            error = tr("%1, строка %2 — %3.").arg(rmpFileName, QString::number(lineNumber), reason);
    };

    while (!in.atEnd()) {
        QString line = in.readLine().trimmed();
        ++lineNumber;

        if (line.isEmpty())
            continue;

        if (line.startsWith("//"))
            continue;

        if (line.startsWith("Model index=", Qt::CaseInsensitive)) {
            bool valid = false;
            const auto value = line.section('=', 1).trimmed();
            const int declared = value.toInt(&valid);
            if (!valid || declared < 0 || declared >= MaxModelCount)
                report(tr("индекс модели «%1» вне диапазона 0–%2").arg(value).arg(MaxModelCount - 1));
            m_rmpIndices.insert(rmpPath, valid ? declared : -1);
            continue;
        }
        if (!line.contains(";"))
            continue;

        QStringList parts = line.split(";");

        if (parts.size() < 6) {
            report(tr("полей %1, требуется не менее 6").arg(parts.size()));
            continue;
        }

        QString valueType = parts[0].trimmed();
        QString paramId = parts[1].trimmed();
        QString description = parts[2].trimmed();

        bool offsetOk = false, bitOffsetOk = false, bitLengthOk = false;
        const int byteOffset = parts[3].trimmed().toInt(&offsetOk);
        const int bitOffset = parts[4].trimmed().toInt(&bitOffsetOk);
        const int bitLength = parts[5].trimmed().toInt(&bitLengthOk);
        if (!offsetOk || byteOffset < 0) {
            report(tr("%1, неверное смещение в байтах «%2»").arg(paramId, parts[3]));
            continue;
        }
        if (!bitOffsetOk || bitOffset < 0) {
            report(tr("%1, неверное смещение в битах «%2»").arg(paramId, parts[4]));
            continue;
        }
        if (!bitLengthOk || bitLength < 0) {
            report(tr("%1, неверная длина поля «%2»").arg(paramId, parts[5]));
            continue;
        }

        const qint64 fieldSize = rmpFieldSize(valueType, bitOffset, bitLength);
        // This is the fixed size requested by MapCommonMemory, not an RMP
        // promise. Accesses are checked again against the successful mapping.
        const qint64 slotSize = sizeof(TCommonModel);
        if (fieldSize <= 0) {
            report(fieldSize < 0 ? tr("%1, неизвестный тип «%2»").arg(paramId, valueType)
                                 : tr("%1, длина поля должна быть больше нуля").arg(paramId));
            continue;
        }
        if (fieldSize > slotSize - byteOffset) {
            report(tr("%1, поле выходит за пределы памяти модели (%2 байт)").arg(paramId).arg(slotSize));
            continue;
        }
        rmpModelSize = qMax(rmpModelSize, int(byteOffset + fieldSize));

        QString type;

        if (valueType.compare("Float", Qt::CaseInsensitive) == 0) {
            type = "float";
        }
        else if (valueType.compare("DWORD", Qt::CaseInsensitive) == 0) {
            type = "uint32";
        }
        else if (valueType.compare("Unsigned short integer", Qt::CaseInsensitive) == 0) {
            type = "uint16";
        }
        else if (valueType.compare("Bit field", Qt::CaseInsensitive) == 0) {
            if (bitLength > 32) {
                report(tr("%1, длина %2 бит превышает 32 бита").arg(paramId).arg(bitLength));
                continue;
            }
            type = "bit";
        }
        else {
            continue;
        }

        if (paramId.isEmpty())
            continue;

        SourceInfo info;
        info.offset = byteOffset;
        info.type = type;
        info.description = description;
        info.bitOffset = bitOffset;
        info.bitLength = bitLength;
        // RMP_RegBitField may use a word-relative bit offset. Normalize only
        // after checking the entire original span against the model slot.
        if (type == "bit") {
            info.offset += bitOffset / 8;
            info.bitOffset = bitOffset % 8;
        }
        info.rmpPath = rmpPath;
        info.rmpFileName = rmpFileName;

        QString key = paramId;
        if (m_ambiguous.contains(paramId)) {
            key = info.qualifiedName(paramId);
        } else if (m_sources.contains(paramId)) {
            const auto prior = m_sources.value(paramId);
            const auto previousKey = prior.qualifiedName(paramId);
            if (previousKey != info.qualifiedName(paramId)) {
                m_ambiguous.insert(paramId);
                m_sources.remove(paramId);
                m_sources.insert(previousKey, prior);
                key = info.qualifiedName(paramId);
            }
        }
        if (m_sources.contains(key)) {
            ++skippedDuplicates;
            continue;
        }
        m_sources.insert(key, info);
        loaded++;
    }

    if (m_connected && !matchesModel(m_modelIndex)) {
        disconnectFromRanet();
        emit connectionFailed(tr("Loaded RMP does not match the connected model."));
    }
    m_rmpModelSizes.insert(rmpPath, rmpModelSize);
    if (file.error() != QFileDevice::NoError && error.isEmpty())
        error = tr("Ошибка чтения %1 — %2.").arg(rmpFileName, file.errorString());
    const bool hasSources = loaded + skippedDuplicates > 0;
    if (!hasSources && error.isEmpty())
        error = tr("%1 — нет доступных сигналов с поддерживаемым типом и именем.").arg(rmpFileName);
    m_rmpLayoutsComplete.insert(rmpPath, error.isEmpty());
    if (!error.isEmpty())
        qWarning().noquote() << "ReadRanet:" << rmpPath << error;

    qDebug() << "ReadRanet: loaded RMP sources:"
             << loaded
             << "from"
             << rmpFileName
             << "duplicates skipped:"
             << skippedDuplicates
             << "RMP model size:"
             << rmpModelSize
             << "total:"
             << m_sources.size();

    return {hasSources, error};
}

bool ReadRanet::hasSource(const QString& sourceName) const
{
    return inWorkerThread() && (m_sources.contains(sourceName) || m_aliases.contains(sourceName));
}

QString ReadRanet::sourceType(const QString& sourceName) const
{
    if (!inWorkerThread())
        return QString();
    const auto sourceIt = m_sources.constFind(m_aliases.value(sourceName, sourceName));
    return sourceIt == m_sources.constEnd()
        ? QString()
        : sourceIt.value().type;
}

int ReadRanet::sourceBitLength(const QString& sourceName) const
{
    if (!inWorkerThread())
        return 0;
    const auto sourceIt = m_sources.constFind(m_aliases.value(sourceName, sourceName));
    return sourceIt == m_sources.constEnd()
        ? 0
        : sourceIt.value().bitLength;
}

bool ReadRanet::Snapshot::hasSource(const QString& sourceName) const
{
    return m_sources.contains(sourceName) || m_aliases.contains(sourceName);
}

bool ReadRanet::Snapshot::matchesModel(int index) const
{
    for (int declared : m_indices)
        if (declared != index)
            return false;
    return index >= 0 && index < MaxModelCount;
}

QString ReadRanet::SourceInfo::address() const
{
    const auto byte = QString::number(offset);
    return type == "bit" ? byte + '.' + QString::number(bitOffset) : byte;
}

const QMap<QString, ReadRanet::SourceInfo>& ReadRanet::referenceSources()
{
    static const auto reference = [] {
        ReadRanet reader;
        reader.loadRmpFile(":/debug/import/ModelKab.rmp", false);
        return reader.m_sources;
    }();
    return reference;
}

void ReadRanet::rebuildAliases()
{
    m_aliases.clear();
    if (m_rmpIndices.size() != 1 || m_rmpModelSizes.size() != 1 || !m_rmpLayoutsComplete.first())
        return;
    const auto prefix = cockpitPrefix(m_rmpIndices.first());
    if (prefix.isEmpty())
        return;
    const auto& reference = referenceSources();
    for (auto it = m_sources.begin(); it != m_sources.end(); ++it) {
        if (it.key().contains(';') || it->offset < int(sizeof(TModelHeader)))
            continue;
        const bool prefixed = it.key().startsWith(prefix);
        const auto key = prefixed ? it.key().sliced(prefix.size()) : it.key();
        if (prefixed && (m_sources.contains(key) || m_ambiguous.contains(key)))
            continue;
        const auto expected = reference.constFind(key);
        if (expected == reference.cend() || expected->type != it->type || expected->width() != it->width()
            || expected->description.isEmpty())
            continue;

        // Only accept documented variants of the same control. Never infer a
        // conversion from a matching suffix or from the byte offset alone.
        const auto base = signalDescription(expected->description);
        const auto actual = signalDescription(it->description);
        const bool lighting = key == "rst_light_lft_side" || key == "rst_light_rght_side"
                           || key == "rst_instrplac" || key == "rst_floodlight";
        if (actual == base) {
            if (lighting)
                it->encoding = Encoding::Lighting5;
        } else if (key == "tbl_tks_mode"
                   && actual == QStringLiteral("Переключатель ПАРА2-0, ПАРА1-1, ГД-2, ОТКЛ-3")) {
            it->encoding = Encoding::ReversedTks;
        } else if (lighting && key != "rst_floodlight"
                   && actual == QString(base).replace("5-Max", "10-Max")) {
            it->encoding = Encoding::Lighting10;
        } else if (!(key == "tbl_rls_litera_rls" && actual == base + " [0-5]")
                   && !(key == "rst_dinstr_bright" && actual == base + " 0..65535")
                   && !(key == "rst_floodlight" && actual == QString(base).replace("0-min,...,5-Max", "0..65535"))) {
            continue;
        }
        if (prefixed)
            m_aliases.insert(key, it.key());
    }
}

ReadRanet::Encoding ReadRanet::Snapshot::encoding(const QString& name) const
{
    const auto it = m_sources.constFind(m_aliases.value(name, name));
    if (it == m_sources.cend())
        return Encoding::Direct;
    // The local generator sweeps the full 16-bit dial, irrespective of the stand's detents.
    if (m_simulated && (it->encoding == Encoding::Lighting5 || it->encoding == Encoding::Lighting10))
        return Encoding::Direct;
    return it->encoding;
}

QString ReadRanet::SourceInfo::issue(const QString& name, int model, bool writing, bool alias) const
{
    if (writing && offset < int(sizeof(TModelHeader)))
        return tr("Запись в служебный заголовок запрещена");
    // A verified alias reads the selected RMP's address. A command also needs the
    // reference address, even when the adapter has a different model index.
    if (rmpFileName.isEmpty() || (alias ? !writing : model != MODEL_INDEX_KAB))
        return {};
    const auto& reference = referenceSources();
    if (reference.isEmpty())
        return tr("Нет встроенной карты ModelKab для сверки");
    auto expected = reference.constFind(name);
    if (expected == reference.cend() && name.contains(';'))
        expected = reference.constFind(name.section(';', 0, 0));
    if (expected != reference.cend() && expected->qualifiedName(name) != qualifiedName(name))
        return tr("Расхождение с ModelKab · ожидается %1, %2 (%3 бит)")
            .arg(expected->address(), expected->type).arg(expected->width());
    return {};
}

QString ReadRanet::Snapshot::addressIssue(const QString& name, bool writing) const
{
    const auto it = m_sources.constFind(m_aliases.value(name, name));
    if (it == m_sources.cend()) {
        const auto prefix = m_indices.size() == 1 ? cockpitPrefix(m_indices.first()) : QString();
        const auto candidate = prefix + name;
        if (!prefix.isEmpty() && m_ambiguous.contains(candidate))
            return tr("У сигнала %1 несколько адресов. Выберите адрес в привязках.").arg(candidate);
        if (!prefix.isEmpty() && m_sources.contains(candidate))
            return tr("Проверьте %1 вручную. Тип, разрядность или описание отличаются от ModelKab.").arg(candidate);
        return tr("Не найден сигнал %1").arg(name);
    }
    if (!m_layouts.value(it->rmpPath))
        return tr("Карта содержит некорректные адреса");
    return it->issue(name, m_indices.value(it->rmpPath, -1), writing, it.key() != name);
}

bool ReadRanet::Snapshot::overlap(const QString& first, const QString& second) const
{
    const auto a = m_sources.constFind(m_aliases.value(first, first));
    const auto b = m_sources.constFind(m_aliases.value(second, second));
    return a != m_sources.cend() && b != m_sources.cend()
        && a->firstBit() < b->firstBit() + b->width() && b->firstBit() < a->firstBit() + a->width();
}

QVariantMap ReadRanet::Snapshot::sourceInfo(const QString& name) const
{
    const auto it = m_sources.constFind(m_aliases.value(name, name));
    if (it == m_sources.cend())
        return {};
    QString address = it->address();
    if (it->rmpFileName.isEmpty())
        address.prepend("SIM ");
    return { { "name", it.key() }, { "type", it->type }, { "offset", it->offset }, { "address", address },
        { "description", it->description }, { "bitOffset", it->bitOffset }, { "bitLength", it->bitLength },
        { "rmpPath", it->rmpPath }, { "rmpFileName", it->rmpFileName },
        { "modelIndex", m_indices.value(it->rmpPath, -1) }, { "width", it->width() } };
}

QVariantList ReadRanet::Snapshot::sourcesForUi() const
{
    QVariantList result;
    result.reserve(m_sources.size());
    for (auto it = m_sources.cbegin(); it != m_sources.cend(); ++it)
        if (!it->rmpFileName.isEmpty())
            result.append(sourceInfo(it.key()));
    return result;
}

QStringList ReadRanet::Snapshot::loadedRmpFileNames() const
{
    QStringList result;

    for (auto it = m_sources.constBegin(); it != m_sources.constEnd(); ++it) {
        QString fileName = it.value().rmpFileName;

        if (!fileName.isEmpty() && !result.contains(fileName)) {
            result.append(fileName);
        }
    }

    result.sort();
    return result;
}
