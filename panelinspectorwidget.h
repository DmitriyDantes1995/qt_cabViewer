#pragma once

#include <QWidget>
#include <QVariantList>

class QTableWidget;
class QPushButton;

class PanelInspectorWidget : public QWidget
{
    Q_OBJECT

public:
    explicit PanelInspectorWidget(QWidget* parent = nullptr);

    void setRows(const QVariantList& rows);

signals:
    void refreshRequested();

private:
    QTableWidget* m_table = nullptr;
    QPushButton* m_refreshButton = nullptr;
};