#include "modeldatabridge.h"
#include "simplifielcabview.h"
#include <QFile>
#include <QFileInfo>
#include <QJSValue>
#include <cmath>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QDebug>
#include <algorithm>

ModelDataBridge::ModelDataBridge(ReadRanet* readRanet,
                                 SimplifiedCabView* cabView,
                                 BindingManager* bindingManager,
                                 QObject* parent)
    : QObject(parent)
    , m_readRanet(readRanet)
{
    m_timer.setInterval(50);
    m_timer.setTimerType(Qt::PreciseTimer);
    connect(&m_timer, &QTimer::timeout, this, [this] {
        m_elapsed += qRound(m_rate * m_timer.interval());
        presentCycle();
    });
    if (readRanet) {
        connect(readRanet, &ReadRanet::controlFinished, this,
            [this](quint64 id, const QString&, const QVariant& actual, ReadRanet::WriteResult result) {
                m_commandLog.finish(id, result, actual);
            });
    }
    addCabView(cabView, "Main View", bindingManager);
}

ModelDataBridge::OperatingMode ModelDataBridge::operatingMode() const
{
    return m_operatingMode;
}

void ModelDataBridge::setOperatingMode(OperatingMode mode)
{
    if (m_operatingMode == mode)
        return;

    endScenario();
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
        // Force the next RaNET frame to refresh properties that may have been
        // changed by the operator while WRITE mode was active.
        for (auto& entry : m_cabViews)
            entry.delivered.clear();
    }

    if (mode == OperatingMode::Simulation)
        resetSimulation();
    else
        deliverSnapshot();
    emit operatingModeChanged(mode);
}

void ModelDataBridge::onNewData(const ReadRanet::Snapshot& snapshot)
{
    if (!m_snapshot.sharesCatalog(snapshot) || m_snapshot.simulated() != snapshot.simulated()
        || !m_snapshot.testChannels().isSharedWith(snapshot.testChannels()))
        for (auto& entry : m_cabViews)
            entry.modelBindings.clear();
    if (m_operatingMode == OperatingMode::Simulation) {
        m_snapshot = snapshot;
        return;
    }
    const bool leavingCycle = m_snapshot.automaticTimeMs() >= 0 && snapshot.automaticTimeMs() < 0;
    const bool revoke = m_operatingMode == OperatingMode::Write
        && (!snapshot.writable() || m_snapshot.session() != snapshot.session());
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
    if (revoke)
        setOperatingMode(OperatingMode::Read); // Also delivers the new read-only frame.
    else
        deliverSnapshot();
}

void ModelDataBridge::onUserPropertyChanged(const QString& objectId,
                                            const QString& propertyName,
                                            const QVariant& value)
{
    // Scenario gestures stay local. Keep beforePreview intact for restoration.
    if (m_scenarioView && sender() == m_scenarioView)
        return;
    if (m_operatingMode != OperatingMode::Write) {
        // A user-capable QML component may still change its local property in
        // READ mode. Invalidate the cache so the next RaNET frame restores it.
        const auto* sourceView = qobject_cast<SimplifiedCabView*>(sender());
        for (auto& entry : m_cabViews)
            if (!sourceView || entry.view == sourceView)
                entry.delivered.remove(qMakePair(objectId, propertyName));
        qInfo() << "ModelDataBridge: user write blocked by global READ mode"
                << "objectId:" << objectId
                << "property:" << propertyName;
        return;
    }

    auto* view = qobject_cast<SimplifiedCabView*>(sender());
    auto* manager = bindingsForView(view);
    if (!manager || !m_readRanet) {
        qWarning() << "WRITE rejected: RaNET or bindings are unavailable"
                   << "objectId:" << objectId
                   << "property:" << propertyName;
        return;
    }

    // Delivery and input must resolve the same session-scoped signal.
    const auto binding = manager->frameBinding(*view, m_snapshot, objectId, propertyName);
    const auto wireValue = binding.toSource(value, m_snapshot.simulated());
    const auto source = binding.sourceName;
    const auto id = m_commandLog.start(QFileInfo(view->scenePath()).fileName(), view->componentTitle(objectId),
        objectId + "." + propertyName, source, m_snapshot, value, wireValue);

    // Check the property even when another control on this instrument is writable.
    QString problem;
    if (!m_snapshot.writable())
        problem = tr("Память недоступна для записи");
    else if (source.isEmpty())
        problem = tr("Нет привязки");
    else if (!binding.canWrite(m_snapshot.simulated()))
        problem = tr("Только чтение");
    else if (!wireValue.isValid())
        problem = tr("Нет кода для выбранного положения");
    else
        problem = manager->issue(binding, view, m_snapshot);
    if (!problem.isEmpty()) {
        for (auto& entry : m_cabViews)
            if (entry.view == view)
                entry.delivered.remove({ objectId, propertyName });
        m_commandLog.finish(id, ReadRanet::WriteResult::Rejected, {}, problem);
        return;
    }

    const bool queued = QMetaObject::invokeMethod(m_readRanet,
        [reader = m_readRanet, enabled = m_writeEnabled, target = m_snapshot,
         id, source, wireValue, mapped = !binding.states.isEmpty()] {
            if (!enabled->load()) {
                emit reader->controlFinished(id, source, wireValue, ReadRanet::WriteResult::Cancelled);
            } else if (!reader->matchesWriteTarget(target)) {
                emit reader->controlFinished(id, source, wireValue, ReadRanet::WriteResult::TargetChanged);
            } else if (!dispatchRanetWrite(reader, source, wireValue, mapped, enabled, id)) {
                emit reader->controlFinished(id, source, wireValue, ReadRanet::WriteResult::Rejected);
            }
        }, Qt::QueuedConnection);
    if (!queued)
        m_commandLog.finish(id, ReadRanet::WriteResult::Rejected, {}, tr("Не удалось передать команду"));
}

bool ModelDataBridge::dispatchRanetWrite(ReadRanet* readRanet,
                                         const QString& sourceName,
                                         const QVariant& value, bool mappedStates,
                                         const std::shared_ptr<std::atomic_bool>& enabled, quint64 id)
{
    if (!readRanet || !readRanet->hasSource(sourceName)) {
        qWarning() << "WRITE rejected: RaNET source does not exist"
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
        return readRanet->sendControl(sourceName, floatValue, enabled, id);
    }

    if (sourceType == "uint16") {
        bool ok = false;
        const double code = value.toDouble(&ok);
        if (!ok || !qIsFinite(code) || code < 0 || code > 65535.000001)
            return false;
        return readRanet->sendControl(sourceName, quint32(qRound(code)), enabled, id);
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
        return readRanet->sendControl(sourceName, quint32(number), enabled, id);
    }

    qWarning().noquote()
        << QStringLiteral("WRITE rejected: unsupported RaNET type %1")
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
    const auto elapsed = m_snapshot.automaticTimeMs();
    for (auto& entry : m_cabViews) {
        if (!entry.view || !entry.bindings || (onlyView && entry.view != onlyView))
            continue;
        const bool supplement = elapsed >= 0 && !entry.view->signalsOnly() && !m_snapshot.modelPid();
        QSet<QPair<QString, QString>> assigned;
        if (entry.modelBindings.isEmpty())
            entry.modelBindings = entry.bindings->frameBindings(*entry.view, m_snapshot);
        const auto bindings = entry.modelBindings;
        for (const auto& binding : bindings) {
            if (!entry.view->channels().field(binding.objectId, binding.propertyName))
                continue;
            if (supplement)
                assigned.insert({ binding.objectId, binding.propertyName });
            if (m_operatingMode == OperatingMode::Write && binding.canWrite(m_snapshot.simulated()))
                continue;
            const auto value = binding.toComponent(m_snapshot.readValue(binding.sourceName));
            if (!value.isValid()) {
                reportErrorOnce("invalid_source_" + binding.sourceName,
                    "Signal delivery failed: invalid value for source: " + binding.sourceName);
                continue;
            }
            deliverValue(entry, binding.objectId, binding.propertyName, binding.sourceName, value);
        }
        if (elapsed < 0)
            continue;
        // Supplement unmapped channels in the isolated demonstration only.
        entry.view->setAutomaticPlayback(true);
        if (!supplement) {
            clearPreview(entry);
            continue;
        }
        entry.previewActive = true;
        for (const auto& ch : entry.view->channels().dynamic())
            if (!assigned.contains({ ch.id, ch.key }))
                deliverValue(entry, ch.id, ch.key, {}, ch.sample(elapsed));
    }
}

void ModelDataBridge::presentCycle()
{
    for (auto& entry : m_cabViews) {
        if (!entry.view || entry.view == m_scenarioView)
            continue;
        entry.view->setAutomaticPlayback(true);
        entry.view->setDisplayTestEnabled(true);
        entry.previewActive = true;
        for (const auto& ch : entry.view->channels().dynamic())
            deliverValue(entry, ch.id, ch.key, {}, ch.sample(m_elapsed, !m_timer.isActive()));
    }
}

bool ModelDataBridge::beginScenario(SimplifiedCabView* view)
{
    if (m_operatingMode != OperatingMode::Simulation || m_scenarioView || !view)
        return false;
    for (auto& entry : m_cabViews) {
        if (entry.view != view)
            continue;
        m_resumeCycle = m_timer.isActive();
        m_timer.stop();
        m_scenarioView = view;
        // Start from the saved scene. The first enum value isn't necessarily neutral.
        const auto initial = view->sceneValues();
        for (const auto& ch : view->channels().dynamic()) {
            const auto saved = initial.value(ch.id).value(ch.key);
            const auto value = ch.pulse >= 0 ? ch.positions.first().value
                : saved.isUndefined() ? ch.sample(0) : saved.toVariant();
            deliverValue(entry, ch.id, ch.key, {}, value);
        }
        // Both runs use the local key display. Only recording gets writable controls.
        view->setAutomaticPlayback(false);
        return true;
    }
    return false;
}

void ModelDataBridge::endScenario()
{
    if (!m_scenarioView)
        return;
    for (auto& entry : m_cabViews)
        if (entry.view == m_scenarioView)
            clearPreview(entry);
    m_scenarioView.clear();
    if (m_resumeCycle)
        m_timer.start();
    presentCycle();
}

void ModelDataBridge::resetSimulation()
{
    if (m_operatingMode != OperatingMode::Simulation || m_scenarioView)
        return;
    m_timer.stop();
    m_elapsed = 0;
    presentCycle();
}

void ModelDataBridge::stepSimulation()
{
    if (m_operatingMode != OperatingMode::Simulation || m_scenarioView)
        return;
    m_timer.stop();
    m_elapsed = (m_elapsed / 1000 + 1) * 1000;
    presentCycle();
}

void ModelDataBridge::setSimulationPaused(bool paused)
{
    if (m_operatingMode != OperatingMode::Simulation || m_scenarioView)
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

QList<ReadRanet::TestChannel> ModelDataBridge::testChannels() const
{
    QList<ReadRanet::TestChannel> result;
    int number = 0;
    for (const auto& entry : m_cabViews) {
        if (!entry.view || !entry.bindings || entry.view->scenePath().isEmpty())
            continue;
        auto channels = entry.bindings->testChannels(*entry.view);
        // Keep the first panel's SIM paths stable. Identical IDs on additional
        // panels have independent slots for the lifetime of this connection.
        if (++number > 1)
            for (auto& channel : channels)
                channel.prefix = QString::number(number) + '/';
        result.append(channels);
    }
    return result;
}

BindingManager* ModelDataBridge::bindingsForView(const SimplifiedCabView* view) const
{
    for (const auto& entry : m_cabViews)
        if (view && entry.view == view)
            return entry.bindings;
    return nullptr;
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
                                 BindingManager* bindings)
{
    if (!cabView || !bindings)
        return;

    for (const CabViewEntry& entry : m_cabViews) {
        if (entry.view == cabView)
            return;
    }

    CabViewEntry entry;
    entry.view = cabView;
    entry.name = name;
    entry.bindings = bindings;
    entry.bindingConnection = connect(bindings, &BindingManager::stateChanged, this, [this, cabView] {
        for (auto& record : m_cabViews) {
            if (record.view == cabView) {
                record.modelBindings.clear();
                if (m_operatingMode != OperatingMode::Simulation)
                    record.delivered.clear();
            }
        }
        if (m_operatingMode != OperatingMode::Simulation)
            deliverSnapshot(cabView);
        emit bindingsChanged(cabView);
    });
    entry.scenePath = cabView->scenePath();

    entry.sceneConnection = connect(cabView, &SimplifiedCabView::sceneChanged, this,
            [this, cabView](const QString& path) {
        for (auto& entry : m_cabViews)
            if (entry.view == cabView) {
                entry.scenePath = path;
                entry.modelBindings.clear();
                entry.delivered.clear();
            }
        // sceneChanged is emitted only on commit/clear, never on a failed load.
        deliverSnapshot(cabView);
        emit viewsChanged(cabView);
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
    emit viewsChanged(cabView);

    qDebug() << "ModelDataBridge: added cab view:"
             << name << entry.scenePath
             << "Count:" << m_cabViews.size();
}

void ModelDataBridge::removeCabView(SimplifiedCabView* cabView)
{
    for (int i = m_cabViews.size() - 1; i >= 0; --i) {
        if (!m_cabViews[i].view || m_cabViews[i].view == cabView) {
            qDebug() << "ModelDataBridge: removed cab view:"
                     << m_cabViews[i].name;

            disconnect(m_cabViews[i].bindingConnection);
            disconnect(m_cabViews[i].sceneConnection);
            disconnect(m_cabViews[i].userConnection);
            disconnect(m_cabViews[i].destroyedConnection);
            m_cabViews.removeAt(i);
            emit viewsChanged(cabView);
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
    QHash<QString, int> titles;

    for (const CabViewEntry& entry : m_cabViews) {
        QVariantMap item;

        item["name"] = entry.name;
        item["scenePath"] = entry.scenePath;
        item["valid"] = entry.view != nullptr;
        // Keep reports portable and unambiguous when two folders contain the same file name.
        const auto& path = entry.scenePath;
        int depth = 1;
        auto key = path.section('/', -depth);
        while (!key.isEmpty() && std::any_of(m_cabViews.cbegin(), m_cabViews.cend(), [&](const auto& other) {
            return other.scenePath != path && other.scenePath.endsWith('/' + key);
        })) {
            ++depth;
            key = path.section('/', -depth);
        }
        item["panelKey"] = key;
        auto title = QFileInfo(path).completeBaseName();
        const auto words = title.toLower().replace('-', '_').split('_');
        if (words.contains("left"))
            title = tr("Левый борт");
        else if (words.contains("right"))
            title = tr("Правый борт");
        else if (title == "Su27")
            title = tr("Центр");
        item["title"] = title;
        ++titles[title];

        if (entry.view) {
            item["objectCount"] = entry.view->objectIds().size();
        } else {
            item["objectCount"] = 0;
        }

        result.append(item);
    }
    for (auto& value : result) {
        auto info = value.toMap();
        if (titles.value(info["title"].toString()) > 1) {
            info["title"] = info["panelKey"];
            value = info;
        }
    }
    return result;
}
