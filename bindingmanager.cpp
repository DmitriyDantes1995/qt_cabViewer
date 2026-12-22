#include "bindingmanager.h"
#include "scenefile.h"

#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QDebug>

QVariant PropertyBinding::toComponent(const QVariant& raw) const
{
    if (!raw.isValid() || !qIsFinite(raw.toDouble()))
        return {};
    if (!rawCodes.isEmpty()) {
        bool ok = false;
        const int code = raw.toInt(&ok);
        if (!ok || code < 0 || code > 65535 || raw.toDouble() != code)
            return {};
        int nearest = 0;
        for (int i = 1; i < rawCodes.size(); ++i)
            if (qAbs(rawCodes[i] - code) < qAbs(rawCodes[nearest] - code))
                nearest = i;
        return nearest;
    }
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

QVariant PropertyBinding::toSource(const QVariant& value, bool isolated) const
{
    if (!canWrite(isolated) || !value.isValid())
        return {};
    if (!rawCodes.isEmpty()) {
        bool ok = false;
        const int position = value.toInt(&ok);
        if (!ok || position < 0 || position >= rawCodes.size() || value.toDouble() != position)
            return {};
        return rawCodes[position];
    }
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

QList<ReadRanet::TestChannel> BindingManager::testChannels(const SimplifiedCabView& view) const
{
    QList<ReadRanet::TestChannel> result;
    for (const auto& ch : view.channels().dynamic()) {
        // Only display controls and the three unresolved captions belong to this
        // profile. A deleted gauge/lever binding must remain visible as missing.
        const auto* item = view.objectById(ch.id);
        const auto text = item->property("m_text").toString();
        const bool lamp = item->property("my_type").toString() == "FaultAnnunciator" && ch.key == "m_value"
            && (text == "MANUAL PROTEST" || text == "RESERVE" || text == "VOR/ILS");
        if (!lamp && !item->property("supportsWindowCapture").toBool())
            continue;
        // Never replace a saved link, even when it points at a missing signal.
        if (!lookup(ch.id, ch.key).sourceName.isEmpty())
            continue;
        if (!ch.positions.isEmpty() && (ch.positions.size() != 2
            || ch.positions.first().value.toDouble() != 0 || ch.positions.last().value.toDouble() != 1))
            continue;
        const auto access = view.channels().field(ch.id, ch.key)->access;
        result.append({ch, view.scenePath(), access == "readwrite" || access == "write"});
    }
    return result;
}

QList<PropertyBinding> BindingManager::frameBindings(const SimplifiedCabView& view,
                                                     const ReadRanet::Snapshot& frame) const
{
    auto links = m_bindings;
    for (const auto& test : frame.testChannels()) {
        const auto& d = test.domain;
        if (test.scene != view.scenePath() || !lookup(d.id, d.key).sourceName.isEmpty()
            || !view.channels().find(d.id, d.key))
            continue;
        PropertyBinding link;
        link.objectId = d.id;
        link.propertyName = d.key;
        link.sourceName = test.name();
        link.readOnly = true;
        link.testWrite = test.writable;
        links.append(link);
    }
    return links;
}

PropertyBinding BindingManager::frameBinding(const SimplifiedCabView& view, const ReadRanet::Snapshot& frame,
                                              const QString& id, const QString& key) const
{
    if (!frame.modelPid())
        return lookup(id, key);
    for (const auto& binding : frameBindings(view, frame))
        if (binding.objectId == id && binding.propertyName == key)
            return binding;
    return {};
}

void BindingManager::swapDocument(BindingManager& other)
{
    m_bindings.swap(other.m_bindings);
    m_currentFilePath.swap(other.m_currentFilePath);
    m_lastError.swap(other.m_lastError);
    std::swap(m_hasUnsavedChanges, other.m_hasUnsavedChanges);
    emit stateChanged();
    emit other.stateChanged();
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
    const QString path = SceneFile::bindingsPath(QFileInfo(scenePath));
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

    QSet<QPair<QString, QString>> destinations;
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

        const auto key = qMakePair(binding.objectId, binding.propertyName);
        if (destinations.contains(key)) {
            m_lastError = tr("Повторная привязка %1.%2 в записи %3. Оставьте один сигнал для свойства.")
                .arg(binding.objectId, binding.propertyName).arg(bindings.size() + 1);
            return false;
        }
        destinations.insert(key);

        if ((obj.contains("readOnly") && !obj["readOnly"].isBool())
            || (obj.contains("testWrite")
                && (!obj["testWrite"].isBool() || (obj["testWrite"].toBool() && !obj["readOnly"].toBool())))
            || (obj.contains("rawCodes")
                && (obj["rawCodes"].toArray().size() < 2 || obj.contains("scale") || obj.contains("states")))
            || (obj.contains("scale") && !(obj["scale"].toDouble() > 0))
            || (obj.contains("states") && (obj["states"].toArray().isEmpty() || obj.contains("scale")))) {
            m_lastError = tr("Invalid binding options for %1").arg(binding.sourceName);
            return false;
        }
        binding.readOnly = obj["readOnly"].toBool();
        binding.testWrite = obj["testWrite"].toBool();
        for (const auto& raw : obj["rawCodes"].toArray()) {
            const int code = raw.toInt(-1);
            if (code < 0 || code > 65535 || binding.rawCodes.contains(code)) {
                m_lastError = tr("Некорректные коды регулятора %1").arg(binding.sourceName);
                return false;
            }
            binding.rawCodes.append(code);
        }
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
        if (binding.testWrite)
            obj["testWrite"] = true;
        if (!binding.rawCodes.isEmpty()) {
            QJsonArray codes;
            for (int code : binding.rawCodes)
                codes.append(code);
            obj["rawCodes"] = codes;
        }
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

    for (const auto& b : m_bindings) {
        const auto error = issue(b, cabView, snapshot);
        if (!error.isEmpty())
            errors << b.objectId + "." + b.propertyName + " · " + error;
    }
    return errors;
}

PropertyBinding BindingManager::lookup(const QString& id, const QString& prop) const
{
    for (const auto& b : m_bindings)
        if (b.objectId == id && b.propertyName == prop)
            return b;
    return {};
}

QString BindingManager::issue(
    const PropertyBinding& b, SimplifiedCabView* view, const ReadRanet::Snapshot& snapshot) const
{
    auto* obj = view ? view->objectById(b.objectId) : nullptr;
    if (!obj)
        return tr("Компонент не найден");
    const auto* meta = view->channels().field(b.objectId, b.propertyName);
    if (!meta)
        return tr("Недоступное свойство");
    if (snapshot.ambiguous(b.sourceName))
        return tr("У сигнала %1 несколько адресов. Выберите адрес в привязках.").arg(b.sourceName);
    const auto info = snapshot.sourceInfo(b.sourceName);
    if (info.isEmpty())
        return tr("Не найден сигнал %1").arg(b.sourceName);
    const auto addressError = snapshot.addressIssue(b.sourceName, b.canWrite(true));
    if (!addressError.isEmpty())
        return addressError;
    const auto type = info.value("type").toString();
    const auto bits = info.value("bitLength").toInt();
    if (!(b.scale > 0) || !qIsFinite(b.scale) || (!b.states.isEmpty() && b.scale != 1))
        return tr("Проверьте множитель и таблицу положений");
    if (type == "bit" && (bits < 1 || bits > 32 || (bits < 31 && b.states.size() > (1 << bits))))
        return tr("Недостаточно битов для кодов положений");
    const auto* ch = view->channels().find(b.objectId, b.propertyName);
    if (!b.rawCodes.isEmpty()) {
        if (type != "uint16" || b.scale != 1 || !b.states.isEmpty() || !ch
            || ch->positions.size() != b.rawCodes.size() || b.rawCodes.size() < 2)
            return tr("Укажите один код uint16 на каждое положение без множителя.");
        for (int i = 0; i < b.rawCodes.size(); ++i) {
            const int code = b.rawCodes.at(i);
            if (code < 0 || code > 65535 || b.rawCodes.indexOf(code) != i
                || ch->positions.at(i).value.toInt() != i)
                return tr("Проверьте соответствие положений и кодов 0…65535.");
        }
    }
    if (ch && !ch->positions.isEmpty()) {
        for (int position : b.states) {
            bool found = false;
            for (const auto& p : ch->positions)
                if (p.value.toInt() == position)
                    found = true;
            if (!found)
                return tr("Нет положения %1").arg(position);
        }
    }
    if (b.testWrite && !b.readOnly)
        return tr("Тестовая запись требует запрета записи в реальную память.");
    if (b.canWrite(true)) {
        const auto access = meta->access;
        if (!access.isEmpty() && access != "write" && access != "readwrite")
            return tr("Компонент допускает только чтение");
        if (type == "uint16" && b.testWrite && b.readOnly) {
            if (b.rawCodes.isEmpty()
                && (!ch || !ch->positions.isEmpty() || ch->minimum < 0
                    || ch->maximum / b.scale > 65535.000001))
                return tr("Для регулятора нужны коды положений или действительный масштаб 0…65535.");
        } else if (type != "float" && type != "bit")
            return tr("Запись этого типа не поддерживается");
        if (type == "bit" && (b.scale != 1 || (bits > 1 && b.states.isEmpty())))
            return tr("Для записи необходима таблица кодов");
        if (type == "bit" && ch && !ch->positions.isEmpty()
            && ch->positions.size() != (b.states.isEmpty() ? 2 : b.states.size()))
            return tr("Задайте все положения переключателя");
        for (const auto& other : m_bindings)
            if (other.canWrite(true) && snapshot.overlap(b.sourceName, other.sourceName)
                && (other.objectId != b.objectId || other.propertyName != b.propertyName))
                return tr("В ячейку уже пишет %1").arg(other.objectId);
    }
    return {};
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
    auto binding = lookup(objectId, propertyName);
    binding.objectId = objectId;
    binding.propertyName = propertyName;
    binding.sourceName = sourceName;
    return addOrUpdateBinding(binding);
}

bool BindingManager::addOrUpdateBinding(const PropertyBinding& binding)
{
    if (binding.sourceName.isEmpty() || binding.objectId.isEmpty() || binding.propertyName.isEmpty())
        return false;
    for (auto& b : m_bindings) {
        if (b.objectId == binding.objectId && b.propertyName == binding.propertyName) {
            b = binding;
            m_hasUnsavedChanges = true;
            emit stateChanged();
            return true;
        }
    }
    m_bindings.append(binding);
    m_hasUnsavedChanges = true;
    emit stateChanged();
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
