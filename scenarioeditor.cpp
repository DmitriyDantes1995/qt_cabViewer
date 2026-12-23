#include "scenarioeditor.h"
#include "panelscenario.h"
#include "simplifielcabview.h"

#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QTableWidget>

ScenarioEditor::ScenarioEditor(PanelScenario* scenario, SimplifiedCabView* view, QWidget* parent)
    : QDialog(parent), m_scenario(scenario), m_view(view)
{
    setObjectName("scenarioEditor");
    setWindowTitle(tr("Сценарии демонстрации"));
    resize(1080, 620);
    const auto button = [](QString title, const char* name) {
        auto* b = new QPushButton(title);
        b->setObjectName(name);
        b->setAutoDefault(false);
        return b;
    };
    const auto label = [](QString text, const char* name) {
        auto* l = new QLabel(text);
        l->setTextFormat(Qt::PlainText);
        l->setObjectName(name);
        return l;
    };
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(22, 18, 22, 18);
    layout->setSpacing(12);
    auto* files = new QHBoxLayout;
    layout->addLayout(files);
    files->addWidget(label(tr("Сценарии демонстрации"), "heading"));
    files->addStretch();
    auto* clear = button(tr("Новый"), "newScenario");
    auto* load = button(tr("Открыть…"), "loadScenario");
    auto* write = button(tr("Сохранить как…"), "saveScenario");
    files->addWidget(clear);
    files->addWidget(load);
    files->addWidget(write);
    m_summary = label({}, "liveCell");
    layout->addWidget(m_summary);
    auto* body = new QHBoxLayout;
    body->setSpacing(16);
    layout->addLayout(body, 1);
    auto* timeline = new QVBoxLayout;
    body->addLayout(timeline, 1);
    auto* tools = new QHBoxLayout;
    timeline->addLayout(tools);
    tools->addWidget(label(tr("Порядок действий"), "name"));
    tools->addStretch();
    tools->addWidget(m_up = button(tr("↑ Выше"), "scenarioUp"));
    tools->addWidget(m_down = button(tr("↓ Ниже"), "scenarioDown"));
    tools->addWidget(m_remove = button(tr("Удалить шаг"), "scenarioRemove"));
    m_empty = label(tr("Пока нет шагов\n\nЗадайте первое действие справа или нажмите\n«Записать действия» и работайте мышью на панели."), "hint");
    m_empty->setAlignment(Qt::AlignCenter);
    timeline->addWidget(m_empty, 1);
    m_table = new QTableWidget(0, 4);
    m_table->setObjectName("scenarioSteps");
    m_table->setHorizontalHeaderLabels({tr("Через, мс"), tr("Прибор"), tr("Свойство"), tr("Значение")});
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setShowGrid(false);
    m_table->setAlternatingRowColors(true);
    m_table->verticalHeader()->setDefaultSectionSize(36);
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    timeline->addWidget(m_table, 1);
    auto* card = new QFrame;
    card->setObjectName("surface");
    card->setFixedWidth(348);
    body->addWidget(card);
    auto* form = new QVBoxLayout(card);
    form->setContentsMargins(16, 16, 16, 16);
    form->setSpacing(7);
    auto addField = [&](QWidget* field, QString title, const char* name) {
        form->addWidget(label(title, "name"));
        field->setObjectName(name);
        field->setAccessibleName(title);
        form->addWidget(field);
    };
    addField(m_object = new QComboBox, tr("Прибор"), "scenarioObject");
    addField(m_channel = new QComboBox, tr("Свойство"), "scenarioChannel");
    addField(m_position = new QComboBox, tr("Значение"), "scenarioPosition");
    m_number = new QDoubleSpinBox;
    m_number->setObjectName("scenarioNumber");
    m_number->setAccessibleName(tr("Значение"));
    form->addWidget(m_number);
    addField(m_delay = new QSpinBox, tr("Задержка перед действием"), "scenarioDelay");
    m_delay->setRange(0, PanelScenario::MaxDelay);
    m_delay->setSuffix(tr(" мс"));
    m_delay->setSingleStep(100);
    m_delay->setValue(1000);
    form->addWidget(m_hint = label({}, "hint"));
    m_hint->setWordWrap(true);
    form->addStretch();
    auto* add = button(tr("+ Добавить в конец"), "scenarioAdd");
    add->setProperty("primary", true);
    form->addWidget(add);
    form->addWidget(m_update = button(tr("Заменить выбранный шаг"), "scenarioUpdate"));
    auto* controls = new QHBoxLayout;
    layout->addLayout(controls);
    auto* back = button(tr("К панели"), "scenarioBack");
    controls->addWidget(back);
    controls->addWidget(label(tr("Только локальная имитация · без РАНЕТ"), "hint"));
    controls->addStretch();
    controls->addWidget(m_record = button(tr("●  Записать действия"), "recordScenario"));
    controls->addWidget(m_play = button(tr("▶  Воспроизвести"), "playScenario"));
    m_play->setProperty("primary", true);
    connect(m_object, &QComboBox::currentIndexChanged, this, &ScenarioEditor::populateChannels);
    connect(m_channel, &QComboBox::currentIndexChanged, this, &ScenarioEditor::populateValues);
    connect(m_table, &QTableWidget::currentCellChanged, this, &ScenarioEditor::selectStep);
    connect(add, &QPushButton::clicked, this, [this] { commitStep(true); });
    connect(m_update, &QPushButton::clicked, this, [this] { commitStep(false); });
    const auto move = [this](int offset) {
        const int row = m_table->currentRow();
        m_scenario->move(row, row + offset);
        refresh(row + offset);
    };
    connect(m_up, &QPushButton::clicked, this, [move] { move(-1); });
    connect(m_down, &QPushButton::clicked, this, [move] { move(1); });
    connect(m_remove, &QPushButton::clicked, this, [this] {
        const int row = m_table->currentRow();
        m_scenario->remove(row);
        refresh(qMin(row, int(m_scenario->steps().size()) - 1));
    });
    connect(back, &QPushButton::clicked, this, &QDialog::reject);
    connect(m_record, &QPushButton::clicked, this, [this] { start(true); });
    connect(m_play, &QPushButton::clicked, this, [this] { start(false); });
    connect(clear, &QPushButton::clicked, this, [this] {
        if (mayDiscard()) {
            m_scenario->reset();
            refresh(-1);
        }
    });
    connect(write, &QPushButton::clicked, this, &ScenarioEditor::save);
    connect(load, &QPushButton::clicked, this, [this] {
        const auto path = QFileDialog::getOpenFileName(this, tr("Открыть сценарий"), m_scenario->path(),
            tr("Сценарии Viewer (*.scenario.json)"));
        if (path.isEmpty() || !mayDiscard())
            return;
        const auto error = m_scenario->load(path);
        if (!error.isEmpty())
            QMessageBox::warning(this, tr("Сценарий не открыт"), error);
        else
            refresh(0);
    });
}

void ScenarioEditor::edit(const QString& id, const QString& key)
{
    bool canRecord = false;
    QSet<QString> seen;
    m_object->clear();
    for (const auto& ch : m_view->channels().dynamic()) {
        canRecord |= m_scenario->recordable(ch.id, ch.key);
        if (!seen.contains(ch.id)) {
            seen.insert(ch.id);
            m_object->addItem(m_view->componentTitle(ch.id) + " · " + ch.id, ch.id);
        }
    }
    m_record->setEnabled(canRecord);
    const int row = id.isEmpty() ? int(m_scenario->steps().size()) - 1 : -1;
    refresh(row);
    if (m_object->findData(id) >= 0) {
        m_object->setCurrentIndex(m_object->findData(id));
        m_channel->setCurrentIndex(qMax(0, m_channel->findData(key)));
    }
    open();
}

void ScenarioEditor::populateChannels()
{
    const auto id = m_object->currentData().toString();
    m_object->setToolTip(m_object->currentText());
    m_channel->clear();
    for (const auto& ch : m_view->channels().dynamic())
        if (ch.id == id)
            m_channel->addItem(ch.title, ch.key);
}

void ScenarioEditor::populateValues()
{
    const auto* ch = m_view->channels().find(m_object->currentData().toString(), m_channel->currentData().toString());
    if (!ch)
        return;
    const bool numeric = ch->positions.isEmpty();
    m_number->setVisible(numeric);
    m_position->setVisible(!numeric);
    m_position->clear();
    if (numeric) {
        m_number->setDecimals(6);
        m_number->setRange(ch->minimum, ch->maximum);
        m_number->setSingleStep(ch->step > 0 ? ch->step : (ch->maximum - ch->minimum) / 100);
        m_number->setValue(ch->minimum);
        m_number->setSuffix(ch->unit.isEmpty() ? QString() : " " + ch->unit);
        m_hint->setText(tr("Диапазон от %1 до %2").arg(ch->minimum).arg(ch->maximum)
            + (ch->step > 0 ? tr(" · шаг кнопок %1").arg(ch->step) : QString()));
    } else {
        for (const auto& pos : ch->positions)
            m_position->addItem(ch->label(pos.value), pos.value);
        m_hint->setText(tr("Для одновременных действий укажите 0 мс."));
    }
}

void ScenarioEditor::refresh(int row)
{
    const auto& steps = m_scenario->steps();
    const QSignalBlocker blocker(m_table);
    m_table->clearContents();
    m_table->setRowCount(steps.size());
    qint64 duration = 0;
    for (int i = 0; i < steps.size(); ++i) {
        const auto& step = steps.at(i);
        const auto* ch = m_view->channels().find(step.id, step.key);
        duration += step.delayMs;
        const QStringList cells{QString::number(step.delayMs), m_view->componentTitle(step.id),
                                ch->title, ch->label(step.value)};
        for (int j = 0; j < cells.size(); ++j) {
            auto* item = new QTableWidgetItem(cells.at(j));
            item->setToolTip(cells.at(j) + "\n" + step.id + " · " + step.key);
            m_table->setItem(i, j, item);
        }
    }
    m_play->setEnabled(!steps.isEmpty());
    m_empty->setVisible(steps.isEmpty());
    m_table->setVisible(!steps.isEmpty());
    const QString name = m_scenario->path().isEmpty() ? tr("Новый сценарий") : QFileInfo(m_scenario->path()).fileName();
    m_summary->setText(tr("%1   ·   Шагов %2   ·   %3 с%4")
        .arg(name).arg(steps.size()).arg(duration / 1000., 0, 'f', 2)
        .arg(m_scenario->dirty() ? tr("   ·   Не сохранён") : QString()));
    if (row >= steps.size())
        row = -1;
    m_table->setCurrentCell(row, 0);
    selectStep(row);
}

void ScenarioEditor::selectStep(int row)
{
    m_up->setEnabled(row > 0);
    m_down->setEnabled(row >= 0 && row + 1 < m_table->rowCount());
    m_remove->setEnabled(row >= 0);
    m_update->setEnabled(row >= 0);
    if (row < 0)
        return;
    const auto& step = m_scenario->steps().at(row);
    m_object->setCurrentIndex(m_object->findData(step.id));
    m_channel->setCurrentIndex(m_channel->findData(step.key));
    if (m_position->count())
        m_position->setCurrentIndex(m_position->findData(step.value));
    else
        m_number->setValue(step.value.toDouble());
    m_delay->setValue(step.delayMs);
}

void ScenarioEditor::commitStep(bool append)
{
    const int row = append ? m_table->rowCount() : m_table->currentRow();
    const auto error = m_scenario->setStep(row, { m_object->currentData().toString(), m_channel->currentData().toString(),
        m_position->count() ? m_position->currentData() : QVariant(m_number->value()), m_delay->value() });
    if (!error.isEmpty())
        QMessageBox::warning(this, tr("Проверьте шаг"), error);
    else
        refresh(row);
}

bool ScenarioEditor::save()
{
    QString path = QFileDialog::getSaveFileName(this, tr("Сохранить сценарий"), m_scenario->path(),
        tr("Сценарии Viewer (*.scenario.json)"));
    if (path.isEmpty())
        return false;
    if (!path.endsWith(".scenario.json", Qt::CaseInsensitive)) {
        if (path.endsWith(".json", Qt::CaseInsensitive))
            path.chop(5);
        path += ".scenario.json";
        if (QFileInfo::exists(path) && QMessageBox::question(this, tr("Заменить сценарий?"),
                tr("Файл «%1» уже существует. Заменить его?").arg(path),
                QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Yes)
            return false;
    }
    const auto error = m_scenario->save(path);
    if (!error.isEmpty()) {
        QMessageBox::warning(this, tr("Сценарий не сохранён"), error);
        return false;
    }
    refresh(m_table->currentRow());
    return true;
}

bool ScenarioEditor::mayDiscard()
{
    if (!m_scenario->dirty())
        return true;
    const auto answer = QMessageBox::question(isVisible() ? this : parentWidget(), tr("Сценарий изменён"),
        tr("Сохранить текущий сценарий? Без сохранения изменения будут потеряны."),
        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Cancel);
    return answer == QMessageBox::Discard || (answer == QMessageBox::Save && save());
}

void ScenarioEditor::start(bool record)
{
    if (record && !mayDiscard())
        return;
    if (m_scenario->start(record))
        accept();
}
