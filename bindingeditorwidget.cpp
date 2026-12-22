#include "bindingeditorwidget.h"
#include <QStyle>
#include <QComboBox>
#include <QFormLayout>
#include <QFileInfo>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>

BindingEditorWidget::BindingEditorWidget(ModelDataBridge* bridge, QWidget* parent)
    : QWidget(parent)
    , m_bridge(bridge)
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(26, 20, 26, 20);
    layout->setSpacing(12);
    auto* head = new QHBoxLayout;
    layout->addLayout(head);
    head->addWidget(new QLabel(tr("Привязка компонента"), this));
    head->itemAt(0)->widget()->setObjectName("heading");
    head->addStretch();
    auto* panel = new QPushButton(tr("Показать на панели"));
    auto* inspect = new QPushButton(tr("Открыть инспектор"));
    head->addWidget(panel);
    head->addWidget(inspect);
    connect(panel, &QPushButton::clicked, this, &BindingEditorWidget::panelRequested);
    connect(inspect, &QPushButton::clicked, this, &BindingEditorWidget::inspectRequested);

    auto* help = new QLabel(tr("Выберите свойство прибора слева, найдите сигнал справа и сохраните привязку."));
    help->setObjectName("purpose");
    help->setWordWrap(true);
    layout->addWidget(help);
    auto* columns = new QHBoxLayout;
    columns->setSpacing(18);
    layout->addLayout(columns);
    const auto column = [&](const QString& name, const char* style) {
        auto* frame = new QFrame;
        frame->setObjectName("surface");
        columns->addWidget(frame, 1);
        auto* box = new QVBoxLayout(frame);
        box->setContentsMargins(20, 18, 20, 20);
        box->setSpacing(8);
        auto* title = new QLabel(name);
        title->setObjectName(style);
        box->addWidget(title);
        return box;
    };
    const auto combo = [](QFormLayout* form, const QString& name, const char* id) {
        auto* input = new QComboBox;
        input->setObjectName(id);
        input->setAccessibleName(name);
        input->setMinimumContentsLength(12);
        input->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        input->setMaxVisibleItems(17);
        form->addRow(name, input);
        return input;
    };
    auto* left = column(tr("1    Прибор и свойство"), "instrumentHeading");
    auto* fields = new QFormLayout;
    fields->setSpacing(10);
    fields->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    left->addLayout(fields);
    m_view = combo(fields, tr("Окно и сцена"), "bindingScene");
    m_id = combo(fields, tr("Компонент"), "bindingObject");
    auto* card = new QFrame;
    card->setObjectName("instrumentCard");
    auto* identity = new QHBoxLayout(card);
    identity->setSpacing(15);
    identity->setContentsMargins(12, 12, 12, 12);
    m_image = new QLabel;
    m_image->setObjectName("bindingImage");
    m_image->setFixedSize(142, 108);
    m_image->setAlignment(Qt::AlignCenter);
    m_image->setToolTip(tr("Снимок прибора в момент выбора. Текущее значение показано рядом."));
    identity->addWidget(m_image);
    auto* info = new QVBoxLayout;
    info->setSpacing(5);
    identity->addLayout(info, 1);
    const auto detail = [info](const char* name) {
        auto* label = new QLabel;
        label->setObjectName(name);
        label->setMinimumWidth(90);
        label->setWordWrap(true);
        label->setTextFormat(Qt::PlainText);
        label->setTextInteractionFlags(Qt::TextSelectableByMouse);
        info->addWidget(label);
        return label;
    };
    m_title = detail("bindingTitle");
    m_identity = detail("bindingIdentity");
    m_actual = detail("bindingActual");
    left->addWidget(card);
    m_conversion = new QFormLayout;
    m_conversion->setSpacing(10);
    m_conversion->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    m_property = combo(m_conversion, tr("Свойство"), "bindingProperty");
    m_access = combo(m_conversion, tr("Направление"), "bindingAccess");
    m_access->addItems(
        { tr("Только чтение"), tr("Чтение и запись по клику"), tr("Запись только в тестовую память") });
    m_conversion->setRowWrapPolicy(QFormLayout::WrapLongRows);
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
    left->addSpacing(6);
    left->addLayout(m_conversion);
    left->addStretch();
    auto* right = column(tr("2    Сигнал РАНЕТ"), "signalHeading");
    auto* signalsForm = new QFormLayout;
    signalsForm->setSpacing(10);
    signalsForm->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    right->addLayout(signalsForm);
    m_file = combo(signalsForm, tr("Карта RMP"), "sourceFile");
    m_search = new QLineEdit;
    m_search->setObjectName("sourceSearch");
    m_search->setClearButtonEnabled(true);
    m_search->setPlaceholderText(tr("Имя, описание или адрес   ·   Ctrl+F"));
    signalsForm->addRow(tr("Поиск"), m_search);
    m_source = combo(signalsForm, tr("Сигнал"), "bindingSource");
    right->addSpacing(6);
    auto* result = new QFrame;
    result->setObjectName("instrumentCard");
    auto* summary = new QVBoxLayout(result);
    summary->setContentsMargins(16, 16, 16, 16);
    summary->setSpacing(10);
    auto* check = new QLabel(tr("3    Проверьте соответствие"));
    check->setObjectName("checkHeading");
    summary->addWidget(check);
    right->addWidget(result, 1);
    m_description = new QLabel;
    m_value = new QLabel;
    m_preview = new QLabel;
    for (auto* label : { m_description, m_value, m_preview }) {
        label->setWordWrap(true);
        label->setTextFormat(Qt::PlainText);
        label->setMinimumWidth(80);
        label->setTextInteractionFlags(Qt::TextSelectableByMouse);
        summary->addWidget(label);
    }
    m_value->setObjectName("bindingAddress");
    m_preview->setObjectName("bindingPreview");
    summary->addStretch();
    auto* actions = new QHBoxLayout;
    layout->addLayout(actions);
    m_remove = new QPushButton(tr("Удалить привязку"));
    m_remove->setObjectName("removeBinding");
    m_remove->setToolTip(tr("Удалить связь выбранного свойства с сигналом. Сам прибор останется на панели."));
    auto* reset = new QPushButton(tr("Сбросить правки"));
    m_save = new QPushButton(tr("Сохранить привязку"));
    m_save->setObjectName("saveBinding");
    m_save->setProperty("primary", true);
    actions->addWidget(m_remove);
    actions->addStretch();
    actions->addWidget(reset);
    actions->addWidget(m_save);
    m_path = new QLabel;
    m_path->setWordWrap(true);
    m_path->setObjectName("purpose");
    m_path->setTextFormat(Qt::PlainText);
    layout->addWidget(m_path);
    layout->addStretch();

    connect(m_view, &QComboBox::activated, this, [this] { loadObjects({}, {}); });
    connect(m_id, &QComboBox::activated, this, [this] { loadProperties({}); });
    connect(m_property, &QComboBox::activated, this, &BindingEditorWidget::loadBinding);
    connect(m_file, &QComboBox::activated, this, [this] { filterSources({}); });
    connect(m_search, &QLineEdit::textChanged, this,
        [this] { filterSources(m_source->currentData().toString()); });
    for (auto* field : { m_states, m_scale, m_rawCodes })
        connect(field, &QLineEdit::textChanged, this, &BindingEditorWidget::refreshValue);
    for (auto* field : { m_source, m_access })
        connect(field, &QComboBox::activated, this, &BindingEditorWidget::refreshValue);
    connect(reset, &QPushButton::clicked, this, &BindingEditorWidget::loadBinding);
    connect(m_save, &QPushButton::clicked, this, [this] {
        QString error;
        auto binding = draft(error);
        if (!error.isEmpty())
            return;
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
    m_sources = m_bridge->latestSnapshot().sourcesForUi();
    m_file->clear();
    m_file->addItem(tr("Все карты"));
    for (const auto& item : m_sources) {
        const auto s = item.toMap();
        if (m_file->findData(s["rmpPath"]) < 0)
            m_file->addItem(s["rmpFileName"].toString(), s["rmpPath"]);
    }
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
    loadObjects(id, property);
}

void BindingEditorWidget::loadObjects(const QString& id, const QString& property)
{
    m_id->clear();
    if (auto* view = currentView()) {
        for (const auto& item : view->objectsForUi()) {
            const auto o = item.toMap();
            if (o["properties"].toList().isEmpty())
                continue;
            const auto key = o["id"].toString();
            const auto title = view->componentTitle(key);
            m_id->addItem(title == key ? key : title + " · " + key, key);
            m_id->setItemData(m_id->count() - 1, o["properties"], Qt::UserRole + 1);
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
        const auto properties = m_id->currentData(Qt::UserRole + 1).toList();
        // Keep configuration fields accessible, but lead with the actual operating channels.
        for (bool dynamic : { true, false }) {
            for (const auto& value : properties) {
                const auto p = value.toMap();
                const auto key = p["name"].toString();
                if (bool(view->channel(id, key)) != dynamic)
                    continue;
                m_property->addItem(p["displayName"].toString(), key);
                m_property->setItemData(m_property->count() - 1, key, Qt::ToolTipRole);
            }
        }
        for (const auto& b : manager()->bindings())
            if (b.objectId == id && m_property->findData(b.propertyName) < 0)
                m_property->addItem(b.propertyName, b.propertyName);
    }
    const auto caption = view ? view->componentCaption(id) : QString();
    const auto name = view ? view->componentTitle(id) : id;
    m_title->setText(name.isEmpty() ? tr("Выберите прибор") : name);
    m_identity->setText(caption.isEmpty() ? id : caption + "\n" + id);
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
    m_remove->setEnabled(!b.sourceName.isEmpty());
    m_access->setCurrentIndex(b.testWrite ? 2 : b.sourceName.isEmpty() || b.readOnly ? 0 : 1);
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
    const QSignalBlocker clear(m_search);
    m_search->clear();
    m_file->setCurrentIndex(0);
    filterSources(b.sourceName);
    const auto path = document ? document->currentFilePath() : QString();
    m_path->setText((path.isEmpty() ? tr("Файл привязок не выбран") : tr("Файл привязок  ·  %1").arg(QFileInfo(path).fileName()))
        + (document && document->hasUnsavedChanges() ? tr(" · изменения не сохранены") : QString()));
    m_path->setToolTip(QDir::toNativeSeparators(path));
    emit selected(m_view->currentData().toString(), id, prop);
}

void BindingEditorWidget::filterSources(const QString& preferred)
{
    const QSignalBlocker block(m_source);
    m_source->clear();
    const auto query = m_search->text().trimmed();
    for (const auto& item : m_sources) {
        const auto s = item.toMap();
        if (m_file->currentIndex() > 0 && s["rmpPath"] != m_file->currentData())
            continue;
        if (!s["name"].toString().contains(query, Qt::CaseInsensitive)
            && !s["description"].toString().contains(query, Qt::CaseInsensitive)
            && !s["address"].toString().contains(query))
            continue;
        m_source->addItem(s["name"].toString(), s["name"]);
    }
    const int index = m_source->findData(preferred);
    if (index >= 0)
        m_source->setCurrentIndex(index);
    else if (!preferred.isEmpty() && query.isEmpty()) {
        m_source->insertItem(0, (m_bridge->latestSnapshot().ambiguous(preferred)
            ? tr("Выберите адрес · ") : tr("Не найден · ")) + preferred, preferred);
        m_source->setCurrentIndex(0);
    } else if (m_source->count() != 1)
        m_source->setCurrentIndex(-1);
    m_source->setPlaceholderText(tr("Выберите сигнал · %1").arg(m_source->count()));
    refreshValue();
}

PropertyBinding BindingEditorWidget::draft(QString& error) const
{
    PropertyBinding b;
    b.objectId = m_id->currentData().toString();
    b.propertyName = m_property->currentData().toString();
    b.sourceName = m_source->currentData().toString();
    b.testWrite = m_access->currentIndex() == 2;
    b.readOnly = m_access->currentIndex() != 1;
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
    if (!manager() || b.objectId.isEmpty() || b.propertyName.isEmpty())
        error = tr("Выберите компонент и доступное свойство.");
    else if (m_sources.isEmpty())
        error = tr("Откройте «Проект» и выберите карту сигналов RMP.");
    else if (b.sourceName.isEmpty())
        error = tr("Найдите сигнал по имени или адресу, затем выберите его в списке выше.");
    else
        error = manager()->issue(b, currentView(), m_bridge->latestSnapshot());
    return b;
}

void BindingEditorWidget::refreshValue()
{
    QString error;
    const auto b = draft(error);
    const auto& frame = m_bridge->latestSnapshot();
    const auto s = frame.sourceInfo(b.sourceName);
    const bool word = s["type"] == "uint16";
    const bool showCodes = word || !m_rawCodes->text().isEmpty();
    const bool showStates = !word || !m_states->text().isEmpty();
    if (m_conversion->isRowVisible(m_rawCodes) != showCodes)
        m_conversion->setRowVisible(m_rawCodes, showCodes);
    if (m_conversion->isRowVisible(m_states) != showStates)
        m_conversion->setRowVisible(m_states, showStates);
    m_description->setText(s["description"].toString().simplified());
    const auto raw = s.isEmpty() ? QVariant() : frame.readValue(b.sourceName);
    const auto* ch = currentView() ? currentView()->channel(b.objectId, b.propertyName) : nullptr;
    const auto actual = b.toComponent(raw);
    const auto label = [&](const QVariant& x) {
        return ch ? ch->label(x) : x.toString();
    };
    const auto* object = currentView() ? currentView()->objectById(b.objectId) : nullptr;
    const auto current = object ? object->property(b.propertyName.toUtf8()) : QVariant();
    m_actual->setText(tr("На панели  ·  %1").arg(current.isValid() ? label(current) : "—"));
    m_property->setToolTip(b.propertyName);
    m_description->setVisible(!m_description->text().isEmpty());
    m_value->setVisible(!s.isEmpty());
    QString address = s["type"].toString() + tr(" · байт %1").arg(s["offset"].toInt());
    if (s["type"] == "bit")
        address += tr(" · бит %1 · длина %2").arg(s["bitOffset"].toInt()).arg(s["bitLength"].toInt());
    m_value->setText(s.isEmpty() ? QString()
                                 : address + "\n"
                + (raw.isValid() ? tr("Ячейка %1   →   Прибор %2")
                                       .arg(raw.toString(), actual.isValid() ? label(actual) : tr("нет кода"))
                                 : m_bridge->operatingMode() == ModelDataBridge::OperatingMode::Simulation
                    ? tr("В имитации приборы переключаются без РАНЕТ")
                    : tr("Для просмотра значения включите чтение")));
    QStringList codes;
    for (int i = 0; i < b.rawCodes.size(); ++i)
        codes << QString::number(b.rawCodes[i]) + " → " + label(i);
    for (int i = 0; i < b.states.size(); ++i)
        codes << QString::number(i) + " → " + label(b.states[i]);
    m_preview->setText(!error.isEmpty() ? error
            : !codes.isEmpty()          ? codes.join("    ·    ")
            : b.scale != 1              ? tr("Множитель × %1").arg(b.scale)
            : b.testWrite               ? tr("Чтение · запись только в тестовую память")
            : b.readOnly                ? tr("РАНЕТ → компонент")
                                        : tr("РАНЕТ ↔ компонент"));
    const bool invalid = !error.isEmpty() && !b.sourceName.isEmpty();
    if (m_preview->property("invalid").toBool() != invalid) {
        m_preview->setProperty("invalid", invalid);
        m_preview->style()->unpolish(m_preview);
        m_preview->style()->polish(m_preview);
    }
    m_save->setEnabled(error.isEmpty());
}
