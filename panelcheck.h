#pragma once

#include "modeldatabridge.h"
#include <QElapsedTimer>

// One disposable run. Only this object's private reader can be used by its bridge.
class PanelCheck final : public QObject {
    Q_OBJECT
public:
    enum Status { Passed, Missing, Unchecked, Failed };
    struct Row {
        QString id, key, title, source, result, detail;
        Status status = Passed;
        bool scenario = false;
        int verifiedWrites = 0;
    };
    struct Report {
        QList<Row> rows;
        int objects = 0, instruments = 0, properties = 0, bindings = 0;
        QString error;
    };

    PanelCheck(const ReadRanet::Snapshot& catalog, QObject* parent);
    void start(const SimplifiedCabView& source, const BindingManager& document, int index);
    const Report& report() const { return m_report; }

signals:
    void progress(int percent, const QString& text);
    void finished();

private:
    enum Gesture { SetValue, Click, Press, Release };
    struct Step {
        int row;
        Gesture gesture;
        QVariant position;
        double code;
        double response = 0;
        double x = .5;
    };
    void probe(int index);
    void checkBinding(const PropertyBinding& link, const QList<QVariant>& samples, int row);
    void planScenarios();
    void sendStep();
    void verifyStep();
    QString checkFeedback(const Step& step);
    void finish(const QString& error = {});
    void fail(int row, const QString& reason);
    SimplifiedCabView m_panel;
    BindingManager m_bindings;
    ReadRanet m_reader;
    ModelDataBridge m_bridge;
    Report m_report;
    QHash<QString, QList<PropertyBinding>> m_bySignal;
    QHash<QString, QStringList> m_responses;
    QList<Step> m_steps;
    QElapsedTimer m_wait;
    int m_next = 0;
    double m_clock = 0;
    bool m_active = false, m_written = false;
};
