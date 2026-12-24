#pragma once
#include "uitexts.h"
#include <QWidget>
#include <QImage>
#include <QVariantMap>

class ModelDataBridge;
class SelfCheckWidget;
class CommandLogModel;
class PanelInspectorModel;
class SimplifiedCabView;
class QTableView;
class QFrame;
class QLineEdit;
class QButtonGroup;
class QLabel;
class QPushButton;
class QTimer;
class QVBoxLayout;
class QBoxLayout;
class QComboBox;
class QScrollArea;

class PanelInspectorWidget final : public QWidget {
    Q_OBJECT
public:
    void retranslateUi();
    explicit PanelInspectorWidget(ModelDataBridge* bridge, QWidget* parent = nullptr, SelfCheckWidget* checks = nullptr);
    void setView(SimplifiedCabView* view, bool multiple = false);
    void limitToPanel();
    void selectProperty(const QString& id, const QString& key);
    void showOverview();
    void setMapState(bool loading, bool available, const QString& error);
    void setAppearance(const QVariantMap& colors);
    QLineEdit* searchField();

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;
signals:
    void mapRequested();
    void viewRequested(const QString& name);
    void panelRequested(const QString& id, const QString& property, const QString& viewName);
    void editRequested(const QString& id, const QString& property, const QString& viewName);

private:
    UiTexts m_texts{staticMetaObject};
    QWidget* createOverview(QPushButton* checksTab);
    void updateOverview();
    void updateOverviewStatus();
    QPushButton* m_overview = nullptr;
    QLabel *m_status, *m_badge, *m_statusDetail, *m_checkScope, *m_result;
    QPushButton *m_checkNow, *m_report, *m_map;
    QVBoxLayout* m_problems;
    bool m_loading = false;
    QString m_mapError;
    QTableView* m_table;
    ModelDataBridge* m_bridge;
    PanelInspectorModel* m_model;
    QString m_restoreId, m_restoreKey, m_restoreView;
    void selectRow(int row);
    void sizeSignalColumns();
    void setupInspector(QVBoxLayout* layout);
    void showDetails(int row);
    void updatePreview();
    void updateSummary();
    void updateAuditStatus();
    QFrame* m_auditBanner;
    QLabel *m_auditTitle, *m_auditDetail;
    QPushButton* m_auditMap;
    QButtonGroup* m_filters;
    QLineEdit *m_search, *m_commandSearch;
    QPushButton *m_signals, *m_journal, *m_more;
    QComboBox* m_cabin;
    QBoxLayout* m_head;
    QScrollArea* m_details;
    QLabel *m_instrument, *m_property, *m_preview, *m_source, *m_metadata, *m_advice;
    QHash<QString, QImage> m_previews;
    int m_detailRow = -1;
    SelfCheckWidget* m_checks;
    CommandLogModel* m_log;
    void setupJournal(QVBoxLayout* page);
    void updateSelection();
    QLabel *m_summary, *m_empty;
    QPushButton *m_edit, *m_panel;
    QTimer* m_timer;
};
