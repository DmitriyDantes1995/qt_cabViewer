#include "panelinspectorwidget.h"
#include "panelinspectormodel.h"
#include <QVBoxLayout>
#include <QButtonGroup>
#include <QHeaderView>
#include <QLineEdit>
#include <QLabel>
#include <QPushButton>
#include <QTableView>
#include <QTimer>

PanelInspectorWidget::PanelInspectorWidget(ModelDataBridge* bridge, QWidget* parent)
    : QWidget(parent)
    , m_model(new PanelInspectorModel(bridge, this))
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
    m_table = new QTableView;
    m_table->setObjectName("signalTable");
    m_table->setModel(m_model);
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
    const auto applyFilter = [this] {
        m_model->setFilter(m_filters->checkedId(), m_search->text());
    };
    connect(m_filters, &QButtonGroup::idClicked, this, applyFilter);
    connect(m_search, &QLineEdit::textChanged, this, applyFilter);
    connect(m_search, &QLineEdit::returnPressed, m_edit, &QPushButton::click);
    connect(m_table, &QTableView::activated, m_edit, &QPushButton::click);
    connect(m_table->selectionModel(), &QItemSelectionModel::currentRowChanged,
        this, &PanelInspectorWidget::updateSelection);
    connect(m_model, &QAbstractItemModel::modelAboutToBeReset, this, [this] {
        const auto current = m_table->currentIndex();
        m_restoreId = current.siblingAtColumn(PanelInspectorModel::Component).data(Qt::UserRole).toString();
        m_restoreKey = current.siblingAtColumn(PanelInspectorModel::Property).data(Qt::UserRole).toString();
    });
    connect(m_model, &QAbstractItemModel::modelReset, this, &PanelInspectorWidget::updateSummary);
    for (auto* action : { m_edit, m_panel }) {
        connect(action, &QPushButton::clicked, this, [this, action] {
            const auto current = m_table->currentIndex();
            if (!current.isValid())
                return;
            const auto id = current.siblingAtColumn(PanelInspectorModel::Component).data(Qt::UserRole).toString();
            const auto key = current.siblingAtColumn(PanelInspectorModel::Property).data(Qt::UserRole).toString();
            if (action == m_edit)
                emit editRequested(id, key);
            else
                emit panelRequested(id, key);
        });
    }
    m_timer = new QTimer(this);
    m_timer->setInterval(300);
    connect(m_timer, &QTimer::timeout, m_model, &PanelInspectorModel::refresh);
    updateSummary();
}

void PanelInspectorWidget::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    m_model->refresh();
    m_timer->start();
}

void PanelInspectorWidget::hideEvent(QHideEvent* event)
{
    m_timer->stop();
    QWidget::hideEvent(event);
}

void PanelInspectorWidget::setView(SimplifiedCabView* view)
{
    m_model->setView(view);
}

void PanelInspectorWidget::setAppearance(const QVariantMap& colors)
{
    m_model->setAppearance(colors);
}

void PanelInspectorWidget::updateSummary()
{
    const int n = m_model->rowCount();
    const auto query = m_search->text().trimmed();
    const int mode = m_filters->checkedId();
    for (int i = 0; i < PanelInspectorModel::FilterCount; ++i) {
        auto* button = m_filters->button(i);
        const auto caption = tr("%1    %2").arg(button->property("caption").toString()).arg(m_model->count(i));
        if (button->text() != caption)
            button->setText(caption);
    }
    m_empty->setText(!query.isEmpty() ? tr("Совпадений нет. Измените запрос или фильтр.")
        : mode == PanelInspectorModel::Errors ? tr("Ошибок привязок не найдено") : tr("Нет свойств для этого фильтра"));
    m_empty->setVisible(!n);
    m_table->setVisible(n > 0);
    if (n)
        selectRow(qMax(0, m_model->rowFor(m_restoreId, m_restoreKey)));
    m_summary->setText(tr("Показано %1 из %2").arg(n).arg(m_model->count(PanelInspectorModel::All)));
    updateSelection();
}

void PanelInspectorWidget::selectProperty(const QString& id, const QString& key)
{
    const int row = m_model->rowFor(id, key);
    if (row >= 0)
        selectRow(row);
}

void PanelInspectorWidget::selectRow(int row)
{
    m_table->selectRow(row);
    // Resetting the model restores selection before the view adjusts its scroll range.
    m_table->scrollTo(m_table->currentIndex());
}

void PanelInspectorWidget::updateSelection()
{
    const auto current = m_table->currentIndex();
    m_edit->setEnabled(current.isValid());
    m_panel->setEnabled(current.data(PanelInspectorModel::OnPanelRole).toBool());
    if (!current.isValid()) {
        m_selection->clear();
        m_selection->setToolTip({});
        return;
    }
    const auto id = current.siblingAtColumn(PanelInspectorModel::Component).data(Qt::UserRole).toString()
        + "." + current.siblingAtColumn(PanelInspectorModel::Property).data(Qt::UserRole).toString();
    const auto description = current.siblingAtColumn(PanelInspectorModel::Signal).data(Qt::ToolTipRole).toString();
    const auto label = description.isEmpty() ? id : id + "  ·  " + description;
    m_selection->setToolTip(label);
    m_selection->setText(m_selection->fontMetrics().elidedText(label, Qt::ElideRight, m_selection->width()));
}
