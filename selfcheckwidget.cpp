#include "selfcheckwidget.h"
#include <QButtonGroup>
#include <QDateTime>
#include <QFileDialog>
#include <QFileInfo>
#include <QJsonDocument>
#include <QMenu>
#include <QMessageBox>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QTableWidget>
#include <QTimer>
#include <algorithm>

namespace {
enum Filter { All, Scenarios, Errors, Incomplete, Changes };
}

SelfCheckWidget::SelfCheckWidget(ModelDataBridge* bridge)
    : m_bridge(bridge)
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(12);
    auto* head = new QHBoxLayout;
    auto* title = m_texts.caption(new QLabel(), QT_TR_NOOP("Самопроверка"));
    title->setObjectName("heading");
    head->addWidget(title);
    head->addStretch();
    const auto action = [head](const QString& text, const char* name) {
        auto* button = new QPushButton(text);
        button->setObjectName(name);
        head->addWidget(button);
        return button;
    };
    m_pick = m_texts.caption(action(QString(), "checkFiles"), QT_TR_NOOP("+ Сценарии…"));
    m_clear = m_texts.caption(action(QString(), "checkClearFiles"), QT_TR_NOOP("Убрать"));
    m_texts.bind([=] { m_clear->setToolTip(tr("Убрать файлы из прогона. Сами файлы останутся на диске.")); });
    m_compare = m_texts.caption(action(QString(), "checkCompare"), QT_TR_NOOP("Сравнить с JSON…"));
    m_export = m_texts.caption(action(QString(), "checkExport"), QT_TR_NOOP("Отчёт"));
    auto* menu = new QMenu(m_export);
    m_texts.caption(menu->addAction(QString(), this, [this] { exportReport(true); }), QT_TR_NOOP("Сохранить HTML для просмотра…"));
    m_texts.caption(menu->addAction(QString(), this, [this] { exportReport(false); }), QT_TR_NOOP("Сохранить JSON для сравнения…"));
    m_export->setMenu(menu);
    connect(m_pick, &QPushButton::clicked, this, [this] {
        const auto files = QFileDialog::getOpenFileNames(this, tr("Выберите один или несколько сценариев"),
            m_files.value(0), tr("Сценарии Viewer (*.scenario.json)"));
        if (!files.isEmpty())
            setScenarioFiles(files);
    });
    connect(m_clear, &QPushButton::clicked, this, [this] { setScenarioFiles({}); });
    connect(m_compare, &QPushButton::clicked, this, [this] {
        const auto path = QFileDialog::getOpenFileName(this, tr("Сравнить с завершённым прогоном"), {},
            tr("Отчёт Viewer (*.check.json)"));
        if (path.isEmpty())
            return;
        if (const auto error = compareWith(path); !error.isEmpty())
            QMessageBox::warning(this, tr("Не удалось сравнить"), error);
    });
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
    m_delta = new QLabel;
    m_delta->setObjectName("checkDelta");
    m_delta->setTextFormat(Qt::PlainText);
    m_delta->setWordWrap(true);
    info->addWidget(m_delta);
    info->addWidget(m_progress);
    layout->addWidget(card);

    auto* filters = new QHBoxLayout;
    m_filters = new QButtonGroup(this);
    const auto add = [&](Filter id, const char* name, const char* text) {
        auto* button = m_texts.caption(new QPushButton, text);
        button->setObjectName(name);
        button->setCheckable(true);
        m_filters->addButton(button, id);
        filters->addWidget(button);
    };
    add(All, "checkAll", QT_TR_NOOP("Все"));
    add(Scenarios, "checkScenarios", QT_TR_NOOP("Сценарии"));
    add(Errors, "checkErrors", QT_TR_NOOP("Ошибки"));
    add(Incomplete, "checkMissing", QT_TR_NOOP("Без проверки связи"));
    add(Changes, "checkChanges", QT_TR_NOOP("Изменения"));
    m_filters->button(All)->setChecked(true);
    filters->addStretch();
    m_search = new QLineEdit;
    m_search->setObjectName("checkSearch");
    m_search->setClearButtonEnabled(true);
    m_texts.bind([=] { m_search->setPlaceholderText(tr("Панель, прибор или сигнал   ·   Ctrl+F")); });
    m_search->setMinimumWidth(280);
    filters->addWidget(m_search);
    layout->addLayout(filters);
    m_table = new QTableWidget(0, 6);
    m_table->setObjectName("checkReport");
    m_texts.bind([=] { m_table->setHorizontalHeaderLabels({tr("Статус"), tr("Прибор / сценарий"), tr("Сигнал"), tr("Результат"), tr("Изменение"), tr("Панель")}); });
    m_table->horizontalHeader()->moveSection(5, 1);
    m_table->setColumnWidth(5, 128);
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
    m_table->setColumnWidth(4, 146);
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
    m_show = m_texts.caption(new QPushButton(), QT_TR_NOOP("На панели"));
    m_show->setObjectName("checkPanel");
    m_edit = m_texts.caption(new QPushButton(), QT_TR_NOOP("К привязке"));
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
        emit panelRequested(row.id, row.key, m_views.value(row.panel));
    });
    connect(m_edit, &QPushButton::clicked, this, [this] {
        const auto row = m_report.rows.at(m_table->currentRow());
        emit editRequested(row.id, row.key, m_views.value(row.panel));
    });
    connect(bridge, &ModelDataBridge::bindingsChanged, this, &SelfCheckWidget::reset);
    connect(bridge, &ModelDataBridge::viewsChanged, this, &SelfCheckWidget::reloadPanels);
    reloadPanels();
}

void SelfCheckWidget::retranslateUi()
{
    m_texts.refresh();
    if (m_run) {
        m_start->setText(tr("Остановить"));
        m_summary->setText(tr("Проверка кабины · панелей %1").arg(m_views.size()));
        m_empty->setText(tr("Переход на другую вкладку остановит проверку."));
    } else if (m_report.rows.isEmpty() && m_report.error.isEmpty()) {
        reset();
    } else {
        display();
    }
}

void SelfCheckWidget::reloadPanels()
{
    const auto owner = m_views.value(m_filePanel);
    m_views.clear();
    for (const auto& entry : m_bridge->cabViewsForUi()) {
        const auto info = entry.toMap();
        const auto key = info["panelKey"].toString();
        if (!key.isEmpty() && info["valid"].toBool())
            m_views.insert(key, info["name"].toString());
    }
    if (m_views.value(m_filePanel) != owner) {
        m_filePanel.clear();
        m_files.clear();
    }
    m_lastRun = {};
    reset();
}

void SelfCheckWidget::setContext(const QString& activeView, int index, bool offline)
{
    m_activeView = activeView;
    const auto& frame = m_bridge->latestSnapshot();
    offline = offline && !frame.hasData();
    if (!frame.sourceCount() || !frame.matchesModel(index))
        index = -1;
    if (m_index == index && m_offline == offline
        && (!offline || m_catalog.sharesCatalog(frame)))
        return;
    m_index = index;
    m_offline = offline;
    m_catalog = offline ? frame : ReadRanet::Snapshot{};
    reset();
}

bool SelfCheckWidget::canStart() const
{
    return !m_run && m_offline && !m_views.isEmpty()
        && !m_bridge->latestSnapshot().hasData();
}

QString SelfCheckWidget::scope() const
{
    if (!m_offline)
        return tr("Отключите обмен в разделе «Подключение» и дождитесь окончания загрузки.");
    if (m_views.isEmpty())
        return tr("Откройте сцену в разделе «Панель».");
    const auto target = m_views.size() > 1 ? tr("Панелей в проверке — %1. ").arg(m_views.size()) : QString();
    return target + (m_index < 0 ? tr("Без подходящей карты RMP проверим положения и шкалы.")
                                 : tr("Проверим шкалы и отклик приборов на копии кабины, без стенда."));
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
    const bool ready = canStart();
    m_delta->hide();
    m_compare->hide();
    m_export->setEnabled(false);
    m_pick->setEnabled(ready);
    m_clear->setVisible(!m_files.isEmpty());
    m_clear->setEnabled(true);
    m_pick->setText(m_files.isEmpty() ? tr("+ Сценарии…") : tr("Файлов %1…").arg(m_files.size()));
    QStringList names;
    for (const auto& file : std::as_const(m_files))
        names << QFileInfo(file).fileName();
    m_pick->setToolTip(names.isEmpty() ? tr("Дополнить проверку файлами из редактора сценариев") : names.join("\n"));
    m_start->setEnabled(ready);
    m_start->setText(tr("Запустить проверку"));
    m_summary->setText(ready ? tr("Самопроверка всей кабины без стенда") : tr("Проверка недоступна"));
    m_hint->setText(scope() + (m_files.isEmpty() || m_views.size() == 1
        ? QString() : tr(" Сценарии из файлов · %1").arg(m_filePanel)));
    m_empty->setText(tr("1. Проверим загрузку компонентов, положения, шкалы и привязки.\n\n"
                        "2. С картой ModelKab проверим отклик приборов на действия в кабине.\n\n")
        + (names.isEmpty() ? tr("3. Для пакетного прогона добавьте файлы кнопкой «+ Сценарии».")
            : tr("3. Воспроизведём файлы по очереди и сверим каждый шаг с показанием прибора.\n")
              + names.mid(0, 3).join("   ·   ") + (names.size() > 3 ? tr("   …") : QString())));
    filter();
    emit contextChanged();
}

void SelfCheckWidget::setScenarioFiles(const QStringList& files)
{
    if (m_run)
        return;
    m_filePanel = files.isEmpty() ? QString() : m_views.key(m_activeView);
    m_files = files;
    m_files.removeDuplicates();
    reset();
}

QString SelfCheckWidget::saveReport(const QString& path) const
{
    return m_report.save(path);
}

QString SelfCheckWidget::compareWith(const QString& path)
{
    if (m_run || m_report.rows.isEmpty())
        return tr("Сначала завершите проверку.");
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return file.errorString();
    if (file.size() > 64 * 1024 * 1024)
        return tr("Отчёт больше 64 МБ.");
    const auto error = m_report.compare(QJsonDocument::fromJson(file.readAll()).object());
    if (error.isEmpty()) {
        m_filters->button(All)->setChecked(true);
        m_search->clear();
        display();
    }
    return error;
}

void SelfCheckWidget::exportReport(bool html)
{
    const auto suffix = html ? QStringLiteral(".html") : QStringLiteral(".check.json");
    const auto name = (m_report.panels.size() == 1 ? QFileInfo(m_report.panels.first()).completeBaseName() : tr("Кабина")) + "-"
        + QDateTime::fromString(m_report.completed, Qt::ISODateWithMs).toLocalTime().toString("yyyyMMdd-HHmmss");
    auto path = QFileDialog::getSaveFileName(this, tr("Сохранить отчёт"), name + suffix,
        html ? tr("Отчёт HTML (*.html)") : tr("Отчёт JSON (*.check.json)"));
    if (path.isEmpty())
        return;
    if (!path.endsWith(suffix, Qt::CaseInsensitive)) {
        if (!html && path.endsWith(".json", Qt::CaseInsensitive))
            path.chop(5);
        path += suffix;
        if (QFileInfo::exists(path) && QMessageBox::question(this, tr("Заменить отчёт?"),
            tr("Файл «%1» уже существует. Заменить его?").arg(path),
            QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Yes)
            return;
    }
    if (const auto error = saveReport(path); !error.isEmpty())
        QMessageBox::warning(this, tr("Не удалось сохранить отчёт"), error);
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
    if (!canStart())
        return;
    reset();
    m_pick->setEnabled(false);
    m_clear->setEnabled(false);
    m_start->setText(tr("Остановить"));
    m_summary->setText(tr("Проверка кабины · панелей %1").arg(m_views.size()));
    m_hint->setText(tr("Создаём копию кабины"));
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
        if (m_report.error.isEmpty()) {
            if (!m_lastRun.isEmpty())
                m_report.compare(m_lastRun);
            m_lastRun = m_report.json(true);
        }
        display();
    });
    QTimer::singleShot(0, m_run, [this] {
        m_run->start(*m_bridge, m_views, m_index, m_files, m_filePanel);
    });
}

void SelfCheckWidget::showResults()
{
    m_search->clear();
    m_filters->button(m_report.failureCount() ? Errors : All)->click();
}

void SelfCheckWidget::display()
{
    m_progress->hide();
    m_pick->setEnabled(true);
    m_clear->setEnabled(true);
    m_start->setText(tr("Повторить"));
    if (!m_report.error.isEmpty()) {
        m_report.rows.clear();
        m_summary->setText(tr("Проверка прервана"));
        m_hint->setText(tr("Устраните причину и повторите проверку."));
        m_empty->setText(m_report.error);
        return;
    }
    m_export->setEnabled(true);
    m_compare->show();
    m_delta->setText(m_report.differences());
    m_delta->setToolTip(m_report.removed.join("\n"));
    m_delta->setVisible(!m_report.comparedTo.isEmpty());
    m_table->setColumnHidden(4, m_report.comparedTo.isEmpty());
    m_table->setColumnHidden(5, m_report.panels.size() < 2);
    QMap<QString, QString> titles;
    for (const auto& entry : m_bridge->cabViewsForUi()) {
        const auto info = entry.toMap();
        titles.insert(info["panelKey"].toString(), info["title"].toString());
    }
    auto& rows = m_report.rows;
    std::stable_sort(rows.begin(), rows.end(), [](const auto& a, const auto& b) {
        if ((a.status == PanelCheck::Failed) != (b.status == PanelCheck::Failed))
            return a.status == PanelCheck::Failed;
        return a.scenario && !b.scenario;
    });
    m_table->setRowCount(rows.size());
    for (int i = 0; i < rows.size(); ++i) {
        const auto& r = rows.at(i);
        const QStringList cells{r.statusLabel(), r.title, r.file.isEmpty() ? r.source : tr("Локальный сценарий"),
                                r.result, r.changeLabel(), titles.value(r.panel)};
        for (int j = 0; j < cells.size(); ++j) {
            auto* cell = new QTableWidgetItem(cells.at(j));
            cell->setToolTip(j == 0 ? r.detail : j == 5 ? r.panel : cells.at(j));
            m_table->setItem(i, j, cell);
        }
    }
    m_summary->setText(m_report.summary());
    m_hint->setText(m_report.coverage());
    setAppearance(m_colors);
    filter();
}

void SelfCheckWidget::setAppearance(const QVariantMap& colors)
{
    m_colors = colors;
    const QStringList keys{"simulation", "write", "muted", "error"};
    for (int i = 0; i < m_table->rowCount(); ++i) {
        m_table->item(i, 0)->setForeground(QColor(colors.value(keys.at(m_report.rows.at(i).status)).toString()));
        const auto change = m_report.rows.at(i).change;
        m_table->item(i, 4)->setForeground(QColor(colors.value(change == "regression" ? "error"
            : change == "fixed" ? "simulation" : "write").toString()));
    }
}

void SelfCheckWidget::filter()
{
    const int id = m_filters->checkedId();
    const auto text = m_search->text().trimmed();
    int first = -1;
    for (int i = 0; i < m_report.rows.size(); ++i) {
        const auto& r = m_report.rows.at(i);
        const bool category = id == All || (id == Errors && r.status == PanelCheck::Failed)
            || (id == Changes && !r.change.isEmpty())
            || (id == Scenarios && r.scenario)
            || (id == Incomplete && (r.status == PanelCheck::Missing || r.status == PanelCheck::Unchecked));
        const bool visible = category && (text.isEmpty() || m_table->item(i, 5)->text().contains(text, Qt::CaseInsensitive)
            || QStringList{r.panel, r.id, r.key, r.title, r.source, r.result, r.detail}.join(" ").contains(text, Qt::CaseInsensitive));
        m_table->setRowHidden(i, !visible);
        if (visible && first < 0)
            first = i;
    }
    const bool ready = !m_report.rows.isEmpty();
    for (auto* button : m_filters->buttons())
        button->setVisible(ready);
    m_filters->button(Changes)->setVisible(ready && !m_report.comparedTo.isEmpty());
    m_search->setVisible(ready);
    m_empty->setVisible(first < 0);
    if (ready && first < 0) {
        const auto missing = m_report.removed;
        m_empty->setText(id == Errors && text.isEmpty() ? tr("Ошибок не обнаружено.")
            : id == Changes && text.isEmpty() && !missing.isEmpty()
                ? tr("Нет в текущем прогоне · %1").arg(missing.mid(0, 5).join(", "))
                  + (missing.size() > 5 ? tr(" … Полный список в отчёте.") : QString())
                : tr("Нет строк по этому фильтру."));
    }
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
    const auto* view = m_bridge->cabViewByName(m_views.value(row.panel));
    m_details->setText((m_views.size() > 1 ? row.panel + " · " : QString())
        + (row.id.isEmpty() ? QString() : row.id + "." + row.key + "   ·   ") + row.detail);
    m_show->setEnabled(view && view->objectById(row.id));
    m_edit->setEnabled(!row.id.isEmpty() && !row.key.isEmpty());
}
