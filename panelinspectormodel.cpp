#include "panelinspectormodel.h"
#include "modeldatabridge.h"
#include "interfaceappearance.h"
#include <QColor>
#include <algorithm>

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
    if (section == Access && (m_category == Diagnostics || m_category == Errors))
        return tr("Причина");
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
    const auto& text = col == Access && !row.valueIssue.isEmpty() ? row.valueIssue : row.cells[col];
    if (role == Qt::DisplayRole)
        return text.isEmpty() ? QStringLiteral("—") : text;
    if (role == Qt::ToolTipRole)
        return col == Component ? row.id : col == Property ? row.key : col == Signal ? row.description : text;
    if (role == IdentityRole && (col == Component || col == Property))
        return col == Component ? row.id : row.key;
    if (role == AdviceRole)
        return row.valueIssue.isEmpty() ? row.advice : row.valueIssue + tr(" · Проверьте карту и коды положений.");
    if (role == OnPanelRole)
        return row.onPanel;
    if (role == Qt::ForegroundRole && col == Access)
        return QColor(m_colors.value(row.valueIssue.isEmpty() ? row.tone : "error").toString());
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
    if (!reset && !readSignals()) {
        updateValues(true);
        return;
    }
    beginResetModel();
    if (reset) {
        m_dirty = false;
        rebuild();
        readSignals();
    }
    filterRows();
    endResetModel();
}

void PanelInspectorModel::rebuild()
{
    m_rows.clear();
    m_counts.fill(0);
    m_unchecked = 0;
    m_testCount = 0;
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
        const bool needsMap = linked && !m_frame.sourceCount() && field;
        m_unchecked += needsMap;
        const auto issue = !linked || needsMap ? QString() : manager->issue(binding, m_view, m_frame);
        const bool error = !issue.isEmpty();
        const bool writable = linked && !needsMap && !error
            && binding.canWrite(!m_frame.hasData() || m_frame.simulated());
        const auto meta = m_frame.sourceInfo(source);
        row.hasSource = !meta.isEmpty();
        row.binding = binding;
        row.checkValue = linked && !needsMap && !error;
        row.description = meta.value("description").toString();
        row.cells[Component] = m_view->componentTitle(id);
        row.cells[Property] = field ? field->title : key;
        row.cells[Signal] = source;
        row.cells[Address] = meta.value("address").toString();
        row.cells[Access] = error ? issue
            : !linked         ? tr("Без привязки")
            : needsMap        ? tr("Нужна карта RMP")
            : source.startsWith("SIM/") && m_frame.modelPid()
                ? (binding.testWrite ? tr("SIM · запись") : tr("SIM · чтение"))
            : binding.testWrite ? tr("Запись только в тесте")
            : binding.readOnly  ? tr("Чтение")
                                : tr("Чтение / запись");
        row.tone = error ? "error" : !linked || needsMap ? "muted" : writable ? "warning" : "success";
        if (!linked)
            row.advice = tr("Работает в имитации. Для обмена выберите сигнал в привязках.");
        else if (needsMap)
            row.advice = tr("Откройте «Проект» и выберите карту RMP для проверки адреса.");
        else if (error)
            row.advice = issue + (field ? tr(" · Проверьте сигнал и преобразование.")
                                        : tr(" · Удалите устаревшую привязку или восстановите компонент."));
        row.matches = { true, linked, !linked, writable, error, !linked || needsMap || error };
        for (int category = 0; category < FilterCount; ++category)
            m_counts[category] += row.matches[category];
        row.searchText = QStringList { id, key, row.cells[Component], row.cells[Property], source,
            row.cells[Address], row.cells[Access], row.description }.join(" ");
        m_rows.append(std::move(row));
    };
    const auto bindings = manager->frameBindings(*m_view, m_frame);
    m_testCount = bindings.size() - manager->bindings().size();
    for (const auto& binding : bindings) {
        assigned.insert({ binding.objectId, binding.propertyName });
        append(binding.objectId, binding.propertyName, binding);
    }
    for (const auto& ch : m_view->channels().dynamic())
        if (!assigned.contains({ ch.id, ch.key }))
            append(ch.id, ch.key, {});
}

// Check hidden rows too: a newly invalid sample must enter the Errors filter.
// Refresh the membership only when a value changes validity, not on every frame.
bool PanelInspectorModel::readSignals()
{
    bool changed = false;
    for (auto& row : m_rows) {
        if (!row.hasSource)
            continue;
        const auto raw = m_frame.readValue(row.cells[Signal]);
        if (row.raw == raw && (raw.isValid() || (!m_frame.hasData() && row.valueIssue.isEmpty())))
            continue;
        row.raw = raw;
        if (!row.checkValue)
            continue;
        QString issue;
        if (m_frame.hasData()) {
            if (!raw.isValid())
                issue = tr("Адрес недоступен в текущем кадре");
            else if (!qIsFinite(raw.toDouble()))
                issue = tr("В ячейке не число");
            else if (!row.binding.toComponent(raw).isValid())
                issue = tr("Нет преобразования для кода %1").arg(raw.toString());
        }
        if (issue == row.valueIssue)
            continue;
        const int delta = int(!issue.isEmpty()) - int(!row.valueIssue.isEmpty());
        row.valueIssue = issue;
        for (const int filter : { Errors, Diagnostics }) {
            row.matches[filter] = !issue.isEmpty();
            m_counts[filter] += delta;
        }
        changed = true;
    }
    return changed;
}

void PanelInspectorModel::filterRows()
{
    m_visible.clear();
    for (int i = 0; i < m_rows.size(); ++i) {
        const auto& row = m_rows.at(i);
        if (row.matches[m_category] && (row.searchText.contains(m_query, Qt::CaseInsensitive)
                || row.valueIssue.contains(m_query, Qt::CaseInsensitive)))
            m_visible.append(i);
    }
    if (m_category == Diagnostics)
        std::stable_partition(m_visible.begin(), m_visible.end(), [this](int i) { return m_rows.at(i).matches[Errors]; });
    updateValues(false);
}

void PanelInspectorModel::updateValues(bool notify)
{
    if (!m_view)
        return;
    for (int i = 0; i < rowCount(); ++i) {
        auto& row = m_rows[m_visible.at(i)];
        const auto* object = m_view->objectById(row.id);
        const auto actual = object ? object->property(row.propertyName.constData()) : QVariant();
        const auto wireText = row.raw.toString();
        const bool wireChanged = wireText != row.cells[WireValue];
        if (wireChanged)
            row.cells[WireValue] = wireText;
        bool panelChanged = false;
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
