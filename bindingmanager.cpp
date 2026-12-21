#include "bindingmanager.h"

#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QDebug>

QVariant PropertyBinding::toComponent(const QVariant& raw) const
{
    if (!raw.isValid())
        return {};
    if (!states.isEmpty()) {
        bool ok = false;
        const int index = raw.toInt(&ok);
        if (!ok || index < 0 || index >= states.size() || index != raw.toDouble())
            return {};
        return states.at(index);
    }
    if (scale == 1.0)
        return raw;
    bool ok = false;
    const double value = raw.toDouble(&ok) * scale;
    return ok && qIsFinite(value) ? QVariant(value) : QVariant();
}

QVariant PropertyBinding::toSource(const QVariant& value) const
{
    if (readOnly || !value.isValid())
        return {};
    if (!states.isEmpty()) {
        bool ok = false;
        const int position = value.toInt(&ok);
        const int index = states.indexOf(position);
        if (!ok || index < 0 || position != value.toDouble())
            return {};
        return index;
    }
    if (scale == 1.0)
        return value;
    bool ok = false;
    const double raw = value.toDouble(&ok) / scale;
    return ok && qIsFinite(raw) ? QVariant(raw) : QVariant();
}

BindingManager::BindingManager(QObject* parent)
    : QObject(parent)
{
}

QList<PropertyBinding> BindingManager::bindings() const
{
    return m_bindings;
}

void BindingManager::clear()
{
    m_bindings.clear();
    m_currentFilePath.clear();
    m_hasUnsavedChanges = false;
    m_lastError.clear();
    emit stateChanged();
}

void BindingManager::addBinding(const PropertyBinding& binding)
{
    m_bindings.append(binding);
    m_hasUnsavedChanges = true;
    emit stateChanged();
}

bool BindingManager::failOpen(const QString& error)
{
    m_lastError = error;
    // Preserve working bindings, but prevent edits for the attempted file/scene
    // from being autosaved into the previously opened file.
    m_currentFilePath.clear();
    m_hasUnsavedChanges = true;
    emit stateChanged();
    return false;
}

bool BindingManager::loadFromJson(const QString& filePath)
{
    QList<PropertyBinding> bindings;
    if (!readBindingsFromFile(filePath, bindings))
        return failOpen(m_lastError);
    m_bindings = std::move(bindings);
    m_currentFilePath = QFileInfo(filePath).absoluteFilePath();
    m_hasUnsavedChanges = false;
    emit stateChanged();
    return true;
}

bool BindingManager::loadForScene(const QString& scenePath)
{
    const QFileInfo scene(scenePath);
    const QString path = scene.absolutePath() + "/" + scene.completeBaseName() + ".bindings.json";
    QList<PropertyBinding> bindings;
    const bool ok = QFile::exists(path)
        ? readBindingsFromFile(path, bindings)
        : writeBindingsToFile(path, bindings);
    // Unlike a manual bindings-open failure, the scene transaction retains A:
    // its bindings still belong to A, including the valid autosave destination.
    if (!ok)
        return false;

    m_bindings = std::move(bindings);
    m_currentFilePath = path;
    m_hasUnsavedChanges = false;
    m_lastError.clear();
    emit stateChanged();
    return true;
}

bool BindingManager::readBindingsFromFile(const QString& filePath,
                                          QList<PropertyBinding>& bindings)
{
    m_lastError.clear();
    QFile file(filePath);

    if (!file.open(QIODevice::ReadOnly)) {
        m_lastError = tr("Не удалось открыть файл: %1").arg(file.errorString());
        return false;
    }

    QJsonParseError parseError;
    const QByteArray data = file.readAll();
    if (file.error() != QFileDevice::NoError) {
        m_lastError = tr("Не удалось прочитать файл: %1").arg(file.errorString());
        return false;
    }
    QJsonDocument doc = QJsonDocument::fromJson(data, &parseError);

    if (parseError.error != QJsonParseError::NoError || !doc.isArray()) {
        m_lastError = parseError.error != QJsonParseError::NoError
                            ? tr("Некорректный JSON: %1").arg(parseError.errorString())
                            : tr("Файл bindings должен содержать массив JSON.");
        return false;
    }

    bindings.clear();

    for (const QJsonValue& value : doc.array()) {
        if (!value.isObject()) {
            m_lastError = tr("Запись bindings должна быть объектом JSON.");
            return false;
        }

        QJsonObject obj = value.toObject();

        PropertyBinding binding;
        binding.sourceName = obj["source"].toString();
        binding.objectId = obj["objectId"].toString();
        binding.propertyName = obj["property"].toString();

        if (binding.sourceName.isEmpty() ||
            binding.objectId.isEmpty() ||
            binding.propertyName.isEmpty()) {
            m_lastError = tr("Запись bindings должна содержать непустые строки source, objectId и property.");
            return false;
        }

        if ((obj.contains("readOnly") && !obj["readOnly"].isBool())
            || (obj.contains("scale") && !(obj["scale"].toDouble() > 0))
            || (obj.contains("states") && (obj["states"].toArray().isEmpty()
                                          || obj.contains("scale")))) {
            m_lastError = tr("Invalid binding options for %1").arg(binding.sourceName);
            return false;
        }
        binding.readOnly = obj["readOnly"].toBool();
        binding.scale = obj["scale"].toDouble(1.0);
        for (const auto& state : obj["states"].toArray()) {
            const int position = state.toInt(-1);
            if (position < 0 || binding.states.contains(position)) {
                m_lastError = tr("Invalid state mapping for %1").arg(binding.sourceName);
                return false;
            }
            binding.states.append(position);
        }
        bindings.append(binding);
    }

    qDebug() << "BindingManager: loaded bindings:" << bindings.size();
    return true;
}

bool BindingManager::writeBindingsToFile(const QString& filePath,
                                         const QList<PropertyBinding>& bindings)
{
    m_lastError.clear();
    if (filePath.isEmpty()) {
        m_lastError = tr("Файл не выбран. Используйте «Save Bindings As...».");
        return false;
    }
    QJsonArray arr;

    for (const PropertyBinding& binding : bindings) {
        QJsonObject obj;
        obj["source"] = binding.sourceName;
        obj["objectId"] = binding.objectId;
        obj["property"] = binding.propertyName;
        if (binding.readOnly)
            obj["readOnly"] = true;
        if (binding.scale != 1.0)
            obj["scale"] = binding.scale;
        if (!binding.states.isEmpty()) {
            QJsonArray states;
            for (int position : binding.states)
                states.append(position);
            obj["states"] = states;
        }
        arr.append(obj);
    }

    QSaveFile file(filePath);
    // A direct-write fallback could truncate the original on failure.
    file.setDirectWriteFallback(false);

    if (!file.open(QIODevice::WriteOnly)) {
        m_lastError = tr("Не удалось начать запись: %1").arg(file.errorString());
        return false;
    }

    const QByteArray data = QJsonDocument(arr).toJson(QJsonDocument::Indented);
    if (file.write(data) != data.size()) {
        m_lastError = tr("Файл записан не полностью: %1").arg(file.errorString());
        file.cancelWriting();
        return false;
    }
    if (!file.commit()) {
        m_lastError = tr("Не удалось заменить файл: %1").arg(file.errorString());
        return false;
    }
    return true;
}

bool BindingManager::saveToJson(const QString& filePath)
{
    if (!writeBindingsToFile(filePath, m_bindings))
        return false;

    m_currentFilePath = QFileInfo(filePath).absoluteFilePath();
    m_hasUnsavedChanges = false;
    emit stateChanged();
    return true;
}

bool BindingManager::createEmptyFile(const QString& filePath)
{
    // Do not discard the previous working set until the new file is committed.
    if (!writeBindingsToFile(filePath, {}))
        return failOpen(m_lastError);

    m_bindings.clear();
    m_currentFilePath = QFileInfo(filePath).absoluteFilePath();
    m_hasUnsavedChanges = false;
    emit stateChanged();
    return true;
}
QStringList BindingManager::validate(SimplifiedCabView* cabView, const ReadRanet::Snapshot& snapshot) const
{
    QStringList errors;

    if (!cabView) {
        errors << "Cab view is null";
        return errors;
    }

    for (const PropertyBinding& binding : m_bindings) {
        if (!snapshot.hasSource(binding.sourceName)) {
            errors << QString("Ranet source not found: %1").arg(binding.sourceName);
        }
        QObject* obj = cabView->objectById(binding.objectId);

        if (!obj) {
            errors << QString("Object not found: %1").arg(binding.objectId);
            continue;
        }

        QVariantMap customProps = obj->property("customProperties").toMap();

        if (!customProps.contains(binding.propertyName)) {
            errors << QString("Property not found: %1.%2")
            .arg(binding.objectId)
                .arg(binding.propertyName);
        }
    }

    return errors;
}
QVariantList BindingManager::bindingsForUi() const
{
    QVariantList result;

    for (const PropertyBinding& binding : m_bindings) {
        QVariantMap item;
        item["source"] = binding.sourceName;
        item["objectId"] = binding.objectId;
        item["property"] = binding.propertyName;

        result.append(item);
    }

    return result;
}
bool BindingManager::addOrUpdateBinding(const QString& sourceName,
                                        const QString& objectId,
                                        const QString& propertyName)
{
    if (sourceName.isEmpty() || objectId.isEmpty() || propertyName.isEmpty()) {
        qDebug() << "BindingManager: add failed, empty field";
        return false;
    }

    for (PropertyBinding& binding : m_bindings) {
        if (binding.objectId == objectId &&
            binding.propertyName == propertyName) {
            binding.sourceName = sourceName;
            m_hasUnsavedChanges = true;
            emit stateChanged();

            qDebug() << "BindingManager: updated binding:"
                     << sourceName << "->" << objectId + "." + propertyName;

            return true;
        }
    }

    PropertyBinding binding;
    binding.sourceName = sourceName;
    binding.objectId = objectId;
    binding.propertyName = propertyName;

    m_bindings.append(binding);
    m_hasUnsavedChanges = true;
    emit stateChanged();

    qDebug() << "BindingManager: added binding:"
             << sourceName << "->" << objectId + "." + propertyName;

    return true;
}

bool BindingManager::removeBinding(const QString& objectId,
                                   const QString& propertyName)
{
    for (int i = 0; i < m_bindings.size(); ++i) {
        const PropertyBinding& binding = m_bindings[i];

        if (binding.objectId == objectId &&
            binding.propertyName == propertyName) {
            qDebug() << "BindingManager: removed binding:"
                     << binding.sourceName << "->" << objectId + "." + propertyName;

            m_bindings.removeAt(i);
            m_hasUnsavedChanges = true;
            emit stateChanged();
            return true;
        }
    }

    qDebug() << "BindingManager: remove failed, binding not found:"
             << objectId << propertyName;

    return false;
}
bool BindingManager::save()
{
    return saveToJson(m_currentFilePath);
}
QString BindingManager::currentFilePath() const
{
    return m_currentFilePath;
}

bool BindingManager::hasUnsavedChanges() const
{
    return m_hasUnsavedChanges;
}

QString BindingManager::lastError() const
{
    return m_lastError;
}
