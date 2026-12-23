#include "panelcheck.h"
#include <QDateTime>
#include <QFileInfo>
#include <QMouseEvent>
#include <QQuickItem>
#include <QTimer>
#include <algorithm>
#include <cmath>

namespace {
bool sameValue(const QVariant& actual, const QVariant& expected)
{
    if (!actual.isValid() || !expected.isValid())
        return false;
    bool a, b;
    const auto x = actual.toDouble(&a);
    const auto y = expected.toDouble(&b);
    if (!a || !b)
        return actual == expected;
    return qIsFinite(x) && qIsFinite(y) && qAbs(x - y) <= 1e-6 * qMax(1., qAbs(y));
}

QList<QVariant> testValues(const SceneChannel& channel)
{
    QList<QVariant> values;
    if (channel.positions.isEmpty())
        return {channel.minimum, channel.sample(2500), channel.maximum};
    for (const auto& pos : channel.positions)
        values << pos.value;
    return values;
}

QVariant actualValue(const SimplifiedCabView& view, const QString& id, const QString& key)
{
    auto* item = view.objectById(id);
    return item ? item->property(key.toUtf8()) : QVariant();
}
}

PanelCheck::PanelCheck(const ReadRanet::Snapshot& catalog, QObject* parent)
    : QObject(parent), m_reader(catalog), m_bridge(&m_reader, &m_panel, &m_bindings),
      m_replay(&m_panel, &m_bridge, this)
{
    m_panel.setAttribute(Qt::WA_DontShowOnScreen);
    m_panel.setAttribute(Qt::WA_QuitOnClose, false);
    m_panel.setAttribute(Qt::WA_ShowWithoutActivating);
    m_panel.setOperatorView(true);
    m_panel.setSignalsOnly(true);
    m_panel.setDisplayTestEnabled(true);
    connect(&m_reader, &ReadRanet::newData, &m_bridge, &ModelDataBridge::onNewData);
    connect(&m_reader, &ReadRanet::newData, this, [this] {
        if (m_active)
            verifyStep();
    });
    connect(&m_reader, &ReadRanet::controlFinished, this,
        [this](quint64, const QString& name, const QVariant& code, ReadRanet::WriteResult result) {
            if (!m_active)
                return;
            const auto& step = m_steps.at(m_next);
            auto& row = m_report.rows[step.row];
            row.observe("command", step.code, code, name);
            if (name != row.source || !sameValue(code, step.code) || result != ReadRanet::WriteResult::Written)
                fail(step.row, tr("Ожидалась запись %1 = %2, получено %3 = %4.").arg(row.source)
                     .arg(step.code).arg(name, code.toString()));
            else
                m_written = true;
        });
    connect(&m_replay, &PanelScenario::stepApplied, this, [this](int index) {
        const auto& step = m_replay.steps().at(index);
        auto& row = m_report.rows.last();
        const auto actual = actualValue(m_panel, step.id, step.key);
        row.observe("replay", step.value, actual, {}, step.id + "." + step.key, step.delayMs);
        if (row.status != Failed && !sameValue(actual, step.value)) {
            row.id = step.id;
            row.key = step.key;
            fail(m_report.rows.size() - 1, tr("Шаг %1 · ожидалось %2, на приборе %3")
                .arg(index + 1).arg(step.value.toString(), actual.toString()));
        }
        emit progress(80 + 20 * (m_fileIndex - 1) / m_files.size(),
            tr("%1 · шаг %2/%3").arg(row.file).arg(index + 1).arg(m_replay.steps().size()));
    });
    connect(&m_replay, &PanelScenario::stateChanged, this, [this] {
        if (m_replay.state() != PanelScenario::Finished)
            return;
        auto& row = m_report.rows.last();
        if (m_replay.played() < m_replay.steps().size()) {
            const auto& step = m_replay.steps().at(m_replay.played());
            row.id = step.id;
            row.key = step.key;
            fail(m_report.rows.size() - 1, m_replay.progress());
        } else if (row.status == Passed) {
            row.result = tr("Проверено шагов %1/%1").arg(m_replay.played());
        }
        QTimer::singleShot(0, this, &PanelCheck::nextFile);
    });
}

void PanelCheck::start(const SimplifiedCabView& source, const BindingManager& document, int index,
                       const QStringList& files)
{
    m_files = files;
    m_report.scene = QFileInfo(source.scenePath()).fileName();
    m_report.model = index;
    if (!m_panel.loadSceneCopy(source))
        return finish(m_panel.restorationErrors().join("\n"));
    m_panel.resize(1360, 850);
    m_panel.show();
    m_report.objects = m_panel.getSceneItems().size();
    if (!m_report.objects || m_report.objects != source.getSceneItems().size()
        || m_panel.objectIds().size() != m_report.objects || m_panel.objectIds() != source.objectIds())
        return finish(tr("Состав копии не совпадает со сценой. Проверьте имена компонентов и библиотеку."));
    for (const auto& link : document.bindings()) {
        m_bindings.addBinding(link);
        m_bySignal[link.sourceName].append(link);
    }
    emit progress(8, tr("Перебираем положения переключателей и проверяем шкалы"));
    QTimer::singleShot(0, this, [this, index] { probe(index); });
}

void PanelCheck::fail(int i, const QString& reason)
{
    auto& row = m_report.rows[i];
    if (row.status == Failed)
        return;
    row.status = Failed;
    row.result = reason;
    row.detail = reason + (row.detail.isEmpty() ? QString() : "\n" + row.detail);
}

void PanelCheck::probe(int index)
{
    const auto& channels = m_panel.channels().dynamic();
    QSet<QString> instruments;
    auto& rows = m_report.rows;
    QMap<QPair<QString, QString>, int> destinations;
    m_panel.setAutomaticPlayback(true);
    for (const auto& ch : channels) {
        instruments.insert(ch.id);
        const auto i = rows.size();
        destinations.insert({ch.id, ch.key}, i);
        Row row;
        row.id = ch.id;
        row.key = ch.key;
        row.title = m_panel.componentTitle(ch.id) + " · " + ch.title;
        row.status = Missing;
        rows.append(row);
        const auto samples = testValues(ch);
        const auto original = actualValue(m_panel, ch.id, ch.key);
        QStringList labels;
        for (const auto& value : samples) {
            const bool set = m_panel.setObjectCustomProperty(ch.id, ch.key, value);
            const auto actual = actualValue(m_panel, ch.id, ch.key);
            rows[i].observe("position", value, actual);
            if (!set || !sameValue(actual, value)) {
                fail(i, tr("Ожидалось %1, на приборе %2").arg(value.toString(), actual.toString()));
                break;
            }
            labels << ch.label(value);
        }
        m_panel.setObjectCustomProperty(ch.id, ch.key, original);
        if (rows[i].status != Failed) {
            rows[i].result = (ch.positions.isEmpty() ? tr("Шкала %1/%2") : tr("Положения %1/%2"))
                .arg(labels.size()).arg(samples.size());
            rows[i].detail = labels.join(" → ");
        }
    }
    m_panel.setAutomaticPlayback(false);
    m_report.instruments = instruments.size();
    m_report.properties = channels.size();
    m_report.bindings = m_bindings.bindings().size();
    if (!m_panel.restorationErrors().isEmpty())
        return finish(m_panel.restorationErrors().join("\n"));

    emit progress(20, tr("Проверяем привязки и чтение в отдельной тестовой памяти"));
    if (m_report.bindings && index >= 0) {
        m_reader.connectIsolated(index, false);
        if (!m_reader.isConnected())
            return finish(tr("Не удалось открыть отдельную тестовую память."));
    }
    const auto& frame = m_bridge.latestSnapshot();
    QHash<QString, QStringList> writable;
    for (const auto& link : m_bindings.bindings()) {
        const auto i = destinations.value({link.objectId, link.propertyName}, rows.size());
        const auto* ch = m_panel.channels().find(link.objectId, link.propertyName);
        if (i == rows.size()) {
            Row row;
            row.id = link.objectId;
            row.key = link.propertyName;
            row.title = m_panel.componentTitle(row.id) + " · " + row.key;
            row.result = tr("Без шкалы");
            rows.append(row);
        }
        rows[i].source = link.sourceName;
        if (rows[i].status == Failed)
            continue;
        if (m_panel.channels().field(link.objectId, link.propertyName) && !frame.hasData()) {
            rows[i].status = Unchecked;
            rows[i].detail += tr(" · Для проверки обмена нужны карта RMP и верный индекс модели.");
            continue;
        }
        checkBinding(link, ch ? testValues(*ch) : QList<QVariant>{}, i);
        if (rows[i].status == Passed && link.canWrite(true))
            writable[link.objectId] << link.propertyName;
    }
    if (rows.isEmpty())
        return finish(tr("В сцене нет динамических свойств или привязок для проверки."));
    if (!frame.hasData() || !frame.simulated() || !frame.writable())
        return startBatch();
    m_panel.setWritableProperties(writable);
    if (index == MODEL_INDEX_KAB)
        planScenarios();
    m_bridge.setOperatingMode(ModelDataBridge::OperatingMode::Write);
    sendStep();
}

void PanelCheck::checkBinding(const PropertyBinding& link, const QList<QVariant>& samples, int i)
{
    const auto& frame = m_bridge.latestSnapshot();
    const auto issue = m_bindings.issue(link, &m_panel, frame);
    if (!issue.isEmpty())
        return fail(i, issue);
    const auto raw = frame.readValue(link.sourceName);
    const auto expected = link.toComponent(raw);
    const auto actual = actualValue(m_panel, link.objectId, link.propertyName);
    m_report.rows[i].observe("read", expected, actual, link.sourceName);
    if (!sameValue(actual, expected))
        return fail(i, tr("Чтение · ожидалось %1, получено %2").arg(expected.toString(), actual.toString()));
    auto& row = m_report.rows[i];
    row.status = Passed;
    row.detail += tr(" · Адрес %1 · ячейка %2 → прибор %3")
        .arg(frame.sourceInfo(link.sourceName).value("address").toString(), raw.toString(), actual.toString());
    row.result += tr(" · чтение");
    if (!link.canWrite(true))
        return;
    if (samples.isEmpty()) {
        row.status = Unchecked;
        row.detail += tr(" · Нет описания положений для проверки записи.");
        return;
    }
    const auto type = frame.sourceInfo(link.sourceName).value("type").toString();
    for (const auto& value : samples) {
        const auto wire = link.toSource(value, true);
        bool ok;
        auto code = wire.toDouble(&ok);
        if (!ok || !qIsFinite(code))
            return fail(i, tr("Нет кода для положения %1").arg(value.toString()));
        if (type == "uint16") code = std::round(code);
        m_steps.append({i, SetValue, value, code});
    }
}

// Only the isolated ModelKab simulator implements these causal relationships.
// Expectations are independent of the current binding's conversion table.
void PanelCheck::planScenarios()
{
    QList<Step> commands;
    commands.swap(m_steps);
    const auto scenario = [this](const QString& name, const QString& source, const QStringList& responses,
                                 const QString& description, QList<Step> steps) {
        const auto controls = m_bySignal.value(source);
        if (controls.isEmpty() && std::none_of(responses.begin(), responses.end(),
                [this](const QString& s) { return m_bySignal.contains(s); }))
            return;
        const int i = m_report.rows.size();
        Row row;
        row.scenario = true;
        row.title = name;
        row.source = source;
        row.result = description;
        row.detail = description + "\n" + source + " → " + responses.join(", ");
        const auto control = controls.value(0);
        row.id = control.objectId;
        row.key = control.propertyName;
        m_report.rows.append(row);
        if (controls.size() != 1 || !control.canWrite(true))
            return fail(i, tr("Нужна одна привязка для записи %1").arg(source));
        const auto& frame = m_bridge.latestSnapshot();
        const auto issue = m_bindings.issue(control, &m_panel, frame);
        if (!issue.isEmpty())
            return fail(i, issue);
        for (const auto& response : responses) {
            const auto links = m_bySignal.value(response);
            if (links.isEmpty())
                return fail(i, tr("Нет привязки индикатора %1").arg(response));
            for (const auto& link : links) {
                const auto problem = m_bindings.issue(link, &m_panel, frame);
                if (!problem.isEmpty() || link.canWrite(true))
                    return fail(i, tr("Проверьте привязку для чтения %1. %2").arg(response, problem));
            }
        }
        m_responses.insert(source, responses);
        for (auto& step : steps) {
            step.row = i;
            m_steps.append(step);
        }
    };
    scenario(tr("Шасси"), "tbl_gears", {"lmp_ip_gear_lh", "lmp_ip_gear_rh", "lmp_ip_gear", "lmp_gears"},
             tr("Выпуск и уборка · 4 лампы"), {{-1, Click, 0, 1, 1}, {-1, Click, 1, 0, 0}});
    scenario(tr("Триммер РН"), "tbl_trimrp", {"lmp_tbltrimrp"}, tr("Отклонение в обе стороны и возврат"),
             {{-1, Press, 0, 1, 0, .16}, {-1, Release, 1, 0, 1, .16},
              {-1, Press, 2, 2, 0, .84}, {-1, Release, 1, 0, 1, .84}});
    scenario(tr("Предкрылки"), "tbl_leading_edge", {"lmp_ip_le_flap_lh", "lmp_ip_le_flap_rh"},
             tr("Три положения · обе лампы"),
             {{-1, Click, 1, 1, 1}, {-1, Click, 2, 2, 0}, {-1, Click, 0, 0, 0}});
    scenario(tr("Гидроаккумулятор"), "btn_hydro_akk_test", {"PHydroAkk"},
             tr("Давление при нажатии и отпускании · 300 → 100"),
             {{-1, Press, 1, 1, 300}, {-1, Release, 0, 0, 100}});
    QList<Step> clock;
    for (double phase : {1., 2., 0.}) {
        clock.append({-1, Press, 1, 1, phase});
        clock.append({-1, Release, 0, 0, phase});
    }
    const auto cycle = tr("Пуск → остановка → сброс");
    scenario(tr("Полётное время"), "btn_timeflight", {"time"}, cycle, clock);
    scenario(tr("Секундомер"), "btn_timesec", {"time_sec"}, cycle, clock);
    m_steps += commands;
}

void PanelCheck::sendStep()
{
    if (m_next == m_steps.size())
        return startBatch();
    const auto& step = m_steps.at(m_next);
    const auto& row = m_report.rows.at(step.row);
    emit progress(22 + (m_files.isEmpty() ? 77 : 57) * m_next / m_steps.size(),
        (row.scenario ? tr("Сценарий · ") : tr("Запись · ")) + row.title);
    m_written = false;
    m_active = true;
    m_wait.start();
    auto* item = qobject_cast<QQuickItem*>(m_panel.objectById(row.id));
    if (!item)
        return fail(step.row, tr("Компонент отсутствует в сцене"));
    if (step.gesture == SetValue) {
        // Exercise the same QML signal as a manual change, including the view's access filters.
        if (!m_panel.setObjectCustomProperty(row.id, row.key, step.position)
            || !QMetaObject::invokeMethod(item, "userPropertyChanged", Qt::DirectConnection,
                                          Q_ARG(QString, row.key), Q_ARG(QVariant, step.position)))
            fail(step.row, tr("Не удалось передать положение %1").arg(step.position.toString()));
        return;
    }
    if (row.source == "btn_timeflight" || row.source == "btn_timesec")
        item = item->findChild<QQuickItem*>(row.key);
    if (!item)
        return fail(step.row, tr("Не найдена кнопка %1").arg(row.key));
    auto* quick = m_panel.findChild<QQuickWidget*>();
    const auto point = item->mapToScene({item->width() * step.x, item->height() * .5});
    const auto mouse = [&](bool down) {
        QMouseEvent event(down ? QEvent::MouseButtonPress : QEvent::MouseButtonRelease,
                          point, quick->mapToGlobal(point), Qt::LeftButton,
                          down ? Qt::LeftButton : Qt::NoButton, Qt::NoModifier);
        QCoreApplication::sendEvent(quick, &event);
    };
    if (step.gesture != Release)
        mouse(true);
    if (step.gesture != Press)
        mouse(false);
}

QString PanelCheck::checkFeedback(const Step& step)
{
    const auto& frame = m_bridge.latestSnapshot();
    auto& row = m_report.rows[step.row];
    const auto responses = m_responses.value(row.source);
    for (const auto& name : responses) {
        const auto raw = frame.readValue(name);
        if (name == "time" || name == "time_sec") {
            if (step.response == 2 && step.gesture == Press)
                m_clock = raw.toDouble();
            row.observe("response", step.response == 1
                ? QVariant(step.gesture == Press ? tr("Пуск") : tr("Больше 0 с"))
                : QVariant(step.response == 2 ? m_clock : 0.), raw, name);
            if ((step.response == 1 && step.gesture == Release && !(raw.toDouble() > 0))
                || (step.response == 2 && (!(m_clock > 0) || !sameValue(raw, m_clock)))
                || (step.response == 0 && !sameValue(raw, 0)))
                return tr("Неверное показание часов %1 · %2 с").arg(name, raw.toString());
        } else {
            row.observe("response", step.response, raw, name);
            if (!sameValue(raw, step.response))
                return tr("%1 · ожидалось %2, получено %3").arg(name).arg(step.response).arg(raw.toString());
        }
        const auto outputs = m_bySignal.value(name);
        for (const auto& link : outputs) {
            // The six ModelKab scenarios use direct lamps, pressure units and seconds.
            // Comparing with the configured mapping here would accept an inverted lamp.
            const auto actual = actualValue(m_panel, link.objectId, link.propertyName);
            row.observe("indicator", raw, actual, name, link.objectId + "." + link.propertyName);
            if (!sameValue(actual, raw)) {
                if (row.status != Failed) {
                    row.faultId = link.objectId;
                    row.faultKey = link.propertyName;
                }
                return tr("%1 · ожидалось %2, на приборе %3").arg(name, raw.toString(), actual.toString());
            }
        }
    }
    return {};
}

void PanelCheck::verifyStep()
{
    const auto& step = m_steps.at(m_next);
    auto& row = m_report.rows[step.row];
    const auto& frame = m_bridge.latestSnapshot();
    if (!m_written && m_wait.elapsed() < 450 && row.status != Failed)
        return;
    // ModelKab clocks expose whole seconds. Observe both running and stopped
    // counters for a full tick after releasing the button.
    if (m_written && step.gesture == Release && step.response != 0
        && (row.source == "btn_timeflight" || row.source == "btn_timesec") && m_wait.elapsed() < 1100)
        return;
    m_active = false;
    const auto raw = frame.readValue(row.source);
    const auto actual = actualValue(m_panel, row.id, row.key);
    row.observe("cell", step.code, raw, row.source);
    row.observe("control", step.position, actual, row.source, row.id + "." + row.key);
    if (!m_written)
        fail(step.row, tr("Нет подтверждения записи %1 = %2").arg(row.source).arg(step.code));
    else if (!frame.simulated() || !sameValue(raw, step.code))
        fail(step.row, tr("В ячейке ожидалось %1, получено %2").arg(step.code).arg(raw.toString()));
    else if (!sameValue(actual, step.position))
        fail(step.row, tr("Ожидалось положение %1, на приборе %2").arg(step.position.toString(), actual.toString()));
    else if (const auto problem = row.scenario ? checkFeedback(step) : QString(); !problem.isEmpty())
        fail(step.row, problem);
    else
        ++row.verifiedWrites;
    ++m_next;
    QTimer::singleShot(0, this, &PanelCheck::sendStep);
}

void PanelCheck::startBatch()
{
    if (m_files.isEmpty())
        return finish();
    // Drop the isolated writer before replaying local property changes.
    m_bridge.setOperatingMode(ModelDataBridge::OperatingMode::Read);
    m_reader.disconnectFromRanet();
    m_panel.setWritableProperties({});
    m_bridge.setOperatingMode(ModelDataBridge::OperatingMode::Simulation);
    m_bridge.setSimulationPaused(true);
    nextFile();
}

void PanelCheck::nextFile()
{
    m_replay.stop();
    if (m_fileIndex == m_files.size())
        return finish();
    const auto path = m_files.at(m_fileIndex++);
    Row& row = m_report.rows.emplaceBack();
    row.scenario = true;
    row.file = QFileInfo(path).fileName();
    row.title = row.file;
    row.detail = tr("Локальная имитация · сверка каждого шага с показанием прибора без обмена с моделью.");
    emit progress(80 + 20 * (m_fileIndex - 1) / m_files.size(),
                  tr("Файл %1/%2 · %3").arg(m_fileIndex).arg(m_files.size()).arg(row.file));
    PanelScenario::Step invalid;
    auto error = m_replay.load(path, &invalid);
    if (error.isEmpty() && m_replay.steps().isEmpty())
        error = tr("Сценарий не содержит действий.");
    if (error.isEmpty()) {
        const auto& first = m_replay.steps().first();
        row.id = first.id;
        row.key = first.key;
        if (m_replay.start(false))
            return;
        error = tr("Не удалось запустить имитацию.");
    } else {
        row.id = invalid.id;
        row.key = invalid.key;
    }
    fail(m_report.rows.size() - 1, error);
    QTimer::singleShot(0, this, &PanelCheck::nextFile);
}

void PanelCheck::finish(const QString& error)
{
    m_active = false;
    for (auto& row : m_report.rows) {
        if (!row.faultId.isEmpty()) {
            row.id = row.faultId;
            row.key = row.faultKey;
        }
        if (!row.scenario && row.verifiedWrites && row.status == Passed)
            row.result += tr(" · запись %1").arg(row.verifiedWrites);
    }
    m_report.error = error;
    m_report.completed = QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs);
    emit finished();
}
