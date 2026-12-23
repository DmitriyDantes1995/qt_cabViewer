#ifndef MODELDATABRIDGE_H
#define MODELDATABRIDGE_H

#include <QObject>
#include <QMap>
#include <QList>
#include <QVariant>
#include "readranet.h"
#include "bindingmanager.h"
#include "commandlogmodel.h"
#include <QSet>
#include <QVariantList>
#include <QVariantMap>
#include <QPointer>
#include <QPair>
#include <atomic>
#include <memory>

class SimplifiedCabView;

class ModelDataBridge : public QObject
{
    Q_OBJECT
public:
    enum class OperatingMode { Read, Write, Simulation };
    Q_ENUM(OperatingMode)

    explicit ModelDataBridge(ReadRanet* readRanet, SimplifiedCabView* cabView, BindingManager* bindingManager, QObject* parent = nullptr);
    OperatingMode operatingMode() const;
    CommandLogModel* commandLog() { return &m_commandLog; }
    const ReadRanet::Snapshot& latestSnapshot() const { return m_snapshot; }
    void addCabView(SimplifiedCabView* cabView,
                    const QString& name,
                    BindingManager* bindings);
    BindingManager* bindingsForView(const SimplifiedCabView* view) const;

    void removeCabView(SimplifiedCabView* cabView);
    QVariantList cabViewsForUi() const;
    QList<ReadRanet::TestChannel> testChannels() const;
    SimplifiedCabView* cabViewByName(const QString& viewName) const;
    void clearHighlights();
    void setSimulationPaused(bool paused);
    void resetSimulation();
    void setSimulationRate(double rate);
    void stepSimulation();
    bool beginScenario(SimplifiedCabView* view);
    void endScenario();
    qint64 simulationMs() const { return m_elapsed; }
    bool simulationPaused() const { return !m_timer.isActive(); }

public slots:
    void setOperatingMode(OperatingMode mode);
    void onNewData(const ReadRanet::Snapshot& snapshot);
    void onUserPropertyChanged(const QString& objectId,
                               const QString& propertyName,
                               const QVariant& value);

signals:
    void operatingModeChanged(OperatingMode mode);
    void viewsChanged(SimplifiedCabView* view);
    void bindingsChanged(SimplifiedCabView* view);

private:
    struct DeliveredValue
    {
        QPointer<QObject> recipient;
        QString sourceName;
        QVariant value;
        QVariant beforePreview;
    };
    struct CabViewEntry
    {
        QString name;
        QString scenePath;
        QPointer<SimplifiedCabView> view;
        QPointer<BindingManager> bindings;
        QMetaObject::Connection bindingConnection;
        // Merged scene bindings and private SIM channels, valid only for this view.
        QList<PropertyBinding> modelBindings;
        bool previewActive = false;
        // The destination identifies one property; changing its source replaces
        // the acknowledgement instead of keeping stale values for old sources.
        QMap<QPair<QString, QString>, DeliveredValue> delivered;
        QMetaObject::Connection sceneConnection;
        QMetaObject::Connection userConnection;
        QMetaObject::Connection destroyedConnection;
    };
    ReadRanet* m_readRanet = nullptr;
    CommandLogModel m_commandLog;

    ReadRanet::Snapshot m_snapshot;
    QTimer m_timer;
    QPointer<SimplifiedCabView> m_scenarioView;
    bool m_resumeCycle = false;
    qint64 m_elapsed = 0;
    double m_rate = 1.;
    void presentCycle();
    void clearPreview(CabViewEntry& entry);
    void deliverValue(CabViewEntry& entry, const QString& id, const QString& property,
                      const QString& source, const QVariant& value);
    void deliverSnapshot(SimplifiedCabView* onlyView = nullptr);
    static bool dispatchRanetWrite(ReadRanet* readRanet,
                                   const QString& sourceName,
                                   const QVariant& value, bool mappedStates,
                                   const std::shared_ptr<std::atomic_bool>& enabled, quint64 id);
    QSet<QString> m_reportedErrors;
    void reportErrorOnce(const QString& key, const QString& message);
    QList<CabViewEntry> m_cabViews;
    OperatingMode m_operatingMode = OperatingMode::Read;
    std::shared_ptr<std::atomic_bool> m_writeEnabled =
        std::make_shared<std::atomic_bool>(false);

};

#endif // MODELDATABRIDGE_H
