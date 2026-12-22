#pragma once

#include "panelcheck.h"

class QPushButton;
class QTableWidget;
class QLineEdit;
class QProgressBar;
class QLabel;
class QButtonGroup;

class SelfCheckWidget final : public QWidget {
    Q_OBJECT
public:
    explicit SelfCheckWidget(ModelDataBridge* bridge);
    void setContext(SimplifiedCabView* panel, int index, bool offline);
    void setAppearance(const QVariantMap& colors);
    QLineEdit* searchField() const { return m_search; }
    void stop();
signals:
    void editRequested(const QString& id, const QString& key);
    void panelRequested(const QString& id, const QString& key);
private:
    void reset();
    void start();
    void display();
    void filter();
    void select();
    ModelDataBridge* m_bridge;
    QPointer<SimplifiedCabView> m_panel;
    ReadRanet::Snapshot m_catalog;
    int m_index = -1;
    bool m_offline = false;
    PanelCheck* m_run = nullptr;
    PanelCheck::Report m_report;
    QLabel *m_summary, *m_hint, *m_empty, *m_details;
    QLineEdit* m_search;
    QTableWidget* m_table;
    QProgressBar* m_progress;
    QPushButton *m_start, *m_edit, *m_show;
    QButtonGroup* m_filters;
    QVariantMap m_colors;
};
