#pragma once

#include <QHash>
#include <QList>
#include <QMap>
#include <QString>
#include <QVariant>

class QObject;

struct SceneChannel {
    struct Position {
        QVariant value;
        QString label;
    };

    QString id, key, title, unit, format;
    QList<Position> positions;
    double minimum = 0, maximum = 1, step = 0;
    int intervalMs = 1000;
    bool reverse = false;
    int pulse = -1, pulseCount = 0;

    QVariant sample(qint64 elapsed, bool stepping = false) const;
    QString label(const QVariant& value) const;
};

// A scene owns one immutable catalog. No references to QML items survive construction.
class SceneChannels {
public:
    struct Field {
        QString title, access, action;
        qsizetype channelIndex = -1; // Manual binding without a simulation range.
    };
    using Fields = QMap<QString, Field>;

    SceneChannels() = default;
    explicit SceneChannels(const QMap<QString, QObject*>& objects);

    const QList<SceneChannel>& dynamic() const { return m_dynamic; }
    Fields fields(const QString& id) const { return m_fields.value(id); }
    const Field* field(const QString& id, const QString& key) const;
    const SceneChannel* find(const QString& id, const QString& key) const;

private:
    QHash<QString, Fields> m_fields;
    QList<SceneChannel> m_dynamic;
};
