#pragma once

#include "modeldatabridge.h"
#include "panelscenario.h"
#include <QElapsedTimer>
#include <QJsonArray>
#include <deque>

// One disposable run. Only this object's private reader can be used by its bridge.
class PanelCheck final : public QObject {
    Q_OBJECT
public:
    enum Status { Passed, Missing, Unchecked, Failed };
    struct Row {
        QString panel, id, key, title, source, result, detail;
        Status status = Passed;
        bool scenario = false;
        int verifiedWrites = 0;
        QString file, change, faultPanel, faultId, faultKey;
        QJsonArray observations;
        void observe(const QString& stage, const QVariant& expected, const QVariant& actual,
                     const QString& signal = {}, const QString& target = {}, int delay = -1);
        QString changeLabel() const;
        QString statusLabel() const;
    };
    struct Report {
        QList<Row> rows;
        int objects = 0, instruments = 0, properties = 0, bindings = 0;
        QString error;
        QStringList panels;
        QString completed, comparedTo, language;
        int model = -1;
        QStringList removed;
        QJsonObject json(bool summaryOnly = false) const;
        QString compare(const QJsonObject& previous);
        int failureCount() const;
        QString summary() const;
        QString coverage() const;
        QString differences() const;
        QString save(const QString& path) const;
        QByteArray html() const;
    };

    PanelCheck(const ReadRanet::Snapshot& catalog, QObject* parent);
    void start(const ModelDataBridge& source, const QMap<QString, QString>& views, int index,
               const QStringList& files, const QString& filePanel);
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
    struct Panel {
        QString key;
        SimplifiedCabView view;
        BindingManager bindings;
        QMap<QPair<QString, QString>, int> destinations;
    };
    void probe();
    void probeProperties(Panel& panel);
    void probeBindings(Panel& panel);
    void checkBinding(Panel& panel, const PropertyBinding& link, const QList<QVariant>& samples, int row);
    void planScenarios();
    void sendStep();
    void verifyStep();
    void startBatch();
    void nextFile();
    QString checkFeedback(const Step& step);
    void finish(const QString& error = {});
    void fail(int row, const QString& reason);
    std::deque<Panel> m_panels;
    ReadRanet m_reader;
    ModelDataBridge m_bridge;
    std::unique_ptr<PanelScenario> m_replay;
    QString m_filePanel;
    QStringList m_files;
    int m_fileIndex = 0;
    Report m_report;
    QHash<QString, QList<int>> m_bySignal;
    QHash<QString, QStringList> m_responses;
    QList<Step> m_steps;
    QElapsedTimer m_wait;
    int m_next = 0;
    double m_clock = 0;
    bool m_active = false, m_written = false;
};
