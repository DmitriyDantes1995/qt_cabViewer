#pragma once

#include "bindingmanager.h"
#include <QAbstractTableModel>
#include <QElapsedTimer>
#include <QPointer>
#include <array>

class ModelDataBridge;
class SimplifiedCabView;

class PanelInspectorModel final : public QAbstractTableModel {
    Q_OBJECT
public:
    enum Column { Component, Property, Signal, Address, WireValue, PanelValue, Access, Panel, ColumnCount };
    enum Filter { All, Linked, Unlinked, Writable, Errors, Diagnostics, Temporary, FilterCount };
    enum Role { IdentityRole = Qt::UserRole, OnPanelRole, AdviceRole, ViewRole, ErrorRole, TypeRole, ConversionRole };

    explicit PanelInspectorModel(ModelDataBridge* bridge, QObject* parent = nullptr);
    int rowCount(const QModelIndex& parent = {}) const override;
    int columnCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role) const override;

    void setView(SimplifiedCabView* view);
    void setWholeCabin(bool enabled);
    bool wholeCabin() const { return m_wholeCabin; }
    void setFilter(int category, const QString& query);
    void setAudit(bool enabled);
    bool audit() const { return m_audit; }
    int uniqueAddresses() const { return m_uniqueAddresses; }
    int testWriteCount() const { return m_testWrites; }
    void setAppearance(const QVariantMap& colors);
    void refresh();
    void retranslate();
    int count(int category) const { return m_counts.at(category); }
    int uncheckedCount() const { return m_unchecked; }
    int testCount() const { return count(Temporary); }
    struct Problem {
        QString viewName, id, key, title, reason;
        bool onPanel;
    };
    QList<Problem> problems() const;
    int rowFor(const QString& id, const QString& key, const QString& viewName = {}) const;

private:
    struct Row {
        QPointer<SimplifiedCabView> view;
        QString viewName, id, key, description, tone, searchText;
        QByteArray propertyName;
        std::array<QString, ColumnCount> cells;
        std::array<bool, FilterCount> matches;
        bool onPanel = false;
        bool hasSource = false;
        PropertyBinding binding;
        QString advice, valueIssue, type, conversion;
        QElapsedTimer wireHighlight, panelHighlight;
        bool checkValue = false;
        QVariant raw, actual;
    };
    void rebuild();
    bool readSignals();
    void filterRows();
    void updateValues(bool notify);

    QPointer<ModelDataBridge> m_bridge;
    QPointer<SimplifiedCabView> m_view;
    ReadRanet::Snapshot m_frame;
    QList<Row> m_rows;
    QList<int> m_visible;
    std::array<int, FilterCount> m_counts {};
    QVariantMap m_colors;
    QString m_query;
    int m_category = All;
    int m_unchecked = 0;
    int m_uniqueAddresses = 0, m_testWrites = 0;
    bool m_wholeCabin = false;
    bool m_audit = false;
    bool m_dirty = true;
};
