#pragma once
#include "modeldatabridge.h"

class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;

class BindingEditorWidget final : public QWidget {
    Q_OBJECT
public:
    BindingEditorWidget(ModelDataBridge* bridge, BindingManager* manager, QWidget* parent);
    void edit(const QString& view, const QString& id, const QString& property = {});
    void refreshValue();

signals:
    void saveRequested(const PropertyBinding& binding);
    void removeRequested(const QString& id, const QString& property);
    void inspectRequested();
    void panelRequested();
    void selected(const QString& view, const QString& id, const QString& prop);

private:
    void loadObjects(const QString& id, const QString& property);
    void loadProperties(const QString& property);
    void loadBinding();
    void filterSources(const QString& preferred);
    PropertyBinding draft(QString& error) const;
    SimplifiedCabView* currentView() const;

    ModelDataBridge* m_bridge;
    BindingManager* m_manager;
    QComboBox *m_view, *m_id, *m_property, *m_file, *m_access, *m_source;
    QLineEdit *m_search, *m_states, *m_scale, *m_rawCodes;
    class QFormLayout* m_conversion;
    QLabel *m_description, *m_value, *m_preview, *m_path;
    QPushButton *m_remove, *m_save;
    QVariantList m_sources;
};
