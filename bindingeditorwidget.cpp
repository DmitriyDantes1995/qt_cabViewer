#include "bindingeditorwidget.h"
#include <QComboBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>

BindingEditorWidget::BindingEditorWidget(ModelDataBridge* bridge, BindingManager* manager, QWidget* parent)
    : QWidget(parent)
    , m_bridge(bridge)
    , m_manager(manager)
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(26, 20, 26, 20);
    layout->setSpacing(18);
    auto* head = new QHBoxLayout;
    layout->addLayout(head);
    head->addWidget(new QLabel(tr("Привязка компонента"), this));
    head->itemAt(0)->widget()->setObjectName("heading");
    head->addStretch();
    auto* panel = new QPushButton(tr("Выбрать на панели"));
    auto* inspect = new QPushButton(tr("Все привязки"));
    head->addWidget(panel);
    head->addWidget(inspect);
    connect(panel, &QPushButton::clicked, this, &BindingEditorWidget::panelRequested);
    connect(inspect, &QPushButton::clicked, this, &BindingEditorWidget::inspectRequested);

    auto* columns = new QHBoxLayout;
    columns->setSpacing(18);
    layout->addLayout(columns);
    const auto column = [&](const QString& name) {
        auto* frame = new QFrame;
        frame->setObjectName("surface");
        columns->addWidget(frame, 1);
        auto* box = new QVBoxLayout(frame);
        box->setContentsMargins(20, 18, 20, 20);
        box->setSpacing(8);
        auto* title = new QLabel(name);
        title->setObjectName("subheading");
        box->addWidget(title);
        return box;
    };
    const auto combo = [](QVBoxLayout* box, const QString& name, const char* id) {
        auto* input = new QComboBox;
        input->setObjectName(id);
        input->setMinimumContentsLength(12);
        input->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        input->setMaxVisibleItems(17);
        box->addWidget(new QLabel(name));
        box->addWidget(input);
        return input;
    };
    auto* left = column(tr("Компонент"));
    m_view = combo(left, tr("Окно и сцена"), "bindingScene");
    m_id = combo(left, tr("Компонент"), "bindingObject");
    m_property = combo(left, tr("Свойство"), "bindingProperty");
    m_access = combo(left, tr("Направление"), "bindingAccess");
    m_access->addItems(
        { tr("Только чтение"), tr("Чтение и запись по клику"), tr("Запись только в тестовую память") });
    m_conversion = new QFormLayout;
    m_conversion->setRowWrapPolicy(QFormLayout::WrapLongRows);
    m_states = new QLineEdit;
    m_states->setObjectName("bindingStates");
    m_states->setPlaceholderText(tr("Без преобразования"));
    m_scale = new QLineEdit;
    m_scale->setObjectName("bindingScale");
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
    auto* right = column(tr("Ячейка РАНЕТ"));
    m_file = combo(right, tr("Файл RMP"), "sourceFile");
    right->addWidget(new QLabel(tr("Поиск сигнала")));
    m_search = new QLineEdit;
    m_search->setObjectName("sourceSearch");
    m_search->setPlaceholderText(tr("Название или описание"));
    right->addWidget(m_search);
    m_source = combo(right, tr("Сигнал"), "bindingSource");
    m_description = new QLabel;
    m_value = new QLabel;
    m_preview = new QLabel;
    for (auto* label : { m_description, m_value, m_preview }) {
        label->setWordWrap(true);
        label->setTextFormat(Qt::PlainText);
        label->setMinimumWidth(80);
        label->setTextInteractionFlags(Qt::TextSelectableByMouse);
        right->addWidget(label);
    }
    m_value->setObjectName("liveCell");
    m_preview->setObjectName("bindingPreview");
    right->addStretch();
    auto* actions = new QHBoxLayout;
    layout->addLayout(actions);
    m_remove = new QPushButton(tr("Удалить привязку"));
    m_remove->setObjectName("removeBinding");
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
        emit saveRequested(binding);
        loadBinding();
    });
    connect(m_remove, &QPushButton::clicked, this, [this] {
        const auto id = m_id->currentData().toString();
        const auto prop = m_property->currentText();
        if (QMessageBox::question(this, tr("Удалить привязку"),
                tr("Удалить связь %1.%2 с сигналом %3?")
                    .arg(id, prop, m_manager->lookup(id, prop).sourceName))
            != QMessageBox::Yes)
            return;
        emit removeRequested(id, prop);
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
        }
        for (const auto& b : m_manager->bindings())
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
    if (auto* view = currentView()) {
        for (const auto& item : view->objectsForUi()) {
            if (item.toMap()["id"].toString() != id)
                continue;
            for (const auto& p : item.toMap()["properties"].toList())
                m_property->addItem(p.toMap()["name"].toString());
        }
        for (const auto& b : m_manager->bindings())
            if (b.objectId == id && m_property->findText(b.propertyName) < 0)
                m_property->addItem(b.propertyName);
    }
    m_property->setCurrentIndex(qMax(0, m_property->findText(property)));
    loadBinding();
}

void BindingEditorWidget::loadBinding()
{
    const auto id = m_id->currentData().toString();
    const auto prop = m_property->currentText();
    const auto b = m_manager->lookup(id, prop);
    m_remove->setEnabled(!b.sourceName.isEmpty());
    m_access->setCurrentIndex(b.testWrite ? 2 : b.sourceName.isEmpty() || b.readOnly ? 0 : 1);
    QStringList states;
    for (int p : b.states)
        states << QString::number(p);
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
    m_path->setText(QDir::toNativeSeparators(m_manager->currentFilePath())
        + (m_manager->hasUnsavedChanges() ? tr(" · изменения не сохранены") : QString()));
    emit selected(m_view->currentData().toString(), id, prop);
}

void BindingEditorWidget::filterSources(const QString& preferred)
{
    m_source->clear();
    const auto query = m_search->text().trimmed();
    for (const auto& item : m_sources) {
        const auto s = item.toMap();
        if (m_file->currentIndex() > 0 && s["rmpPath"] != m_file->currentData())
            continue;
        if (!s["name"].toString().contains(query, Qt::CaseInsensitive)
            && !s["description"].toString().contains(query, Qt::CaseInsensitive))
            continue;
        m_source->addItem(s["name"].toString(), s["name"]);
    }
    const int index = m_source->findData(preferred);
    if (index >= 0)
        m_source->setCurrentIndex(index);
    else if (!preferred.isEmpty() && query.isEmpty()) {
        m_source->insertItem(0, tr("Не найден · ") + preferred, preferred);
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
    b.propertyName = m_property->currentText();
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
    if (b.objectId.isEmpty() || b.propertyName.isEmpty())
        error = tr("Выберите компонент и доступное свойство.");
    else if (b.sourceName.isEmpty())
        error = tr("Выберите сигнал из загруженной карты.");
    else
        error = m_manager->issue(b, currentView(), m_bridge->latestSnapshot());
    return b;
}

void BindingEditorWidget::refreshValue()
{
    QString error;
    const auto b = draft(error);
    const auto& frame = m_bridge->latestSnapshot();
    const auto s = frame.sourceInfo(b.sourceName);
    const bool word = s["type"] == "uint16";
    m_conversion->setRowVisible(m_rawCodes, word || !m_rawCodes->text().isEmpty());
    m_conversion->setRowVisible(m_states, !word || !m_states->text().isEmpty());
    m_description->setText(s["description"].toString());
    const auto raw = s.isEmpty() ? QVariant() : frame.readValue(b.sourceName);
    const auto* ch = currentView() ? currentView()->channel(b.objectId, b.propertyName) : nullptr;
    const auto actual = b.toComponent(raw);
    const auto label = [&](const QVariant& x) {
        return ch ? ch->label(x) : x.toString();
    };
    QString address = s["type"].toString() + tr(" · байт %1").arg(s["offset"].toInt());
    if (s["type"] == "bit")
        address += tr(" · бит %1 · длина %2").arg(s["bitOffset"].toInt()).arg(s["bitLength"].toInt());
    m_value->setText(s.isEmpty() ? QString()
                                 : address + "\n"
                + (raw.isValid() ? tr("Ячейка %1   →   Прибор %2")
                                       .arg(raw.toString(), actual.isValid() ? label(actual) : tr("нет кода"))
                                 : tr("Нет входящего кадра")));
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
    m_preview->setStyleSheet(error.isEmpty() ? "color:#78e1ed" : "color:#ffb19b");
    m_save->setEnabled(error.isEmpty());
}
