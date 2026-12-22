#pragma once
#include <QWidget>
#include <QVariantList>

class QTableWidget;
class QLineEdit;
class QButtonGroup;
class QLabel;
class QPushButton;
class QTimer;

class PanelInspectorWidget final : public QWidget {
    Q_OBJECT
public:
    explicit PanelInspectorWidget(QWidget* parent = nullptr);
    void setRows(const QVariantList& rows);
    void selectProperty(const QString& id, const QString& key);
    void setAppearance(const QVariantMap& colors) { m_colors = colors; }
    QLineEdit* searchField() const { return m_search; }

protected:
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;
signals:
    void refreshRequested();
    void panelRequested(const QString& id, const QString& property);
    void editRequested(const QString& id, const QString& property);

private:
    QTableWidget* m_table;
    QButtonGroup* m_filters;
    QLineEdit* m_search;
    void updateSelection();
    QLabel *m_summary, *m_selection, *m_empty;
    QPushButton *m_edit, *m_panel;
    QTimer* m_timer;
    QVariantMap m_colors;
};
