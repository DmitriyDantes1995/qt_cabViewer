#pragma once
#include <QWidget>
#include <QVariantMap>

class ModelDataBridge;
class SelfCheckWidget;
class CommandLogModel;
class PanelInspectorModel;
class SimplifiedCabView;
class QTableView;
class QLineEdit;
class QButtonGroup;
class QLabel;
class QPushButton;
class QTimer;
class QVBoxLayout;

class PanelInspectorWidget final : public QWidget {
    Q_OBJECT
public:
    explicit PanelInspectorWidget(ModelDataBridge* bridge, QWidget* parent = nullptr, SelfCheckWidget* checks = nullptr);
    void setView(SimplifiedCabView* view);
    void selectProperty(const QString& id, const QString& key);
    void showProblems();
    void setAppearance(const QVariantMap& colors);
    QLineEdit* searchField() const;

protected:
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;
signals:
    void panelRequested(const QString& id, const QString& property);
    void editRequested(const QString& id, const QString& property);

private:
    QTableView* m_table;
    PanelInspectorModel* m_model;
    QString m_restoreId, m_restoreKey;
    void selectRow(int row);
    void updateSummary();
    QButtonGroup* m_filters;
    QLineEdit *m_search, *m_commandSearch;
    QPushButton *m_signals, *m_journal;
    SelfCheckWidget* m_checks;
    CommandLogModel* m_log;
    void setupJournal(QVBoxLayout* page);
    void updateSelection();
    QLabel *m_summary, *m_selection, *m_empty, *m_help;
    QPushButton *m_edit, *m_panel;
    QTimer* m_timer;
};
