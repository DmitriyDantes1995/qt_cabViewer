#include "panelinspectormodel.h"
#include "modeldatabridge.h"
#include "interfaceappearance.h"
#include <QColor>

PanelInspectorModel::PanelInspectorModel(ModelDataBridge* bridge, QObject* parent)
    : QAbstractTableModel(parent)
    , m_bridge(bridge)
    , m_colors(CabinaUi::currentColors())
{
    const auto invalidate = [this](SimplifiedCabView* view) {
        if (!m_view || m_view == view)
            m_dirty = true;
    };
    connect(bridge, &ModelDataBridge::viewsChanged, this, invalidate);
    connect(bridge, &ModelDataBridge::bindingsChanged, this, invalidate);
}

int PanelInspectorModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : m_visible.size();
}

int PanelInspectorModel::columnCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : ColumnCount;
}

QVariant PanelInspectorModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (orientation != Qt::Horizontal || role != Qt::DisplayRole)
        return QAbstractTableModel::headerData(section, orientation, role);
    static const QStringList captions { tr("Компонент"), tr("Свойство"), tr("Сигнал РАНЕТ"), tr("Байт.бит"),
        tr("В ячейке"), tr("На панели"), tr("Доступ по привязке") };
    return captions.value(section);
}

QVariant PanelInspectorModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() >= rowCount() || index.column() >= ColumnCount)
        return {};
    const auto& row = m_rows.at(m_visible.at(index.row()));
    const auto col = index.column();
    const auto& text = row.cells[col];
    if (role == Qt::DisplayRole)
        return text.isEmpty() ? QStringLiteral("—") : text;
    if (role == Qt::ToolTipRole)
        return col == Component ? row.id : col == Property ? row.key : col == Signal ? row.description : text;
    if (role == IdentityRole && (col == Component || col == Property))
        return col == Component ? row.id : row.key;
    if (role == OnPanelRole)
        return row.onPanel;
    if (role == Qt::ForegroundRole && col == Access)
        return QColor(m_colors.value(row.tone).toString());
    return {};
}

void PanelInspectorModel::setAppearance(const QVariantMap& colors)
{
    if (m_colors == colors)
        return;
    m_colors = colors;
    if (rowCount())
        emit dataChanged(index(0, Access), index(rowCount() - 1, Access), { Qt::ForegroundRole });
}

void PanelInspectorModel::setView(SimplifiedCabView* view)
{
    if (m_view != view) {
        m_view = view;
        m_dirty = true;
    }
    refresh();
}

void PanelInspectorModel::setFilter(int category, const QString& query)
{
    const auto trimmed = query.trimmed();
    if (category == m_category && m_query == trimmed)
        return;
    m_category = category;
    m_query = trimmed;
    beginResetModel();
    filterRows();
    endResetModel();
}

int PanelInspectorModel::rowFor(const QString& id, const QString& key) const
{
    for (int i = 0; i < rowCount(); ++i) {
        const auto& row = m_rows.at(m_visible.at(i));
        if (row.id == id && row.key == key)
            return i;
    }
    return -1;
}

void PanelInspectorModel::refresh()
{
    if (!m_bridge)
        return;
    const auto& frame = m_bridge->latestSnapshot();
    // Only the live model excludes test-only commands from the writable filter.
    const auto live = [](const ReadRanet::Snapshot& snapshot) {
        return snapshot.hasData() && !snapshot.simulated();
    };
    const bool reset = m_dirty || !frame.sharesCatalog(m_frame) || live(frame) != live(m_frame);
    m_frame = frame;
    if (!reset) {
        updateValues(true);
        return;
    }
    beginResetModel();
    m_dirty = false;
    rebuild();
    filterRows();
    endResetModel();
}

void PanelInspectorModel::rebuild()
{
    m_rows.clear();
    m_counts.fill(0);
    auto* manager = m_bridge->bindingsForView(m_view);
    if (!manager)
        return;
    QSet<QPair<QString, QString>> assigned;
    const auto append = [&](const QString& id, const QString& key, const PropertyBinding& binding) {
        Row row;
        row.id = id;
        row.key = key;
        row.propertyName = key.toUtf8();
        row.onPanel = m_view->objectById(id) != nullptr;
        const auto* field = m_view->channels().field(id, key);
        const auto& source = binding.sourceName;
        const bool linked = !source.isEmpty();
        const bool needsMap = linked && !m_frame.sourceCount() && row.onPanel;
        const auto issue = !linked || needsMap ? QString() : manager->issue(binding, m_view, m_frame);
        const bool error = !issue.isEmpty();
        const bool writable = linked && !needsMap && !error
            && binding.canWrite(!m_frame.hasData() || m_frame.simulated());
        const auto meta = m_frame.sourceInfo(source);
        row.hasSource = !meta.isEmpty();
        row.description = meta.value("description").toString();
        row.cells[Component] = m_view->componentTitle(id);
        row.cells[Property] = field ? field->title : key;
        row.cells[Signal] = source;
        row.cells[Address] = meta.value("address").toString();
        row.cells[Access] = error ? issue
            : !linked         ? tr("Без привязки")
            : needsMap        ? tr("Нужна карта RMP")
            : binding.testWrite ? tr("Запись только в тесте")
            : binding.readOnly  ? tr("Чтение")
                                : tr("Чтение / запись");
        row.tone = error ? "error" : !linked || needsMap ? "muted" : writable ? "warning" : "success";
        row.searchText = QStringList { id, key, row.cells[Component], row.cells[Property], source,
            row.cells[Address] }.join(" ");
        row.matches = { true, linked, !linked, writable, error };
        for (int category = 0; category < FilterCount; ++category)
            m_counts[category] += row.matches[category];
        m_rows.append(std::move(row));
    };
    const auto bindings = manager->bindings();
    for (const auto& binding : bindings) {
        assigned.insert({ binding.objectId, binding.propertyName });
        append(binding.objectId, binding.propertyName, binding);
    }
    for (const auto& ch : m_view->channels().dynamic())
        if (!assigned.contains({ ch.id, ch.key }))
            append(ch.id, ch.key, {});
}

void PanelInspectorModel::filterRows()
{
    m_visible.clear();
    for (int i = 0; i < m_rows.size(); ++i) {
        const auto& row = m_rows.at(i);
        if (row.matches[m_category] && row.searchText.contains(m_query, Qt::CaseInsensitive))
            m_visible.append(i);
    }
    updateValues(false);
}

void PanelInspectorModel::updateValues(bool notify)
{
    if (!m_view)
        return;
    for (int i = 0; i < rowCount(); ++i) {
        auto& row = m_rows[m_visible.at(i)];
        const auto raw = row.hasSource ? m_frame.readValue(row.cells[Signal]) : QVariant();
        const auto* object = m_view->objectById(row.id);
        const auto actual = object ? object->property(row.propertyName.constData()) : QVariant();
        bool wireChanged = false, panelChanged = false;
        if (raw != row.raw) {
            row.raw = raw;
            const auto text = raw.toString();
            wireChanged = text != row.cells[WireValue];
            row.cells[WireValue] = text;
        }
        if (actual != row.actual) {
            row.actual = actual;
            const auto* ch = m_view->channels().find(row.id, row.key);
            const auto text = ch ? ch->label(actual) : actual.toString();
            panelChanged = text != row.cells[PanelValue];
            row.cells[PanelValue] = text;
        }
        if (notify && (wireChanged || panelChanged))
            emit dataChanged(index(i, wireChanged ? WireValue : PanelValue),
                index(i, panelChanged ? PanelValue : WireValue), { Qt::DisplayRole, Qt::ToolTipRole });
    }
}
