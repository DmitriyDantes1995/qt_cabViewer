#ifndef READRANET_H
#define READRANET_H

#include <QObject>
#include <QMap>
#include <QTimer>
#include "scenechannels.h"
class QProcess;
#include <QQueue>
#include <QDeadlineTimer>
#include <QElapsedTimer>
#include <atomic>
#include <memory>
#include <optional>
#include <QVariant>
#include <QStringList>
#include <QByteArray>
#include <QSet>

#include "common/ModelCommonHeader.h"

class ReadRanet : public QObject
{
    Q_OBJECT

public:
    enum class Encoding { Direct, ReversedTks, Lighting5, Lighting10 };

private:
    struct SourceInfo
    {
        QString type;
        QString description;
        Encoding encoding = Encoding::Direct;
        QString rmpPath;
        QString rmpFileName;
        QString qualifiedName(const QString& name) const;
        QString address() const;
        int firstBit() const { return offset * 8 + (type == "bit" ? bitOffset : 0); }
        int width() const { return type == "bit" ? bitLength : type == "uint16" ? 16 : 32; }
        QString issue(const QString& name, int model, bool writing, bool alias) const;
        int offset = 0;
        int bitOffset = 0;
        int bitLength = 0;
    };

public:
    enum class WriteResult { Pending, Written, Rejected, Cancelled, TargetChanged, Superseded, Timeout };
    Q_ENUM(WriteResult)
    enum class Link { Offline, Waiting, Ready, Stale, WrongModel, Stopped, Paused, ReadOnly, Playing, WriteStalled, Interrupted, WaitingReadOnly };

    // Exists only for the lifetime of an explicitly requested private model.
    struct TestChannel {
        SceneChannel domain;
        QString scene;
        bool writable = false;
        QString prefix;
        QString name() const { return "SIM/" + prefix + domain.id + "/" + domain.key; }
        bool binary() const {
            return domain.positions.size() == 2 && domain.positions.first().value.toDouble() == 0
                && domain.positions.last().value.toDouble() == 1;
        }
    };

    // A value copy: no mapped pointers, no access to the worker's mutable state.
    // The byte copy and catalog belong to the same worker event. This does not
    // establish an atomic frame protocol with an external RaNET producer.
    class Snapshot
    {
    public:
        qint64 modelPid() const { return m_modelPid; }
        const QList<TestChannel>& testChannels() const { return m_tests; }
        bool simulated() const { return m_simulated; }
        qint64 automaticTimeMs() const { return m_automaticTimeMs; }
        bool hasData() const { return !m_bytes.isEmpty(); }
        QVariant readValue(const QString& sourceName) const;
        bool hasSource(const QString& sourceName) const;
        QVariantList sourcesForUi() const;
        QVariantMap sourceInfo(const QString& name) const;
        Encoding encoding(const QString& name) const;
        QString bindingSource(const QString& signal) const { return m_aliases.key(signal, signal); }
        QString addressIssue(const QString& name, bool writing) const;
        bool overlap(const QString& first, const QString& second) const;
        bool ambiguous(const QString& name) const { return m_ambiguous.contains(name); }
        QSet<QString> ambiguousNames() const { return m_ambiguous; }
        int sourceCount() const { return m_sources.size(); }
        // Every frame from one catalog shares its immutable map. A reload can keep the same size.
        bool sharesCatalog(const Snapshot& other) const { return m_sources.isSharedWith(other.m_sources); }
        bool writable() const { return m_link == Link::Ready; }
        Link link() const { return m_link; }
        quint64 session() const { return m_session; }
        QString linkMessage() const;
        bool matchesModel(int index) const;
        QList<int> modelIndices() const { return m_indices.values(); }
        QStringList loadedRmpFileNames() const;

    private:
        friend class ReadRanet;
        bool m_simulated = false;
        qint64 m_modelPid = 0;
        QList<TestChannel> m_tests;
        Link m_link = Link::Offline;
        quint64 m_session = 0;
        QMap<QString, int> m_indices, m_sizes;
        QMap<QString, bool> m_layouts;
        qint64 m_automaticTimeMs = -1;
        QByteArray m_bytes;
        QMap<QString, QString> m_aliases;
        QMap<QString, SourceInfo> m_sources;
        QSet<QString> m_ambiguous;
    };

    explicit ReadRanet(QObject* parent = nullptr);
    explicit ReadRanet(const Snapshot& catalog);
    ~ReadRanet() override;

    void connectTestModel(int index, bool automatic, const QList<TestChannel>& tests);
    int serveTestModel();
    // Worker-thread API. GUI consumers use Snapshot exclusively.
    bool loadSourcesFromRmp(const QString& filePath, bool append = false);
    bool hasSource(const QString& sourceName) const;
    QString sourceType(const QString& sourceName) const;
    int sourceBitLength(const QString& sourceName) const;
    bool isConnected() const;
    bool matchesWriteTarget(const Snapshot& requested) const;
    bool sendControl(const QString& sourceName, const QVariant& value,
                     const std::shared_ptr<std::atomic_bool>& enabled, quint64 id = 0);

public slots:
    void loadSourcesFromRmpFiles(const QStringList& filePaths, bool newProject = false);
    bool writeFloat(const QString& sourceName, float value, quint64 id = 0);
    bool writeBit(const QString& sourceName, bool value);

    void connectToRanet(
        const QString& commonMemoryName,
        int modelIndex,
        const QString& modelName = {},
        const QString& modelMap = {}
    );

    void disconnectFromRanet();
    void simulateSu27(const QString& rmp, bool automatic = false);
    void setSimulationAutomatic(bool automatic);
    void setTestInterrupted(bool interrupted);
    void connectIsolated(int modelIndex, bool automatic);

signals:
    void newData(const ReadRanet::Snapshot& snapshot);
    void sourcesChanged();
    void catalogResult(const QStringList& paths, const QString& error, int duplicates);
    void controlFinished(quint64 id, const QString& source, const QVariant& value, WriteResult result);

    void connected(
        const QString& commonMemoryName,
        int modelIndex
        );

    void disconnected();

    void waitingForRanet();
    void connectionFailed(const QString& errorMessage);

private slots:
    void readNextFrame();

private:
    QProcess* m_partner = nullptr;
    QList<TestChannel> m_tests;
    QByteArray layoutId() const;
    bool addTestChannels(const QList<TestChannel>& tests);
    void stopTestModel();
    bool advancePartner(char command);
    void updateTestChannels(qint64 elapsed);
    bool inWorkerThread() const;
    void clearSources();
    // A partial map can supply read-only samples, but cannot replace a project catalog.
    struct RmpLoadResult {
        bool hasSources;
        QString error;
    };
    RmpLoadResult loadRmpFile(const QString& filePath, bool append);
    void publishSnapshot();
    void checkLink();
    bool canWriteNow() const;
    Link m_link = Link::Offline;
    quint64 m_session = 0;
    DWORD m_lastFrame = 0;
    QElapsedTimer m_heartbeat, m_busy;
    bool m_seenFrame = false;
    void releaseMappedMemory();
    QElapsedTimer m_simulationTime;
    bool m_automatic = false;
    qint64 m_frameTimeMs = 0;
    struct DemoClock {
        bool pressed = false;
        int phase = 0;
        double start = 0;
        double elapsed = 0;
    };
    DemoClock m_flightClock;
    DemoClock m_stopwatch;
    void updateSimulatedFrame();
    bool matchesModel(int index) const;
    WriteResult tryWriteValue(const QString& source, const QVariant& value, bool integer, quint64 id = 0);
    void cancelPending();
    struct PendingControl {
        QString source;
        QVariant value;
        std::weak_ptr<std::atomic_bool> enabled;
        QDeadlineTimer deadline;
        quint64 id;
    };
    QQueue<PendingControl> m_pending;
    QMap<QString, int> m_rmpIndices;
    QSet<QString> m_ambiguous;

    QMap<QString, QString> m_aliases;
    QMap<QString, SourceInfo> m_sources;
    QMap<QString, int> m_rmpModelSizes;
    QMap<QString, bool> m_rmpLayoutsComplete;

    QTimer* m_readTimer = nullptr;

    HANDLE m_mapFile = nullptr;
    bool m_readOnlyMapping = false;
    QString m_modelName;
    bool matchesHeader(const TModelHeader& header) const;
    static const QMap<QString, SourceInfo>& referenceSources();
    void rebuildAliases();
    Snapshot catalogSnapshot() const;
    void setCatalog(const Snapshot& catalog);
    std::optional<Snapshot> m_projectCatalog;
    TCommonModel* m_modelBuffer = nullptr;
    qsizetype m_mappedSize = 0;

    QString m_commonMemoryName;
    int m_modelIndex = -1;
    bool m_connected = false;

};

Q_DECLARE_METATYPE(ReadRanet::Snapshot)

#endif // READRANET_H
