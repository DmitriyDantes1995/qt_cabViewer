#pragma once
#include "uitexts.h"
#include "modeldatabridge.h"

class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;

class BindingEditorWidget final : public QWidget {
    Q_OBJECT
public:
    void retranslateUi();
    BindingEditorWidget(ModelDataBridge* bridge, QWidget* parent);
    void edit(const QString& view, const QString& id, const QString& property = {});
    void refreshValue();

    void chooseSource();
    void setMapState(bool loading, bool available, const QString& error);
signals:
    void saveRequested(BindingManager* document, const PropertyBinding& binding);
    void removeRequested(BindingManager* document, const QString& id, const QString& property);
    void inspectRequested();
    void mapRequested();
    void panelRequested();
    void selected(const QString& view, const QString& id, const QString& prop);

private:
    UiTexts m_texts{staticMetaObject};
    bool eventFilter(QObject* watched, QEvent* event) override;
    void refreshOverview(int previewIndex = -1);
    void populateViews(const QString& name);
    void populateObjects(const QString& id);
    void populateProperties(const QString& property);
    void updatePath();
    void loadObjects(const QString& id, const QString& property);
    void loadProperties(const QString& property);
    void loadBinding();
    void updateDraft();
    PropertyBinding readFields(QString& error) const;
    SimplifiedCabView* currentView() const;

    ModelDataBridge* m_bridge;
    BindingManager* manager() const { return m_bridge->bindingsForView(currentView()); }
    QComboBox *m_view, *m_id, *m_property;
    QLineEdit *m_states, *m_scale, *m_rawCodes;
    class QFormLayout* m_conversion;
    QWidget* m_parameters;
    QImage m_scene;
    QLabel *m_image, *m_identity, *m_actual;
    QLabel *m_source, *m_description, *m_status, *m_value, *m_preview, *m_address, *m_path;
    QPushButton *m_map, *m_pick, *m_remove, *m_reset, *m_save;
    PropertyBinding m_draft;
    QString m_catalogError;
};
