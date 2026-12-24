#pragma once

#include <QAbstractTableModel>
#include <QTime>
#include "readranet.h"

// One session across all panels. Rows never retain references to a scene or a live mapping.
class CommandLogModel final : public QAbstractTableModel {
    Q_OBJECT
public:
    using Result = ReadRanet::WriteResult;
    enum Column { Time, Component, Signal, Address, Requested, Wire, Status, Memory, ColumnCount };
    enum Role { SearchRole = Qt::UserRole, ResultRole };
    static constexpr int Capacity = 500;

    int rowCount(const QModelIndex& parent = {}) const override;
    int columnCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role) const override;

    quint64 start(const QString& scene, const QString& component, const QString& property,
                  const QString& source, const ReadRanet::Snapshot& snapshot,
                  const QVariant& requested, const QVariant& wire);
    void finish(quint64 id, Result result, const QVariant& actual = {}, const QString& reason = {});
    void clear();
    void retranslate();
    void setAppearance(const QVariantMap& colors);

private:
    struct Entry {
        quint64 id;
        QTime time;
        QString scene, title, property, source, address, memory;
        QVariant requested, wire;
        Result result = Result::Pending;
        QString reason;
    };
    QString statusText(const Entry& row) const;
    QList<Entry> m_entries;
    quint64 m_serial = 0;
    QVariantMap m_colors;
};
