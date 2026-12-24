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
        if (m_wholeCabin || !m_view || m_view == view)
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
    if (!m_audit && orientation == Qt::Horizontal && role == Qt::ToolTipRole) {
        if (section == WireValue) return tr("Значение из ячейки модели. Прочерк означает отсутствие данных.");
        if (section == PanelValue) return tr("Текущее показание прибора в кабине");
    }
    if (orientation != Qt::Horizontal || role != Qt::DisplayRole)
        return QAbstractTableModel::headerData(section, orientation, role);
    if (section == Access && (m_category == Diagnostics || m_category == Errors))
        return tr("Причина");
    if (m_audit) {
        if (section == WireValue) return tr("Тип RMP");
        if (section == PanelValue) return tr("Коды / масштаб");
        if (section == Access) return tr("Доступ к RaNET");
    } else {
        if (section == Component) return tr("Прибор");
        if (section == Signal) return tr("Сигнал");
        if (section == WireValue) return tr("Значение");
    }
    const QStringList captions { tr("Компонент"), tr("Свойство"), tr("Сигнал RaNET"), tr("Байт.бит"),
        tr("В ячейке"), tr("На панели"), tr("Доступ по привязке"), tr("Панель") };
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
    if (role == ViewRole)
        return row.view ? row.viewName : QString();
    if (role == Qt::ToolTipRole && col == Panel && row.view)
        return row.view->scenePath();
    if (role == Qt::ToolTipRole)
        return col == Component ? row.id : col == Property ? row.key : col == Signal ? row.description : text;
    if (role == IdentityRole) {
        if (col == Component) return row.id;
        if (col == Property) return row.key;
        if (col == Signal) return row.cells[Signal];
    }
    if (role == AdviceRole)
        return row.valueIssue.isEmpty() ? row.advice : row.valueIssue + tr(" · Проверьте карту и коды положений.");
    if (role == OnPanelRole)
        return row.onPanel;
    if (role == ErrorRole)
        return row.matches[Errors];
    if (role == TypeRole)
        return row.type;
    if (role == ConversionRole)
        return row.conversion;
    if (role == Qt::BackgroundRole && ((col == WireValue && row.wireHighlight.isValid())
        || (col == PanelValue && row.panelHighlight.isValid()))) {
        QColor color(m_colors.value("success").toString());
        color.setAlpha(55);
        return color;
    }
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
        if (!m_wholeCabin)
            m_dirty = true;
    }
    refresh();
}

void PanelInspectorModel::setWholeCabin(bool enabled)
{
    if (m_wholeCabin == enabled)
        return;
    m_wholeCabin = enabled;
    m_dirty = true;
    refresh();
}

void PanelInspectorModel::setAudit(bool enabled)
{
    if (m_audit != enabled) {
        m_audit = enabled;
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

QList<PanelInspectorModel::Problem> PanelInspectorModel::problems() const
{
    // The overview covers the same rows as the counters, regardless of the table search.
    QList<Problem> result;
    for (const auto& row : m_rows) {
        if (!row.matches[Errors] || !row.view)
            continue;
        const auto prefix = m_wholeCabin ? row.cells[Panel] + "  ·  " : QString();
        result.append({row.viewName, row.id, row.key,
            prefix + row.cells[Component] + "  ·  " + row.cells[Property],
            row.valueIssue.isEmpty() ? row.cells[Access] : row.valueIssue, row.onPanel});
    }
    return result;
}

int PanelInspectorModel::rowFor(const QString& id, const QString& key, const QString& viewName) const
{
    for (int i = 0; i < rowCount(); ++i) {
        const auto& row = m_rows.at(m_visible.at(i));
        if (row.id == id && row.key == key
            && (viewName.isEmpty() ? row.view == m_view : row.viewName == viewName))
            return i;
    }
    return -1;
}

void PanelInspectorModel::retranslate()
{
    m_dirty = true;
    refresh();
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
    m_uniqueAddresses = m_testWrites = 0;
    struct PanelData {
        SimplifiedCabView* view;
        BindingManager* manager;
        QString name, file, title;
        QList<PropertyBinding> bindings;
    };
    QList<PanelData> panels;
    QHash<QString, QStringList> addresses;
    for (const auto& entry : m_bridge->cabViewsForUi()) {
        const auto info = entry.toMap();
        const auto name = info["name"].toString();
        auto* view = m_bridge->cabViewByName(name);
        // A cleared scene can still own bindings whose missing targets need repair.
        if (!view || (!m_wholeCabin && view != m_view))
            continue;
        auto* manager = m_bridge->bindingsForView(view);
        const auto bindings = m_audit ? manager->bindings() : manager->frameBindings(*view, m_frame);
        panels.append({view, manager, name, info["panelKey"].toString(), info["title"].toString(), bindings});
    }

    // Count each shared RaNET cell once across all the selected panels.
    if (m_audit) {
        for (const auto& panel : panels) {
            for (const auto& b : panel.bindings) {
                const auto info = m_frame.sourceInfo(b.sourceName);
                if (!info.value("rmpFileName").toString().isEmpty()) {
                    const auto prefix = m_wholeCabin ? panel.file + " / " : QString();
                    addresses[info.value("address").toString()] << prefix + b.objectId + "." + b.propertyName;
                }
            }
        }
        m_uniqueAddresses = addresses.size();
    }
    const auto append = [&](const PanelData& panel, const QString& id, const QString& key,
                            const PropertyBinding& binding) {
        auto* view = panel.view;
        Row row;
        row.view = view;
        row.viewName = panel.name;
        row.cells[Panel] = panel.title;
        row.id = id;
        row.key = key;
        row.propertyName = key.toUtf8();
        row.onPanel = view->objectById(id) != nullptr;
        const auto* field = view->channels().field(id, key);
        const auto& source = binding.sourceName;
        const bool linked = !source.isEmpty();
        const bool temporary = !m_audit && source.startsWith("SIM/")
            && panel.manager->lookup(id, key).sourceName.isEmpty();
        const auto targetError = linked && !m_frame.sourceCount()
            ? binding.targetIssue(view->channels()) : QString();
        const bool needsMap = linked && !m_frame.sourceCount() && targetError.isEmpty();
        m_unchecked += needsMap;
        const auto issue = !linked || !m_frame.sourceCount() ? targetError : panel.manager->issue(binding, view, m_frame);
        const bool error = !issue.isEmpty();
        const bool writable = linked && !needsMap && !error
            && binding.canWrite(!m_audit && (!m_frame.hasData() || m_frame.simulated()));
        const auto meta = m_frame.sourceInfo(source);
        row.hasSource = !meta.isEmpty();
        row.binding = binding;
        row.checkValue = linked && !needsMap && !error;
        row.description = meta.value("description").toString();
        row.cells[Component] = view->componentTitle(id);
        row.cells[Property] = field ? field->title : key;
        row.cells[Signal] = source;
        row.cells[Address] = meta.value("address").toString();
        row.cells[Access] = error ? issue
            : !linked         ? tr("Без привязки")
            : needsMap        ? tr("Нужна карта RMP")
            : temporary
                ? (binding.testWrite ? tr("SIM · запись") : tr("SIM · чтение"))
            : binding.testWrite ? (m_audit ? tr("Чтение · запись в тесте") : tr("Запись только в тесте"))
            : binding.readOnly  ? tr("Чтение")
                                : tr("Чтение / запись");
        row.tone = error ? "error" : !linked || needsMap ? "muted" : writable ? "warning" : "success";
        if (!linked)
            row.advice = tr("Работает в режиме имитации. Для обмена выберите сигнал в привязках.");
        else if (needsMap)
            row.advice = tr("Откройте «Проект» и выберите карту RMP для проверки адреса.");
        else if (error)
            row.advice = issue + (field ? tr(" · Проверьте сигнал и преобразование.")
                                        : tr(" · Удалите устаревшую привязку или восстановите компонент."));
        if (row.hasSource) {
            const auto type = meta.value("type").toString();
            row.type = type == "bit" ? tr("%1 бит").arg(meta.value("bitLength").toInt()) : type;
            QStringList codes;
            const auto& table = binding.rawCodes.isEmpty() ? binding.states : binding.rawCodes;
            for (int code : table)
                codes.append(QString::number(code));
            const auto mapping = !codes.isEmpty() ? codes.join(", ")
                : binding.scale == 1 ? tr("Напрямую") : tr("× %1").arg(binding.scale, 0, 'g', 8);
            row.conversion = mapping;
            if (!binding.states.isEmpty()) {
                const auto* channel = view->channels().find(id, key);
                QStringList positions;
                for (int code = 0; code < binding.states.size(); ++code) {
                    const auto value = binding.toComponent(code);
                    positions << tr("%1 → %2").arg(code).arg(channel ? channel->label(value) : value.toString());
                }
                row.conversion = positions.join("    ");
            } else if (!binding.rawCodes.isEmpty()) {
                row.conversion = tr("Коды АЦП — %1").arg(mapping);
            }
            if (m_audit) {
                row.cells[WireValue] = row.type;
                row.cells[PanelValue] = mapping;
            }
        }
        if (m_audit && row.hasSource) {
            const auto address = row.cells[Address];
            const auto shared = addresses.value(address);
            const auto model = meta.value("modelIndex").toInt();
            const auto detail = tr("%1 · %2 · %3 · %4")
                .arg(meta.value("rmpFileName").toString(),
                     model < 0 ? tr("индекс не указан") : tr("модель %1").arg(model),
                     row.type, row.conversion);
            if (!error) {
                row.advice = detail;
                m_testWrites += binding.testWrite;
                if (shared.size() > 1) {
                    row.cells[Access] += tr(" · общая ячейка");
                    row.advice += tr(" · Общая ячейка %1 — %2").arg(address, shared.join(", "));
                    row.tone = "warning";
                }
            }
        } else if (m_audit && !linked) {
            row.cells[Access] = tr("Нет адреса RaNET");
            row.advice = tr("Уточните сигнал у разработчика модели. Временная ячейка SIM не заменяет адрес RaNET.");
        }
        row.matches = { true, linked && !temporary, !linked, writable, error,
                        !linked || needsMap || error, temporary };
        for (int category = 0; category < FilterCount; ++category)
            m_counts[category] += row.matches[category];
        row.searchText = QStringList { panel.file, panel.title, id, key, row.cells[Component], row.cells[Property], source,
            row.cells[Address], row.cells[Access], row.description, row.advice }.join(" ");
        m_rows.append(std::move(row));
    };
    for (const auto& panel : panels) {
        QSet<QPair<QString, QString>> assigned;
        for (const auto& binding : panel.bindings) {
            assigned.insert({ binding.objectId, binding.propertyName });
            append(panel, binding.objectId, binding.propertyName, binding);
        }
        for (const auto& ch : panel.view->channels().dynamic())
            if (!assigned.contains({ ch.id, ch.key }))
                append(panel, ch.id, ch.key, {});
    }
}

// Check hidden rows too: a newly invalid sample must enter the Errors filter.
// Refresh the membership only when a value changes validity, not on every frame.
bool PanelInspectorModel::readSignals()
{
    if (m_audit)
        return false;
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
    if (m_audit)
        return;
    for (int i = 0; i < rowCount(); ++i) {
        auto& row = m_rows[m_visible.at(i)];
        if (!row.view)
            continue;
        const auto* object = row.view->objectById(row.id);
        const auto actual = object ? object->property(row.propertyName.constData()) : QVariant();
        const auto wireText = row.raw.toString();
        const bool wireChanged = wireText != row.cells[WireValue];
        if (wireChanged)
            row.cells[WireValue] = wireText;
        bool panelChanged = false;
        if (actual != row.actual) {
            row.actual = actual;
            const auto* ch = row.view->channels().find(row.id, row.key);
            const auto text = ch ? ch->label(actual) : actual.toString();
            panelChanged = text != row.cells[PanelValue];
            row.cells[PanelValue] = text;
        }
        // Expire the two highlights independently on the regular inspector refresh.
        const auto updateHighlight = [notify](QElapsedTimer& timer, bool changed) {
            if (!notify) {
                timer.invalidate();
                return false;
            }
            if (changed)
                timer.start();
            else if (timer.isValid() && timer.hasExpired(650))
                timer.invalidate();
            else
                return false;
            return true;
        };
        const bool wire = updateHighlight(row.wireHighlight, wireChanged);
        const bool panel = updateHighlight(row.panelHighlight, panelChanged);
        if (wire || panel)
            emit dataChanged(index(i, wire ? WireValue : PanelValue),
                index(i, panel ? PanelValue : WireValue), { Qt::DisplayRole, Qt::ToolTipRole, Qt::BackgroundRole });
    }
}
