#pragma once
#include "uitexts.h"

#include <QDialog>

class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QPushButton;
class QSpinBox;
class QTableWidget;
class PanelScenario;
class SimplifiedCabView;

class ScenarioEditor : public QDialog {
    Q_OBJECT
public:
    void retranslateUi();
    ScenarioEditor(PanelScenario* scenario, SimplifiedCabView* view, QWidget* parent);
    void edit(const QString& id = {}, const QString& key = {});
    bool mayDiscard();

private:
    UiTexts m_texts{staticMetaObject};
    PanelScenario* const m_scenario;
    SimplifiedCabView* const m_view;
    QTableWidget* m_table;
    QComboBox *m_object, *m_channel, *m_position;
    QSpinBox* m_delay;
    QDoubleSpinBox* m_number;
    QLabel *m_summary, *m_hint, *m_empty;
    QPushButton *m_up, *m_down, *m_remove, *m_update, *m_play, *m_record;
    void refresh(int row);
    void selectStep(int row);
    void populateChannels();
    void populateValues();
    void commitStep(bool append);
    bool save();
    void start(bool record);
};
