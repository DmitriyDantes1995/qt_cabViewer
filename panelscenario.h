#pragma once

#include <QElapsedTimer>
#include <QTimer>
#include <QVariant>

class ModelDataBridge;
class SimplifiedCabView;

// One document per main panel. Only channel values can be replayed, never QML or RANET commands.
class PanelScenario : public QObject {
    Q_OBJECT
public:
    struct Step {
        QString id, key;
        QVariant value;
        int delayMs = 0;
    };
    enum State { Idle, Recording, Playing, Paused, Finished };
    static constexpr int MaxDelay = 3600000;
    static constexpr int MaxSteps = 10000;
    PanelScenario(SimplifiedCabView* view, ModelDataBridge* bridge, QObject* parent);
    State state() const { return m_state; }
    bool active() const { return m_state != Idle; }
    bool dirty() const { return m_dirty; }
    QString path() const { return m_path; }
    const QList<Step>& steps() const { return m_steps; }
    int played() const { return m_next; }
    QString progress() const;
    bool recordable(const QString& id, const QString& key) const;
    QString setStep(int row, Step step);
    void move(int row, int target);
    void remove(int row);
    void reset();
    QString load(const QString& path, Step* invalid = nullptr);
    QString save(const QString& path);
    bool start(bool record);
    void stop();
    void togglePause();
    void advance();

signals:
    void stateChanged();
    void stepApplied(int index);

private:
    SimplifiedCabView* const m_view;
    ModelDataBridge* const m_bridge;
    QList<Step> m_steps;
    QString m_path, m_error;
    State m_state = Idle;
    bool m_dirty = false;
    int m_next = 0;
    qint64 m_due = 0;
    QElapsedTimer m_clock;
    QTimer m_timer;
    QString validate(Step& step) const;
    void capture(const QString& id, const QString& key, const QVariant& value);
    void schedule();
    void setState(State state);
};
