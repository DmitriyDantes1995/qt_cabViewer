#include "panelinspectorwidget.h"

#include <QTableWidget>
#include <QHeaderView>
#include <QPushButton>
#include <QVBoxLayout>
#include <QVariantMap>

PanelInspectorWidget::PanelInspectorWidget(QWidget* parent)
    : QWidget(parent)
{
    QVBoxLayout* layout = new QVBoxLayout(this);

    m_refreshButton = new QPushButton("Refresh", this);
    layout->addWidget(m_refreshButton);

    m_table = new QTableWidget(this);
    m_table->setColumnCount(5);
    m_table->setHorizontalHeaderLabels({
        "Object ID",
        "Property",
        "Ranet Source",
        "Live Value",
        "Status"
    });

    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);

    layout->addWidget(m_table);

    connect(m_refreshButton, &QPushButton::clicked,
            this, &PanelInspectorWidget::refreshRequested);
}

void PanelInspectorWidget::setRows(const QVariantList& rows)
{
    m_table->setRowCount(rows.size());

    for (int i = 0; i < rows.size(); ++i) {
        QVariantMap row = rows[i].toMap();

        m_table->setItem(i, 0, new QTableWidgetItem(row["objectId"].toString()));
        m_table->setItem(i, 1, new QTableWidgetItem(row["property"].toString()));
        m_table->setItem(i, 2, new QTableWidgetItem(row["source"].toString()));
        m_table->setItem(i, 3, new QTableWidgetItem(row["value"].toString()));
        m_table->setItem(i, 4, new QTableWidgetItem(row["status"].toString()));
    }
}