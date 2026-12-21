#pragma once
#include <QWidget>
#include <QVariantList>

class QTableWidget;
class QLineEdit;
class QComboBox;
class QLabel;

class PanelInspectorWidget final : public QWidget {
    Q_OBJECT
public:
    explicit PanelInspectorWidget(QWidget* parent = nullptr);
    void setRows(const QVariantList& rows);
signals:
    void refreshRequested();
    void editRequested(const QString& id, const QString& property);

private:
    QTableWidget* m_table;
    QComboBox* m_filter;
    QLineEdit* m_search;
    QLabel* m_summary;
};
