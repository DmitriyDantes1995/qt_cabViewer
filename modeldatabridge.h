#ifndef MODELDATABRIDGE_H
#define MODELDATABRIDGE_H

#include <QObject>
#include <QMap>
#include <QList>
#include <QVariant>
#include "readranet.h"
#include "bindingmanager.h"
#include <QSet>
#include <QList>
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
    enum class OperatingMode
    {
        Read,
        Write
    };
    Q_ENUM(OperatingMode)

    explicit ModelDataBridge(ReadRanet* readRanet, SimplifiedCabView* cabView, BindingManager* bindingManager, QObject* parent = nullptr);
    OperatingMode operatingMode() const;
    const ReadRanet::Snapshot& latestSnapshot() const { return m_snapshot; }
    void addCabView(SimplifiedCabView* cabView,
                    const QString& name,
                    const QString& scenePath);

    void removeCabView(SimplifiedCabView* cabView);
    QVariantList cabViewsForUi() const;
    QVariantList bindingStatusesForUi(const QList<PropertyBinding>& bindings) const;

    QVariantList bindingStatusesForView(const QList<PropertyBinding>& bindings,
                                        const QString& viewName) const;

    QVariantList inspectorRowsForView(SimplifiedCabView* view) const;
    SimplifiedCabView* cabViewByName(const QString& viewName) const;
    void clearHighlights();

public slots:
    void setOperatingMode(OperatingMode mode);
    void onNewData(const ReadRanet::Snapshot& snapshot);
    void onUserPropertyChanged(const QString& objectId,
                               const QString& propertyName,
                               const QVariant& value);

signals:
    void operatingModeChanged(OperatingMode mode);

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
        bool previewActive = false;
        // The destination identifies one property; changing its source replaces
        // the acknowledgement instead of keeping stale values for old sources.
        QMap<QPair<QString, QString>, DeliveredValue> delivered;
        QMetaObject::Connection sceneConnection;
        QMetaObject::Connection userConnection;
        QMetaObject::Connection destroyedConnection;
    };
    BindingManager* m_bindingManager = nullptr;
    ReadRanet* m_readRanet = nullptr;

    ReadRanet::Snapshot m_snapshot;
    void clearPreview(CabViewEntry& entry);
    void deliverValue(CabViewEntry& entry, const QString& id, const QString& property,
                      const QString& source, const QVariant& value);
    void deliverSnapshot(SimplifiedCabView* onlyView = nullptr);
    QObject* sceneObjectForUserEvent(const QString& objectId) const;
    bool validateWritableProperty(QObject* sceneObject,
                                  const QString& objectId,
                                  const QString& propertyName) const;
    static bool dispatchRanetWrite(ReadRanet* readRanet,
                                   const QString& sourceName,
                                   const QVariant& value, bool mappedStates,
                                   const std::shared_ptr<std::atomic_bool>& enabled);
    QSet<QString> m_reportedErrors;
    void reportErrorOnce(const QString& key, const QString& message);
    QList<CabViewEntry> m_cabViews;
    OperatingMode m_operatingMode = OperatingMode::Read;
    std::shared_ptr<std::atomic_bool> m_writeEnabled =
        std::make_shared<std::atomic_bool>(false);

};

#endif // MODELDATABRIDGE_H
