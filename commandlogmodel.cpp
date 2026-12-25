#include "commandlogmodel.h"
#include <QColor>

int CommandLogModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : m_entries.size();
}

int CommandLogModel::columnCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : ColumnCount;
}

QVariant CommandLogModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (orientation != Qt::Horizontal || role != Qt::DisplayRole)
        return QAbstractTableModel::headerData(section, orientation, role);
    const QStringList captions { tr("Время"), tr("Прибор"), tr("Сигнал RaNET"), tr("Байт.бит"),
        tr("На панели"), tr("В ячейку"), tr("Результат"), tr("Память") };
    return captions.value(section);
}

QString CommandLogModel::statusText(const Entry& row) const
{
    switch (row.result) {
    case Result::Pending: return tr("В очереди");
    case Result::Written: return tr("Записано");
    case Result::Cancelled: return tr("Отменено · смена режима или отключение");
    case Result::TargetChanged: return tr("Отменено · карта или подключение изменились");
    case Result::Superseded: return tr("Заменено новым значением");
    case Result::Timeout: return tr("Отклонено · истекло время ожидания");
    case Result::Rejected:
        return row.reason.isEmpty() ? tr("Отклонено · запись недоступна") : tr("Отклонено · %1").arg(row.reason);
    }
    return {};
}

QVariant CommandLogModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() >= rowCount())
        return {};
    const auto& row = m_entries.at(index.row());
    const auto column = index.column();
    if (role == ResultRole)
        return int(row.result);
    if (role == SearchRole)
        return QStringList { row.title, row.property, row.scene, row.source, row.address,
                             statusText(row), row.memory }.join(' ');
    if (role == Qt::ForegroundRole && column == Status && !m_colors.isEmpty()) {
        const auto tone = row.result == Result::Written ? "success" : row.result == Result::Pending ? "warning"
            : row.result == Result::Rejected || row.result == Result::Timeout ? "error" : "muted";
        return QColor(m_colors.value(tone).toString());
    }
    if (role == Qt::ToolTipRole)
        return row.scene + " · " + row.property + "\n" + row.source + " · " + row.address + "\n" + statusText(row);
    if (role != Qt::DisplayRole)
        return {};
    switch (column) {
    case Time: return row.time.toString("HH:mm:ss.zzz");
    case Component: return row.title;
    case Signal: return row.source.isEmpty() ? tr("Без привязки") : row.source;
    case Address: return row.address.isEmpty() ? QStringLiteral("—") : row.address;
    case Requested: return row.requested.toString();
    case Wire: return row.wire.isValid() ? row.wire.toString() : QStringLiteral("—");
    case Status: return statusText(row);
    case Memory: return row.memory;
    }
    return {};
}

quint64 CommandLogModel::start(const QString& scene, const QString& component, const QString& property,
                               const QString& source, const ReadRanet::Snapshot& snapshot,
                               const QVariant& requested, const QVariant& wire)
{
    if (m_entries.size() == Capacity) {
        beginRemoveRows({}, Capacity - 1, Capacity - 1);
        m_entries.removeLast();
        endRemoveRows();
    }
    const auto signal = snapshot.sourceInfo(source);
    const auto address = signal.value("address").toString();
    const auto memory = !snapshot.hasData() ? tr("Нет связи") : snapshot.simulated() ? tr("Тест") : tr("RaNET");
    const auto id = ++m_serial;
    beginInsertRows({}, 0, 0);
    m_entries.prepend({id, QTime::currentTime(), scene, component, property, signal.value("name", source).toString(), address, memory,
                       requested, wire, Result::Pending, {}});
    endInsertRows();
    return id;
}

void CommandLogModel::finish(quint64 id, Result result, const QVariant& actual, const QString& reason)
{
    // Commands are contiguous and newest first. A late reply cannot resurrect a cleared row.
    const auto offset = m_serial - id;
    if (offset >= quint64(m_entries.size()))
        return;
    auto& entry = m_entries[int(offset)];
    if (entry.id != id || entry.result != Result::Pending)
        return;
    entry.result = result;
    entry.reason = reason;
    if (actual.isValid())
        entry.wire = actual;
    emit dataChanged(index(int(offset), 0), index(int(offset), ColumnCount - 1));
}

void CommandLogModel::retranslate()
{
    emit headerDataChanged(Qt::Horizontal, 0, ColumnCount - 1);
    if (rowCount())
        emit dataChanged(index(0, 0), index(rowCount() - 1, ColumnCount - 1));
}

void CommandLogModel::clear()
{
    beginResetModel();
    m_entries.clear();
    endResetModel();
}

void CommandLogModel::setAppearance(const QVariantMap& colors)
{
    if (m_colors == colors)
        return;
    m_colors = colors;
    if (rowCount())
        emit dataChanged(index(0, Status), index(rowCount() - 1, Status), { Qt::ForegroundRole });
}
