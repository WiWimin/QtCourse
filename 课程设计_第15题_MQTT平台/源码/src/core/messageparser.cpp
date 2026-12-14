#include "core/messageparser.h"

#include <QDateTime>
#include <QJsonDocument>
#include <QJsonValue>
#include <QStringList>

QString ParsedMessage::summary() const
{
    if (!valid)
        return QStringLiteral("解析失败：%1").arg(error);

    if (msgType == QStringLiteral("telemetry")) {
        QStringList parts;
        const QStringList keys = {"temp", "hum", "lux"};
        for (const QString &k : keys) {
            if (payload.contains(k)) {
                const QJsonValue v = payload.value(k);
                const QString unit = (k == "temp") ? QStringLiteral("℃")
                                   : (k == "hum")  ? QStringLiteral("%")
                                                   : QStringLiteral("lx");
                parts << QStringLiteral("%1 %2").arg(
                    QString::number(v.toDouble(), 'f', k == "lux" ? 0 : 1), unit);
            }
        }
        return parts.join(QStringLiteral("  "));
    }
    if (msgType == QStringLiteral("heartbeat")) {
        return QStringLiteral("RSSI %1 dBm").arg(payload.value("rssi").toInt());
    }
    if (msgType == QStringLiteral("event")) {
        return QStringLiteral("%1 %2")
            .arg(payload.value("level").toString(), payload.value("message").toString());
    }
    if (msgType == QStringLiteral("cmd_ack")) {
        return QStringLiteral("seq=%1 %2 %3").arg(seq)
            .arg(payload.value("status").toString(), payload.value("message").toString());
    }
    if (msgType == QStringLiteral("cmd")) {
        return QStringLiteral("命令 %1").arg(payload.value("command").toString());
    }
    return QStringLiteral("未识别类型");
}

QString MessageParser::topicDeviceId(const QString &topic)
{
    // 约定 iot/{device_id}/...
    const QStringList seg = topic.split(QLatin1Char('/'));
    return seg.size() >= 3 ? seg.at(1) : QString();
}

ParsedMessage MessageParser::parse(const QString &topic, const QByteArray &payload)
{
    ParsedMessage m;
    m.topic = topic;
    m.raw = payload;

    QJsonParseError err{};
    const QJsonDocument doc = QJsonDocument::fromJson(payload, &err);
    if (err.error != QJsonParseError::NoError) {
        m.valid = false;
        m.error = QStringLiteral("非法 JSON：%1").arg(err.errorString());
        return m;
    }
    if (!doc.isObject()) {
        m.valid = false;
        m.error = QStringLiteral("报文不是 JSON 对象");
        return m;
    }

    const QJsonObject obj = doc.object();
    m.deviceId = obj.value(QStringLiteral("device_id")).toString();
    m.msgType  = obj.value(QStringLiteral("msg_type")).toString();
    m.timestamp = static_cast<qint64>(obj.value(QStringLiteral("timestamp")).toDouble());
    m.seq       = obj.value(QStringLiteral("seq")).toInt();
    m.payload   = obj.value(QStringLiteral("payload")).toObject();

    if (m.deviceId.isEmpty()) {
        m.valid = false;
        m.error = QStringLiteral("缺少必填字段 device_id");
        return m;
    }
    if (m.msgType.isEmpty()) {
        m.valid = false;
        m.error = QStringLiteral("缺少必填字段 msg_type");
        return m;
    }
    if (m.timestamp <= 0) {
        m.timestamp = QDateTime::currentMSecsSinceEpoch();   // 宽容：补当前时间
    }

    // Topic 与报文内的设备标识不一致：记录下来，不判为非法（便于排查设备串号）
    const QString tDev = topicDeviceId(topic);
    if (!tDev.isEmpty() && tDev != m.deviceId)
        m.error = QStringLiteral("Topic 设备段(%1)与 device_id(%2)不一致").arg(tDev, m.deviceId);

    m.valid = true;
    return m;
}
