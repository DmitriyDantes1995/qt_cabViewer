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
    m_timer.setInterval(50);
    m_timer.setTimerType(Qt::PreciseTimer);
    connect(&m_timer, &QTimer::timeout, this, [this] {
        m_elapsed += qRound(m_rate * m_timer.interval());
        presentCycle();
    });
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

    m_timer.stop();
    if (m_operatingMode == OperatingMode::Simulation) {
        for (auto& entry : m_cabViews) {
            if (!entry.view)
                continue;
            clearPreview(entry);
            entry.view->setAutomaticPlayback(false);
            entry.view->setDisplayTestEnabled(false);
            entry.delivered.clear();
        }
    }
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

    if (mode == OperatingMode::Simulation) {
        m_elapsed = 0;
        presentCycle();
        m_timer.start();
    } else {
        deliverSnapshot();
    }
    emit operatingModeChanged(mode);
}

void ModelDataBridge::onNewData(const ReadRanet::Snapshot& snapshot)
{
    if (m_operatingMode == OperatingMode::Simulation) {
        m_snapshot = snapshot;
        return;
    }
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

    auto* view = qobject_cast<SimplifiedCabView*>(sender());
    const auto binding = m_bindingManager->lookup(objectId, propertyName);
    const auto wireValue = binding.toSource(value, m_snapshot.simulated());
    // A component may expose both an input and read-only indicators.
    // Validate the actual property again, even if its parent accepts clicks.
    if (!m_snapshot.writable() || !wireValue.isValid() || binding.sourceName.isEmpty()
        || !m_bindingManager->issue(binding, view, m_snapshot).isEmpty()) {
        for (auto& entry : m_cabViews)
            if (entry.view == view)
                entry.delivered.remove({ objectId, propertyName });
        return;
    }
    const auto sourceName = binding.sourceName;
    const bool mappedStates = !binding.states.isEmpty();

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

                if (!success)
                    emit readRanet->controlRejected(sourceName);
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
        if (!conversionOk || !qIsFinite(floatValue)) {
            qWarning() << "WRITE rejected: value cannot be converted to float"
                       << "source:" << sourceName
                       << "value:" << value;
            return false;
        }
        return readRanet->writeFloat(sourceName, floatValue);
    }

    if (sourceType == "uint16") {
        bool ok = false;
        const double code = value.toDouble(&ok);
        if (!ok || !qIsFinite(code) || code < 0 || code > 65535.000001)
            return false;
        return readRanet->sendControl(sourceName, quint32(qRound(code)), enabled);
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
    if (m_operatingMode == OperatingMode::Simulation) {
        presentCycle();
        return;
    }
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
        if (m_operatingMode == OperatingMode::Write && binding.canWrite(m_snapshot.simulated()))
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
        for (const auto& ch : entry.view->channels())
            if (!assigned.contains({ ch.id, ch.key }))
                deliverValue(entry, ch.id, ch.key, {}, ch.sample(elapsed));
    }
}

void ModelDataBridge::presentCycle()
{
    for (auto& entry : m_cabViews) {
        if (!entry.view)
            continue;
        entry.view->setAutomaticPlayback(true);
        entry.view->setDisplayTestEnabled(true);
        entry.previewActive = true;
        for (const auto& ch : entry.view->channels())
            deliverValue(entry, ch.id, ch.key, {},
                ch.pulse >= 0 && !m_timer.isActive()
                    ? QVariant(int((m_elapsed / 1000) % ch.pulseCount == ch.pulse))
                    : ch.sample(m_elapsed));
    }
}

void ModelDataBridge::stepSimulation()
{
    if (m_operatingMode != OperatingMode::Simulation)
        return;
    m_timer.stop();
    m_elapsed = (m_elapsed / 1000 + 1) * 1000;
    presentCycle();
}

void ModelDataBridge::setSimulationPaused(bool paused)
{
    if (m_operatingMode != OperatingMode::Simulation)
        return;
    if (paused)
        m_timer.stop();
    else
        m_timer.start();
}

void ModelDataBridge::setSimulationRate(double rate)
{
    m_rate = qBound(.5, rate, 2.);
}

void ModelDataBridge::refreshBindings()
{
    if (m_operatingMode == OperatingMode::Simulation)
        return;
    for (auto& entry : m_cabViews)
        entry.delivered.clear();
    deliverSnapshot();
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
        emit viewsChanged();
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
    emit viewsChanged();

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
            emit viewsChanged();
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
QVariantList ModelDataBridge::inspectorRowsForView(SimplifiedCabView* view) const
{
    QVariantList rows;
    if (!view || !m_bindingManager)
        return rows;
    QSet<QPair<QString, QString>> assigned;
    const auto append = [&](const QString& id, const QString& prop, const PropertyBinding& b) {
        const auto* ch = view->channel(id, prop);
        auto* object = view->objectById(id);
        const auto actual = object ? object->property(prop.toUtf8()) : QVariant();
        const auto issue = b.sourceName.isEmpty() ? QString() : m_bindingManager->issue(b, view, m_snapshot);
        const auto meta = m_snapshot.sourceInfo(b.sourceName);
        const auto raw = meta.isEmpty() ? QVariant() : m_snapshot.readValue(b.sourceName);
        rows.append(QVariantMap { { "objectId", id }, { "name", view->componentTitle(id) },
            { "property", prop }, { "source", b.sourceName }, { "address", meta["address"] },
            { "value", raw }, { "panel", ch ? ch->label(actual) : actual.toString() },
            { "status",
                !issue.isEmpty()             ? issue
                    : b.sourceName.isEmpty() ? tr("Без привязки")
                    : b.testWrite            ? tr("Запись только в тесте")
                    : b.readOnly             ? tr("Чтение")
                                             : tr("Чтение / запись") },
            { "error", !issue.isEmpty() },
            { "write",
                !b.sourceName.isEmpty() && b.canWrite(!m_snapshot.hasData() || m_snapshot.simulated()) } });
    };
    for (const auto& b : m_bindingManager->bindings()) {
        assigned.insert({ b.objectId, b.propertyName });
        append(b.objectId, b.propertyName, b);
    }
    for (const auto& ch : view->channels())
        if (!assigned.contains({ ch.id, ch.key }))
            append(ch.id, ch.key, {});
    return rows;
}
