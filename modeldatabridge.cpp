#include "modeldatabridge.h"
#include "simplifielcabview.h"
#include <QFile>
#include <QJSValue>
#include <cmath>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QDebug>

ModelDataBridge::ModelDataBridge(ReadRanet* readRanet,
                                 SimplifiedCabView* cabView,
                                 BindingManager* bindingManager,
                                 QObject* parent)
    : QObject(parent)
    , m_bindingManager(bindingManager)
    , m_readRanet(readRanet)
{
 addCabView(cabView, "Main View", "");
}

ModelDataBridge::OperatingMode ModelDataBridge::operatingMode() const
{
    return m_operatingMode;
}

void ModelDataBridge::setOperatingMode(OperatingMode mode)
{
    if (m_operatingMode == mode)
        return;

    m_operatingMode = mode;
    // A previous WRITE session must never resume its pending controls.
    m_writeEnabled->store(false);
    if (mode == OperatingMode::Write)
        m_writeEnabled = std::make_shared<std::atomic_bool>(true);

    if (mode == OperatingMode::Read) {
        // Force the next Ranet frame to refresh properties that may have been
        // changed by the operator while WRITE mode was active.
        for (auto& entry : m_cabViews)
            entry.delivered.clear();
    }

    qInfo() << "ModelDataBridge: global operating mode changed to"
            << (mode == OperatingMode::Read ? "READ" : "WRITE");
    emit operatingModeChanged(mode);
}

void ModelDataBridge::onNewData(const ReadRanet::Snapshot& snapshot)
{
    const bool leavingCycle = m_snapshot.automaticTimeMs() >= 0 && snapshot.automaticTimeMs() < 0;
    if (leavingCycle) {
        // Release simulated momentary buttons before the operator can take over.
        for (auto& entry : m_cabViews) {
            if (!entry.view)
                continue;
            clearPreview(entry);
            entry.delivered.clear();
            entry.view->setAutomaticPlayback(false);
        }
    }
    m_snapshot = snapshot;
    if (!snapshot.hasData()) {
        setOperatingMode(OperatingMode::Read);
        for (auto& entry : m_cabViews)
            entry.delivered.clear();
        return;
    }
    deliverSnapshot();
}

void ModelDataBridge::onUserPropertyChanged(const QString& objectId,
                                            const QString& propertyName,
                                            const QVariant& value)
{
    if (m_operatingMode != OperatingMode::Write) {
        // A user-capable QML component may still change its local property in
        // READ mode. Invalidate the cache so the next Ranet frame restores it.
        const auto* sourceView = qobject_cast<SimplifiedCabView*>(sender());
        for (auto& entry : m_cabViews)
            if (!sourceView || entry.view == sourceView)
                entry.delivered.remove(qMakePair(objectId, propertyName));
        qInfo() << "ModelDataBridge: user write blocked by global READ mode"
                << "objectId:" << objectId
                << "property:" << propertyName;
        return;
    }

    if (!m_bindingManager || !m_readRanet) {
        qWarning() << "WRITE rejected: Ranet or bindings are unavailable"
                   << "objectId:" << objectId
                   << "property:" << propertyName;
        return;
    }

    QString sourceName;
    QVariant wireValue;
    bool mappedStates = false;
    bool bindingFound = false;
    for (const PropertyBinding& binding : m_bindingManager->bindings()) {
        if (binding.objectId == objectId
            && binding.propertyName == propertyName) {
            mappedStates = !binding.states.isEmpty();
            if (binding.readOnly && m_snapshot.simulated())
                return; // Local exercise only. Do not send an unconfirmed control to RaNET.
            wireValue = binding.toSource(value);
            if (!wireValue.isValid()) {
                // A read-only instrument can still be locally interactive in QML.
                for (auto& entry : m_cabViews)
                    entry.delivered.remove(qMakePair(objectId, propertyName));
                return;
            }
            sourceName = binding.sourceName;
            bindingFound = true;
            break;
        }
    }

    if (!bindingFound) {
        if (m_snapshot.simulated())
            return;
        qWarning() << "WRITE rejected: binding does not exist"
                   << "objectId:" << objectId
                   << "property:" << propertyName;
        return;
    }

    if (sourceName.isEmpty()) {
        qWarning() << "WRITE rejected: binding source is empty"
                   << "objectId:" << objectId
                   << "property:" << propertyName;
        return;
    }

    QObject* sceneObject = sceneObjectForUserEvent(objectId);
    if (!validateWritableProperty(sceneObject, objectId, propertyName))
        return;

    {
        QPointer<ReadRanet> readRanet = m_readRanet;
        const std::shared_ptr<std::atomic_bool> writeEnabled = m_writeEnabled;

        const bool queued = QMetaObject::invokeMethod(
            m_readRanet,
            [readRanet, writeEnabled, sourceName, objectId, propertyName, mappedStates, value = wireValue]() {
                if (!readRanet)
                    return;

                if (!writeEnabled->load()) {
                    qInfo() << "ModelDataBridge: queued write cancelled by global READ mode"
                            << objectId << propertyName << sourceName;
                    return;
                }

                const QString sourceType = readRanet->sourceType(sourceName);
                const bool success = dispatchRanetWrite(
                    readRanet, sourceName, value, mappedStates, writeEnabled);

                qInfo() << "ModelDataBridge: outbound binding write"
                        << "objectId:" << objectId
                        << "property:" << propertyName
                        << "source:" << sourceName
                        << "sourceType:" << sourceType
                        << "value:" << value
                        << "success:" << success;
            },
            Qt::QueuedConnection
            );

        if (!queued) {
            qWarning() << "ModelDataBridge: failed to queue outbound property write"
                       << objectId << propertyName << sourceName;
        }
    }
}

QObject* ModelDataBridge::sceneObjectForUserEvent(
    const QString& objectId) const
{
    const auto* sourceView = qobject_cast<const SimplifiedCabView*>(sender());
    if (sourceView) {
        if (QObject* object = sourceView->objectById(objectId))
            return object;
    }

    for (const CabViewEntry& entry : m_cabViews) {
        if (entry.view) {
            if (QObject* object = entry.view->objectById(objectId))
                return object;
        }
    }

    return nullptr;
}

bool ModelDataBridge::validateWritableProperty(
    QObject* sceneObject,
    const QString& objectId,
    const QString& propertyName) const
{
    if (!sceneObject) {
        qWarning() << "WRITE rejected: scene object does not exist"
                   << "objectId:" << objectId
                   << "property:" << propertyName;
        return false;
    }

    const QVariantMap customProperties =
        sceneObject->property("customProperties").toMap();
    if (!customProperties.contains(propertyName)) {
        qWarning() << "WRITE rejected: property is not exposed by component"
                   << "objectId:" << objectId
                   << "property:" << propertyName;
        return false;
    }

    const QVariantMap schema = sceneObject->property("propertySchema").toMap();
    if (!schema.contains(propertyName))
        return true; // Legacy schema: access metadata is optional.

    const QVariantMap metadata = schema.value(propertyName).toMap();
    const QString access = metadata.value("access").toString()
                               .trimmed().toLower();
    if (access.isEmpty())
        return true;

    if (access == QStringLiteral("write")
        || access == QStringLiteral("readwrite")) {
        return true;
    }

    if (access == QStringLiteral("read")) {
        qWarning() << "WRITE rejected: property is read-only"
                   << "objectId:" << objectId
                   << "property:" << propertyName;
    } else {
        qWarning() << "WRITE rejected: invalid property access metadata"
                   << "objectId:" << objectId
                   << "property:" << propertyName
                   << "access:" << access;
    }
    return false;
}

bool ModelDataBridge::dispatchRanetWrite(ReadRanet* readRanet,
                                         const QString& sourceName,
                                         const QVariant& value, bool mappedStates,
                                         const std::shared_ptr<std::atomic_bool>& enabled)
{
    if (!readRanet || !readRanet->hasSource(sourceName)) {
        qWarning() << "WRITE rejected: Ranet source does not exist"
                   << "source:" << sourceName;
        return false;
    }

    const QString sourceType = readRanet->sourceType(sourceName);
    if (sourceType == QStringLiteral("float")) {
        bool conversionOk = false;
        const float floatValue = value.toFloat(&conversionOk);
        if (!conversionOk) {
            qWarning() << "WRITE rejected: value cannot be converted to float"
                       << "source:" << sourceName
                       << "value:" << value;
            return false;
        }
        return readRanet->writeFloat(sourceName, floatValue);
    }

    if (sourceType == QStringLiteral("bit")) {
        const int bitLength = readRanet->sourceBitLength(sourceName);
        bool ok = false;
        const double number = value.toDouble(&ok);
        if (!ok || !qIsFinite(number) || number < 0 || number > UINT32_MAX ||
            number != quint32(number) || bitLength < 1 || bitLength > 32 ||
            (bitLength != 1 && !mappedStates) ||
            (bitLength < 32 && (quint32(number) >> bitLength) != 0))
            return false;
        return readRanet->sendControl(sourceName, quint32(number), enabled);
    }

    qWarning().noquote()
        << QStringLiteral("WRITE rejected: unsupported Ranet type %1")
               .arg(sourceType.isEmpty() ? QStringLiteral("<unknown>")
                                         : sourceType)
        << "source:" << sourceName;
    return false;
}


void ModelDataBridge::deliverSnapshot(SimplifiedCabView* onlyView)
{
    if (!m_snapshot.hasData())
        return;
    if (!m_bindingManager) {
        qDebug() << "ModelDataBridge: m_bindingManager is null";
        return;
    }

    const auto bindings = m_bindingManager->bindings();
    const auto elapsed = m_snapshot.automaticTimeMs();
    QSet<QPair<QString, QString>> assigned;
    for (const auto& binding : bindings) {
        if (elapsed >= 0)
            assigned.insert({binding.objectId, binding.propertyName});
        if (m_operatingMode == OperatingMode::Write && !binding.readOnly)
            continue;
        const QVariant value = binding.toComponent(m_snapshot.readValue(binding.sourceName));
        if (!value.isValid()) {
            reportErrorOnce("invalid_source_" + binding.sourceName,
                            "Signal delivery failed: invalid value for source: " + binding.sourceName);
            continue;
        }
        for (auto& entry : m_cabViews)
            if (entry.view && (!onlyView || entry.view == onlyView))
                deliverValue(entry, binding.objectId, binding.propertyName, binding.sourceName, value);
    }
    if (elapsed < 0)
        return;

    // Visual checks for properties without a confirmed channel in ModelKab.
    // These are never exported, registered as real sources or sent to the model.
    for (auto& entry : m_cabViews) {
        if (!entry.view || (onlyView && entry.view != onlyView))
            continue;
        entry.view->setAutomaticPlayback(true);
        if (entry.view->signalsOnly()) {
            clearPreview(entry);
            continue;
        }
        entry.previewActive = true;
        const auto local = [&](const QString& id, const QString& property, const QVariant& value) {
            if (!assigned.contains({id, property}))
                deliverValue(entry, id, property, {}, value);
        };
        const int tick = int(elapsed / 1000);
        const double sweep = (1.0 - std::cos(elapsed * 0.0006)) / 2.0;
        for (int n : {4, 5, 18, 24})
            local("FaultAnnunciator_" + QString::number(n), "m_value", bool(((tick + n) / 2) % 2));
        local("Su30FuelIndicator_1", "tankLS", int(sweep < 0.4));
        local("Su30FuelIndicator_1", "reserve", int(sweep < 0.15));
        local("RedSafetySwitchVisual_1", "visualVariant", (tick / 2) % 2);
        local("RedSafetySwitchVisual_2", "visualVariant", (tick / 3) % 2);
        local("Su30HmtdsBright_2", "value", qRound(sweep * 100));
        local("Su30TargetType_2", "value", (tick / 2) % 3);
        local("TpGain_1", "value", tick % 7);

        const QString center = "Su30HdgBaroDisplay_1";
        local(center, "hdg", qRound(sweep * 360));
        local(center, "baro", qRound((1 - sweep) * 360));
        local(center, "indicator", tick % 2);
        const auto pulse = [&](const QString& id, const QStringList& keys, int interval) {
            if (keys.isEmpty())
                return;
            const int key = int((elapsed / interval) % keys.size());
            for (int i = 0; i < keys.size(); ++i)
                local(id, keys[i], int(key == i && elapsed % interval < interval * 2 / 3));
        };
        pulse(center, {"brightnessMinus", "brightnessPlus", "feButton"}, 1200);
        for (const auto id : {"Su30Mfd_1", "Su30Mfd_2"}) {
            if (const auto* panel = entry.view->objectById(id))
                pulse(id, panel->property("buttonNames").value<QJSValue>().toVariant().toStringList(), 400);
        }
    }
}

void ModelDataBridge::clearPreview(CabViewEntry& entry)
{
    if (!entry.previewActive)
        return;
    for (auto it = entry.delivered.begin(); it != entry.delivered.end();) {
        if (!it->sourceName.isEmpty()) {
            ++it;
            continue;
        }
        if (it->recipient)
            entry.view->setObjectCustomProperty(it.key().first, it.key().second, it->beforePreview);
        it = entry.delivered.erase(it);
    }
    entry.previewActive = false;
}

void ModelDataBridge::deliverValue(CabViewEntry& entry, const QString& id, const QString& property,
                                   const QString& source, const QVariant& value)
{
    const auto destination = qMakePair(id, property);
    auto* recipient = entry.view->objectById(id);
    if (!recipient) {
        entry.delivered.remove(destination);
        return;
    }
    const auto previous = entry.delivered.constFind(destination);
    if (previous != entry.delivered.cend() && previous->recipient == recipient
        && previous->sourceName == source && previous->value == value)
        return;
    QVariant beforePreview;
    if (source.isEmpty()) {
        beforePreview = previous != entry.delivered.cend() && previous->recipient == recipient
                        && previous->sourceName.isEmpty() ? previous->beforePreview
                                                        : recipient->property(property.toUtf8());
    }
    // A replacement object and a previously failed delivery both require a fresh application.
    if (entry.view->setObjectCustomProperty(id, property, value))
        entry.delivered[destination] = {recipient, source, value, beforePreview};
    else
        entry.delivered.remove(destination);
}

void ModelDataBridge::reportErrorOnce(const QString& key, const QString& message)
{
    if (m_reportedErrors.contains(key))
        return;

    m_reportedErrors.insert(key);
    qDebug() << message;
}
void ModelDataBridge::addCabView(SimplifiedCabView* cabView,
                                 const QString& name,
                                 const QString& scenePath)
{
    if (!cabView)
        return;

    for (const CabViewEntry& entry : m_cabViews) {
        if (entry.view == cabView)
            return;
    }

    CabViewEntry entry;
    entry.view = cabView;
    entry.name = name;
    entry.scenePath = cabView->scenePath();

    entry.sceneConnection = connect(cabView, &SimplifiedCabView::sceneChanged, this,
            [this, cabView](const QString& path) {
        for (auto& entry : m_cabViews)
            if (entry.view == cabView) {
                entry.scenePath = path;
                entry.delivered.clear();
            }
        // sceneChanged is emitted only on commit/clear, never on a failed load.
        deliverSnapshot(cabView);
    });

    entry.userConnection = connect(
        cabView,
        &SimplifiedCabView::userPropertyChanged,
        this,
        &ModelDataBridge::onUserPropertyChanged,
        Qt::UniqueConnection
        );
    entry.destroyedConnection = connect(cabView, &QObject::destroyed, this,
                                       [this, cabView]() { removeCabView(cabView); });
    m_cabViews.append(entry);
    deliverSnapshot(cabView);

    qDebug() << "ModelDataBridge: added cab view:"
             << name << scenePath
             << "Count:" << m_cabViews.size();
}

void ModelDataBridge::removeCabView(SimplifiedCabView* cabView)
{
    for (int i = m_cabViews.size() - 1; i >= 0; --i) {
        if (!m_cabViews[i].view || m_cabViews[i].view == cabView) {
            qDebug() << "ModelDataBridge: removed cab view:"
                     << m_cabViews[i].name;

            disconnect(m_cabViews[i].sceneConnection);
            disconnect(m_cabViews[i].userConnection);
            disconnect(m_cabViews[i].destroyedConnection);
            m_cabViews.removeAt(i);
        }
    }
}
SimplifiedCabView* ModelDataBridge::cabViewByName(const QString& viewName) const
{
    for (const CabViewEntry& entry : m_cabViews) {
        if (entry.name == viewName)
            return entry.view.data();
    }

    return nullptr;
}

void ModelDataBridge::clearHighlights()
{
    for (const CabViewEntry& entry : m_cabViews) {
        if (entry.view)
            entry.view->clearHighlight();
    }
}
QVariantList ModelDataBridge::cabViewsForUi() const
{
    QVariantList result;

    for (const CabViewEntry& entry : m_cabViews) {
        QVariantMap item;

        item["name"] = entry.name;
        item["scenePath"] = entry.scenePath;
        item["valid"] = entry.view != nullptr;

        if (entry.view) {
            item["objectCount"] = entry.view->objectIds().size();
        } else {
            item["objectCount"] = 0;
        }

        result.append(item);
    }

    return result;
}
QVariantList ModelDataBridge::bindingStatusesForUi(const QList<PropertyBinding>& bindings) const
{
    QVariantList result;

    for (const PropertyBinding& binding : bindings) {
        QVariantMap bindingItem;

        bindingItem["source"] = binding.sourceName;
        bindingItem["objectId"] = binding.objectId;
        bindingItem["property"] = binding.propertyName;

        int okCount = 0;
        QVariantList viewStatuses;

        for (const CabViewEntry& entry : m_cabViews) {
            QVariantMap viewItem;

            viewItem["viewName"] = entry.name;
            viewItem["scenePath"] = entry.scenePath;

            bool ok = false;
            QString message;

            if (!entry.view) {
                message = "view is null";
            } else {
                QObject* obj = entry.view->objectById(binding.objectId);

                if (!obj) {
                    message = "object not found";
                } else {
                    QVariantMap props = obj->property("customProperties").toMap();

                    if (!props.contains(binding.propertyName)) {
                        message = "property not found";
                    } else {
                        ok = true;
                        message = "OK";
                        okCount++;
                    }
                }
            }

            viewItem["ok"] = ok;
            viewItem["message"] = message;

            viewStatuses.append(viewItem);
        }

        bindingItem["okCount"] = okCount;
        bindingItem["totalViews"] = m_cabViews.size();
        bindingItem["views"] = viewStatuses;

        result.append(bindingItem);
    }

    return result;
}
QVariantList ModelDataBridge::bindingStatusesForView(const QList<PropertyBinding>& bindings,
                                                     const QString& viewName) const
{
    QVariantList result;

    const CabViewEntry* selectedEntry = nullptr;

    for (const CabViewEntry& entry : m_cabViews) {
        if (entry.name == viewName) {
            selectedEntry = &entry;
            break;
        }
    }

    for (const PropertyBinding& binding : bindings) {
        QVariantMap item;

        item["source"] = binding.sourceName;
        item["objectId"] = binding.objectId;
        item["property"] = binding.propertyName;
        item["viewName"] = viewName;

        bool ok = false;
        QString message;

        if (!selectedEntry || !selectedEntry->view) {
            message = "view not found";
        } else {
            QObject* obj = selectedEntry->view->objectById(binding.objectId);

            if (!obj) {
                message = "object not found";
            } else {
                QVariantMap props = obj->property("customProperties").toMap();

                if (!props.contains(binding.propertyName)) {
                    message = "property not found";
                } else {
                    ok = true;
                    message = "OK";
                }
            }
        }

        item["ok"] = ok;
        item["message"] = message;

        result.append(item);
    }

    return result;
}

QVariantList ModelDataBridge::inspectorRowsForView(SimplifiedCabView* view) const
{
    QVariantList result;

    if (!view || !m_bindingManager)
        return result;

    for (const PropertyBinding& binding : m_bindingManager->bindings()) {
        QObject* obj = view->objectById(binding.objectId);

        if (!obj)
            continue;

        QVariantMap customProps = obj->property("customProperties").toMap();

        if (!customProps.contains(binding.propertyName))
            continue;

        const QVariant value = m_snapshot.readValue(binding.sourceName);

        QVariantMap row;
        row["objectId"] = binding.objectId;
        row["property"] = binding.propertyName;
        row["source"] = binding.sourceName;
        row["value"] = value;
        row["status"] = value.isValid() ? "OK" : "Invalid source";

        result.append(row);
    }

    return result;
}
