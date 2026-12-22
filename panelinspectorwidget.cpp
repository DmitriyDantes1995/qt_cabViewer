#include "panelinspectorwidget.h"
#include <QVBoxLayout>
#include <QButtonGroup>
#include <QSignalBlocker>
#include <QHeaderView>
#include <QLineEdit>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QTimer>
#include "interfaceappearance.h"

PanelInspectorWidget::PanelInspectorWidget(QWidget* parent)
    : QWidget(parent)
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(22, 16, 22, 18);
    auto* head = new QHBoxLayout;
    head->setSpacing(12);
    layout->addLayout(head);
    auto* title = new QLabel(tr("Инспектор"));
    title->setObjectName("heading");
    head->addWidget(title);
    m_summary = new QLabel;
    m_summary->setObjectName("muted");
    head->addWidget(m_summary);
    head->addStretch();
    m_search = new QLineEdit;
    m_search->setObjectName("inspectSearch");
    m_search->setPlaceholderText(tr("Прибор, сигнал, адрес или свойство   ·   Ctrl+F"));
    m_search->setAccessibleName(tr("Поиск по свойствам и привязкам"));
    m_search->setMinimumWidth(225);
    m_search->setClearButtonEnabled(true);
    head->addWidget(m_search);
    auto* filters = new QHBoxLayout;
    filters->setSpacing(8);
    layout->addLayout(filters);
    m_filters = new QButtonGroup(this);
    m_filters->setObjectName("inspectFilters");
    const QStringList names { tr("Все"), tr("С привязкой"), tr("Без привязки"), tr("Запись"), tr("Ошибки") };
    const char* styles[] = { "all", "linked", "missing", "write", "errors" };
    for (int i = 0; i < names.size(); ++i) {
        auto* button = new QPushButton(names[i]);
        button->setProperty("category", styles[i]);
        button->setProperty("caption", names[i]);
        button->setCheckable(true);
        button->setCursor(Qt::PointingHandCursor);
        m_filters->addButton(button, i);
        filters->addWidget(button);
    }
    m_filters->button(0)->setChecked(true);
    filters->addStretch();
    auto* help = new QLabel(tr("Сравните ячейку с прибором. Прочерк означает отсутствие данных. Двойной щелчок открывает привязку."));
    help->setObjectName("purpose");
    help->setWordWrap(true);
    layout->addWidget(help);
    m_empty = new QLabel;
    m_empty->setObjectName("emptyInspector");
    m_empty->setAlignment(Qt::AlignCenter);
    layout->addWidget(m_empty, 1);
    m_table = new QTableWidget(0, 7);
    m_table->setObjectName("signalTable");
    m_table->setHorizontalHeaderLabels({ tr("Компонент"), tr("Свойство"), tr("Сигнал РАНЕТ"), tr("Байт.бит"),
        tr("В ячейке"), tr("На панели"), tr("Доступ по привязке") });
    m_table->verticalHeader()->hide();
    m_table->verticalHeader()->setDefaultSectionSize(35);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setShowGrid(false);
    m_table->setAlternatingRowColors(true);
    m_table->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->setColumnWidth(0, 210);
    m_table->setColumnWidth(1, 184);
    m_table->setColumnWidth(2, 180);
    m_table->setColumnWidth(3, 85);
    m_table->setColumnWidth(4, 102);
    m_table->setColumnWidth(5, 120);
    layout->addWidget(m_table, 1);
    auto* actions = new QHBoxLayout;
    layout->addLayout(actions);
    m_selection = new QLabel;
    m_selection->setObjectName("inspectSelection");
    m_selection->setTextFormat(Qt::PlainText);
    m_selection->setMinimumWidth(140);
    m_selection->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    m_selection->setTextInteractionFlags(Qt::TextSelectableByMouse);
    actions->addWidget(m_selection, 1);
    m_panel = new QPushButton(tr("Показать на панели"));
    m_panel->setObjectName("inspectPanel");
    actions->addWidget(m_panel);
    m_edit = new QPushButton(tr("Открыть привязку  →"));
    m_edit->setObjectName("inspectEdit");
    actions->addWidget(m_edit);
    connect(m_filters, &QButtonGroup::idClicked, this, &PanelInspectorWidget::refreshRequested);
    connect(m_search, &QLineEdit::textChanged, this, &PanelInspectorWidget::refreshRequested);
    connect(m_search, &QLineEdit::returnPressed, m_edit, &QPushButton::click);
    connect(m_table, &QTableWidget::cellActivated, m_edit, &QPushButton::click);
    connect(m_table, &QTableWidget::currentCellChanged, this, &PanelInspectorWidget::updateSelection);
    for (auto* action : { m_edit, m_panel }) {
        connect(action, &QPushButton::clicked, this, [this, action] {
            const int row = m_table->currentRow();
            if (row < 0)
                return;
            const auto id = m_table->item(row, 0)->data(Qt::UserRole).toString();
            const auto key = m_table->item(row, 1)->data(Qt::UserRole).toString();
            if (action == m_edit)
                emit editRequested(id, key);
            else
                emit panelRequested(id, key);
        });
    }
    m_timer = new QTimer(this);
    m_timer->setInterval(300);
    connect(m_timer, &QTimer::timeout, this, &PanelInspectorWidget::refreshRequested);
}

void PanelInspectorWidget::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    m_timer->start();
}

void PanelInspectorWidget::hideEvent(QHideEvent* event)
{
    m_timer->stop();
    QWidget::hideEvent(event);
}

void PanelInspectorWidget::setRows(const QVariantList& rows)
{
    const QSignalBlocker block(m_table);
    const QString query = m_search->text().trimmed();
    const int current = m_table->currentRow();
    const QString selectedId = current < 0 ? QString() : m_table->item(current, 0)->data(Qt::UserRole).toString();
    const QString selectedKey = current < 0 ? QString() : m_table->item(current, 1)->data(Qt::UserRole).toString();
    const int mode = m_filters->checkedId();
    int n = 0, selected = -1;
    int counts[5] = {};
    if (m_colors.isEmpty())
        m_colors = CabinaUi::currentColors();
    for (const auto& item : rows) {
        const auto data = item.toMap();
        const QString id = data["objectId"].toString(), source = data["source"].toString();
        const bool error = data["error"].toBool();
        const bool include[] = { true, !source.isEmpty(), source.isEmpty(), data["write"].toBool(), error };
        for (int i = 0; i < 5; ++i)
            counts[i] += include[i];
        if (!include[mode])
            continue;
        const auto key = data["property"].toString();
        const QStringList cells { data["name"].toString(), data["propertyTitle"].toString(), source,
            data["address"].toString(), data["value"].toString(), data["panel"].toString(),
            data["status"].toString() };
        if (!query.isEmpty() && !(id + " " + key + " " + cells.mid(0, 4).join(" ")).contains(query, Qt::CaseInsensitive))
            continue;
        if (id == selectedId && key == selectedKey)
            selected = n;
        if (n == m_table->rowCount())
            m_table->insertRow(n);
        for (int col = 0; col < cells.size(); ++col) {
            auto* cell = m_table->item(n, col);
            if (!cell) {
                cell = new QTableWidgetItem;
                m_table->setItem(n, col, cell);
            }
            const auto text = cells[col].isEmpty() ? QStringLiteral("—") : cells[col];
            if (cell->text() != text)
                cell->setText(text);
            const auto help = col == 0 ? id : col == 1 ? key
                : col == 2 ? data["description"].toString() : cells[col];
            if (cell->toolTip() != help)
                cell->setToolTip(help);
            if (col < 2)
                cell->setData(Qt::UserRole, col == 0 ? id : key);
            if (!col)
                cell->setData(Qt::UserRole + 1, data["onPanel"]);
            if (col == cells.size() - 1) {
                const auto key = error ? "error" : source.isEmpty() || data["needsMap"].toBool() ? "muted"
                    : data["write"].toBool() ? "warning" : "success";
                const QColor color(m_colors.value(key).toString());
                if (cell->foreground().color() != color)
                    cell->setForeground(color);
            }
        }
        ++n;
    }
    m_table->setRowCount(n);
    for (int i = 0; i < 5; ++i) {
        auto* button = m_filters->button(i);
        const auto caption = tr("%1    %2").arg(button->property("caption").toString()).arg(counts[i]);
        if (button->text() != caption)
            button->setText(caption);
    }
    m_empty->setText(!query.isEmpty() ? tr("Совпадений нет. Измените запрос или фильтр.")
        : mode == 4 ? tr("Ошибок привязок не найдено") : tr("Нет свойств для этого фильтра"));
    m_empty->setVisible(!n);
    m_table->setVisible(n > 0);
    if (n && (selected < 0 || current != selected))
        m_table->selectRow(qMax(0, selected));
    m_summary->setText(tr("Показано %1 из %2").arg(n).arg(rows.size()));
    updateSelection();
}

void PanelInspectorWidget::selectProperty(const QString& id, const QString& key)
{
    for (int row = 0; row < m_table->rowCount(); ++row) {
        if (m_table->item(row, 0)->data(Qt::UserRole) == id && m_table->item(row, 1)->data(Qt::UserRole) == key) {
            m_table->selectRow(row);
            m_table->scrollToItem(m_table->item(row, 0));
            break;
        }
    }
}

void PanelInspectorWidget::updateSelection()
{
    const int row = m_table->currentRow();
    m_edit->setEnabled(row >= 0);
    m_panel->setEnabled(row >= 0 && m_table->item(row, 0)->data(Qt::UserRole + 1).toBool());
    if (row < 0) {
        m_selection->clear();
        return;
    }
    const auto id = m_table->item(row, 0)->toolTip() + "." + m_table->item(row, 1)->toolTip();
    const auto description = m_table->item(row, 2)->toolTip();
    const auto label = description.isEmpty() ? id : id + "  ·  " + description;
    m_selection->setToolTip(label);
    m_selection->setText(m_selection->fontMetrics().elidedText(label, Qt::ElideRight, m_selection->width()));
}
