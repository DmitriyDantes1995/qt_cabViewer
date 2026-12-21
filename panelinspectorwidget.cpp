#include "panelinspectorwidget.h"
#include <QVBoxLayout>
#include <QComboBox>
#include <QHeaderView>
#include <QLineEdit>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QTimer>

PanelInspectorWidget::PanelInspectorWidget(QWidget* parent)
    : QWidget(parent)
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(22, 16, 22, 18);
    auto* head = new QHBoxLayout;
    layout->addLayout(head);
    auto* title = new QLabel(tr("Инспектор"));
    title->setObjectName("heading");
    head->addWidget(title);
    m_summary = new QLabel;
    head->addWidget(m_summary);
    head->addStretch();
    m_search = new QLineEdit;
    m_search->setObjectName("inspectSearch");
    m_search->setPlaceholderText(tr("Прибор, сигнал, адрес или свойство"));
    m_search->setMinimumWidth(255);
    head->addWidget(m_search);
    m_filter = new QComboBox;
    m_filter->setObjectName("inspectFilter");
    m_filter->addItems(
        { tr("Все свойства"), tr("С привязкой"), tr("Без привязки"), tr("Запись"), tr("Ошибки") });
    head->addWidget(m_filter);
    auto* edit = new QPushButton(tr("К привязке ↗"));
    head->addWidget(edit);
    m_table = new QTableWidget(0, 7);
    m_table->setHorizontalHeaderLabels({ tr("Компонент"), tr("Свойство"), tr("Сигнал РАНЕТ"), tr("Байт.бит"),
        tr("Значение"), tr("На панели"), tr("Статус") });
    m_table->verticalHeader()->hide();
    m_table->verticalHeader()->setDefaultSectionSize(35);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setShowGrid(false);
    m_table->setAlternatingRowColors(true);
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->setColumnWidth(0, 210);
    m_table->setColumnWidth(1, 145);
    m_table->setColumnWidth(2, 180);
    m_table->setColumnWidth(3, 85);
    m_table->setColumnWidth(4, 102);
    m_table->setColumnWidth(5, 120);
    layout->addWidget(m_table, 1);
    connect(m_filter, &QComboBox::currentIndexChanged, this, &PanelInspectorWidget::refreshRequested);
    connect(m_search, &QLineEdit::textChanged, this, &PanelInspectorWidget::refreshRequested);
    connect(m_table, &QTableWidget::cellDoubleClicked, edit, &QPushButton::click);
    connect(edit, &QPushButton::clicked, this, [this] {
        const int row = m_table->currentRow();
        if (row >= 0)
            emit editRequested(
                m_table->item(row, 0)->data(Qt::UserRole).toString(), m_table->item(row, 1)->text());
    });
    auto* timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, [this] {
        if (isVisible())
            emit refreshRequested();
    });
    timer->start(300);
}

void PanelInspectorWidget::setRows(const QVariantList& rows)
{
    const QString query = m_search->text().trimmed();
    int n = 0, errors = 0;
    m_table->setUpdatesEnabled(false);
    for (const auto& item : rows) {
        const auto data = item.toMap();
        const QString id = data["objectId"].toString(), source = data["source"].toString();
        const bool error = data["error"].toBool();
        errors += error;
        const int mode = m_filter->currentIndex();
        if ((mode == 1 && source.isEmpty()) || (mode == 2 && !source.isEmpty())
            || (mode == 3 && !data["write"].toBool()) || (mode == 4 && !error))
            continue;
        const QStringList cells { data["name"].toString(), data["property"].toString(), source,
            data["address"].toString(), data["value"].toString(), data["panel"].toString(),
            data["status"].toString() };
        if (!(id + " " + cells.mid(0, 4).join(" ")).contains(query, Qt::CaseInsensitive))
            continue;
        if (n == m_table->rowCount())
            m_table->insertRow(n);
        for (int col = 0; col < cells.size(); ++col) {
            auto* cell = m_table->item(n, col);
            if (!cell) {
                cell = new QTableWidgetItem;
                m_table->setItem(n, col, cell);
            }
            cell->setText(cells[col].isEmpty() ? QStringLiteral("—") : cells[col]);
            cell->setToolTip(col ? cells[col] : id);
            if (!col)
                cell->setData(Qt::UserRole, id);
            if (col == cells.size() - 1)
                cell->setForeground(QColor(error ? "#ffad96"
                        : source.isEmpty()       ? "#a4b7c8"
                        : data["write"].toBool() ? "#ffc17d"
                                                 : "#7adfaf"));
        }
        ++n;
    }
    m_table->setRowCount(n);
    if (n && m_table->currentRow() < 0)
        m_table->selectRow(0);
    m_table->setUpdatesEnabled(true);
    m_summary->setText(tr("%1 из %2   ·   Ошибок %3").arg(n).arg(rows.size()).arg(errors));
}
