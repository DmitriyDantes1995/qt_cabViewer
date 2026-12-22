#include "scenechannels.h"

#include <QCoreApplication>
#include <QTime>
#include <QtMath>
#include <algorithm>
#include <cmath>

namespace {
QString propertyTitle(const QString& key, const QVariantMap& metadata)
{
    const auto title = metadata.value("displayName", metadata.value("label")).toString();
    if (title.isEmpty())
        return key;
    if (title == "Value" && metadata.value("type") == "enum")
        return "Положение";
    return QCoreApplication::translate("ComponentProperties", title.toUtf8());
}

bool readRange(SceneChannel& channel, const QVariantMap& meta)
{
    bool lo = false, hi = false;
    channel.minimum = meta.value("min").toDouble(&lo);
    channel.maximum = meta.value("max").toDouble(&hi);
    if (!lo || !hi || !qIsFinite(channel.minimum) || !qIsFinite(channel.maximum)
        || channel.maximum <= channel.minimum)
        return false;
    channel.step = meta.value("step").toDouble();
    if (!qIsFinite(channel.step) || channel.step < 0)
        channel.step = 0;
    // Enumerate small stepped controls, sweep larger instrument scales.
    if (channel.step > 0 && (channel.maximum - channel.minimum) / channel.step <= 31) {
        const int last = qMax(1, qCeil((channel.maximum - channel.minimum) / channel.step - 1e-9));
        for (int i = 0; i <= last; ++i) {
            const double value = i == last ? channel.maximum : channel.minimum + i * channel.step;
            channel.positions.append({ value, QString::number(value) });
        }
    }
    return true;
}

// Use the effective calibration after the library profile and scene overrides
// have been applied. BaseSceneComponent normalizes and sorts calibration points.
QVariantMap gaugeChannels(QObject* object)
{
    if (!object->property("supportsGaugeCalibration").toBool())
        return {};
    QVariant profile;
    QMetaObject::invokeMethod(object, "gaugeComponentProfileData", Q_RETURN_ARG(QVariant, profile));
    return profile.toMap().value("channels").toMap();
}

void applyGaugeRange(QVariantMap& meta, const QVariantMap& gauge)
{
    if (gauge.isEmpty() || meta.contains("min") || meta.contains("max"))
        return;
    if (gauge.value("mappingMode") == "ByPoints") {
        const auto points = gauge.value("mappingPoints").toList();
        if (points.size() < 2)
            return;
        meta["min"] = points.first().toMap().value("input");
        meta["max"] = points.last().toMap().value("input");
    } else {
        meta["min"] = gauge.value("inputMin");
        meta["max"] = gauge.value("inputMax");
    }
}

bool readDomain(SceneChannel& channel, const QVariantMap& meta)
{
    const auto type = meta.value("type").toString().toLower();
    if (type == "number")
        return readRange(channel, meta);
    if (type == "bool" || type == "boolean") {
        channel.positions = { { false, "Выкл." }, { true, "Вкл." } };
    } else if (type == "enum") {
        const auto options = meta.value("values", meta.value("options")).toList();
        for (const auto& option : options) {
            const auto position = option.toMap();
            const auto label = position.value("label").toString();
            channel.positions.append({ position.value("value"),
                label.isEmpty() ? QString() : QCoreApplication::translate("ComponentProperties", label.toUtf8()) });
        }
    }
    return !channel.positions.isEmpty();
}
} // namespace

SceneChannels::SceneChannels(const QMap<QString, QObject*>& objects)
{
    for (auto it = objects.cbegin(); it != objects.cend(); ++it) {
        auto* obj = it.value();
        const auto gauges = gaugeChannels(obj);
        const auto schema = obj->property("propertySchema").toMap();
        const auto pulses = obj->property("componentInfo").toMap().value("pulseSequence").toStringList();
        auto keys = obj->property("customProperties").toMap().keys();
        const auto order = [&schema](const QString& key) {
            return schema.value(key).toMap().value("order", 1000).toInt();
        };
        std::stable_sort(keys.begin(), keys.end(), [&](const QString& a, const QString& b) {
            return order(a) < order(b);
        });
        auto& fields = m_fields[it.key()];
        for (const auto& key : keys) {
            auto meta = schema.value(key).toMap();
            // For legacy components without a schema only manual bindings are available.
            if (!schema.isEmpty() && !meta.value("bindable").toBool())
                continue;
            auto& field = fields[key];
            field.title = propertyTitle(key, meta);
            field.access = meta.value("access").toString().toLower();
            field.action = meta.value("action").toString();

            SceneChannel ch;
            if (!gauges.isEmpty() && meta.value("type") == "number")
                applyGaugeRange(meta, gauges.value(meta.value("gaugeChannel", key).toString()).toMap());
            if (!readDomain(ch, meta))
                continue;
            ch.id = it.key();
            ch.key = key;
            ch.title = field.title;
            ch.unit = meta.value("unit").toString();
            ch.format = meta.value("format").toString();
            ch.intervalMs = qMax(1, meta.value("intervalMs", 1000).toInt());
            ch.reverse = meta.value("reverse").toBool();
            if (ch.positions.size() == 2) {
                ch.pulse = pulses.indexOf(key);
                ch.pulseCount = pulses.size();
            }
            field.channelIndex = m_dynamic.size();
            m_dynamic.append(std::move(ch));
        }
    }
}

const SceneChannels::Field* SceneChannels::field(const QString& id, const QString& key) const
{
    const auto fields = m_fields.constFind(id);
    if (fields == m_fields.cend())
        return nullptr;
    const auto field = fields->constFind(key);
    return field == fields->cend() ? nullptr : &field.value();
}

const SceneChannel* SceneChannels::find(const QString& id, const QString& key) const
{
    const auto* descriptor = field(id, key);
    return descriptor && descriptor->channelIndex >= 0 ? &m_dynamic.at(descriptor->channelIndex) : nullptr;
}

QVariant SceneChannel::sample(qint64 elapsed, bool stepping) const
{
    if (pulse >= 0) {
        const int interval = stepping ? 1000 : pulseCount > 3 ? 400 : 1200;
        const bool pressed = (elapsed / interval) % pulseCount == pulse
            && (stepping || elapsed % interval < interval * 2 / 3);
        return positions.at(int(pressed)).value;
    }
    if (!positions.isEmpty()) {
        const auto index = (elapsed / intervalMs) % positions.size();
        return positions.at(reverse ? positions.size() - 1 - index : index).value;
    }
    const double ratio = (1.0 - std::cos((elapsed % 10000) * M_PI / 5000.0)) * .5;
    const double value = minimum + (maximum - minimum) * ratio;
    if (step <= 0 || value == maximum)
        return value;
    return qMin(maximum, minimum + std::round((value - minimum) / step) * step);
}

QString SceneChannel::label(const QVariant& value) const
{
    if (!value.isValid())
        return QStringLiteral("—");
    if (format == "time")
        return QTime(0, 0).addSecs(value.toInt()).toString("HH:mm:ss");
    for (const auto& pos : positions)
        if (pos.value == value)
            return pos.label.isEmpty() ? value.toString() : pos.label;
    const auto number = value.metaType().id() == QMetaType::Double
        ? QString::number(value.toDouble(), 'g', 5) : value.toString();
    return unit.isEmpty() ? number : number + " " + unit;
}
