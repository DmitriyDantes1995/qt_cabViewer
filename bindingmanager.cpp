#include "bindingmanager.h"
#include "scenefile.h"

#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QLockFile>
#include <QDebug>
#include <QSet>
#include <algorithm>

namespace {
bool acceptsCommands(const SimplifiedCabView& view, const QString& id, const QString& key)
{
    const auto* field = view.channels().field(id, key);
    return field && (field->access == "readwrite" || field->access == "write");
}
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
    QSet<QString> configured;
    for (const auto& binding : m_bindings)
        configured.insert(binding.objectId);
    for (const auto& ch : view.channels().dynamic()) {
        // Leave incomplete real instruments visible in the audit. Display
        // buttons can share a device with individually configured channels.
        const auto* item = view.objectById(ch.id);
        // The guard is a separate mechanical part with no electrical signal.
        const bool cover = item->property("my_type").toString() == "GuardedControl"
            && (ch.key == "cover" || ch.key == "guardOpen");
        if (configured.contains(ch.id) && !cover && !item->property("supportsWindowCapture").toBool())
            continue;
        // Never replace a saved link, even when it points at a missing signal.
        if (!lookup(ch.id, ch.key).sourceName.isEmpty())
            continue;
        if (std::any_of(ch.positions.cbegin(), ch.positions.cend(), [](const auto& pos) {
                bool ok = false;
                const double value = pos.value.toDouble(&ok);
                return !ok || !qIsFinite(value);
            }))
            continue;
        result.append({ch, view.scenePath(), acceptsCommands(view, ch.id, ch.key), {}});
    }
    return result;
}

// Keep the saved code table in project units. Only the active map's copy is
// used for conversion, so changing stands never rewrites the project.
PropertyBinding BindingManager::forMap(PropertyBinding b, const ReadRanet::Snapshot& frame)
{
    const auto encoding = frame.encoding(b.sourceName);
    if (encoding == ReadRanet::Encoding::ReversedTks && b.states.size() == 4)
        std::reverse(b.states.begin(), b.states.end());
    if (b.rawCodes.isEmpty() && b.scale == 1) {
        if (encoding == ReadRanet::Encoding::Lighting10)
            b.scale = 65535.0 / 10;
        else if (encoding == ReadRanet::Encoding::Lighting5)
            b.scale = 65535.0 / 5;
    }
    return b;
}

QList<PropertyBinding> BindingManager::mappedBindings(const ReadRanet::Snapshot& frame) const
{
    QList<PropertyBinding> result;
    result.reserve(m_bindings.size());
    for (const auto& saved : m_bindings)
        result.append(forMap(saved, frame));
    return result;
}

QList<PropertyBinding> BindingManager::frameBindings(const SimplifiedCabView& view,
                                                     const ReadRanet::Snapshot& frame) const
{
    auto links = mappedBindings(frame);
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
        return forMap(lookup(id, key), frame);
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
    // Opening a scene for inspection must not create files in the library.
    const bool ok = !QFile::exists(path) || readBindingsFromFile(path, bindings);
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

    const QByteArray data = file.readAll();
    if (file.error() != QFileDevice::NoError) {
        m_lastError = tr("Не удалось прочитать файл: %1").arg(file.errorString());
        return false;
    }
    return SceneFile::parseBindings(data, bindings, m_lastError);
}

bool BindingManager::writeBindingsToFile(const QString& filePath,
                                         const QList<PropertyBinding>& bindings)
{
    m_lastError.clear();
    if (filePath.isEmpty()) {
        m_lastError = tr("Файл не выбран. Используйте «Save Bindings As...».");
        return false;
    }
    QLockFile lock(filePath + ".lock");
    if (!lock.tryLock(0)) {
        m_lastError = tr("Не удалось получить доступ к файлу привязок.");
        return false;
    }
    QSaveFile file(filePath);
    // A direct-write fallback could truncate the original on failure.
    file.setDirectWriteFallback(false);

    if (!file.open(QIODevice::WriteOnly)) {
        m_lastError = tr("Не удалось начать запись: %1").arg(file.errorString());
        return false;
    }

    const QByteArray data = SceneFile::encodeBindings(bindings);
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

PropertyBinding BindingManager::bindingForSource(const SimplifiedCabView& view, const ReadRanet::Snapshot& snapshot,
                                                const QString& id, const QString& property, const QString& source) const
{
    // The cabin mode never changes the permissions stored in a project.
    const auto saved = lookup(id, property);
    PropertyBinding b;
    b.objectId = id;
    b.propertyName = property;
    b.sourceName = source;
    if (!saved.sourceName.isEmpty()) {
        b.readOnly = saved.readOnly;
        b.testWrite = saved.testWrite;
    } else {
        const auto type = snapshot.sourceInfo(source).value("type").toString();
        const bool command = acceptsCommands(view, id, property) && snapshot.addressIssue(source, true).isEmpty();
        b.readOnly = !command || (type != "bit" && type != "float");
        b.testWrite = command && type == "uint16";
    }
    return b;
}

QString BindingManager::issue(
    const PropertyBinding& b, SimplifiedCabView* view, const ReadRanet::Snapshot& snapshot) const
{
    if (!view)
        return tr("Компонент не найден");
    const auto targetError = b.targetIssue(view->channels());
    if (!targetError.isEmpty())
        return targetError;
    if (snapshot.ambiguous(b.sourceName))
        return tr("У сигнала %1 несколько адресов. Выберите адрес в привязках.").arg(b.sourceName);
    const auto addressError = snapshot.addressIssue(b.sourceName, b.canWrite(true));
    if (!addressError.isEmpty())
        return addressError;
    const auto info = snapshot.sourceInfo(b.sourceName);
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
    if (b.testWrite && !b.readOnly)
        return tr("Тестовая запись требует запрета записи в реальную память.");
    if (b.canWrite(true)) {
        if (type == "uint16") {
            // SceneChannels enumerates short numeric ranges for the demo too.
            // A scaled numeric step still maps linearly if it spans at least one ADC code.
            if (b.rawCodes.isEmpty()
                && (!ch || (!ch->positions.isEmpty() && (b.scale == 1 || ch->step < b.scale)) || ch->minimum < 0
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
