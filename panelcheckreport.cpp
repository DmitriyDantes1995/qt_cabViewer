#include "panelcheck.h"
#include <QDateTime>
#include <QJsonDocument>
#include <QSaveFile>
#include <algorithm>

namespace {
const QStringList statuses{"passed", "missing", "unchecked", "failed"};

QString kind(const PanelCheck::Row& r)
{
    return !r.file.isEmpty() ? "file" : r.scenario ? "model" : "property";
}

// Stable across sorting, renaming captions, and changing the signal of a property.
QStringList identity(const QJsonObject& r)
{
    const auto type = r["kind"].toString();
    if (type == "property" && !r["id"].toString().isEmpty() && !r["key"].toString().isEmpty())
        return {type, r["panel"].toString(), r["id"].toString(), r["key"].toString()};
    if (type == "model" && !r["source"].toString().isEmpty())
        return {type, r["source"].toString()};
    if (type == "file" && !r["file"].toString().isEmpty())
        return {type, r["panel"].toString(), r["file"].toString().toCaseFolded()};
    return {};
}

QString displayTime(const QString& iso)
{
    return QDateTime::fromString(iso, Qt::ISODateWithMs).toLocalTime().toString("dd.MM.yyyy HH:mm:ss");
}

QString escaped(const QString& value)
{
    return value.toHtmlEscaped();
}

QString shown(const QJsonValue& value)
{
    if (value.isBool())
        return value.toBool() ? QStringLiteral("1 (true)") : QStringLiteral("0 (false)");
    return value.isNull() ? QStringLiteral("—") : escaped(value.toVariant().toString());
}
}

void PanelCheck::Row::observe(const QString& stage, const QVariant& expected, const QVariant& actual,
                              const QString& signal, const QString& target, int delay)
{
    QJsonObject observation{{"stage", stage}, {"expected", QJsonValue::fromVariant(expected)},
                            {"actual", QJsonValue::fromVariant(actual)}};
    if (!signal.isEmpty())
        observation["source"] = signal;
    if (!target.isEmpty())
        observation["target"] = target;
    if (delay >= 0)
        observation["delayMs"] = delay;
    observations.append(observation);
}

QString PanelCheck::Row::statusLabel() const
{
    const QStringList labels{tr("Пройдено"), tr("Без привязки"), tr("Не проверено"), tr("Ошибка")};
    return labels.at(status);
}

QString PanelCheck::Row::changeLabel() const
{
    const QMap<QString, QString> labels{
        {"regression", tr("Новая ошибка")}, {"fixed", tr("Исправлено")},
        {"added", tr("Добавлено")}, {"lost", tr("Потеря проверки")}, {"changed", tr("Изменено")}};
    return labels.value(change);
}

QJsonObject PanelCheck::Report::json(bool summaryOnly) const
{
    QJsonArray list;
    for (const auto& r : rows) {
        QJsonObject item{{"kind", kind(r)}, {"id", r.id}, {"key", r.key}, {"title", r.title},
                         {"source", r.source}, {"file", r.file}, {"status", statuses.at(r.status)},
                         {"verifiedWrites", r.verifiedWrites}, {"result", r.result}};
        if (panels.size() > 1)
            item["panel"] = r.panel;
        // Keep the replay sequence in the baseline. Equal file names and step counts
        // do not guarantee the same properties, values, order or timing.
        if (!summaryOnly || !r.file.isEmpty())
            item["observations"] = r.observations;
        else
            item["observationCount"] = r.observations.size();
        if (!summaryOnly) {
            item["detail"] = r.detail;
            item["change"] = r.change;
        }
        list.append(item);
    }
    QJsonObject report{{"format", "cabina.check"}, {"version", 1}, {"model", model},
            {"completed", completed}, {"comparedTo", comparedTo}, {"objects", objects},
            {"instruments", instruments}, {"properties", properties}, {"bindings", bindings},
            {"rows", list}, {"removed", QJsonArray::fromStringList(removed)}};
    report["language"] = language;
    if (panels.size() == 1)
        report["scene"] = panels.first();
    else
        report["panels"] = QJsonArray::fromStringList(panels);
    return report;
}

QString PanelCheck::Report::compare(const QJsonObject& previous)
{
    const auto date = previous["completed"].toString();
    const auto list = previous["rows"].toArray();
    if (previous["format"] != "cabina.check" || previous["version"].toInt() != 1
        || !QDateTime::fromString(date, Qt::ISODateWithMs).isValid() || list.isEmpty())
        return tr("Нужен JSON завершённой самопроверки Viewer.");
    const auto scenes = previous.contains("panels") ? previous["panels"].toArray()
                                                    : QJsonArray{previous["scene"]};
    if (scenes != QJsonArray::fromStringList(panels) || previous["model"].toInt(-2) != model)
        return tr("Выберите отчёт для того же набора панелей и индекса модели.");
    QMap<QStringList, QJsonObject> old;
    for (const auto& value : list) {
        const auto item = value.toObject();
        const auto key = identity(item);
        if ((panels.size() > 1 && !panels.contains(item["panel"].toString()))
            || key.isEmpty() || old.contains(key) || !statuses.contains(item["status"].toString())
            || !item["title"].isString() || !item["result"].isString() || item["verifiedWrites"].toInt(-1) < 0)
            return tr("Отчёт содержит неполные или повторяющиеся строки.");
        old.insert(key, item);
    }

    comparedTo = date;
    removed.clear();
    // Older reports always used Russian. Localized descriptions alone are not changes.
    const bool sameLanguage = previous["language"].toString("ru") == language;
    const auto current = json(true)["rows"].toArray();
    for (int i = 0; i < rows.size(); ++i) {
        auto& row = rows[i];
        const auto prior = old.take(identity(current.at(i).toObject()));
        const auto before = prior["status"].toString();
        row.change.clear();
        if (row.status == Failed && before != "failed")
            row.change = "regression";
        else if (prior.isEmpty())
            row.change = "added";
        else if (before == "failed" && row.status == Passed)
            row.change = "fixed";
        else if ((before == "passed" && row.status != Passed)
                 || (row.status != Failed && prior["verifiedWrites"].toInt() > row.verifiedWrites))
            row.change = "lost";
        else if (before != statuses.at(row.status) || prior["source"].toString() != row.source
                 || (!row.file.isEmpty() && prior["observations"].toArray() != row.observations)
                 || prior["verifiedWrites"].toInt() != row.verifiedWrites
                 || prior["observationCount"].toInt(prior["observations"].toArray().size()) != row.observations.size()
                 || (sameLanguage && prior["result"].toString() != row.result))
            row.change = "changed";
    }
    for (const auto& prior : std::as_const(old))
        removed.append((panels.size() > 1 ? prior["panel"].toString() + " · " : QString()) + prior["title"].toString());
    return {};
}

int PanelCheck::Report::failureCount() const
{
    return std::count_if(rows.cbegin(), rows.cend(), [](const Row& row) { return row.status == Failed; });
}

QString PanelCheck::Report::summary() const
{
    int missing = 0, unchecked = 0, scenarios = 0, passed = 0;
    for (const auto& r : rows) {
        missing += r.status == Missing;
        unchecked += r.status == Unchecked;
        scenarios += r.scenario;
        passed += r.scenario && r.status == Passed;
    }
    return tr("Ошибок %1   ·   Сценарии %2/%3   ·   Без привязки %4   ·   Не проверено %5")
        .arg(failureCount()).arg(passed).arg(scenarios).arg(missing).arg(unchecked);
}

QString PanelCheck::Report::coverage() const
{
    int commands = 0;
    for (const auto& r : rows)
        commands += !r.scenario && r.status == Passed && r.verifiedWrites > 0;
    return (panels.size() > 1 ? tr("Панелей %1   ·   ").arg(panels.size()) : QString())
        + tr("Объектов %1   ·   Приборов %2   ·   Свойств %3   ·   Привязок %4   ·   Проверено команд %5")
        .arg(objects).arg(instruments).arg(properties).arg(bindings).arg(commands);
}

QString PanelCheck::Report::differences() const
{
    if (comparedTo.isEmpty())
        return {};
    QMap<QString, int> counts;
    for (const auto& row : rows)
        if (!row.change.isEmpty())
            ++counts[row.change];
    QStringList changes;
    if (counts.isEmpty() && removed.isEmpty())
        changes << tr("Без изменений");
    if (counts.value("regression")) changes << tr("Новых ошибок %1").arg(counts.value("regression"));
    if (counts.value("fixed")) changes << tr("Исправлено %1").arg(counts.value("fixed"));
    if (counts.value("lost")) changes << tr("Потеря проверок %1").arg(counts.value("lost"));
    if (counts.value("added")) changes << tr("Добавлено %1").arg(counts.value("added"));
    if (counts.value("changed")) changes << tr("Изменено %1").arg(counts.value("changed"));
    if (!removed.isEmpty()) changes << tr("Нет в прогоне %1").arg(removed.size());
    return tr("Сравнение с %1   ·   %2").arg(displayTime(comparedTo), changes.join("   ·   "));
}

QString PanelCheck::Report::save(const QString& path) const
{
    if (!error.isEmpty() || completed.isEmpty() || rows.isEmpty())
        return tr("Сначала завершите проверку.");
    const bool web = path.endsWith(".html", Qt::CaseInsensitive);
    if (!web && !path.endsWith(".check.json", Qt::CaseInsensitive))
        return tr("Сохраните отчёт в отдельный файл *.html или *.check.json.");
    const auto bytes = web ? html() : QJsonDocument(json()).toJson(QJsonDocument::Compact);
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit())
        return file.errorString();
    return {};
}

QByteArray PanelCheck::Report::html() const
{
    const QMap<QString, QString> stages{
        {"position", tr("Положение")}, {"read", tr("Чтение")}, {"command", tr("Команда")},
        {"cell", tr("Ячейка")}, {"control", tr("Орган управления")}, {"response", tr("Обратный сигнал")},
        {"indicator", tr("Индикатор")}, {"replay", tr("Шаг сценария")}};
    QString body = QStringLiteral(R"html(<!doctype html><html lang="%1"><meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>%2</title>
<style>
body{background:#f1f5f9;color:#203247;font:15px/1.5 "Segoe UI",sans-serif;max-width:1100px;margin:32px auto;padding:0 20px}
header{background:#152a42;color:white;padding:22px 26px;border-radius:12px}
h1{font-size:26px;margin:4px 0 10px}small{color:#93e5d2;letter-spacing:1px}
strong{color:#146752}p{overflow-wrap:anywhere}
details{background:white;margin:6px 0;border-radius:7px;padding:12px 16px;break-inside:avoid}
summary{cursor:pointer;overflow-wrap:anywhere}summary b{display:inline-block;min-width:145px;color:#0b7052}
.failed b{color:#b33127}.missing b,.unchecked b{color:#8f5300}
em{color:#4258a0;margin-left:10px}table{border-collapse:collapse;width:100%;font-size:14px}
td,th{text-align:left;padding:7px;border-bottom:1px solid #dfe7ef;overflow-wrap:anywhere}
th{background:#e8eef5}code{color:#4258a0}details p{white-space:pre-line}
</style><header><small>VIEWER &nbsp; / &nbsp; %3</small>)html")
        .arg(tr("ru"), tr("Самопроверка кабины"), tr("ИМИТАЦИЯ БЕЗ СТЕНДА"));
    body += "<h1>" + escaped(panels.join(" · ")) + " · " + displayTime(completed) + "</h1>";
    body += escaped(summary());
    body += "</header><p>" + escaped(coverage())
        + (model < 0 ? tr(" · Без карты") : tr(" · Модель %1").arg(model)) + "</p>";
    if (!comparedTo.isEmpty())
        body += "<strong>" + escaped(differences()) + "</strong>";
    if (!removed.isEmpty())
        body += "<p>" + tr("Нет в текущем прогоне · ") + escaped(removed.join(", ")) + "</p>";
    body += tr("<p>Раскройте строку для сверки значений. Файлы сценариев проверяют свойства локально. "
               "Обратные сигналы проверяются во встроенных сценариях модели.</p>");
    for (const auto& r : rows) {
        body += "<details class=\"" + statuses.at(r.status) + "\"" + (r.status == Failed ? " open" : "")
            + "><summary><b>" + r.statusLabel() + "</b> "
            + (panels.size() > 1 ? escaped(r.panel) + " · " : QString()) + escaped(r.title)
            + " · " + escaped(r.result) + "<em>" + r.changeLabel() + "</em></summary>";
        const auto target = r.id.isEmpty() ? QString() : r.id + "." + r.key;
        body += "<p><code>" + escaped(target + "  " + r.source) + "</code>\n" + escaped(r.detail) + "</p>";
        if (!r.observations.isEmpty()) {
            body += tr("<table><tr><th>Этап</th><th>Сигнал или свойство</th><th>Ожидалось</th><th>Получено</th></tr>");
            int step = 0;
            for (const auto& value : r.observations) {
                const auto o = value.toObject();
                auto stage = stages.value(o["stage"].toString());
                if (o.contains("delayMs"))
                    stage += tr(" %1 · +%2 мс").arg(++step).arg(o["delayMs"].toInt());
                const auto key = o["target"].toString(o["source"].toString(target));
                body += "<tr><td>" + stage + "</td><td>" + escaped(key) + "</td><td>"
                        + shown(o["expected"]) + "</td><td>" + shown(o["actual"]) + "</td></tr>";
            }
            body += "</table>";
        }
        body += "</details>";
    }
    return (body + "</html>").toUtf8();
}
