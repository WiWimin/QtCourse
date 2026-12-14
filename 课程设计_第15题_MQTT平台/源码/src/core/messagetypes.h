#ifndef MESSAGETYPES_H
#define MESSAGETYPES_H

#include <QByteArray>
#include <QJsonObject>
#include <QMetaType>
#include <QString>

// ---------------------------------------------------------------------------
// 解析后的统一消息结构：无论遥测、心跳、事件还是命令应答，都先归一成这个结构，
// 便于入库、上屏和统计。valid=false 时 error 里说明原因（如缺字段、非 JSON）。
// ---------------------------------------------------------------------------
struct ParsedMessage
{
    QString      topic;        // 原始 Topic
    QString      deviceId;     // device_id 字段
    QString      msgType;      // telemetry / heartbeat / event / cmd / cmd_ack
    qint64       timestamp = 0;
    int          seq = 0;
    QJsonObject  payload;      // 业务载荷
    QByteArray   raw;          // 原始报文字节（保留用于详情展示与排查）
    bool         valid = false;
    QString      error;        // 非法原因

    // 列表展示用的摘要：取载荷里最关键的 2~3 个字段
    QString summary() const;
};

Q_DECLARE_METATYPE(ParsedMessage)

#endif // MESSAGETYPES_H
