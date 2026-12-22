#pragma once

#include <QObject>
#include <QString>
#include <QList>
#include <QJsonObject>
#include <QStringList>
#include "simplifielcabview.h"
#include "readranet.h"

struct PropertyBinding
{
    QString sourceName;
    QString objectId;
    QString propertyName;
    bool readOnly = false;
    double scale = 1.0;
    QList<int> states = {};  // Wire code -> component position.

    // Keep readOnly set for these links so older versions also deny live writes.
    bool testWrite = false;
    QList<int> rawCodes = {}; // Component detent index -> 16-bit ADC code.

    bool canWrite(bool isolated) const { return testWrite ? isolated : !readOnly; }
    QVariant toComponent(const QVariant& raw) const;
    QVariant toSource(const QVariant& value, bool isolated = false) const;
};

class BindingManager : public QObject
{
    Q_OBJECT

public:
    explicit BindingManager(QObject* parent = nullptr);

    bool loadFromJson(const QString& filePath);
    bool loadForScene(const QString& scenePath);
    bool saveToJson(const QString& filePath);
    bool createEmptyFile(const QString& filePath);

    QList<PropertyBinding> bindings() const;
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
