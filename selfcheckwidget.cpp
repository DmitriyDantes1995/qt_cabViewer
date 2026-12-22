#include "selfcheckwidget.h"
#include <QButtonGroup>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QTableWidget>
#include <QTimer>
#include <algorithm>

namespace {
enum Filter { All, Scenarios, Errors, Incomplete };
}

SelfCheckWidget::SelfCheckWidget(ModelDataBridge* bridge)
    : m_bridge(bridge)
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(22, 16, 22, 18);
    layout->setSpacing(12);
    auto* head = new QHBoxLayout;
    auto* title = new QLabel(tr("Самопроверка"));
    title->setObjectName("heading");
    head->addWidget(title);
    auto* note = new QLabel(tr("Копия сцены  ·  отдельная тестовая память  ·  без стенда"));
    note->setObjectName("muted");
    head->addWidget(note);
    head->addStretch();
    m_start = new QPushButton;
    m_start->setObjectName("runSelfCheck");
    m_start->setProperty("primary", true);
    head->addWidget(m_start);
    layout->addLayout(head);

    auto* card = new QFrame;
    card->setObjectName("surface");
    auto* info = new QVBoxLayout(card);
    info->setContentsMargins(16, 12, 16, 12);
    m_summary = new QLabel;
    m_summary->setObjectName("checkSummary");
    m_summary->setWordWrap(true);
    m_hint = new QLabel;
    m_hint->setObjectName("checkCoverage");
    m_hint->setTextFormat(Qt::PlainText);
    m_hint->setWordWrap(true);
    m_progress = new QProgressBar;
    m_progress->setTextVisible(false);
    m_progress->setObjectName("checkProgress");
    info->addWidget(m_summary);
    info->addWidget(m_hint);
    info->addWidget(m_progress);
    layout->addWidget(card);

    auto* filters = new QHBoxLayout;
    m_filters = new QButtonGroup(this);
    const auto add = [&](Filter id, const char* name, const QString& text) {
        auto* button = new QPushButton(text);
        button->setObjectName(name);
        button->setCheckable(true);
        m_filters->addButton(button, id);
        filters->addWidget(button);
    };
    add(All, "checkAll", tr("Все"));
    add(Scenarios, "checkScenarios", tr("Сценарии"));
    add(Errors, "checkErrors", tr("Ошибки"));
    add(Incomplete, "checkMissing", tr("Без проверки связи"));
    m_filters->button(All)->setChecked(true);
    filters->addStretch();
    m_search = new QLineEdit;
    m_search->setObjectName("checkSearch");
    m_search->setClearButtonEnabled(true);
    m_search->setPlaceholderText(tr("Прибор, свойство или сигнал   ·   Ctrl+F"));
    m_search->setMinimumWidth(280);
    filters->addWidget(m_search);
    layout->addLayout(filters);
    m_table = new QTableWidget(0, 4);
    m_table->setObjectName("checkReport");
    m_table->setHorizontalHeaderLabels({tr("Статус"), tr("Прибор / сценарий"), tr("Сигнал"), tr("Результат")});
    m_table->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    m_table->verticalHeader()->hide();
    m_table->verticalHeader()->setDefaultSectionSize(34);
    m_table->setShowGrid(false);
    m_table->setAlternatingRowColors(true);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setWordWrap(false);
    m_table->setColumnWidth(0, 148);
    m_table->setColumnWidth(2, 185);
    m_table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    layout->addWidget(m_table, 1);
    m_empty = new QLabel;
    m_empty->setAlignment(Qt::AlignCenter);
    m_empty->setObjectName("connectionChecks");
    m_empty->setWordWrap(true);
    m_empty->setTextFormat(Qt::PlainText);
    layout->addWidget(m_empty, 1);
    auto* actions = new QHBoxLayout;
    m_details = new QLabel;
    m_details->setWordWrap(true);
    m_details->setTextFormat(Qt::PlainText);
    m_details->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_details->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    actions->addWidget(m_details, 1);
    m_show = new QPushButton(tr("На панели"));
    m_show->setObjectName("checkPanel");
    m_edit = new QPushButton(tr("К привязке"));
    m_edit->setObjectName("checkEdit");
    actions->addWidget(m_show);
    actions->addWidget(m_edit);
    layout->addLayout(actions);
    connect(m_start, &QPushButton::clicked, this, [this] { m_run ? stop() : start(); });
    connect(m_filters, &QButtonGroup::idClicked, this, &SelfCheckWidget::filter);
    connect(m_search, &QLineEdit::textChanged, this, &SelfCheckWidget::filter);
    connect(m_table, &QTableWidget::currentCellChanged, this, &SelfCheckWidget::select);
    connect(m_show, &QPushButton::clicked, this, [this] {
        const auto row = m_report.rows.at(m_table->currentRow());
        emit panelRequested(row.id, row.key);
    });
    connect(m_edit, &QPushButton::clicked, this, [this] {
        const auto row = m_report.rows.at(m_table->currentRow());
        emit editRequested(row.id, row.key);
    });
    const auto invalidate = [this](SimplifiedCabView* view) {
        if (view == m_panel)
            reset();
    };
    connect(bridge, &ModelDataBridge::bindingsChanged, this, invalidate);
    connect(bridge, &ModelDataBridge::viewsChanged, this, invalidate);
    reset();
}

void SelfCheckWidget::setContext(SimplifiedCabView* panel, int index, bool offline)
{
    const auto& frame = m_bridge->latestSnapshot();
    offline = offline && !frame.hasData();
    if (!frame.sourceCount() || !frame.matchesModel(index))
        index = -1;
    if (m_panel == panel && m_index == index && m_offline == offline
        && (!offline || m_catalog.sharesCatalog(frame)))
        return;
    m_panel = panel;
    m_index = index;
    m_offline = offline;
    m_catalog = offline ? frame : ReadRanet::Snapshot{};
    reset();
}

void SelfCheckWidget::reset()
{
    delete m_run;
    m_run = nullptr;
    m_report = {};
    m_table->setRowCount(0);
    m_filters->button(All)->setChecked(true);
    m_search->clear();
    m_progress->hide();
    const bool ready = m_offline && m_panel && !m_panel->getSceneItems().isEmpty();
    m_start->setEnabled(ready);
    m_start->setText(tr("Запустить проверку"));
    m_summary->setText(ready ? tr("Проверьте панель перед подключением") : tr("Проверка недоступна"));
    m_hint->setText(!m_offline ? tr("Отключите обмен на вкладке «РАНЕТ» и дождитесь окончания загрузки.")
        : !ready ? tr("Откройте сцену на вкладке «Проект».")
        : m_index >= 0 ? tr("Проверка не меняет файлы, рабочую панель и журнал команд.")
        : tr("Без подходящей карты RMP можно проверить только положения и шкалы."));
    m_empty->setText(tr("1. Проверим загрузку компонентов, положения, шкалы и привязки.\n\n"
                        "2. С картой ModelKab проверим отклик приборов на действия в кабине."));
    filter();
}

void SelfCheckWidget::stop()
{
    if (!m_run)
        return;
    reset();
    m_summary->setText(tr("Остановлено · неполный результат сброшен"));
}

void SelfCheckWidget::start()
{
    if (!m_offline || !m_panel || m_bridge->latestSnapshot().hasData())
        return;
    reset();
    m_start->setText(tr("Остановить"));
    m_summary->setText(tr("Проверка панели"));
    m_hint->setText(tr("Создаём копию открытой сцены"));
    m_progress->setValue(0);
    m_progress->show();
    m_empty->setText(tr("Переход на другую вкладку остановит проверку."));
    m_run = new PanelCheck(m_catalog, this);
    connect(m_run, &PanelCheck::progress, this, [this](int percent, const QString& text) {
        m_hint->setText(text);
        m_progress->setValue(percent);
    });
    connect(m_run, &PanelCheck::finished, this, [this] {
        m_report = m_run->report();
        m_run->deleteLater();
        m_run = nullptr;
        display();
    });
    QTimer::singleShot(0, m_run, [this] {
        auto* doc = m_bridge->bindingsForView(m_panel);
        if (!m_panel || !doc)
            return reset();
        m_run->start(*m_panel, *doc, m_index);
    });
}

void SelfCheckWidget::display()
{
    m_progress->hide();
    m_start->setText(tr("Повторить"));
    if (!m_report.error.isEmpty()) {
        m_report.rows.clear();
        m_summary->setText(tr("Проверка прервана"));
        m_hint->setText(tr("Устраните причину и повторите проверку."));
        m_empty->setText(m_report.error);
        return;
    }
    auto& rows = m_report.rows;
    std::stable_sort(rows.begin(), rows.end(), [](const auto& a, const auto& b) {
        if ((a.status == PanelCheck::Failed) != (b.status == PanelCheck::Failed))
            return a.status == PanelCheck::Failed;
        return a.scenario && !b.scenario;
    });
    int errors = 0, missing = 0, unchecked = 0, scenarios = 0, passed = 0, commands = 0;
    m_table->setRowCount(rows.size());
    const QStringList labels{tr("Пройдено"), tr("Без привязки"), tr("Не проверено"), tr("Ошибка")};
    for (int i = 0; i < rows.size(); ++i) {
        const auto& r = rows.at(i);
        errors += r.status == PanelCheck::Failed;
        missing += r.status == PanelCheck::Missing;
        unchecked += r.status == PanelCheck::Unchecked;
        scenarios += r.scenario;
        passed += r.scenario && r.status == PanelCheck::Passed;
        commands += !r.scenario && r.status == PanelCheck::Passed && r.verifiedWrites > 0;
        const QStringList cells{labels.at(r.status), r.title, r.source, r.result};
        for (int j = 0; j < cells.size(); ++j) {
            auto* cell = new QTableWidgetItem(cells.at(j));
            cell->setToolTip(j == 0 ? r.detail : cells.at(j));
            m_table->setItem(i, j, cell);
        }
    }
    m_summary->setText(tr("Ошибок %1   ·   Сценарии %2/%3   ·   Без привязки %4   ·   Не проверено %5")
        .arg(errors).arg(passed).arg(scenarios).arg(missing).arg(unchecked));
    m_hint->setText(tr("Объектов %1   ·   Приборов %2   ·   Свойств %3   ·   Привязок %4   ·   Проверено команд %5")
        .arg(m_report.objects).arg(m_report.instruments).arg(m_report.properties)
        .arg(m_report.bindings).arg(commands));
    setAppearance(m_colors);
    filter();
}

void SelfCheckWidget::setAppearance(const QVariantMap& colors)
{
    m_colors = colors;
    const QStringList keys{"simulation", "write", "muted", "error"};
    for (int i = 0; i < m_table->rowCount(); ++i)
        m_table->item(i, 0)->setForeground(QColor(colors.value(keys.at(m_report.rows.at(i).status)).toString()));
}

void SelfCheckWidget::filter()
{
    const int id = m_filters->checkedId();
    const auto text = m_search->text().trimmed();
    int first = -1;
    for (int i = 0; i < m_report.rows.size(); ++i) {
        const auto& r = m_report.rows.at(i);
        const bool category = id == All || (id == Errors && r.status == PanelCheck::Failed)
            || (id == Scenarios && r.scenario)
            || (id == Incomplete && (r.status == PanelCheck::Missing || r.status == PanelCheck::Unchecked));
        const bool visible = category && (text.isEmpty()
            || QStringList{r.id, r.key, r.title, r.source, r.result, r.detail}.join(" ").contains(text, Qt::CaseInsensitive));
        m_table->setRowHidden(i, !visible);
        if (visible && first < 0)
            first = i;
    }
    const bool ready = !m_report.rows.isEmpty();
    for (auto* button : m_filters->buttons())
        button->setVisible(ready);
    m_search->setVisible(ready);
    m_empty->setVisible(first < 0);
    if (ready && first < 0)
        m_empty->setText(id == Errors && text.isEmpty() ? tr("Ошибок не обнаружено.") : tr("Нет строк по этому фильтру."));
    m_table->setVisible(first >= 0);
    m_table->setCurrentCell(first, 0);
    select();
}

void SelfCheckWidget::select()
{
    const int i = m_table->currentRow();
    const bool selected = i >= 0 && i < m_report.rows.size() && !m_table->isRowHidden(i);
    m_edit->setVisible(selected);
    m_show->setVisible(selected);
    m_details->setVisible(selected);
    if (!selected)
        return;
    const auto& row = m_report.rows.at(i);
    m_details->setText((row.id.isEmpty() ? QString() : row.id + "." + row.key + "   ·   ") + row.detail);
    m_show->setEnabled(m_panel && m_panel->objectById(row.id));
    m_edit->setEnabled(!row.id.isEmpty() && !row.key.isEmpty());
}
