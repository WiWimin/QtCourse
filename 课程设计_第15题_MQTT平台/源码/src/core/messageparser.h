#ifndef MESSAGEPARSER_H
#define MESSAGEPARSER_H

#include "core/messagetypes.h"

// ---------------------------------------------------------------------------
// 报文解析器：纯函数式实现，不依赖界面，便于单独测试
// 规则（与 1.1 说明书 4.2 节一致）：
//   1. 必须是 JSON 对象，否则判非法；
//   2. 必须有 device_id、msg_type 两个必填字段；
//   3. timestamp / seq / payload 缺失时给默认值，但仍认为合法（宽容解析）；
//   4. device_id 与 Topic 中的设备段不一致时记 warning，不判非法。
// ---------------------------------------------------------------------------
class MessageParser
{
public:
    static ParsedMessage parse(const QString &topic, const QByteArray &payload);

private:
    static QString topicDeviceId(const QString &topic);
};

#endif // MESSAGEPARSER_H
