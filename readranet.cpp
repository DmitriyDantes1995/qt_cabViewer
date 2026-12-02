#include "readranet.h"
#include "ranetintegerreader.h"

#include <QFileInfo>
#include <QTextStream>
#include <QStringConverter>
#include <QThread>

#include <cstring>
#include <limits>

namespace
{
qint64 rmpFieldSize(const QString& valueType, int bitOffset, int bitLength)
{
    const QString type = valueType.trimmed().toLower();

    if (type == QStringLiteral("bit field")) {
        if (bitOffset < 0 || bitLength <= 0) {
            return 0;
        }
        return (qint64(bitOffset) + bitLength + 7) / 8;
    }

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

    return 0;
}
}

ReadRanet::ReadRanet(QObject* parent)
    : QObject(parent)
{
    qRegisterMetaType<ReadRanet::Snapshot>();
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
    if (m_readTimer) {
        m_readTimer->stop();
    }

    releaseMappedMemory();
}

void ReadRanet::connectToRanet(
    const QString& commonMemoryName,
    int modelIndex)
{
    if (!inWorkerThread())
        return;
    disconnectFromRanet();

    const QString trimmedMemoryName = commonMemoryName.trimmed();

    if (trimmedMemoryName.isEmpty()) {
        emit connectionFailed(
            QStringLiteral("Имя общей памяти не задано.")
            );
        return;
    }

    if (modelIndex < 0 || modelIndex >= MaxModelCount) {
        emit connectionFailed(
            QStringLiteral("Недопустимый индекс модели: %1.")
                .arg(modelIndex)
            );
        return;
    }

    HANDLE mapFile = nullptr;
    TCommonModel* readBuffer = nullptr;
    TCommonModel* modelBuffer = nullptr;

    const QByteArray memoryNameBytes =
        trimmedMemoryName.toLocal8Bit();

    const bool mapped = MapCommonMemory(
        modelIndex,
        memoryNameBytes.constData(),
        &mapFile,
        &readBuffer,
        &modelBuffer
        );

    if (!mapped) {
        if (readBuffer) {
            UnmapViewOfFile(readBuffer);
        }

        if (modelBuffer) {
            UnmapViewOfFile(modelBuffer);
        }

        if (mapFile &&
            mapFile != INVALID_HANDLE_VALUE) {
            CloseHandle(mapFile);
        }

        emit connectionFailed(
            QStringLiteral(
                "Не удалось подключиться к общей памяти \"%1\", "
                "модель с индексом %2. Убедитесь, что RaNET запущен."
                )
                .arg(trimmedMemoryName)
                .arg(modelIndex)
            );

        return;
    }

    m_mapFile = mapFile;
    m_readBuffer = readBuffer;
    m_modelBuffer = modelBuffer;
    // MapCommonMemory requests exactly sizeof(TCommonModel) bytes for this
    // selected slot. A successful MapViewOfFile validates that entire range.
    // Never derive this bound from the RMP or the producer's WriteSize.
    m_mappedSize = sizeof(TCommonModel);

    m_commonMemoryName = trimmedMemoryName;
    m_modelIndex = modelIndex;
    m_connected = true;

    if (!m_readTimer) {
        m_readTimer = new QTimer(this);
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
    const bool wasConnected = m_connected;

    if (m_readTimer) {
        m_readTimer->stop();
    }

    releaseMappedMemory();

    if (wasConnected) {
        publishSnapshot(); // Metadata remains available; live values are invalid.
        emit disconnected();
    }
}

void ReadRanet::readNextFrame()
{
    if (!inWorkerThread() || !m_connected) {
        return;
    }

    publishSnapshot();
}

void ReadRanet::publishSnapshot()
{
    Snapshot snapshot;
    snapshot.m_sources = m_sources;
    if (m_connected && m_modelBuffer && m_mappedSize > 0)
        snapshot.m_bytes = QByteArray(reinterpret_cast<const char*>(m_modelBuffer),
                                     m_mappedSize);
    emit newData(snapshot);
}

bool ReadRanet::isConnected() const
{
    return inWorkerThread() && m_connected;
}

void ReadRanet::releaseMappedMemory()
{
    if (m_readBuffer) {
        UnmapViewOfFile(m_readBuffer);
        m_readBuffer = nullptr;
    }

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
    m_modelIndex = -1;
    m_connected = false;
}

QVariant ReadRanet::Snapshot::readValue(const QString& sourceName) const
{
    if (!hasData())
        return QVariant();
    if (!m_sources.contains(sourceName)) {
        qDebug() << "Unknown Ranet source:" << sourceName;
        return QVariant();
    }

    SourceInfo info = m_sources.value(sourceName);
    const qsizetype memorySize = m_bytes.size();
    if (info.type == "bit" && (info.bitOffset < 0 || info.bitOffset > 7
                              || info.bitLength < 1 || info.bitLength > 32)) {
        qWarning() << "Ranet bit source has invalid bit range:"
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
        qWarning() << "Ranet source offset is outside mapped model:"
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

    qDebug() << "Unsupported Ranet source type:" << info.type;
    return QVariant();
}

int ReadRanet::writableRmpModelSize(const SourceInfo& info) const
{
    if (!m_rmpLayoutsComplete.value(info.rmpPath, false)) {
        return 0;
    }
    return m_rmpModelSizes.value(info.rmpPath, 0);
}

bool ReadRanet::writeFloat(const QString& sourceName, float value)
{
    if (!inWorkerThread())
        return false;
    if (!m_connected || !m_modelBuffer) {
        qWarning() << "ReadRanet::writeFloat: Ranet is not connected or mapped memory is invalid";
        return false;
    }

    const auto sourceIt = m_sources.constFind(sourceName);
    if (sourceIt == m_sources.constEnd()) {
        qWarning() << "ReadRanet::writeFloat: unknown source:" << sourceName;
        return false;
    }

    const SourceInfo& info = sourceIt.value();
    if (info.type != QStringLiteral("float")) {
        qWarning() << "ReadRanet::writeFloat: source is not Float:"
                   << sourceName << "type:" << info.type;
        return false;
    }

    TModelHeader* const header = reinterpret_cast<TModelHeader*>(m_modelBuffer);
    if (header->StopModel != 0) {
        qWarning() << "ReadRanet::writeFloat: write blocked by StopModel:" << sourceName;
        return false;
    }
    if (header->ReadOnly != 0) {
        qWarning() << "ReadRanet::writeFloat: write blocked by ReadOnly:" << sourceName;
        return false;
    }
    if (header->Playing != 0) {
        qWarning() << "ReadRanet::writeFloat: write blocked by Playing:" << sourceName;
        return false;
    }
    if (header->Pause != 0) {
        qWarning() << "ReadRanet::writeFloat: write blocked by Pause:" << sourceName;
        return false;
    }

    constexpr int headerSize = static_cast<int>(sizeof(TModelHeader));
    constexpr int valueSize = static_cast<int>(sizeof(float));
    const int rmpModelSize = writableRmpModelSize(info);

    if (rmpModelSize > m_mappedSize ||
        !RanetIntegerReader::isReadable(m_modelBuffer, m_mappedSize,
                                        info.offset, valueSize)) {
        qWarning() << "ReadRanet::writeFloat: RMP range exceeds mapped slot:"
                   << sourceName << "offset:" << info.offset
                   << "RMP size:" << rmpModelSize << "mapped size:" << m_mappedSize;
        return false;
    }

    if (rmpModelSize <= headerSize) {
        qWarning() << "ReadRanet::writeFloat: loaded RMP does not define a complete model size:"
                   << sourceName << "RMP:" << info.rmpFileName
                   << "rmpModelSize:" << rmpModelSize;
        return false;
    }

    if (info.offset < headerSize || info.offset > rmpModelSize - valueSize) {
        qWarning() << "ReadRanet::writeFloat: source offset is outside loaded RMP payload:"
                   << sourceName << "offset:" << info.offset
                   << "headerSize:" << headerSize << "rmpModelSize:" << rmpModelSize;
        return false;
    }

    if (header->WriteSize != 0) {
        qWarning() << "ReadRanet::writeFloat: previous frame is still pending:"
                   << sourceName << "WriteSize:" << header->WriteSize;
        return false;
    }

    char* raw = reinterpret_cast<char*>(m_modelBuffer);
    float oldValue = 0.0f;
    std::memcpy(&oldValue, raw + info.offset, sizeof(oldValue));
    std::memcpy(raw + info.offset, &value, sizeof(value));

    ++header->FrameCount;
    const DWORD frameCount = header->FrameCount;
    const unsigned int publishedSize = static_cast<unsigned int>(rmpModelSize);

    // Publish only after the payload and frame counter have been updated.
    header->WriteSize = publishedSize;

    qInfo() << "ReadRanet::writeFloat: published laboratory frame"
            << "source:" << sourceName
            << "offset:" << info.offset
            << "oldValue:" << oldValue
            << "newValue:" << value
            << "FrameCount:" << frameCount
            << "WriteSize:" << publishedSize;

    return true;
}

bool ReadRanet::writeBit(const QString& sourceName, bool value)
{
    if (!inWorkerThread())
        return false;
    if (!m_connected || !m_modelBuffer) {
        qWarning() << "ReadRanet::writeBit: Ranet is not connected or mapped memory is invalid";
        return false;
    }

    const auto sourceIt = m_sources.constFind(sourceName);
    if (sourceIt == m_sources.constEnd()) {
        qWarning() << "ReadRanet::writeBit: unknown source:" << sourceName;
        return false;
    }

    const SourceInfo& info = sourceIt.value();
    if (info.type != QStringLiteral("bit")) {
        qWarning() << "ReadRanet::writeBit: source is not bit:"
                   << sourceName << "type:" << info.type;
        return false;
    }

    if (info.bitLength != 1) {
        qWarning() << "ReadRanet::writeBit: only bitLength == 1 is supported:"
                   << sourceName << "bitLength:" << info.bitLength;
        return false;
    }

    if (info.bitOffset < 0 || info.bitOffset >= 8) {
        qWarning() << "ReadRanet::writeBit: invalid bitOffset:"
                   << sourceName << "bitOffset:" << info.bitOffset;
        return false;
    }

    TModelHeader* const header = reinterpret_cast<TModelHeader*>(m_modelBuffer);
    if (header->StopModel != 0) {
        qWarning() << "ReadRanet::writeBit: write blocked by StopModel:" << sourceName;
        return false;
    }
    if (header->ReadOnly != 0) {
        qWarning() << "ReadRanet::writeBit: write blocked by ReadOnly:" << sourceName;
        return false;
    }
    if (header->Playing != 0) {
        qWarning() << "ReadRanet::writeBit: write blocked by Playing:" << sourceName;
        return false;
    }
    if (header->Pause != 0) {
        qWarning() << "ReadRanet::writeBit: write blocked by Pause:" << sourceName;
        return false;
    }

    constexpr int headerSize = static_cast<int>(sizeof(TModelHeader));
    const int rmpModelSize = writableRmpModelSize(info);

    if (rmpModelSize > m_mappedSize ||
        !RanetIntegerReader::isReadable(m_modelBuffer, m_mappedSize,
                                        info.offset, 1)) {
        qWarning() << "ReadRanet::writeBit: RMP range exceeds mapped slot:"
                   << sourceName << "offset:" << info.offset
                   << "RMP size:" << rmpModelSize << "mapped size:" << m_mappedSize;
        return false;
    }

    if (rmpModelSize <= headerSize) {
        qWarning() << "ReadRanet::writeBit: loaded RMP does not define a complete model size:"
                   << sourceName << "RMP:" << info.rmpFileName
                   << "rmpModelSize:" << rmpModelSize;
        return false;
    }

    if (info.offset < headerSize || info.offset >= rmpModelSize) {
        qWarning() << "ReadRanet::writeBit: source offset is outside loaded RMP payload:"
                   << sourceName << "offset:" << info.offset
                   << "headerSize:" << headerSize << "rmpModelSize:" << rmpModelSize;
        return false;
    }

    if (header->WriteSize != 0) {
        qWarning() << "ReadRanet::writeBit: previous frame is still pending:"
                   << sourceName << "WriteSize:" << header->WriteSize;
        return false;
    }

    unsigned char* raw = reinterpret_cast<unsigned char*>(m_modelBuffer);
    const unsigned char oldByte = raw[info.offset];
    const unsigned char mask = static_cast<unsigned char>(1u << info.bitOffset);
    const unsigned char newByte = value
        ? static_cast<unsigned char>(oldByte | mask)
        : static_cast<unsigned char>(oldByte & static_cast<unsigned char>(~mask));

    raw[info.offset] = newByte;

    ++header->FrameCount;
    const DWORD frameCount = header->FrameCount;
    const unsigned int publishedSize = static_cast<unsigned int>(rmpModelSize);

    // Publish only after the byte and frame counter have been updated.
    header->WriteSize = publishedSize;

    qInfo() << "ReadRanet::writeBit: published laboratory frame"
            << "source:" << sourceName
            << "offset:" << info.offset
            << "bitOffset:" << info.bitOffset
            << "oldByte:" << static_cast<unsigned int>(oldByte)
            << "newByte:" << static_cast<unsigned int>(newByte)
            << "value:" << value
            << "FrameCount:" << frameCount
            << "WriteSize:" << publishedSize;

    return true;
}

bool ReadRanet::loadSourcesFromRmp(const QString& filePath, bool append)
{
    if (!inWorkerThread())
        return false;
    const bool loaded = loadRmpFile(filePath, append);
    publishSnapshot();
    emit sourcesChanged();
    return loaded;
}

void ReadRanet::loadSourcesFromRmpFiles(const QStringList& filePaths)
{
    if (!inWorkerThread())
        return;
    bool first = true;
    for (const QString& path : filePaths) {
        if (path.isEmpty())
            continue;
        const bool loaded = loadRmpFile(path, !first);
        qDebug() << "RMP loaded:" << loaded << path;
        first = false;
    }
    // One event / one publication for the entire selection. Polling and WRITE
    // cannot interleave with a partly loaded catalog on this worker thread.
    publishSnapshot();
    emit sourcesChanged();
}

bool ReadRanet::loadRmpFile(const QString& filePath, bool append)
{
    QFile file(filePath);

    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        qDebug() << "ReadRanet: failed to open RMP file:" << filePath;
        return false;
    }

    if (!append) {
        m_sources.clear();
        m_rmpModelSizes.clear();
        m_rmpLayoutsComplete.clear();
    }

    QFileInfo fileInfo(filePath);
    QString rmpFileName = fileInfo.fileName();
    const QString rmpPath = fileInfo.absoluteFilePath();

    QTextStream in(&file);
    in.setEncoding(QStringConverter::System);

    int loaded = 0;
    int skippedDuplicates = 0;
    int unknownLayoutTypes = 0;
    int rmpModelSize = 0;
    bool rmpLayoutComplete = true;
    int lineNumber = 0;

    while (!in.atEnd()) {
        QString line = in.readLine().trimmed();
        ++lineNumber;

        if (line.isEmpty())
            continue;

        if (line.startsWith("//"))
            continue;

        if (!line.contains(";"))
            continue;

        QStringList parts = line.split(";");

        if (parts.size() < 6) {
            rmpLayoutComplete = false;
            qWarning() << "ReadRanet: malformed RMP line:" << rmpFileName << lineNumber;
            continue;
        }

        QString valueType = parts[0].trimmed();
        QString paramId = parts[1].trimmed();
        QString description = parts[2].trimmed();

        bool offsetOk = false, bitOffsetOk = false, bitLengthOk = false;
        const int byteOffset = parts[3].trimmed().toInt(&offsetOk);
        const int bitOffset = parts[4].trimmed().toInt(&bitOffsetOk);
        const int bitLength = parts[5].trimmed().toInt(&bitLengthOk);
        if (!offsetOk || !bitOffsetOk || !bitLengthOk ||
            byteOffset < 0 || bitOffset < 0 || bitLength < 0) {
            rmpLayoutComplete = false;
            qWarning() << "ReadRanet: invalid RMP offset/length:"
                       << rmpFileName << "line:" << lineNumber << line;
            continue;
        }

        const qint64 fieldSize = rmpFieldSize(valueType, bitOffset, bitLength);
        // This is the fixed size requested by MapCommonMemory, not an RMP
        // promise. Accesses are checked again against the successful mapping.
        const qint64 slotSize = sizeof(TCommonModel);
        if (fieldSize > 0 && byteOffset <= slotSize && fieldSize <= slotSize - byteOffset) {
            rmpModelSize = qMax(rmpModelSize, int(byteOffset + fieldSize));
        }
        else {
            rmpLayoutComplete = false;
            ++unknownLayoutTypes;
            qWarning() << "ReadRanet: unknown or out-of-mapping RMP field:"
                       << valueType << "offset:" << byteOffset
                       << "bitOffset:" << bitOffset
                       << "bitLength:" << bitLength
                       << "from" << rmpFileName;
            continue;
        }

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
            if (bitOffset > 7) {
                rmpLayoutComplete = false;
                qWarning() << "ReadRanet: invalid bit offset:" << rmpFileName << lineNumber;
                continue;
            }
            type = "bit";
        }
        else {
            continue;
        }

        if (paramId.isEmpty())
            continue;

        if (m_sources.contains(paramId)) {
            qDebug() << "ReadRanet: duplicate source skipped:"
                     << paramId
                     << "from"
                     << rmpFileName;
            skippedDuplicates++;
            continue;
        }

        SourceInfo info;
        info.offset = byteOffset;
        info.type = type;
        info.description = description;
        info.bitOffset = bitOffset;
        info.bitLength = bitLength;
        info.rmpPath = rmpPath;
        info.rmpFileName = rmpFileName;

        m_sources.insert(paramId, info);
        loaded++;
    }

    m_rmpModelSizes.insert(rmpPath, rmpModelSize);
    m_rmpLayoutsComplete.insert(rmpPath, rmpLayoutComplete);

    qDebug() << "ReadRanet: loaded RMP sources:"
             << loaded
             << "from"
             << rmpFileName
             << "duplicates skipped:"
             << skippedDuplicates
             << "unknown layout types:"
             << unknownLayoutTypes
             << "RMP model size:"
             << rmpModelSize
             << "total:"
             << m_sources.size();

    return loaded > 0;
}

bool ReadRanet::hasSource(const QString& sourceName) const
{
    return inWorkerThread() && m_sources.contains(sourceName);
}

QString ReadRanet::sourceType(const QString& sourceName) const
{
    if (!inWorkerThread())
        return QString();
    const auto sourceIt = m_sources.constFind(sourceName);
    return sourceIt == m_sources.constEnd()
        ? QString()
        : sourceIt.value().type;
}

int ReadRanet::sourceBitLength(const QString& sourceName) const
{
    if (!inWorkerThread())
        return 0;
    const auto sourceIt = m_sources.constFind(sourceName);
    return sourceIt == m_sources.constEnd()
        ? 0
        : sourceIt.value().bitLength;
}

bool ReadRanet::Snapshot::hasSource(const QString& sourceName) const
{
    return m_sources.contains(sourceName);
}

QVariantList ReadRanet::Snapshot::sourcesForUi() const
{
    QVariantList result;

    for (auto it = m_sources.constBegin(); it != m_sources.constEnd(); ++it) {
        QVariantMap item;

        item["name"] = it.key();
        item["offset"] = it.value().offset;
        item["type"] = it.value().type;
        item["description"] = it.value().description;
        item["bitOffset"] = it.value().bitOffset;
        item["bitLength"] = it.value().bitLength;
        item["rmpPath"] = it.value().rmpPath;
        item["rmpFileName"] = it.value().rmpFileName;

        result.append(item);
    }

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
