#include "panelinspectorwidget.h"
#include "panelinspectormodel.h"
#include "selfcheckwidget.h"
#include <QStackedWidget>
#include "modeldatabridge.h"
#include <QSortFilterProxyModel>
#include <QVBoxLayout>
#include <QButtonGroup>
#include <QHeaderView>
#include <QLineEdit>
#include <QLabel>
#include <QPushButton>
#include <QTableView>
#include <QTimer>

PanelInspectorWidget::PanelInspectorWidget(ModelDataBridge* bridge, QWidget* parent, SelfCheckWidget* checks)
    : QWidget(parent)
    , m_model(new PanelInspectorModel(bridge, this))
    , m_checks(checks)
    , m_log(bridge->commandLog())
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(22, 16, 22, 18);
    root->setSpacing(10);
    auto* navigation = new QHBoxLayout;
    root->addLayout(navigation);
    auto* group = new QButtonGroup(this);
    const auto tab = [navigation, group](const QString& name, const char* id) {
        auto* b = new QPushButton(name);
        b->setObjectName(id);
        b->setCheckable(true);
        b->setProperty("diagnosticTab", true);
        b->setCursor(Qt::PointingHandCursor);
        navigation->addWidget(b);
        group->addButton(b);
        return b;
    };
    m_signals = tab(tr("Сигналы"), "inspectSignals");
    m_signals->setChecked(true);
    auto* audit = tab(tr("Аудит РАНЕТ"), "inspectAudit");
    audit->setToolTip(tr("Проверить адреса по карте RMP без временных ячеек SIM и тестовой записи"));
    if (m_checks)
        tab(tr("Самопроверка и отчёты"), "navSelfCheck");
    m_journal = tab(tr("Журнал команд"), "inspectCommands");
    navigation->addStretch();
    auto* pages = new QStackedWidget;
    root->addWidget(pages, 1);
    auto* inspector = new QWidget;
    pages->addWidget(inspector);
    auto* layout = new QVBoxLayout(inspector);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);
    auto* head = new QHBoxLayout;
    layout->addLayout(head);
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
    m_commandSearch = new QLineEdit;
    m_commandSearch->setObjectName("commandSearch");
    m_commandSearch->setPlaceholderText(tr("Прибор, адрес, сигнал или результат   ·   Ctrl+F"));
    m_commandSearch->setAccessibleName(tr("Поиск по журналу команд"));
    m_commandSearch->setClearButtonEnabled(true);
    m_commandSearch->setMinimumWidth(225);
    m_commandSearch->hide();
    navigation->addWidget(m_commandSearch);
    auto* filters = new QHBoxLayout;
    filters->setSpacing(8);
    layout->addLayout(filters);
    m_filters = new QButtonGroup(this);
    m_filters->setObjectName("inspectFilters");
    const QStringList names { tr("Все"), tr("С привязкой"), tr("Без привязки"), tr("Запись"), tr("Ошибки"), tr("Требуют внимания") };
    const char* styles[] = { "all", "linked", "missing", "write", "errors", "diagnostics" };
    for (int i = 0; i < names.size(); ++i) {
        auto* button = new QPushButton(names[i]);
        button->setProperty("category", styles[i]);
        button->setProperty("caption", names[i]);
        button->setCheckable(true);
        button->setCursor(Qt::PointingHandCursor);
        m_filters->addButton(button, i);
        if (i == PanelInspectorModel::Diagnostics) {
            button->setObjectName("inspectDiagnostics");
            button->setToolTip(tr("Ошибки, непроверенные адреса и свойства без привязки"));
            filters->insertWidget(1, button);
        } else {
            filters->addWidget(button);
        }
    }
    m_filters->button(0)->setChecked(true);
    filters->addStretch();
    m_help = new QLabel;
    m_help->setObjectName("purpose");
    m_help->setWordWrap(true);
    m_help->setTextFormat(Qt::PlainText);
    layout->addWidget(m_help);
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
    m_selection->setWordWrap(true);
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
    auto* journal = new QWidget;
    auto* page = new QVBoxLayout(journal);
    page->setContentsMargins(0, 0, 0, 0);
    page->setSpacing(8);
    setupJournal(page);
    pages->addWidget(journal);
    if (m_checks)
        pages->addWidget(m_checks);
    connect(group, &QButtonGroup::buttonToggled, this, [this, audit, inspector, journal, pages](QAbstractButton* tab, bool active) {
        if (!active)
            return;
        const bool signalsPage = tab == m_signals || tab == audit;
        if (m_checks && pages->currentWidget() == m_checks)
            m_checks->stop();
        m_timer->stop();
        m_commandSearch->setVisible(tab == m_journal);
        if (signalsPage) {
            m_model->setAudit(tab == audit);
            pages->setCurrentWidget(inspector);
            if (isVisible())
                m_timer->start();
        } else {
            pages->setCurrentWidget(tab == m_journal ? journal : m_checks);
        }
    });
    updateSummary();
}

QLineEdit* PanelInspectorWidget::searchField() const
{
    if (m_checks && !m_checks->isHidden())
        return m_checks->searchField();
    return m_journal->isChecked() ? m_commandSearch : m_search;
}

void PanelInspectorWidget::setupJournal(QVBoxLayout* page)
{
    auto* controls = new QHBoxLayout;
    page->addLayout(controls);
    auto* help = new QLabel(tr("Последние %1 команд всех окон. «Записано» означает изменение ячейки. "
                               "Отклик прибора проверяйте в режиме «Наблюдение».").arg(CommandLogModel::Capacity));
    help->setObjectName("purpose");
    help->setWordWrap(true);
    controls->addWidget(help, 1);
    auto* clear = new QPushButton(tr("Очистить журнал"));
    clear->setObjectName("clearCommands");
    controls->addWidget(clear);
    connect(clear, &QPushButton::clicked, m_log, &CommandLogModel::clear);

    auto* empty = new QLabel;
    empty->setObjectName("emptyJournal");
    empty->setAlignment(Qt::AlignCenter);
    empty->setWordWrap(true);
    page->addWidget(empty, 1);
    auto* table = new QTableView;
    table->setObjectName("commandTable");
    auto* proxy = new QSortFilterProxyModel(table);
    proxy->setSourceModel(m_log);
    proxy->setFilterRole(CommandLogModel::SearchRole);
    proxy->setFilterCaseSensitivity(Qt::CaseInsensitive);
    connect(m_commandSearch, &QLineEdit::textChanged, proxy, &QSortFilterProxyModel::setFilterFixedString);
    table->setModel(proxy);
    table->verticalHeader()->hide();
    table->verticalHeader()->setDefaultSectionSize(35);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setShowGrid(false);
    table->setAlternatingRowColors(true);
    auto* header = table->horizontalHeader();
    header->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    header->moveSection(CommandLogModel::Memory, CommandLogModel::Status);
    const int widths[] = {112, 184, 176, 82, 106, 100, 160, 86};
    for (int i = 0; i < CommandLogModel::ColumnCount; ++i)
        table->setColumnWidth(i, widths[i]);
    header->setStretchLastSection(true);
    page->addWidget(table, 1);
    auto* details = new QLabel;
    details->setObjectName("inspectSelection");
    details->setTextFormat(Qt::PlainText);
    details->setTextInteractionFlags(Qt::TextSelectableByMouse);
    details->setWordWrap(true);
    page->addWidget(details);
    const auto refresh = [this, table, proxy, clear, empty, details] {
        const auto count = proxy->sourceModel() ? proxy->sourceModel()->rowCount() : 0;
        const bool visible = proxy->rowCount() > 0;
        clear->setEnabled(count > 0);
        table->setVisible(visible);
        empty->setVisible(!visible);
        empty->setText(count ? tr("Совпадений нет. Измените запрос.")
            : tr("Команд пока нет. В режиме «Управление» нажмите на выделенный прибор.\n"
                 "Наблюдение и демонстрация не отправляют команды."));
        m_journal->setText(tr("Журнал команд   %1").arg(count));
        details->setText(table->currentIndex().data(Qt::ToolTipRole).toString().replace('\n', "   ·   "));
    };
    connect(proxy, &QAbstractItemModel::rowsInserted, this, refresh);
    connect(proxy, &QAbstractItemModel::rowsRemoved, this, refresh);
    connect(proxy, &QAbstractItemModel::modelReset, this, refresh);
    connect(proxy, &QAbstractItemModel::dataChanged, this, refresh);
    connect(table->selectionModel(), &QItemSelectionModel::currentRowChanged, this, refresh);
    refresh();
}

void PanelInspectorWidget::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    if (m_journal->isChecked() || (m_checks && !m_checks->isHidden()))
        return;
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
    m_log->setAppearance(colors);
}

void PanelInspectorWidget::updateSummary()
{
    const int n = m_model->rowCount();
    const auto query = m_search->text().trimmed();
    const int mode = m_filters->checkedId();
    const bool problems = mode == PanelInspectorModel::Diagnostics || mode == PanelInspectorModel::Errors;
    m_table->setColumnHidden(PanelInspectorModel::WireValue, problems);
    m_table->setColumnHidden(PanelInspectorModel::PanelValue, problems);
    for (int i = 0; i < PanelInspectorModel::FilterCount; ++i) {
        auto* button = m_filters->button(i);
        const auto caption = tr("%1    %2").arg(button->property("caption").toString()).arg(m_model->count(i));
        if (button->text() != caption)
            button->setText(caption);
    }
    m_empty->setText(!query.isEmpty() ? tr("Совпадений нет. Измените запрос или фильтр.")
        : mode == PanelInspectorModel::Diagnostics ? tr("Нет проблем со свойствами панели")
        : mode == PanelInspectorModel::Errors && m_model->uncheckedCount() ? tr("Для проверки сигналов выберите карту RMP в «Проекте».")
        : mode == PanelInspectorModel::Errors ? tr("Ошибок привязок не найдено") : tr("Нет свойств для этого фильтра"));
    const int pending = m_model->uncheckedCount();
    const int missing = m_model->count(PanelInspectorModel::Unlinked);
    const int errors = m_model->count(PanelInspectorModel::Errors);
    if (m_model->audit()) {
        m_help->setText(tr("По карте RMP · адресов %1   ·   запись %2   ·   запись только в тесте %3   ·   "
                           "без адреса %4   ·   без карты %5   ·   ошибок %6. Стенд не проверяется.")
            .arg(m_model->uniqueAddresses()).arg(m_model->count(PanelInspectorModel::Writable))
            .arg(m_model->testWriteCount()).arg(missing).arg(pending).arg(errors));
    } else {
        m_help->setText(tr("Ошибок %1   ·   Без карты RMP %2   ·   Без привязки %3     —     %4")
        .arg(errors).arg(pending).arg(missing)
        .arg(m_model->testCount() ? tr("Только для имитации · %1 ячеек. Введите SIM/ в поиске.").arg(m_model->testCount())
             : pending ? tr("Добавьте карту в «Проекте», чтобы проверить адреса.")
             : problems && errors ? tr("Выберите строку для пояснения. Двойной щелчок откроет привязку.")
             : problems || mode == PanelInspectorModel::Unlinked
                ? tr("Двойной щелчок откроет привязку. Для демонстрации сигнал не требуется.")
                : tr("Сравните ячейку с прибором. Прочерк означает отсутствие данных.")));
    }
    m_empty->setVisible(!n);
    m_table->setVisible(n > 0);
    if (n)
        selectRow(qMax(0, m_model->rowFor(m_restoreId, m_restoreKey)));
    m_summary->setText(tr("Показано %1 из %2").arg(n).arg(m_model->count(PanelInspectorModel::All)));
    updateSelection();
}

void PanelInspectorWidget::selectProperty(const QString& id, const QString& key)
{
    m_signals->setChecked(true);
    if (id.isEmpty() || key.isEmpty())
        return;
    int row = m_model->rowFor(id, key);
    if (row < 0 && !m_search->text().isEmpty()) {
        m_search->clear();
        row = m_model->rowFor(id, key);
    }
    if (row >= 0)
        selectRow(row);
}

void PanelInspectorWidget::showProblems()
{
    m_signals->setChecked(true);
    m_search->clear();
    const auto filter = m_model->count(PanelInspectorModel::Errors) ? PanelInspectorModel::Errors
        : m_model->count(PanelInspectorModel::Diagnostics) ? PanelInspectorModel::Diagnostics
        : PanelInspectorModel::All;
    m_filters->button(filter)->click();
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
    const auto advice = current.data(PanelInspectorModel::AdviceRole).toString();
    const auto identity = description.isEmpty() ? id : id + "  ·  " + description;
    const auto label = advice.isEmpty() ? identity : advice + "\n" + identity;
    m_selection->setToolTip(label);
    m_selection->setText(label);
}
