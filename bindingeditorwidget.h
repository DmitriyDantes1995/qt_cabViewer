#pragma once

#include <QWidget>
#include <QVariantList>
#include <QListWidget>
#include <QColor>

class QLineEdit;
class QComboBox;
class QPushButton;
class QLabel;
class QListWidget;

class BindingEditorWidget : public QWidget
{
    Q_OBJECT

public:
    explicit BindingEditorWidget(QWidget* parent = nullptr);

    void setSources(const QVariantList& sources);
    void setObjects(const QVariantList& objects);
    void setBindings(const QVariantList& bindings);
    void setStatusText(const QString& text, bool ok);
    void setCabViews(const QVariantList& views);
    void setBindingStatuses(const QVariantList& statuses);
    void setBindingStatusesForSelectedView(const QVariantList& statuses);
    QString selectedCabViewName() const;
    QString selectedObjectId() const;
    void setLiveValue(const QString& sourceName, const QVariant& value);
    QString selectedSourceName() const;
    QVariantMap selectedSourceInfo() const;
    void setRmpFiles(const QStringList& files);

signals:
    void addOrUpdateRequested(QString sourceName,
                              QString objectId,
                              QString propertyName);
    void removeRequested(QString objectId, QString propertyName);
    void selectedCabViewChanged(QString viewName);
    void selectedObjectChanged(const QString& objectId);
    void refreshRequested();


private:
    QPushButton* m_addButton = nullptr;
    QPushButton* m_removeButton = nullptr;
    QLineEdit* m_sourceSearch = nullptr;
    QVariantList m_sources;
    QVariantList m_objects;
    QListWidget* m_bindingsList = nullptr;
    QLineEdit* m_objectSearch = nullptr;
    QLabel* m_statusLabel = nullptr;
    QListWidget* m_sourceList = nullptr;
    QListWidget* m_objectList = nullptr;
    QListWidget* m_propertyList = nullptr;
    QListWidget* m_cabViewsList = nullptr;
    QPushButton* m_refreshButton = nullptr;
    QLabel* m_liveValueLabel = nullptr;
    QVariantMap m_selectedSourceInfo;
    QListWidget* m_rmpFilesList = nullptr;
    QString m_selectedRmpFile;
    QString m_selectedObjectId;
    QString m_selectedCabViewName;

    void updateAddButtonState();
    void refreshObjects();
    void refreshSources();
    void updatePropertiesForSelectedObject();
};
