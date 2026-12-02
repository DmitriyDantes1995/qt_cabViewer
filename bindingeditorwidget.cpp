#include "bindingeditorwidget.h"

#include <QComboBox>
#include <QPushButton>
#include <QVBoxLayout>
#include <QLabel>
#include <QVariantMap>
#include <QLineEdit>
#include <QListWidget>
#include "QHBoxLayout"
#include <QSignalBlocker>

BindingEditorWidget::BindingEditorWidget(QWidget* parent)
    : QWidget(parent)
{
    QVBoxLayout* layout = new QVBoxLayout(this);

    QHBoxLayout* topLayout = new QHBoxLayout();
    layout->addLayout(topLayout);

    // ===== Column 1: RMP Sources =====
    QVBoxLayout* sourceLayout = new QVBoxLayout();
    topLayout->addLayout(sourceLayout, 2);

    sourceLayout->addWidget(new QLabel("Ranet Source"));
    sourceLayout->addWidget(new QLabel("Loaded RMP"));

    m_rmpFilesList = new QListWidget(this);
    m_rmpFilesList->setMaximumHeight(90);
    sourceLayout->addWidget(m_rmpFilesList);

    connect(m_rmpFilesList, &QListWidget::currentItemChanged,
            this, [this](QListWidgetItem* current, QListWidgetItem*) {
                if (!current)
                    return;

                m_selectedRmpFile = current->data(Qt::UserRole).toString();
                refreshSources();
            });

    m_sourceSearch = new QLineEdit(this);
    m_sourceSearch->setPlaceholderText("Search Ranet source...");
    sourceLayout->addWidget(m_sourceSearch);

    m_sourceList = new QListWidget(this);
    m_sourceList->setMinimumHeight(260);
    sourceLayout->addWidget(m_sourceList);

    m_liveValueLabel = new QLabel("Value: -", this);
    m_liveValueLabel->setWordWrap(true);
    sourceLayout->addWidget(m_liveValueLabel);

    // ===== Column 2: Objects =====
    QVBoxLayout* objectLayout = new QVBoxLayout();
    topLayout->addLayout(objectLayout, 1);

    objectLayout->addWidget(new QLabel("Object ID"));

    m_objectSearch = new QLineEdit(this);
    m_objectSearch->setPlaceholderText("Search object id...");
    objectLayout->addWidget(m_objectSearch);

    m_objectList = new QListWidget(this);
    m_objectList->setMinimumHeight(260);
    objectLayout->addWidget(m_objectList);

    // ===== Column 3: Properties =====
    QVBoxLayout* propertyLayout = new QVBoxLayout();
    topLayout->addLayout(propertyLayout, 1);

    propertyLayout->addWidget(new QLabel("Custom Property"));

    m_propertyList = new QListWidget(this);
    m_propertyList->setMinimumHeight(260);
    propertyLayout->addWidget(m_propertyList);

    propertyLayout->addStretch();

    m_refreshButton = new QPushButton("Refresh", this);
    layout->addWidget(m_refreshButton);

    connect(m_refreshButton, &QPushButton::clicked,
            this, [this]() {
                emit refreshRequested();
            });

    // ===== Actions =====
    m_addButton = new QPushButton("Add / Update Binding", this);
    layout->addWidget(m_addButton);
    m_addButton->setEnabled(false);

    layout->addWidget(new QLabel("Current Bindings"));

    m_bindingsList = new QListWidget(this);
    m_bindingsList->setMinimumHeight(180);
    layout->addWidget(m_bindingsList);

    m_removeButton = new QPushButton("Remove Selected Binding", this);
    layout->addWidget(m_removeButton);

    m_statusLabel = new QLabel(this);
    m_statusLabel->setWordWrap(true);
    layout->addWidget(m_statusLabel);

    layout->addWidget(new QLabel("Loaded Scenes"));

    m_cabViewsList = new QListWidget(this);
    m_cabViewsList->setMinimumHeight(80);
    layout->addWidget(m_cabViewsList);

    connect(m_cabViewsList, &QListWidget::currentItemChanged,
            this, [this](QListWidgetItem* current, QListWidgetItem*) {
                const QString viewName = current
                    ? current->data(Qt::UserRole).toString()
                    : QString();
                if (viewName != m_selectedCabViewName) {
                    m_selectedCabViewName = viewName;
                    emit selectedCabViewChanged(viewName);
                }
            });

    // ===== Connections =====
    connect(m_objectList, &QListWidget::currentItemChanged,
            this, [this](QListWidgetItem* current, QListWidgetItem*) {
                const QString objectId = current
                    ? current->data(Qt::UserRole).toString()
                    : QString();
                if (objectId != m_selectedObjectId) {
                    m_selectedObjectId = objectId;
                    emit selectedObjectChanged(objectId);
                }
                updatePropertiesForSelectedObject();
            });

    connect(m_bindingsList, &QListWidget::itemClicked,
            this, [this](QListWidgetItem* item) {
                if (!item)
                    return;

                QString sourceName = item->data(Qt::UserRole).toString();
                QString objectId = item->data(Qt::UserRole + 1).toString();
                QString propertyName = item->data(Qt::UserRole + 2).toString();

                if (sourceName.isEmpty() || objectId.isEmpty() || propertyName.isEmpty())
                    return;

                for (int i = 0; i < m_sourceList->count(); ++i) {
                    QListWidgetItem* sourceItem = m_sourceList->item(i);

                    if (sourceItem && sourceItem->data(Qt::UserRole).toString() == sourceName) {
                        m_sourceList->setCurrentItem(sourceItem);
                        break;
                    }
                }

                for (int i = 0; i < m_objectList->count(); ++i) {
                    QListWidgetItem* objectItem = m_objectList->item(i);

                    if (objectItem && objectItem->data(Qt::UserRole).toString() == objectId) {
                        m_objectList->setCurrentItem(objectItem);
                        break;
                    }
                }

                updatePropertiesForSelectedObject();

                for (int i = 0; i < m_propertyList->count(); ++i) {
                    QListWidgetItem* propertyItem = m_propertyList->item(i);

                    if (propertyItem && propertyItem->data(Qt::UserRole).toString() == propertyName) {
                        m_propertyList->setCurrentItem(propertyItem);
                        break;
                    }
                }

            });

    connect(m_objectSearch, &QLineEdit::textChanged,
            this, &BindingEditorWidget::refreshObjects);

    connect(m_sourceSearch, &QLineEdit::textChanged,
            this, &BindingEditorWidget::refreshSources);

    connect(m_removeButton, &QPushButton::clicked, this, [this]() {
        QListWidgetItem* item = m_bindingsList->currentItem();

        if (!item)
            return;

        QString objectId = item->data(Qt::UserRole + 1).toString();
        QString propertyName = item->data(Qt::UserRole + 2).toString();

        if (objectId.isEmpty() || propertyName.isEmpty())
            return;

        emit removeRequested(objectId, propertyName);
    });

    connect(m_addButton, &QPushButton::clicked, this, [this]() {
        emit addOrUpdateRequested(
            m_sourceList->currentItem()
                ? m_sourceList->currentItem()->data(Qt::UserRole).toString()
                : QString(),
            m_objectList->currentItem()
                ? m_objectList->currentItem()->data(Qt::UserRole).toString()
                : QString(),
            m_propertyList->currentItem()
                ? m_propertyList->currentItem()->data(Qt::UserRole).toString()
                : QString()
            );
    });

    connect(m_sourceList, &QListWidget::currentItemChanged,
            this, [this](QListWidgetItem*, QListWidgetItem*) {
                updateAddButtonState();
            });

    connect(m_objectList, &QListWidget::currentItemChanged,
            this, [this](QListWidgetItem*, QListWidgetItem*) {
                updateAddButtonState();
            });

    connect(m_propertyList, &QListWidget::currentItemChanged,
            this, [this](QListWidgetItem*, QListWidgetItem*) {
                updateAddButtonState();
            });
}

void BindingEditorWidget::setSources(const QVariantList& sources)
{
    m_sources = sources;
    refreshSources();
}

void BindingEditorWidget::setObjects(const QVariantList& objects)
{
    m_objects = objects;
    refreshObjects();
}

void BindingEditorWidget::setBindings(const QVariantList& bindings)
{
    m_bindingsList->clear();

    for (const QVariant& itemVar : bindings) {
        QVariantMap item = itemVar.toMap();

        QString source = item["source"].toString();
        QString objectId = item["objectId"].toString();
        QString property = item["property"].toString();

        if (source.isEmpty() || objectId.isEmpty() || property.isEmpty())
            continue;

        QListWidgetItem* listItem = new QListWidgetItem(
            source + " -> " + objectId + "." + property
            );

        listItem->setData(Qt::UserRole, source);
        listItem->setData(Qt::UserRole + 1, objectId);
        listItem->setData(Qt::UserRole + 2, property);

        m_bindingsList->addItem(listItem);
    }
}

void BindingEditorWidget::updatePropertiesForSelectedObject()
{
    m_propertyList->clear();

    QString selectedId = m_objectList->currentItem()
                             ? m_objectList->currentItem()->data(Qt::UserRole).toString()
                             : QString();

    for (const QVariant& itemVar : m_objects) {
        QVariantMap item = itemVar.toMap();

        if (item["id"].toString() != selectedId)
            continue;

        QVariantList properties = item["properties"].toList();

        for (const QVariant& propVar : properties) {
            QVariantMap prop = propVar.toMap();
            QString name = prop["name"].toString();

            if (!name.isEmpty()) {
                QListWidgetItem* listItem = new QListWidgetItem(prop.value("displayName", name).toString());
                listItem->setData(Qt::UserRole, name);
                m_propertyList->addItem(listItem);
                updateAddButtonState();
            }
        }

        break;
    }
}

void BindingEditorWidget::refreshSources()
{
    QString filter = m_sourceSearch->text().trimmed();


    m_sourceList->clear();

    for (const QVariant& itemVar : m_sources) {
        QVariantMap item = itemVar.toMap();
        QString name = item["name"].toString();
        QString type = item["type"].toString();
        QString description = item["description"].toString();
        QString rmpFileName = item["rmpFileName"].toString();
        int offset = item["offset"].toInt();
        int bitOffset = item["bitOffset"].toInt();

        if (name.isEmpty())
            continue;

        if (!m_selectedRmpFile.isEmpty() && rmpFileName != m_selectedRmpFile) {
            continue;
        }

        QString searchable = name + " " + description + " " + type + " " + QString::number(offset);

        if (!filter.isEmpty() &&
            !searchable.contains(filter, Qt::CaseInsensitive)) {
            continue;
        }

        QString label = name;

        if (!description.isEmpty()) {
            label += " — " + description;
        }

        label += " [" + type + "] offset: " + QString::number(offset);

        QListWidgetItem* listItem = new QListWidgetItem(label);
        listItem->setData(Qt::UserRole, name);
        listItem->setData(Qt::UserRole + 1, item);
        m_sourceList->addItem(listItem);
    }
}

void BindingEditorWidget::refreshObjects()
{
    QString filter = m_objectSearch->text().trimmed();

    QString previous = m_objectList->currentItem()
                           ? m_objectList->currentItem()->data(Qt::UserRole).toString()
                           : QString();

    const QSignalBlocker blocker(m_objectList);
    m_objectList->clear();

    for (const QVariant& itemVar : m_objects) {
        QVariantMap item = itemVar.toMap();

        QString id = item["id"].toString();
        QString type = item["type"].toString();
        QString subtype = item["subtype"].toString();

        if (id.isEmpty())
            continue;

        QString searchable = id + " " + type + " " + subtype;

        if (!filter.isEmpty() &&
            !searchable.contains(filter, Qt::CaseInsensitive)) {
            continue;
        }

        QString label = id;

        if (!subtype.isEmpty()) {
            label += " [" + subtype + "]";
        }

        QListWidgetItem* listItem = new QListWidgetItem(label);
        listItem->setData(Qt::UserRole, id);
        m_objectList->addItem(listItem);
    }

    for (int i = 0; i < m_objectList->count(); ++i) {
        QListWidgetItem* item = m_objectList->item(i);

        if (item && item->data(Qt::UserRole).toString() == previous) {
            m_objectList->setCurrentItem(item);
            break;
        }
    }

    updatePropertiesForSelectedObject();

    const QString selectedId = m_objectList->currentItem()
        ? m_objectList->currentItem()->data(Qt::UserRole).toString()
        : QString();
    if (selectedId != m_selectedObjectId) {
        m_selectedObjectId = selectedId;
        emit selectedObjectChanged(selectedId);
    }
}

void BindingEditorWidget::setStatusText(const QString& text, bool ok)
{
    m_statusLabel->setText(text);

    if (ok) {
        m_statusLabel->setStyleSheet("color: #7CFC98;");
    } else {
        m_statusLabel->setStyleSheet("color: #ff7777;");
    }
}
void BindingEditorWidget::setCabViews(const QVariantList& views)
{
    const QString previous = selectedCabViewName();
    const QSignalBlocker blocker(m_cabViewsList);
    m_cabViewsList->clear();

    for (const QVariant& itemVar : views) {
        QVariantMap item = itemVar.toMap();

        QString name = item["name"].toString();
        QString scenePath = item["scenePath"].toString();
        int objectCount = item["objectCount"].toInt();

        QString label = name + " | objects: " + QString::number(objectCount);

        if (!scenePath.isEmpty()) {
            label += " | " + scenePath;
        }

        QListWidgetItem* listItem = new QListWidgetItem(label);
        listItem->setData(Qt::UserRole, name);
        m_cabViewsList->addItem(listItem);

    }

    for (int i = 0; i < m_cabViewsList->count(); ++i) {
        QListWidgetItem* item = m_cabViewsList->item(i);
        if (item && item->data(Qt::UserRole).toString() == previous) {
            m_cabViewsList->setCurrentItem(item);
            break;
        }
    }

    if (!m_cabViewsList->currentItem() && m_cabViewsList->count() > 0)
        m_cabViewsList->setCurrentRow(0);

    const QString selected = selectedCabViewName();
    if (selected != m_selectedCabViewName) {
        m_selectedCabViewName = selected;
        emit selectedCabViewChanged(selected);
    }
}
void BindingEditorWidget::setBindingStatuses(const QVariantList& statuses)
{
    m_bindingsList->clear();

    for (const QVariant& statusVar : statuses) {
        QVariantMap status = statusVar.toMap();

        QString source = status["source"].toString();
        QString objectId = status["objectId"].toString();
        QString property = status["property"].toString();

        QVariantList views = status["views"].toList();

        QStringList okViews;
        QStringList missingViews;

        for (const QVariant& viewVar : views) {
            QVariantMap view = viewVar.toMap();

            QString viewName = view["viewName"].toString();
            bool ok = view["ok"].toBool();
            QString message = view["message"].toString();

            if (ok) {
                okViews << viewName;
            } else {
                missingViews << viewName + " (" + message + ")";
            }
        }

        QString label = QString("%1 -> %2.%3")
                            .arg(source)
                            .arg(objectId)
                            .arg(property);

        if (!okViews.isEmpty()) {
            label += " | OK: " + okViews.join(", ");
        }

        if (!missingViews.isEmpty()) {
            label += " | Missing: " + missingViews.join(", ");
        }

        m_bindingsList->addItem(label);
    }
}

void BindingEditorWidget::setBindingStatusesForSelectedView(const QVariantList& statuses)
{
    m_bindingsList->clear();

    for (const QVariant& statusVar : statuses) {
        QVariantMap status = statusVar.toMap();

        QString source = status["source"].toString();
        QString objectId = status["objectId"].toString();
        QString property = status["property"].toString();
        QString message = status["message"].toString();
        bool ok = status["ok"].toBool();
        if (!ok)
            continue;

        QString label = QString("%1 -> %2.%3 | %4")
                            .arg(source)
                            .arg(objectId)
                            .arg(property)
                            .arg(message);

        QListWidgetItem* item = new QListWidgetItem(label);

        item->setData(Qt::UserRole, source);
        item->setData(Qt::UserRole + 1, objectId);
        item->setData(Qt::UserRole + 2, property);

        m_bindingsList->addItem(item);
    }
}
QString BindingEditorWidget::selectedCabViewName() const
{
    return m_cabViewsList->currentItem()
    ? m_cabViewsList->currentItem()->data(Qt::UserRole).toString()
    : QString();
}
void BindingEditorWidget::setLiveValue(const QString& sourceName, const QVariant& value)
{
    QVariantMap info = selectedSourceInfo();

    QString type = info["type"].toString();
    int offset = info["offset"].toInt();
    int bitOffset = info["bitOffset"].toInt();

    QString text;
    text += "Selected Source:\n";
    text += sourceName + "\n";
    text += "Type: " + type + "\n";
    text += "Offset: " + QString::number(offset);

    if (type == "bit") {
        text += " bit: " + QString::number(bitOffset);
    }

    text += "\n";

    if (!value.isValid()) {
        text += "Value: invalid";
    } else {
        text += "Value: " + value.toString();
    }

    m_liveValueLabel->setText(text);
}

QString BindingEditorWidget::selectedSourceName() const
{
    return m_sourceList->currentItem()
    ? m_sourceList->currentItem()->data(Qt::UserRole).toString()
    : QString();
}

QVariantMap BindingEditorWidget::selectedSourceInfo() const
{
    return m_sourceList->currentItem()
    ? m_sourceList->currentItem()->data(Qt::UserRole + 1).toMap()
    : QVariantMap();
}
void BindingEditorWidget::updateAddButtonState()
{
    bool hasSource = m_sourceList->currentItem() != nullptr;
    bool hasObject = m_objectList->currentItem() != nullptr;
    bool hasProperty = m_propertyList->currentItem() != nullptr;

    m_addButton->setEnabled(hasSource && hasObject && hasProperty);
}
void BindingEditorWidget::setRmpFiles(const QStringList& files)
{
    m_rmpFilesList->clear();

    QListWidgetItem* allItem = new QListWidgetItem("All RMP files");
    allItem->setData(Qt::UserRole, "");
    m_rmpFilesList->addItem(allItem);

    for (const QString& fileName : files) {
        QListWidgetItem* item = new QListWidgetItem(fileName);
        item->setData(Qt::UserRole, fileName);
        m_rmpFilesList->addItem(item);
    }

    m_rmpFilesList->setCurrentRow(0);
}
QString BindingEditorWidget::selectedObjectId() const
{
    return m_selectedObjectId;
}
