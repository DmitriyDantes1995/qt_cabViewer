#pragma once

#include <QObject>
#include <QString>
#include <QList>
#include <QJsonObject>
#include <QStringList>
#include "simplifielcabview.h"
#include "readranet.h"

#include "scenebindings.h"

class BindingManager : public QObject
{
    Q_OBJECT

public:
    explicit BindingManager(QObject* parent = nullptr);

    bool loadFromJson(const QString& filePath);
    bool loadForScene(const QString& scenePath);
    bool saveToJson(const QString& filePath);
    bool exportCopy(const QString& filePath) { return writeBindingsToFile(filePath, m_bindings); }
    bool createEmptyFile(const QString& filePath);

    QList<PropertyBinding> bindings() const;
    static PropertyBinding forMap(PropertyBinding binding, const ReadRanet::Snapshot& frame);
    QList<PropertyBinding> mappedBindings(const ReadRanet::Snapshot& frame) const;
    QList<ReadRanet::TestChannel> testChannels(const SimplifiedCabView& view) const;
    QList<PropertyBinding> frameBindings(const SimplifiedCabView& view, const ReadRanet::Snapshot& frame) const;
    PropertyBinding frameBinding(const SimplifiedCabView& view, const ReadRanet::Snapshot& frame,
                                 const QString& id, const QString& key) const;
    QStringList validate(SimplifiedCabView* cabView, const ReadRanet::Snapshot& snapshot) const;
    QVariantList bindingsForUi() const;
    bool save();
    QString currentFilePath() const;
    bool hasUnsavedChanges() const;
    QString lastError() const;

    void swapDocument(BindingManager& other);
    void clear();
    void addBinding(const PropertyBinding& binding);
    PropertyBinding lookup(const QString& id, const QString& property) const;
    PropertyBinding bindingForSource(const SimplifiedCabView& view, const ReadRanet::Snapshot& snapshot,
                                     const QString& id, const QString& property, const QString& source) const;
    bool addOrUpdateBinding(const PropertyBinding& binding);
    QString issue(const PropertyBinding& binding, SimplifiedCabView* view,
                  const ReadRanet::Snapshot& snapshot) const;
    bool addOrUpdateBinding(const QString& sourceName,
                            const QString& objectId,
                            const QString& propertyName);

    bool removeBinding(const QString& objectId,
                       const QString& propertyName);


signals:
    void stateChanged();

private:
    bool readBindingsFromFile(const QString& filePath, QList<PropertyBinding>& bindings);
    bool writeBindingsToFile(const QString& filePath,
                             const QList<PropertyBinding>& bindings);
    bool failOpen(const QString& error);

    QList<PropertyBinding> m_bindings;
    QString m_currentFilePath;
    bool m_hasUnsavedChanges = false;
    QString m_lastError;
};
