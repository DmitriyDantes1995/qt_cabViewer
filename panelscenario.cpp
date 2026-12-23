#include "panelscenario.h"
#include "modeldatabridge.h"
#include "simplifielcabview.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>

PanelScenario::PanelScenario(SimplifiedCabView* view, ModelDataBridge* bridge, QObject* parent)
    : QObject(parent), m_view(view), m_bridge(bridge)
{
    m_timer.setSingleShot(true);
    m_timer.setTimerType(Qt::PreciseTimer);
    connect(&m_timer, &QTimer::timeout, this, &PanelScenario::advance);
    connect(view, &SimplifiedCabView::userPropertyChanged, this, &PanelScenario::capture);
    connect(bridge, &ModelDataBridge::operatingModeChanged, this, &PanelScenario::stop);
}

bool PanelScenario::recordable(const QString& id, const QString& key) const
{
    const auto* field = m_view->channels().field(id, key);
    return field && field->channelIndex >= 0 && (field->access == "readwrite" || field->access == "write");
}

QString PanelScenario::validate(Step& step) const
{
    const auto* ch = m_view->channels().find(step.id, step.key);
    if (!ch)
        return tr("Нет свойства %1 · %2 в этой сцене.").arg(step.id, step.key);
    if (step.delayMs < 0 || step.delayMs > MaxDelay)
        return tr("Задержка должна быть от 0 до %1 мс.").arg(MaxDelay);

    const auto input = QJsonValue::fromVariant(step.value);
    for (const auto& pos : ch->positions) {
        if (input == QJsonValue::fromVariant(pos.value)) {
            step.value = pos.value;
            return {};
        }
    }
    if (ch->positions.isEmpty() && input.isDouble()) {
        const double value = input.toDouble();
        // Continuous controls use step for wheel movement, not as a limit on drag precision.
        if (value >= ch->minimum && value <= ch->maximum)
            return {};
    }
    return tr("Недопустимое значение для %1 · %2.").arg(step.id, step.key);
}

QString PanelScenario::setStep(int row, Step step)
{
    if (active() || row < 0 || row > m_steps.size() || row >= MaxSteps)
        return tr("Нельзя изменить шаг. Максимум %1 шагов.").arg(MaxSteps);
    if (const auto error = validate(step); !error.isEmpty())
        return error;
    if (row == m_steps.size())
        m_steps.append(step);
    else
        m_steps[row] = step;
    m_dirty = true;
    return {};
}

void PanelScenario::move(int row, int target)
{
    if (!active() && row >= 0 && row < m_steps.size() && target >= 0 && target < m_steps.size()) {
        m_steps.move(row, target);
        m_dirty = true;
    }
}

void PanelScenario::remove(int row)
{
    if (!active() && row >= 0 && row < m_steps.size()) {
        m_steps.removeAt(row);
        m_dirty = !m_steps.isEmpty() || !m_path.isEmpty();
    }
}

void PanelScenario::reset()
{
    if (active())
        return;
    m_steps.clear();
    m_path.clear();
    m_dirty = false;
}

QString PanelScenario::load(const QString& path, Step* invalid)
{
    if (active())
        return tr("Сначала остановите сценарий.");
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return file.errorString();
    if (file.size() > 8 * 1024 * 1024)
        return tr("Файл больше 8 МБ.");
    const auto root = QJsonDocument::fromJson(file.readAll()).object();
    const auto steps = root["steps"].toArray();
    if (root["format"] != "cabina.scenario" || root["version"].toInt() != 1
        || !root["steps"].isArray() || steps.size() > MaxSteps)
        return tr("Нужен сценарий Viewer версии 1, до %1 шагов.").arg(MaxSteps);

    QList<Step> parsed;
    for (const auto& item : steps) {
        const auto obj = item.toObject();
        Step step{obj["id"].toString(), obj["key"].toString(), obj["value"].toVariant(), obj["delayMs"].toInt(-1)};
        if (const auto error = validate(step); !error.isEmpty()) {
            if (invalid)
                *invalid = step;
            return tr("Шаг %1. %2").arg(parsed.size() + 1).arg(error);
        }
        parsed.append(step);
    }
    m_steps = std::move(parsed);
    m_path = path;
    m_dirty = false;
    return {};
}

QString PanelScenario::save(const QString& path)
{
    if (active() || !path.endsWith(".scenario.json", Qt::CaseInsensitive))
        return tr("Сохраните сценарий отдельно в файл *.scenario.json.");
    QJsonArray steps;
    for (const auto& step : std::as_const(m_steps))
        steps.append(QJsonObject{{"id", step.id}, {"key", step.key}, {"value", QJsonValue::fromVariant(step.value)},
                                 {"delayMs", step.delayMs}});
    const auto bytes = QJsonDocument(QJsonObject{{"format", "cabina.scenario"}, {"version", 1},
                                                 {"steps", steps}}).toJson();
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit())
        return file.errorString();
    m_path = path;
    m_dirty = false;
    return {};
}

void PanelScenario::setState(State state)
{
    m_state = state;
    emit stateChanged();
}

bool PanelScenario::start(bool record)
{
    if (active() || (!record && m_steps.isEmpty()) || !m_bridge->beginScenario(m_view))
        return false;
    m_error.clear();
    m_next = 0;
    m_clock.start();
    if (record) {
        reset();
        setState(Recording);
    } else {
        m_due = m_steps.first().delayMs;
        setState(Playing);
        schedule();
    }
    return true;
}

void PanelScenario::capture(const QString& id, const QString& key, const QVariant& value)
{
    if (m_state != Recording || !recordable(id, key))
        return;
    Step step{id, key, value, int(qMin<qint64>(m_clock.restart(), MaxDelay + 1))};
    m_error = validate(step);
    if (m_steps.size() == MaxSteps)
        m_error = tr("Достигнут предел в %1 шагов.").arg(MaxSteps);
    if (!m_error.isEmpty()) {
        setState(Finished);
        return;
    }
    m_steps.append(step);
    m_dirty = true;
}

void PanelScenario::stop()
{
    if (!active())
        return;
    m_timer.stop();
    m_bridge->endScenario();
    setState(Idle);
}

void PanelScenario::togglePause()
{
    if (m_state == Playing) {
        m_timer.stop();
        m_due = qMax<qint64>(0, m_due - m_clock.elapsed());
        setState(Paused);
    } else if (m_state == Paused) {
        m_clock.start();
        setState(Playing);
        schedule();
    }
}

void PanelScenario::schedule()
{
    // Use absolute deadlines so time spent drawing previous steps does not accumulate.
    m_timer.start(int(qMax<qint64>(0, m_due - m_clock.elapsed())));
}

void PanelScenario::advance()
{
    if (m_state != Playing && m_state != Paused)
        return;
    const auto& step = m_steps.at(m_next);
    if (!m_view->setObjectCustomProperty(step.id, step.key, step.value)) {
        m_error = tr("Шаг %1 не выполнен · %2 · %3").arg(m_next + 1).arg(step.id, step.key);
        setState(Finished);
        return;
    }
    emit stepApplied(m_next);
    if (++m_next == m_steps.size()) {
        setState(Finished);
        return;
    }
    if (m_state == Paused)
        m_due = m_steps.at(m_next).delayMs;
    else {
        m_due += m_steps.at(m_next).delayMs;
        schedule();
    }
}

QString PanelScenario::progress() const
{
    if (!m_error.isEmpty())
        return m_error;
    const bool record = m_state == Recording;
    const int count = record ? int(m_steps.size()) : m_next;
    QString text = record ? tr("Записано действий · %1").arg(count)
                          : tr("Шаг %1 из %2").arg(count).arg(m_steps.size());
    if (count) {
        const auto& step = m_steps.at(count - 1);
        const auto* ch = m_view->channels().find(step.id, step.key);
        text += "   ·   " + m_view->componentTitle(step.id) + "   ·   " + ch->title + " → " + ch->label(step.value);
    }
    return text;
}
