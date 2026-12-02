#ifndef READRANET_H
#define READRANET_H

#include <QObject>
#include <QMap>
#include <QTimer>
#include <QVariant>
#include <QStringList>
#include <QByteArray>

#include "common/ModelCommonHeader.h"

class ReadRanet : public QObject
{
    Q_OBJECT

    struct SourceInfo
    {
        QString type;
        QString description;
        QString rmpPath;
        QString rmpFileName;
        int offset = 0;
        int bitOffset = 0;
        int bitLength = 0;
    };

public:
    // A value copy: no mapped pointers, no access to the worker's mutable state.
    // The byte copy and catalog belong to the same worker event. This does not
    // establish an atomic frame protocol with an external RaNET producer.
    class Snapshot
    {
    public:
        bool hasData() const { return !m_bytes.isEmpty(); }
        QVariant readValue(const QString& sourceName) const;
        bool hasSource(const QString& sourceName) const;
        QVariantList sourcesForUi() const;
        QStringList loadedRmpFileNames() const;

    private:
        friend class ReadRanet;
        QByteArray m_bytes;
        QMap<QString, SourceInfo> m_sources;
    };

    explicit ReadRanet(QObject* parent = nullptr);
    ~ReadRanet() override;

    // Worker-thread API. GUI consumers use Snapshot exclusively.
    bool loadSourcesFromRmp(const QString& filePath, bool append = false);
    bool hasSource(const QString& sourceName) const;
    QString sourceType(const QString& sourceName) const;
    int sourceBitLength(const QString& sourceName) const;
    bool isConnected() const;

public slots:
    void loadSourcesFromRmpFiles(const QStringList& filePaths);
    bool writeFloat(const QString& sourceName, float value);
    bool writeBit(const QString& sourceName, bool value);

    void connectToRanet(
        const QString& commonMemoryName,
        int modelIndex
        );

    void disconnectFromRanet();

signals:
    void newData(const ReadRanet::Snapshot& snapshot);
    void sourcesChanged();

    void connected(
        const QString& commonMemoryName,
        int modelIndex
        );

    void disconnected();

    void connectionFailed(const QString& errorMessage);

private slots:
    void readNextFrame();

private:
    bool inWorkerThread() const;
    bool loadRmpFile(const QString& filePath, bool append);
    void publishSnapshot();
    void releaseMappedMemory();
    int writableRmpModelSize(const SourceInfo& info) const;

    QMap<QString, SourceInfo> m_sources;
    QMap<QString, int> m_rmpModelSizes;
    QMap<QString, bool> m_rmpLayoutsComplete;

    QTimer* m_readTimer = nullptr;

    HANDLE m_mapFile = nullptr;
    TCommonModel* m_readBuffer = nullptr;
    TCommonModel* m_modelBuffer = nullptr;
    qsizetype m_mappedSize = 0;

    QString m_commonMemoryName;
    int m_modelIndex = -1;
    bool m_connected = false;

};

Q_DECLARE_METATYPE(ReadRanet::Snapshot)

#endif // READRANET_H
