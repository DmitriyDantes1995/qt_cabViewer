#include "bindingeditorwidget.h"
#include <QComboBox>
#include <QDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QStyle>
#include <QTableWidget>

namespace {
QLabel* label(const QString& text, const char* name)
{
    auto* result = new QLabel(text);
    result->setObjectName(name);
    result->setTextFormat(Qt::PlainText);
    result->setMinimumWidth(60);
    result->setWordWrap(true);
    return result;
}

QPushButton* button(const QString& text, const char* name)
{
    auto* result = new QPushButton(text);
    result->setObjectName(name);
    result->setCursor(Qt::PointingHandCursor);
    return result;
}

QComboBox* combo(const QString& title, const char* name)
{
    auto* result = new QComboBox;
    result->setObjectName(name);
    result->setAccessibleName(title);
    result->setMinimumContentsLength(12);
    result->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    result->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    result->setMaxVisibleItems(17);
    return result;
}
}

BindingEditorWidget::BindingEditorWidget(ModelDataBridge* bridge, QWidget* parent)
    : QWidget(parent)
    , m_bridge(bridge)
{
    setObjectName("bindingEditor");
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(24, 28, 24, 18);
    layout->setSpacing(16);
    layout->addStretch(1);
    auto* head = new QHBoxLayout;
    layout->addLayout(head);
    head->addWidget(label(tr("Привязки"), "pageTitle"));
    head->addStretch();
    m_view = combo(tr("Панель"), "bindingScene");
    m_view->setMaximumWidth(360);
    head->addWidget(m_view);
    auto* inspect = button(tr("Диагностика"), "bindingDiagnostics");
    head->addWidget(inspect);
    connect(inspect, &QPushButton::clicked, this, &BindingEditorWidget::inspectRequested);

    auto* columns = new QHBoxLayout;
    columns->setSpacing(10);
    layout->addLayout(columns);
    const auto column = [columns](const char* name) {
        auto* frame = new QFrame;
        frame->setObjectName(name);
        columns->addWidget(frame, 1);
        auto* box = new QVBoxLayout(frame);
        box->setContentsMargins(20, 18, 20, 20);
        box->setSpacing(12);
        return box;
    };
    auto* left = column("bindingInstrument");
    auto* heading = new QHBoxLayout;
    heading->addWidget(label(tr("Прибор"), "instrumentHeading"), 1);
    auto* panel = button(tr("На панели"), "bindingPanel");
    panel->setToolTip(tr("Показать выбранный прибор на панели"));
    heading->addWidget(panel);
    connect(panel, &QPushButton::clicked, this, &BindingEditorWidget::panelRequested);
    left->addLayout(heading);
    auto* identity = new QHBoxLayout;
    identity->setSpacing(14);
    m_image = label({}, "bindingImage");
    m_image->setFixedSize(134, 108);
    m_image->setAlignment(Qt::AlignCenter);
    m_image->setToolTip(tr("Снимок прибора в момент выбора"));
    identity->addWidget(m_image);
    auto* info = new QVBoxLayout;
    info->setSpacing(6);
    identity->addLayout(info, 1);
    m_id = combo(tr("Прибор"), "bindingObject");
    info->addWidget(m_id);
    info->addWidget(m_identity = label({}, "bindingIdentity"));
    info->addWidget(m_actual = label({}, "bindingActual"));
    left->addLayout(identity);
    left->addStretch();
    auto* property = new QHBoxLayout;
    property->addWidget(label(tr("Свойство"), "purpose"));
    m_property = combo(tr("Свойство"), "bindingProperty");
    property->addWidget(m_property, 1);
    left->addLayout(property);

    auto* link = new QLabel;
    link->setObjectName("bindingLink");
    link->setFixedSize(38, 38);
    link->setAlignment(Qt::AlignCenter);
    link->setPixmap(QIcon(":/icons/links.svg").pixmap(22, 22));
    columns->addWidget(link, 0, Qt::AlignVCenter);

    auto* right = column("bindingSignal");
    right->addWidget(label(tr("Сигнал РАНЕТ"), "signalHeading"));
    right->addStretch();
    right->addWidget(m_source = label({}, "bindingSource"));
    right->addWidget(m_description = label({}, "bindingDescription"));
    right->addWidget(m_value = label({}, "bindingValue"));
    right->addWidget(m_status = label({}, "bindingStatus"));
    for (auto* text : {m_source, m_description, m_status, m_value, m_actual})
        text->setTextInteractionFlags(Qt::TextSelectableByMouse);
    right->addStretch();
    m_map = button(tr("Выбрать карту RMP…"), "bindingMap");
    m_map->setProperty("primary", true);
    right->addWidget(m_map);
    connect(m_map, &QPushButton::clicked, this, &BindingEditorWidget::mapRequested);
    m_pick = button({}, "chooseSignal");
    m_pick->setToolTip(tr("Поиск по названию, описанию или адресу · Ctrl+F"));
    right->addWidget(m_pick);
    connect(m_pick, &QPushButton::clicked, this, &BindingEditorWidget::chooseSource);

    m_parameters = new QFrame;
    m_parameters->setObjectName("projectCard");
    layout->addWidget(m_parameters);
    auto* settings = new QVBoxLayout(m_parameters);
    settings->setContentsMargins(16, 10, 16, 10);
    settings->setSpacing(12);
    auto* summary = new QHBoxLayout;
    settings->addLayout(summary);
    auto* toggle = button(tr("Параметры привязки"), "bindingDetails");
    toggle->setCheckable(true);
    QIcon expand(":/icons/chevron-down.svg");
    expand.addFile(":/icons/chevron-up.svg", {}, QIcon::Normal, QIcon::On);
    toggle->setIcon(expand);
    summary->addWidget(toggle);
    m_preview = label({}, "bindingPreview");
    m_preview->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    summary->addWidget(m_preview, 1);
    auto* details = new QWidget;
    settings->addWidget(details);
    details->hide();
    connect(toggle, &QPushButton::toggled, details, &QWidget::setVisible);
    auto* advanced = new QHBoxLayout(details);
    advanced->setContentsMargins(0, 0, 0, 6);
    advanced->setSpacing(28);
    m_conversion = new QFormLayout;
    m_conversion->setSpacing(10);
    m_conversion->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    m_states = new QLineEdit;
    m_states->setObjectName("bindingStates");
    m_states->setPlaceholderText(tr("Без преобразования"));
    m_states->setToolTip(tr("Положения прибора для кодов ячейки 0, 1, 2 и далее. Разделяйте запятыми."));
    m_scale = new QLineEdit;
    m_scale->setObjectName("bindingScale");
    m_scale->setToolTip(tr("При чтении числовое значение ячейки умножается на этот коэффициент."));
    m_conversion->addRow(tr("Коды положений"), m_states);
    m_rawCodes = new QLineEdit;
    m_rawCodes->setObjectName("bindingRawCodes");
    m_rawCodes->setPlaceholderText(tr("От 0 до 65535 через запятую"));
    m_rawCodes->setToolTip(tr("Код АЦП для каждого положения компонента по порядку, начиная с нулевого"));
    m_conversion->addRow(tr("Коды АЦП"), m_rawCodes);
    m_conversion->addRow(tr("Множитель"), m_scale);
    advanced->addLayout(m_conversion, 1);
    auto* metadata = new QVBoxLayout;
    advanced->addLayout(metadata, 1);
    metadata->addWidget(m_address = label({}, "bindingAddress"));
    metadata->addWidget(m_path = label({}, "purpose"));
    m_address->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_remove = button(tr("Удалить привязку"), "removeBinding");
    m_remove->setToolTip(tr("Прибор останется на панели"));
    metadata->addWidget(m_remove, 0, Qt::AlignLeft);

    auto* actions = new QHBoxLayout;
    layout->addLayout(actions);
    actions->addStretch();
    m_reset = button(tr("Сбросить правки"), "resetBinding");
    m_save = button(tr("Сохранить привязку"), "saveBinding");
    m_save->setProperty("primary", true);
    actions->addWidget(m_reset);
    actions->addWidget(m_save);
    // Reserve the action row so the fields stay put on the first keystroke.
    auto policy = m_save->sizePolicy();
    policy.setRetainSizeWhenHidden(true);
    m_save->setSizePolicy(policy);
    layout->addStretch(3);

    connect(m_view, &QComboBox::activated, this, [this] { loadObjects({}, {}); });
    connect(m_id, &QComboBox::activated, this, [this] { loadProperties({}); });
    connect(m_property, &QComboBox::activated, this, &BindingEditorWidget::loadBinding);
    for (auto* field : { m_states, m_scale, m_rawCodes })
        connect(field, &QLineEdit::textChanged, this, &BindingEditorWidget::updateDraft);
    connect(m_reset, &QPushButton::clicked, this, &BindingEditorWidget::loadBinding);
    connect(m_save, &QPushButton::clicked, this, [this] {
        const auto binding = m_draft;
        emit saveRequested(manager(), binding);
        loadBinding();
    });
    connect(m_remove, &QPushButton::clicked, this, [this] {
        const auto id = m_id->currentData().toString();
        const auto prop = m_property->currentData().toString();
        QPointer<BindingManager> document = manager();
        if (!document)
            return;
        if (QMessageBox::question(this, tr("Удалить привязку"),
                tr("Удалить связь %1.%2 с сигналом %3?")
                    .arg(id, prop, document->lookup(id, prop).sourceName))
            != QMessageBox::Yes)
            return;
        if (!document || document != manager())
            return;
        emit removeRequested(document, id, prop);
        loadBinding();
    });
}

SimplifiedCabView* BindingEditorWidget::currentView() const
{
    return m_bridge->cabViewByName(m_view->currentData().toString());
}

void BindingEditorWidget::edit(const QString& name, const QString& id, const QString& property)
{
    m_view->clear();
    for (const auto& record : m_bridge->cabViewsForUi()) {
        const auto v = record.toMap();
        if (v["scenePath"].toString().isEmpty())
            continue;
        m_view->addItem((v["name"] == "Main View" ? tr("Панель") : tr("Отдельное окно")) + " · "
                + QFileInfo(v["scenePath"].toString()).fileName(),
            v["name"]);
    }
    m_view->setCurrentIndex(qMax(0, m_view->findData(name)));
    m_view->setVisible(m_view->count() > 1);
    loadObjects(id, property);
}

void BindingEditorWidget::loadObjects(const QString& id, const QString& property)
{
    m_id->clear();
    if (auto* view = currentView()) {
        const auto ids = view->objectIds();
        QHash<QString, int> counts;
        for (const auto& key : ids)
            if (!view->channels().fields(key).isEmpty())
                ++counts[view->componentTitle(key)];
        for (const auto& key : ids) {
            if (view->channels().fields(key).isEmpty())
                continue;
            const auto title = view->componentTitle(key);
            m_id->addItem(counts.value(title) > 1 ? title + " · " + key : title, key);
            m_id->setItemData(m_id->count() - 1, key, Qt::ToolTipRole);
        }
        for (const auto& b : manager()->bindings())
            if (m_id->findData(b.objectId) < 0)
                m_id->addItem(b.objectId, b.objectId);
        if (!id.isEmpty() && m_id->findData(id) < 0)
            m_id->addItem(id, id);
    }
    m_id->setCurrentIndex(qMax(0, m_id->findData(id)));
    loadProperties(property);
}

void BindingEditorWidget::loadProperties(const QString& property)
{
    const auto id = m_id->currentData().toString();
    m_property->clear();
    auto* view = currentView();
    if (view) {
        const auto fields = view->channels().fields(id);
        // Keep configuration fields accessible, but lead with the actual operating channels.
        for (bool dynamic : { true, false }) {
            for (auto it = fields.cbegin(); it != fields.cend(); ++it) {
                if ((it->channelIndex >= 0) != dynamic)
                    continue;
                const auto& key = it.key();
                m_property->addItem(it->title, key);
                m_property->setItemData(m_property->count() - 1, key, Qt::ToolTipRole);
            }
        }
        for (const auto& b : manager()->bindings())
            if (b.objectId == id && m_property->findData(b.propertyName) < 0)
                m_property->addItem(b.propertyName, b.propertyName);
    }
    const auto caption = view ? view->componentCaption(id) : QString();
    const auto name = view ? view->componentTitle(id) : id;
    m_id->setToolTip(id);
    m_identity->setText(caption);
    m_identity->setVisible(!caption.isEmpty() && caption != name);
    m_image->setAccessibleName(name);
    const auto pixmap = view ? view->componentPreview(id, QSize(134, 100)) : QPixmap();
    if (pixmap.isNull())
        m_image->setText(tr("Нет снимка"));
    else
        m_image->setPixmap(pixmap);
    m_property->setCurrentIndex(qMax(0, m_property->findData(property)));
    loadBinding();
}

void BindingEditorWidget::loadBinding()
{
    const auto id = m_id->currentData().toString();
    const auto prop = m_property->currentData().toString();
    auto* document = manager();
    const auto b = document ? document->lookup(id, prop) : PropertyBinding{};
    m_source->setText(b.sourceName);
    QStringList states;
    for (int p : b.states)
        states << QString::number(p);
    const QSignalBlocker blockStates(m_states), blockCodes(m_rawCodes), blockScale(m_scale);
    m_states->setText(states.join(", "));
    QStringList codes;
    for (int code : b.rawCodes)
        codes << QString::number(code);
    m_rawCodes->setText(codes.join(", "));
    m_scale->setText(QString::number(b.scale, 'g', 17));
    const auto path = document ? document->currentFilePath() : QString();
    m_path->setText((path.isEmpty() ? tr("Файл привязок не выбран") : tr("Файл привязок  ·  %1").arg(QFileInfo(path).fileName()))
        + (document && document->hasUnsavedChanges() ? tr(" · изменения не сохранены") : QString()));
    m_path->setToolTip(QDir::toNativeSeparators(path));
    updateDraft();
    emit selected(m_view->currentData().toString(), id, prop);
}

void BindingEditorWidget::chooseSource()
{
    const auto& frame = m_bridge->latestSnapshot();
    if (!frame.sourceCount()) {
        m_map->setFocus(Qt::ShortcutFocusReason);
        return;
    }
    if (!m_pick->isEnabled())
        return;

    auto* dialog = new QDialog(this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle(tr("Выбор сигнала РАНЕТ"));
    dialog->resize(860, 540);
    auto* layout = new QVBoxLayout(dialog);
    layout->setContentsMargins(18, 16, 18, 16);
    layout->setSpacing(12);
    layout->addWidget(label(tr("%1  ·  %2").arg(m_id->currentText(), m_property->currentText()), "cardTitle"));
    auto* filters = new QHBoxLayout;
    layout->addLayout(filters);
    auto* search = new QLineEdit;
    search->setObjectName("sourceSearch");
    search->setPlaceholderText(tr("Название, описание или адрес сигнала"));
    search->setClearButtonEnabled(true);
    filters->addWidget(search, 1);
    auto* file = combo(tr("Карта RMP"), "sourceFile");
    file->addItem(tr("Все карты"));
    file->setMaximumWidth(260);
    filters->addWidget(file);

    const auto sources = frame.sourcesForUi();
    auto* table = new QTableWidget(sources.size(), 3);
    table->setObjectName("sourceResults");
    table->setHorizontalHeaderLabels({tr("Сигнал"), tr("Описание"), tr("Адрес")});
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setAlternatingRowColors(true);
    table->setWordWrap(false);
    table->setShowGrid(false);
    table->verticalHeader()->hide();
    table->verticalHeader()->setDefaultSectionSize(32);
    table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    table->setColumnWidth(0, 245);
    table->setColumnWidth(2, 100);
    layout->addWidget(table, 1);
    for (int row = 0; row < sources.size(); ++row) {
        const auto info = sources.at(row).toMap();
        const auto path = info["rmpPath"];
        if (file->findData(path) < 0) {
            file->addItem(info["rmpFileName"].toString(), path);
            file->setItemData(file->count() - 1, path, Qt::ToolTipRole);
        }
        auto* name = new QTableWidgetItem(info["name"].toString());
        name->setData(Qt::UserRole, path);
        name->setToolTip(name->text() + "\n" + path.toString());
        table->setItem(row, 0, name);
        auto* description = new QTableWidgetItem(info["description"].toString().simplified());
        description->setToolTip(description->text());
        table->setItem(row, 1, description);
        table->setItem(row, 2, new QTableWidgetItem(info["address"].toString()));
    }
    file->setVisible(file->count() > 2);
    auto* actions = new QHBoxLayout;
    layout->addLayout(actions);
    auto* count = label({}, "purpose");
    actions->addWidget(count, 1);
    auto* cancel = button(tr("Отмена"), "cancelSource");
    auto* pick = button(tr("Выбрать сигнал"), "pickSource");
    pick->setProperty("primary", true);
    pick->setDefault(true);
    actions->addWidget(cancel);
    actions->addWidget(pick);
    connect(cancel, &QPushButton::clicked, dialog, &QDialog::reject);
    connect(pick, &QPushButton::clicked, dialog, &QDialog::accept);
    connect(table, &QTableWidget::cellDoubleClicked, dialog, &QDialog::accept);
    connect(table, &QTableWidget::itemSelectionChanged, dialog, [table, pick] {
        pick->setEnabled(table->selectionModel()->hasSelection());
    });

    // Searching only affects the picker. Esc leaves the previous draft intact.
    const auto filter = [search, file, table, count, pick, current = m_source->text()] {
        const auto query = search->text().trimmed();
        const auto path = file->currentData();
        int matches = 0, last = -1, existing = -1;
        table->setCurrentCell(-1, -1);
        for (int row = 0; row < table->rowCount(); ++row) {
            const auto* name = table->item(row, 0);
            const bool found = (!path.isValid() || name->data(Qt::UserRole) == path)
                && (name->text().contains(query, Qt::CaseInsensitive)
                    || table->item(row, 1)->text().contains(query, Qt::CaseInsensitive)
                    || table->item(row, 2)->text().contains(query));
            table->setRowHidden(row, !found);
            if (found) {
                ++matches;
                last = row;
                if (name->text() == current)
                    existing = row;
            }
        }
        const int row = matches == 1 ? last : query.isEmpty() ? existing : -1;
        if (row >= 0)
            table->setCurrentCell(row, 0);
        else
            table->scrollToTop();
        pick->setEnabled(row >= 0);
        count->setText(matches ? tr("Найдено сигналов  ·  %1").arg(matches) : tr("Сигналы не найдены"));
    };
    connect(search, &QLineEdit::textChanged, dialog, filter);
    connect(file, &QComboBox::currentIndexChanged, dialog, filter);
    connect(this, &BindingEditorWidget::selected, dialog, &QDialog::reject);
    connect(dialog, &QDialog::accepted, this, [this, table] {
        if (!table->selectionModel()->hasSelection())
            return;
        m_source->setText(table->item(table->currentRow(), 0)->text());
        updateDraft();
    });
    filter();
    dialog->open();
    search->setFocus();
    if (table->currentRow() >= 0)
        table->scrollToItem(table->currentItem(), QAbstractItemView::PositionAtCenter);
}

PropertyBinding BindingEditorWidget::readFields(QString& error) const
{
    auto* document = manager();
    if (!document) {
        error = tr("Выберите панель кабины.");
        return {};
    }
    auto b = document->bindingForSource(*currentView(), m_bridge->latestSnapshot(),
        m_id->currentData().toString(), m_property->currentData().toString(), m_source->text());
    b.scale = QString(m_scale->text()).replace(',', '.').toDouble();
    for (auto* field : { m_states, m_rawCodes }) {
        if (field->text().trimmed().isEmpty())
            continue;
        auto& list = field == m_states ? b.states : b.rawCodes;
        for (const auto& token : field->text().split(',')) {
            bool ok = false;
            const auto code = token.trimmed().toInt(&ok);
            if (!ok || code < 0 || list.contains(code)) {
                error = tr("Нужны уникальные целые коды от 0 через запятую.");
                return b;
            }
            list << code;
        }
    }
    return b;
}

void BindingEditorWidget::setMapState(bool loading, bool available, const QString& error)
{
    m_map->setEnabled(!loading && available);
    m_map->setText(loading ? tr("Загрузка карты…") : tr("Выбрать карту RMP…"));
    m_pick->setEnabled(!loading);
    m_catalogError = loading ? QString() : error;
    updateDraft();
}

void BindingEditorWidget::updateDraft()
{
    QString error;
    m_draft = readFields(error);
    const auto& b = m_draft;
    const auto& frame = m_bridge->latestSnapshot();
    const auto s = frame.sourceInfo(b.sourceName);
    const bool mapped = frame.sourceCount() > 0;
    const bool word = s["type"] == "uint16";
    const bool showCodes = word || !m_rawCodes->text().isEmpty();
    const bool showStates = !word || !m_states->text().isEmpty();
    if (m_conversion->isRowVisible(m_rawCodes) != showCodes)
        m_conversion->setRowVisible(m_rawCodes, showCodes);
    if (m_conversion->isRowVisible(m_states) != showStates)
        m_conversion->setRowVisible(m_states, showStates);

    auto* view = currentView();
    const auto* ch = view ? view->channels().find(b.objectId, b.propertyName) : nullptr;
    const auto labelValue = [&](const QVariant& x) { return ch ? ch->label(x) : x.toString(); };
    m_property->setToolTip(b.propertyName);

    const auto* document = manager();
    const auto saved = document ? document->lookup(b.objectId, b.propertyName) : PropertyBinding{};
    const bool assigned = !saved.sourceName.isEmpty();
    const bool changed = document && (!error.isEmpty() || b.sourceName != saved.sourceName
        || b.states != saved.states || b.rawCodes != saved.rawCodes || b.scale != saved.scale);
    const bool unsaved = document && document->hasUnsavedChanges();
    const bool missing = b.sourceName.isEmpty();
    if (error.isEmpty() && (b.objectId.isEmpty() || b.propertyName.isEmpty()))
        error = tr("Выберите прибор и свойство.");
    if (error.isEmpty() && mapped && !missing)
        error = document->issue(b, view, frame);
    const bool invalid = !error.isEmpty();
    m_map->setVisible(!mapped);
    m_pick->setVisible(mapped);
    m_pick->setText(missing || s.isEmpty() ? tr("Выбрать сигнал…") : tr("Сменить сигнал…"));
    m_source->setVisible(!missing);
    m_description->setText(s["description"].toString().simplified());
    m_description->setVisible(!m_description->text().isEmpty());
    const bool failed = !m_catalogError.isEmpty() || invalid || unsaved;
    m_status->setText(!m_catalogError.isEmpty() ? m_catalogError
        : invalid ? error
        : !mapped ? (assigned ? tr("Для проверки привязки нужна карта сигналов.") : tr("Загрузите карту, чтобы выбрать сигнал."))
        : missing ? tr("Сигнал ещё не выбран")
        : unsaved || changed ? tr("Изменения не сохранены")
                             : tr("✓  Привязка сохранена"));
    const auto role = failed ? "error" : changed ? "edited" : !mapped || missing ? "pending" : "saved";
    if (m_status->property("state").toString() != role) {
        m_status->setProperty("state", role);
        m_status->style()->unpolish(m_status);
        m_status->style()->polish(m_status);
    }
    m_parameters->setVisible(assigned || !missing);
    m_remove->setVisible(assigned);
    m_remove->setEnabled(assigned);
    m_reset->setVisible(changed);
    const bool needsSave = changed || (assigned && unsaved);
    m_save->setVisible(needsSave);
    m_save->setEnabled(needsSave && mapped && !missing && m_pick->isEnabled() && !invalid);

    QString address = s["type"].toString() + tr(" · байт %1").arg(s["offset"].toInt());
    if (s["type"] == "bit")
        address += tr(" · бит %1 · длина %2").arg(s["bitOffset"].toInt()).arg(s["bitLength"].toInt());
    m_address->setText(s.isEmpty() ? QString() : s["rmpFileName"].toString() + "  ·  " + address);
    m_address->setVisible(!s.isEmpty());
    QStringList codes;
    for (int i = 0; i < b.rawCodes.size(); ++i)
        codes << QString::number(b.rawCodes[i]) + " → " + labelValue(i);
    for (int i = 0; i < b.states.size(); ++i)
        codes << QString::number(i) + " → " + labelValue(b.states[i]);
    m_preview->setText(!mapped || invalid ? QString()
            : !codes.isEmpty() ? codes.join("    ·    ")
            : b.scale != 1 ? tr("Множитель × %1").arg(b.scale)
            : b.testWrite ? tr("Запись только в тестовую память")
            : b.readOnly ? tr("Только чтение") : tr("Чтение и запись"));
    refreshValue();
}

void BindingEditorWidget::refreshValue()
{
    const auto& b = m_draft;
    auto* view = currentView();
    const auto* ch = view ? view->channels().find(b.objectId, b.propertyName) : nullptr;
    const auto labelValue = [&](const QVariant& x) { return ch ? ch->label(x) : x.toString(); };
    const auto* object = view ? view->objectById(b.objectId) : nullptr;
    const auto current = object ? object->property(b.propertyName.toUtf8()) : QVariant();
    m_actual->setText(tr("Сейчас  ·  %1").arg(current.isValid() ? labelValue(current) : "—"));
    const auto raw = m_bridge->latestSnapshot().readValue(b.sourceName);
    m_value->setVisible(raw.isValid());
    if (raw.isValid()) {
        const auto actual = b.toComponent(raw);
        m_value->setText(tr("Ячейка %1   →   Прибор %2").arg(raw.toString(), actual.isValid() ? labelValue(actual) : tr("нет кода")));
    }
}
