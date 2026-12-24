#pragma once
#include "uitexts.h"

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
    void retranslateUi();
    explicit SelfCheckWidget(ModelDataBridge* bridge);
    void setContext(const QString& activeView, int index, bool offline);
    void setAppearance(const QVariantMap& colors);
    QLineEdit* searchField() const { return m_search; }
    bool canStart() const;
    void start();
    void showResults();
    const PanelCheck::Report& report() const { return m_report; }
    QString scope() const;
    void stop();
    void setScenarioFiles(const QStringList& files);
    QString saveReport(const QString& path) const;
    QString compareWith(const QString& path);
signals:
    void contextChanged();
    void editRequested(const QString& id, const QString& key, const QString& view);
    void panelRequested(const QString& id, const QString& key, const QString& view);
private:
    UiTexts m_texts{staticMetaObject};
    void reloadPanels();
    void reset();
    void display();
    void exportReport(bool html);
    void filter();
    void select();
    ModelDataBridge* m_bridge;
    QMap<QString, QString> m_views; // Portable panel key -> window name for navigation.
    QString m_activeView, m_filePanel;
    ReadRanet::Snapshot m_catalog;
    int m_index = -1;
    bool m_offline = false;
    PanelCheck* m_run = nullptr;
    PanelCheck::Report m_report;
    QStringList m_files;
    QJsonObject m_lastRun;
    QPushButton *m_pick, *m_clear, *m_export, *m_compare;
    QLabel *m_delta;
    QLabel *m_summary, *m_hint, *m_empty, *m_details;
    QLineEdit* m_search;
    QTableWidget* m_table;
    QProgressBar* m_progress;
    QPushButton *m_start, *m_edit, *m_show;
    QButtonGroup* m_filters;
    QVariantMap m_colors;
};
