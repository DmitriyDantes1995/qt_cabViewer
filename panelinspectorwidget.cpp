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
#include <QResizeEvent>
#include <QStyle>
#include <QFileInfo>
#include <QScrollArea>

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
    // Detached panel inspectors open directly on the selected signal.
    if (m_checks)
        m_overview = tab(tr("Обзор"), "inspectOverview");
    m_signals = tab(tr("Сигналы"), "inspectSignals");
    auto* audit = tab(tr("Аудит РАНЕТ"), "inspectAudit");
    audit->setToolTip(tr("Проверить адреса по карте RMP без временных ячеек SIM и тестовой записи"));
    auto* checksTab = m_checks ? tab(tr("Самопроверка и отчёты"), "navSelfCheck") : nullptr;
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
    m_cabin = new QPushButton(tr("Вся кабина"));
    m_cabin->setObjectName("inspectCabin");
    m_cabin->setCheckable(true);
    m_cabin->setProperty("diagnosticTab", true);
    m_cabin->setCursor(Qt::PointingHandCursor);
    m_cabin->setToolTip(tr("Показать связи всех открытых панелей. Чтобы оставить одну, выберите её в списке сверху."));
    m_cabin->hide();
    head->addWidget(m_cabin);
    connect(m_cabin, &QPushButton::toggled, m_model, &PanelInspectorModel::setWholeCabin);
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
    const QStringList names { tr("Все"), tr("С привязкой"), tr("Без привязки"), tr("Запись"), tr("Ошибки"), tr("Требуют внимания"), tr("SIM") };
    const char* styles[] = { "all", "linked", "missing", "write", "errors", "diagnostics", "temporary" };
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
        } else if (i == PanelInspectorModel::Temporary) {
            button->setToolTip(tr("Временные каналы CabinaModel без постоянной привязки РАНЕТ"));
            filters->insertWidget(3, button);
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
    m_table->horizontalHeader()->moveSection(PanelInspectorModel::Panel, 0);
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
        m_restoreView = current.data(PanelInspectorModel::ViewRole).toString();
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
            const auto viewName = current.data(PanelInspectorModel::ViewRole).toString();
            if (viewName.isEmpty())
                return;
            if (action == m_edit)
                emit editRequested(id, key, viewName);
            else
                emit panelRequested(id, key, viewName);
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
    auto* overview = m_checks ? createOverview(checksTab) : nullptr;
    if (overview)
        pages->addWidget(overview);
    if (m_checks)
        pages->addWidget(m_checks);
    connect(group, &QButtonGroup::buttonToggled, this, [this, audit, inspector, journal, pages, overview](QAbstractButton* tab, bool active) {
        if (!active)
            return;
        const bool signalsPage = tab == m_signals || tab == audit || tab == m_overview;
        if (m_checks && pages->currentWidget() == m_checks)
            m_checks->stop();
        m_timer->stop();
        m_commandSearch->setVisible(tab == m_journal);
        if (signalsPage) {
            if (tab == m_overview && !m_cabin->isHidden())
                m_cabin->setChecked(true);
            if (tab == audit && m_filters->checkedId() == PanelInspectorModel::Temporary)
                m_filters->button(PanelInspectorModel::All)->click();
            m_model->setAudit(tab == audit);
            pages->setCurrentWidget(tab == m_overview ? overview : inspector);
            if (tab == m_overview)
                updateOverview();
            if (isVisible())
                m_timer->start();
        } else {
            pages->setCurrentWidget(tab == m_journal ? journal : m_checks);
        }
    });
    (m_overview ? m_overview : m_signals)->setChecked(true);
    updateSummary();
}

QWidget* PanelInspectorWidget::createOverview(QPushButton* checksTab)
{
    using Model = PanelInspectorModel;
    auto* scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setObjectName("diagnosticOverview");
    auto* canvas = new QWidget;
    auto* center = new QHBoxLayout(canvas);
    center->setContentsMargins(0, 10, 0, 10);
    auto* body = new QWidget;
    body->setMaximumWidth(1100);
    center->addWidget(body);
    auto* content = new QVBoxLayout(body);
    content->setContentsMargins(0, 0, 0, 0);
    content->setSpacing(16);
    scroll->setWidget(canvas);
    canvas->setAutoFillBackground(false);

    auto* status = new QFrame;
    status->setObjectName("overviewBanner");
    auto* row = new QHBoxLayout(status);
    row->setContentsMargins(22, 20, 22, 20);
    row->setSpacing(16);
    m_badge = new QLabel;
    m_badge->setObjectName("overviewBadge");
    m_badge->setFixedSize(48, 48);
    m_badge->setAlignment(Qt::AlignCenter);
    row->addWidget(m_badge);
    auto* description = new QVBoxLayout;
    row->addLayout(description, 1);
    m_status = new QLabel;
    m_status->setObjectName("overviewStatus");
    m_status->setWordWrap(true);
    description->addWidget(m_status);
    m_statusDetail = new QLabel;
    m_statusDetail->setObjectName("purpose");
    m_statusDetail->setTextFormat(Qt::PlainText);
    m_statusDetail->setWordWrap(true);
    description->addWidget(m_statusDetail);
    m_map = new QPushButton(tr("Выбрать RMP…"));
    m_map->setObjectName("overviewMap");
    m_map->setCursor(Qt::PointingHandCursor);
    connect(m_map, &QPushButton::clicked, this, &PanelInspectorWidget::mapRequested);
    row->addWidget(m_map);
    content->addWidget(status);

    auto* counts = new QHBoxLayout;
    counts->setSpacing(12);
    content->addLayout(counts);
    const auto metric = [this, counts](Model::Filter category, const QString& id, const QString& title) {
        auto* button = new QPushButton;
        button->setObjectName("overviewShow" + id);
        button->setProperty("metric", true);
        button->setCursor(Qt::PointingHandCursor);
        auto* layout = new QHBoxLayout(button);
        layout->setContentsMargins(20, 14, 18, 14);
        auto* text = new QVBoxLayout;
        text->setSpacing(2);
        auto* value = new QLabel;
        value->setObjectName("overview" + id);
        value->setProperty("count", true);
        text->addWidget(value);
        auto* caption = new QLabel(title);
        text->addWidget(caption);
        layout->addLayout(text, 1);
        auto* arrow = new QLabel("→");
        arrow->setObjectName("overviewArrow");
        layout->addWidget(arrow);
        for (auto* label : {value, caption, arrow})
            label->setAttribute(Qt::WA_TransparentForMouseEvents);
        counts->addWidget(button, 1);
        const auto refresh = [this, category, value, button, title] {
            const auto count = m_model->count(category);
            value->setNum(count);
            button->setAccessibleName(title + " " + QString::number(count));
            button->setVisible(category != Model::Temporary || count > 0);
        };
        refresh();
        connect(m_model, &QAbstractItemModel::modelReset, button, refresh);
        connect(button, &QPushButton::clicked, this, [this, category] {
            m_signals->setChecked(true);
            m_search->clear();
            m_filters->button(category)->click();
        });
    };
    metric(Model::All, "All", tr("Все свойства"));
    metric(Model::Linked, "Linked", tr("С привязкой"));
    metric(Model::Unlinked, "Unlinked", tr("Без привязки"));
    metric(Model::Temporary, "Temporary", tr("Временные SIM"));

    auto* check = new QFrame;
    check->setObjectName("projectCard");
    auto* actions = new QHBoxLayout(check);
    actions->setContentsMargins(22, 18, 22, 18);
    actions->setSpacing(12);
    auto* info = new QVBoxLayout;
    auto* heading = new QLabel(tr("Самопроверка кабины"));
    heading->setObjectName("cardTitle");
    info->addWidget(heading);
    m_checkScope = new QLabel;
    m_checkScope->setObjectName("purpose");
    m_checkScope->setWordWrap(true);
    m_checkScope->setTextFormat(Qt::PlainText);
    info->addWidget(m_checkScope);
    m_result = new QLabel;
    m_result->setObjectName("overviewResult");
    m_result->setTextFormat(Qt::PlainText);
    m_result->setWordWrap(true);
    info->addWidget(m_result);
    actions->addLayout(info, 1);
    m_report = new QPushButton;
    m_report->setObjectName("overviewReport");
    m_report->setCursor(Qt::PointingHandCursor);
    actions->addWidget(m_report);
    m_checkNow = new QPushButton(tr("Запустить самопроверку"));
    m_checkNow->setObjectName("overviewCheck");
    m_checkNow->setIcon(QIcon(":/icons/check.svg"));
    m_checkNow->setProperty("primary", true);
    m_checkNow->setCursor(Qt::PointingHandCursor);
    actions->addWidget(m_checkNow);
    connect(m_report, &QPushButton::clicked, this, [this, checksTab] {
        checksTab->setChecked(true);
        m_checks->showResults();
    });
    connect(m_checkNow, &QPushButton::clicked, this, [this, checksTab] {
        checksTab->setChecked(true);
        m_checks->start();
    });
    // The active panel can change without changing the cabin's list of signal errors.
    connect(m_checks, &SelfCheckWidget::contextChanged, this, &PanelInspectorWidget::updateOverviewStatus);
    content->addWidget(check);
    m_problems = new QVBoxLayout;
    m_problems->setSpacing(8);
    content->addLayout(m_problems);
    content->addStretch();
    return scroll;
}

void PanelInspectorWidget::setMapState(bool loading, bool available, const QString& error)
{
    m_map->setEnabled(!loading && available);
    if (m_loading == loading && m_mapError == error)
        return;
    m_loading = loading;
    m_mapError = error;
    updateOverview();
}

void PanelInspectorWidget::updateOverviewStatus()
{
    m_checkNow->setEnabled(m_checks->canStart());
    const auto& report = m_checks->report();
    m_checkScope->setText(report.rows.isEmpty() ? m_checks->scope() : report.coverage());
    m_checkNow->setText(report.rows.isEmpty() ? tr("Запустить самопроверку") : tr("Повторить проверку"));
    const int failed = report.failureCount();
    m_report->setText(failed ? tr("Показать ошибки") : tr("Открыть отчёт"));
    m_report->setVisible(!report.rows.isEmpty());
    m_result->setVisible(!report.rows.isEmpty());
    m_result->setText(report.summary());

    using Model = PanelInspectorModel;
    const int errors = m_model->count(Model::Errors);
    const int pending = m_model->uncheckedCount();
    const bool mapped = !pending && m_mapError.isEmpty();
    const auto state = [this](const QString& tone, const QString& symbol, const QString& title, const QString& detail) {
        m_badge->setText(symbol);
        m_status->setText(title);
        m_statusDetail->setText(detail);
        auto* banner = m_badge->parentWidget();
        if (banner->property("tone") != tone) {
            banner->setProperty("tone", tone);
            for (auto* widget : {banner, static_cast<QWidget*>(m_badge)}) {
                widget->style()->unpolish(widget);
                widget->style()->polish(widget);
            }
        }
    };
    m_map->setVisible(!mapped && !m_loading);
    if (m_loading)
        state("neutral", "…", tr("Проверяем карту RMP"), tr("Сверяем адреса сигналов с привязками."));
    else if (errors)
        state("error", "!", tr("Ошибок в сигналах и привязках — %1").arg(errors),
              !m_mapError.isEmpty() ? m_mapError : pending ? tr("Без карты RMP осталось непроверенных привязок — %1.").arg(pending)
                : tr("Выберите прибор в списке ниже, чтобы проверить его привязку."));
    else if (!m_mapError.isEmpty())
        state("error", "!", tr("Не удалось загрузить карту RMP"), m_mapError);
    else if (!report.error.isEmpty())
        state("error", "!", tr("Самопроверка прервана"), report.error);
    else if (failed)
        state("error", "!", tr("Самопроверка кабины · ошибок %1").arg(failed),
              tr("Нажмите «Показать ошибки», чтобы увидеть причину и перейти к прибору."));
    else if (pending)
        state("warning", "!", tr("Для проверки адресов нужна карта RMP"),
              tr("Непроверенных привязок — %1. Для имитации карта не нужна.").arg(pending));
    else if (!m_model->count(Model::All))
        state("neutral", "–", tr("Нет свойств для проверки"), tr("Откройте панель с приборами в разделе «Проект»."));
    else if (!m_model->count(Model::Linked))
        state("neutral", "i", tr("Привязок пока нет"), tr("Для имитации сигналы не нужны. Для обмена настройте привязки."));
    else
        state("ok", "✓", tr("Ошибок в привязках нет"),
              m_model->testCount() ? tr("Временные сигналы SIM доступны только в тестовой модели.")
              : m_model->count(Model::Unlinked) ? tr("Адреса сверены с картой RMP. Свойства без привязки доступны в имитации.")
              : tr("Все свойства связаны с сигналами. Адреса сверены с картой RMP."));
}

void PanelInspectorWidget::updateOverview()
{
    if (!m_overview || !m_overview->isChecked())
        return;
    updateOverviewStatus();
    while (auto* item = m_problems->takeAt(0)) {
        delete item->widget();
        delete item;
    }
    if (!m_model->count(PanelInspectorModel::Errors) || m_loading)
        return;
    auto* heading = new QLabel(tr("Что исправить"));
    heading->setObjectName("cardTitle");
    m_problems->addWidget(heading);
    heading->show();
    for (const auto& issue : m_model->problems()) {
        auto* card = new QFrame;
        card->setObjectName("surface");
        auto* row = new QHBoxLayout(card);
        row->setContentsMargins(18, 12, 16, 12);
        row->setSpacing(12);
        auto* info = new QVBoxLayout;
        auto* title = new QLabel(issue.title);
        title->setObjectName("fileHeading");
        title->setToolTip(issue.id + "." + issue.key);
        auto* reason = new QLabel(issue.reason);
        reason->setObjectName("overviewReason");
        for (auto* label : {title, reason}) {
            label->setWordWrap(true);
            label->setTextFormat(Qt::PlainText);
            label->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
            info->addWidget(label);
        }
        row->addLayout(info, 1);
        auto* show = new QPushButton(tr("Показать в кабине"));
        show->setObjectName("overviewPanel");
        show->setEnabled(issue.onPanel);
        auto* edit = new QPushButton(tr("Исправить привязку"));
        edit->setObjectName("overviewEdit");
        for (auto* action : {show, edit}) {
            row->addWidget(action);
            action->setCursor(Qt::PointingHandCursor);
        }
        connect(show, &QPushButton::clicked, this, [this, issue] {
            emit panelRequested(issue.id, issue.key, issue.viewName);
        });
        connect(edit, &QPushButton::clicked, this, [this, issue] {
            emit editRequested(issue.id, issue.key, issue.viewName);
        });
        m_problems->addWidget(card);
        card->show();
    }
}

QLineEdit* PanelInspectorWidget::searchField()
{
    if (m_overview && m_overview->isChecked())
        m_signals->setChecked(true);
    if (m_checks && !m_checks->isHidden())
        return m_checks->searchField();
    return m_journal->isChecked() ? m_commandSearch : m_search;
}

void PanelInspectorWidget::setupJournal(QVBoxLayout* page)
{
    auto* controls = new QHBoxLayout;
    page->addLayout(controls);
    auto* help = new QLabel(tr("Последние %1 команд всех окон. «Записано» означает изменение ячейки. "
                               "Отклик прибора проверяйте в режиме «Чтение».").arg(CommandLogModel::Capacity));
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
            : tr("Команд пока нет. В режиме «Запись» нажмите на выделенный прибор.\n"
                 "Чтение и имитация не отправляют команды."));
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

void PanelInspectorWidget::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    if (event->size().width() != event->oldSize().width())
        sizeSignalColumns();
}

void PanelInspectorWidget::sizeSignalColumns()
{
    using Model = PanelInspectorModel;
    // Allocate spare space only when the layout changes. The user can still
    // resize individual columns without incoming frames undoing the adjustment.
    static constexpr struct { int column, minimum, weight; } widths[] = {
        { Model::Panel, 118, 0 }, { Model::Component, 160, 2 }, { Model::Property, 132, 2 },
        { Model::Signal, 180, 2 }, { Model::Address, 96, 0 }, { Model::WireValue, 102, 1 },
        { Model::PanelValue, 120, 1 }, { Model::Access, 170, 2 }
    };
    int extra = width() - layout()->contentsMargins().left() - layout()->contentsMargins().right()
        - style()->pixelMetric(QStyle::PM_ScrollBarExtent) - 2 * m_table->frameWidth();
    int totalWeight = 0;
    for (const auto& col : widths) {
        if (m_table->isColumnHidden(col.column))
            continue;
        extra -= col.minimum;
        totalWeight += col.weight;
    }
    const int unit = qMax(0, extra) / totalWeight;
    for (const auto& col : widths)
        if (!m_table->isColumnHidden(col.column))
            m_table->setColumnWidth(col.column, col.minimum + col.weight * unit);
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

void PanelInspectorWidget::setView(SimplifiedCabView* view, bool multiple)
{
    if (multiple && m_cabin->isHidden())
        m_cabin->setChecked(true);
    if (!multiple)
        m_cabin->setChecked(false);
    m_cabin->setVisible(multiple);
    m_model->setView(view);
}

void PanelInspectorWidget::limitToPanel()
{
    if (!m_overview || !m_overview->isChecked())
        m_cabin->setChecked(false);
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
    const bool cabin = m_model->wholeCabin();
    const bool panelVisible = !m_table->isColumnHidden(PanelInspectorModel::Panel);
    if (panelVisible != cabin) {
        m_table->setColumnHidden(PanelInspectorModel::Panel, !cabin);
        m_search->setPlaceholderText(cabin ? tr("Панель, прибор, сигнал или адрес   ·   Ctrl+F")
                                          : tr("Прибор, сигнал, адрес или свойство   ·   Ctrl+F"));
    }
    const bool layoutChanged = panelVisible != cabin || m_table->isColumnHidden(PanelInspectorModel::WireValue) != problems;
    m_table->setColumnHidden(PanelInspectorModel::WireValue, problems);
    m_table->setColumnHidden(PanelInspectorModel::PanelValue, problems);
    if (layoutChanged)
        sizeSignalColumns();
    m_filters->button(PanelInspectorModel::Temporary)->setVisible(
        m_model->testCount() || mode == PanelInspectorModel::Temporary);
    for (int i = 0; i < PanelInspectorModel::FilterCount; ++i) {
        auto* button = m_filters->button(i);
        const auto title = i == PanelInspectorModel::Unlinked && m_model->testCount()
            ? tr("Без сигнала") : button->property("caption").toString();
        const auto caption = tr("%1    %2").arg(title).arg(m_model->count(i));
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
    } else if (m_model->testCount()) {
        m_help->setText(tr("Привязок %1   ·   Временных SIM %2   ·   Без сигнала %3. "
                           "В «Аудите РАНЕТ» видны только постоянные адреса.")
            .arg(m_model->count(PanelInspectorModel::Linked)).arg(m_model->testCount()).arg(missing));
    } else {
        m_help->setText(tr("Ошибок %1   ·   Без карты RMP %2   ·   Без привязки %3     —     %4")
        .arg(errors).arg(pending).arg(missing)
        .arg(pending ? tr("Добавьте карту в «Проекте», чтобы проверить адреса.")
             : problems && errors ? tr("Выберите строку для пояснения. Двойной щелчок откроет привязку.")
             : problems || mode == PanelInspectorModel::Unlinked
                ? tr("Двойной щелчок откроет привязку. Для имитации сигнал не требуется.")
                : tr("Сравните ячейку с прибором. Прочерк означает отсутствие данных.")));
    }
    m_empty->setVisible(!n);
    m_table->setVisible(n > 0);
    if (n)
        selectRow(qMax(0, m_model->rowFor(m_restoreId, m_restoreKey, m_restoreView)));
    m_summary->setText(tr("Показано %1 из %2").arg(n).arg(m_model->count(PanelInspectorModel::All)));
    updateSelection();
    updateOverview();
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

void PanelInspectorWidget::showOverview()
{
    m_overview->setChecked(true);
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
    const auto file = current.siblingAtColumn(PanelInspectorModel::Panel).data(Qt::ToolTipRole).toString();
    const auto prefix = m_model->wholeCabin() ? QFileInfo(file).fileName() + "  ·  " : QString();
    const auto identity = prefix + id + (description.isEmpty() ? QString() : "  ·  " + description);
    const auto label = advice.isEmpty() ? identity : advice + "\n" + identity;
    m_selection->setToolTip(label);
    m_selection->setText(label);
}
