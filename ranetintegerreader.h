#ifndef RANETINTEGERREADER_H
#define RANETINTEGERREADER_H

#include <QString>
#include <QVariant>

#include <cstring>

namespace RanetIntegerReader
{
inline bool isReadable(const void* memory,
                       qsizetype memorySize,
                       qsizetype byteOffset,
                       qsizetype byteCount)
{
    return memory && memorySize >= 0 && byteOffset >= 0 && byteCount >= 0
        && byteOffset <= memorySize && byteCount <= memorySize - byteOffset;
}

inline QVariant readValue(const void* memory,
                          qsizetype memorySize,
                          qsizetype byteOffset,
                          const QString& sourceType)
{
    if (!isReadable(memory, memorySize, byteOffset, 0)) {
        return QVariant();
    }

    const char* const raw = static_cast<const char*>(memory);

    if (sourceType == QStringLiteral("uint16")) {
        if (!isReadable(memory, memorySize, byteOffset, sizeof(quint16))) {
            return QVariant();
        }

        quint16 value = 0;
        std::memcpy(&value, raw + byteOffset, sizeof(value));
        return QVariant::fromValue(value);
    }

    if (sourceType == QStringLiteral("uint32")) {
        if (!isReadable(memory, memorySize, byteOffset, sizeof(quint32))) {
            return QVariant();
        }

        quint32 value = 0;
        std::memcpy(&value, raw + byteOffset, sizeof(value));
        return QVariant::fromValue(value);
    }

    return QVariant();
}
}

#endif // RANETINTEGERREADER_H
