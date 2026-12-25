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
    : QObject(parent), m_reader(catalog), m_bridge(&m_reader, nullptr, nullptr)
{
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
}

void PanelCheck::start(const ModelDataBridge& source, const QMap<QString, QString>& views, int index,
                       const QStringList& files, const QString& filePanel)
{
    m_files = files;
    m_filePanel = filePanel;
    m_report.language = tr("ru");
    m_report.panels = views.keys();
    m_report.model = index;
    for (auto it = views.cbegin(); it != views.cend(); ++it) {
        const auto* original = source.cabViewByName(it.value());
        const auto* document = source.bindingsForView(original);
        auto& panel = m_panels.emplace_back();
        panel.key = it.key();
        auto& view = panel.view;
        view.setAttribute(Qt::WA_DontShowOnScreen);
        view.setAttribute(Qt::WA_QuitOnClose, false);
        view.setAttribute(Qt::WA_ShowWithoutActivating);
        view.setOperatorView(true);
        view.setSignalsOnly(true);
        view.setDisplayTestEnabled(true);
        if (!view.loadSceneCopy(*original))
            return finish(panel.key + " · " + view.restorationErrors().join("\n"));
        view.resize(1360, 850);
        view.show();
        const int count = view.getSceneItems().size();
        if (!count || count != original->getSceneItems().size()
            || view.objectIds().size() != count || view.objectIds() != original->objectIds())
            return finish(tr("%1 · Состав копии не совпадает со сценой. Проверьте имена компонентов и библиотеку.").arg(panel.key));
        m_report.objects += count;
        for (const auto& link : document->bindings())
            panel.bindings.addBinding(link);
        m_report.bindings += panel.bindings.bindings().size();
        m_bridge.addCabView(&view, panel.key, &panel.bindings);
    }
    emit progress(8, tr("Перебираем положения переключателей и проверяем шкалы"));
    QTimer::singleShot(0, this, &PanelCheck::probe);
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

void PanelCheck::probeProperties(Panel& panel)
{
    const auto& channels = panel.view.channels().dynamic();
    QSet<QString> instruments;
    auto& rows = m_report.rows;
    panel.view.setAutomaticPlayback(true);
    for (const auto& ch : channels) {
        instruments.insert(ch.id);
        const auto i = rows.size();
        panel.destinations.insert({ch.id, ch.key}, i);
        Row row;
        row.panel = panel.key;
        row.id = ch.id;
        row.key = ch.key;
        row.title = panel.view.componentTitle(ch.id) + " · " + ch.title;
        row.status = Missing;
        rows.append(row);
        const auto samples = testValues(ch);
        const auto original = actualValue(panel.view, ch.id, ch.key);
        QStringList labels;
        for (const auto& value : samples) {
            const bool set = panel.view.setObjectCustomProperty(ch.id, ch.key, value);
            const auto actual = actualValue(panel.view, ch.id, ch.key);
            rows[i].observe("position", value, actual);
            if (!set || !sameValue(actual, value)) {
                fail(i, tr("Ожидалось %1, на приборе %2").arg(value.toString(), actual.toString()));
                break;
            }
            labels << ch.label(value);
        }
        panel.view.setObjectCustomProperty(ch.id, ch.key, original);
        if (rows[i].status != Failed) {
            rows[i].result = (ch.positions.isEmpty() ? tr("Шкала %1/%2") : tr("Положения %1/%2"))
                .arg(labels.size()).arg(samples.size());
            rows[i].detail = labels.join(" → ");
        }
    }
    panel.view.setAutomaticPlayback(false);
    m_report.instruments += instruments.size();
    m_report.properties += channels.size();
}

void PanelCheck::probe()
{
    // Finish exercising every scale before the first shared frame sets the instruments.
    for (auto& panel : m_panels) {
        probeProperties(panel);
        if (!panel.view.restorationErrors().isEmpty())
            return finish(panel.key + " · " + panel.view.restorationErrors().join("\n"));
    }
    const auto index = m_report.model;
    emit progress(20, tr("Проверяем привязки и чтение в отдельной тестовой памяти"));
    if (m_report.bindings && index >= 0) {
        m_reader.connectIsolated(index, false);
        if (!m_reader.isConnected())
            return finish(tr("Не удалось открыть отдельную тестовую память."));
    }
    const auto& frame = m_bridge.latestSnapshot();
    for (auto& panel : m_panels)
        probeBindings(panel);
    if (m_report.rows.isEmpty())
        return finish(tr("В сцене нет динамических свойств или привязок для проверки."));
    if (!frame.hasData() || !frame.simulated() || !frame.writable())
        return startBatch();
    if (index == MODEL_INDEX_KAB)
        planScenarios();
    m_bridge.setOperatingMode(ModelDataBridge::OperatingMode::Write);
    QTimer::singleShot(0, this, &PanelCheck::sendStep);
}

void PanelCheck::probeBindings(Panel& panel)
{
    const auto& frame = m_bridge.latestSnapshot();
    auto& rows = m_report.rows;
    QHash<QString, QStringList> writable;
    for (const auto& link : panel.bindings.bindings()) {
        const auto i = panel.destinations.value({link.objectId, link.propertyName}, rows.size());
        const auto* ch = panel.view.channels().find(link.objectId, link.propertyName);
        if (i == rows.size()) {
            Row row;
            row.panel = panel.key;
            row.id = link.objectId;
            row.key = link.propertyName;
            row.title = panel.view.componentTitle(row.id) + " · " + row.key;
            row.result = tr("Без шкалы");
            rows.append(row);
        }
        rows[i].source = link.sourceName;
        m_bySignal[link.sourceName].append(i);
        if (rows[i].status == Failed)
            continue;
        if (panel.view.channels().field(link.objectId, link.propertyName) && !frame.hasData()) {
            rows[i].status = Unchecked;
            rows[i].detail += tr(" · Для проверки обмена нужны карта RMP и верный индекс модели.");
            continue;
        }
        checkBinding(panel, link, ch ? testValues(*ch) : QList<QVariant>{}, i);
        if (rows[i].status == Passed && link.canWrite(true))
            writable[link.objectId] << link.propertyName;
    }
    panel.view.setWritableProperties(writable);
}

void PanelCheck::checkBinding(Panel& panel, const PropertyBinding& link, const QList<QVariant>& samples, int i)
{
    const auto& frame = m_bridge.latestSnapshot();
    const auto issue = panel.bindings.issue(link, &panel.view, frame);
    if (!issue.isEmpty())
        return fail(i, issue);
    const auto raw = frame.readValue(link.sourceName);
    const auto expected = link.toComponent(raw);
    const auto actual = actualValue(panel.view, link.objectId, link.propertyName);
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
        int target = controls.value(0, -1);
        for (const auto& name : responses)
            if (target < 0)
                target = m_bySignal.value(name).value(0, -1);
        if (target < 0)
            return;

        const auto& instrument = m_report.rows.at(target);
        Row row;
        row.scenario = true;
        row.title = name;
        row.source = source;
        row.result = description;
        row.detail = description + "\n" + source + " → " + responses.join(", ");
        row.panel = instrument.panel;
        row.id = instrument.id;
        row.key = instrument.key;
        const int i = m_report.rows.size();
        m_report.rows.append(row);
        const auto writable = [this](const Row& r) {
            const auto* panel = m_bridge.cabViewByName(r.panel);
            return m_bridge.bindingsForView(panel)->lookup(r.id, r.key).canWrite(true);
        };
        if (controls.size() != 1 || !writable(row))
            return fail(i, tr("Нужна одна привязка для записи %1").arg(source));
        const auto& control = m_report.rows.at(target);
        if (control.status == Failed)
            return fail(i, control.result);
        for (const auto& response : responses) {
            const auto links = m_bySignal.value(response);
            if (links.isEmpty())
                return fail(i, tr("Нет привязки индикатора %1").arg(response));
            for (const int index : links) {
                const auto& indicator = m_report.rows.at(index);
                if (indicator.status == Failed || writable(indicator)) {
                    auto& scenario = m_report.rows[i];
                    scenario.panel = indicator.panel;
                    scenario.id = indicator.id;
                    scenario.key = indicator.key;
                    return fail(i, tr("Проверьте привязку для чтения %1. %2").arg(response, indicator.result));
                }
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
    auto* panel = m_bridge.cabViewByName(row.panel);
    emit progress(22 + (m_files.isEmpty() ? 77 : 57) * m_next / m_steps.size(),
        (m_panels.size() > 1 ? row.panel + " · " : QString()) + (row.scenario ? tr("Сценарий · ") : tr("Запись · ")) + row.title);
    m_written = false;
    m_active = true;
    m_wait.start();
    auto* item = qobject_cast<QQuickItem*>(panel->objectById(row.id));
    if (!item)
        return fail(step.row, tr("Компонент отсутствует в сцене"));
    if (step.gesture == SetValue) {
        // Exercise the same QML signal as a manual change, including the view's access filters.
        if (!panel->setObjectCustomProperty(row.id, row.key, step.position)
            || !QMetaObject::invokeMethod(item, "userPropertyChanged", Qt::DirectConnection,
                                          Q_ARG(QString, row.key), Q_ARG(QVariant, step.position)))
            fail(step.row, tr("Не удалось передать положение %1").arg(step.position.toString()));
        return;
    }
    if (row.source == "btn_timeflight" || row.source == "btn_timesec")
        item = item->findChild<QQuickItem*>(row.key);
    if (!item)
        return fail(step.row, tr("Не найдена кнопка %1").arg(row.key));
    auto* quick = panel->findChild<QQuickWidget*>();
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
        for (const int index : outputs) {
            const auto& link = m_report.rows.at(index);
            // The six ModelKab scenarios use direct lamps, pressure units and seconds.
            // Comparing with the configured mapping here would accept an inverted lamp.
            const auto actual = actualValue(*m_bridge.cabViewByName(link.panel), link.id, link.key);
            row.observe("indicator", raw, actual, name, (m_panels.size() > 1 ? link.panel + " / " : QString()) + link.id + "." + link.key);
            if (!sameValue(actual, raw)) {
                if (row.status != Failed) {
                    row.faultPanel = link.panel;
                    row.faultId = link.id;
                    row.faultKey = link.key;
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
    // A row may already have failed on a previous gesture. Its next queued
    // write must still finish before the following control is exercised.
    if (!m_written && m_wait.elapsed() < 450)
        return;
    // ModelKab clocks expose whole seconds. Observe both running and stopped
    // counters for a full tick after releasing the button.
    if (m_written && step.gesture == Release && step.response != 0
        && (row.source == "btn_timeflight" || row.source == "btn_timesec") && m_wait.elapsed() < 1100)
        return;
    m_active = false;
    const auto raw = frame.readValue(row.source);
    const auto actual = actualValue(*m_bridge.cabViewByName(row.panel), row.id, row.key);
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
    for (auto& panel : m_panels)
        panel.view.setWritableProperties({});
    m_bridge.setOperatingMode(ModelDataBridge::OperatingMode::Simulation);
    m_bridge.setSimulationPaused(true);
    m_replay = std::make_unique<PanelScenario>(m_bridge.cabViewByName(m_filePanel), &m_bridge, nullptr);
    connect(m_replay.get(), &PanelScenario::stepApplied, this, [this](int index) {
        const auto& step = m_replay->steps().at(index);
        auto& row = m_report.rows.last();
        const auto actual = actualValue(*m_bridge.cabViewByName(m_filePanel), step.id, step.key);
        row.observe("replay", step.value, actual, {}, step.id + "." + step.key, step.delayMs);
        if (row.status != Failed && !sameValue(actual, step.value)) {
            row.id = step.id;
            row.key = step.key;
            fail(m_report.rows.size() - 1, tr("Шаг %1 · ожидалось %2, на приборе %3")
                .arg(index + 1).arg(step.value.toString(), actual.toString()));
        }
        emit progress(80 + 20 * (m_fileIndex - 1) / m_files.size(),
            tr("%1 · шаг %2/%3").arg(row.file).arg(index + 1).arg(m_replay->steps().size()));
    });
    connect(m_replay.get(), &PanelScenario::stateChanged, this, [this] {
        if (m_replay->state() != PanelScenario::Finished)
            return;
        auto& row = m_report.rows.last();
        if (m_replay->played() < m_replay->steps().size()) {
            const auto& step = m_replay->steps().at(m_replay->played());
            row.id = step.id;
            row.key = step.key;
            fail(m_report.rows.size() - 1, m_replay->progress());
        } else if (row.status == Passed) {
            row.result = tr("Проверено шагов %1/%1").arg(m_replay->played());
        }
        QTimer::singleShot(0, this, &PanelCheck::nextFile);
    });
    nextFile();
}

void PanelCheck::nextFile()
{
    m_replay->stop();
    if (m_fileIndex == m_files.size())
        return finish();
    const auto path = m_files.at(m_fileIndex++);
    Row& row = m_report.rows.emplaceBack();
    row.panel = m_filePanel;
    row.scenario = true;
    row.file = QFileInfo(path).fileName();
    row.title = row.file;
    row.detail = tr("Локальная имитация · сверка каждого шага с показанием прибора без обмена с моделью.");
    emit progress(80 + 20 * (m_fileIndex - 1) / m_files.size(),
                  tr("Файл %1/%2 · %3").arg(m_fileIndex).arg(m_files.size()).arg(row.file));
    PanelScenario::Step invalid;
    auto error = m_replay->load(path, &invalid);
    if (error.isEmpty() && m_replay->steps().isEmpty())
        error = tr("Сценарий не содержит действий.");
    if (error.isEmpty()) {
        const auto& first = m_replay->steps().first();
        row.id = first.id;
        row.key = first.key;
        if (m_replay->start(false))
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
            row.panel = row.faultPanel;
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
