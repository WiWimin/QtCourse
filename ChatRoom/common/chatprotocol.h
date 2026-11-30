#ifndef CHATPROTOCOL_H
#define CHATPROTOCOL_H

#include <QByteArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QString>

/**
 * @brief 聊天室通讯协议（服务器端与客户端共用）
 *
 * 帧格式：一条 JSON 对象 + '\n'
 * 为什么需要 '\n'：TCP 是字节流，本身没有“消息边界”。一次 readyRead 可能读到
 * 半条消息（拆包），也可能读到两条消息拼在一起（粘包）。用 '\n' 做分隔符，
 * 缓冲区里只要凑齐一个 '\n' 就切出一条完整消息，剩下的留在缓冲区等下次。
 *
 * 消息类型（与实验指导书中的示例保持一致）：
 *   login    C->S      {"type":"login","text":"昵称"}
 *   loginok  S->C      {"type":"loginok","username":"最终昵称","text":"欢迎..."}
 *   newuser  S->All    {"type":"newuser","username":"..."}
 *   leave    S->All    {"type":"leave","username":"..."}
 *   userlist S->C      {"type":"userlist","userlist":["a","b"]}
 *   message  C->S/S->All  {"type":"message","sender":"a","text":"..."}
 *   private  C->S      {"type":"private","to":"b","text":"..."}
 *            S->C      {"type":"private","sender":"a","to":"b","text":"..."}
 *   system   S->C      {"type":"system","text":"..."}
 *   logout   C->S      {"type":"logout"}
 */
namespace ChatProtocol {

static const char TYPE_LOGIN[]    = "login";
static const char TYPE_LOGIN_OK[] = "loginok";
static const char TYPE_NEW_USER[] = "newuser";
static const char TYPE_LEAVE[]    = "leave";
static const char TYPE_USER_LIST[]= "userlist";
static const char TYPE_MESSAGE[]  = "message";
static const char TYPE_PRIVATE[]  = "private";
static const char TYPE_SYSTEM[]   = "system";
static const char TYPE_LOGOUT[]   = "logout";

/// 单条消息的最大长度，超过就认为是异常客户端，直接丢弃
static const int MAX_FRAME_SIZE = 64 * 1024;

/**
 * @brief 把 JSON 对象编码成可发送的字节帧（Compact + '\n'）
 */
inline QByteArray encode(const QJsonObject &object)
{
    return QJsonDocument(object).toJson(QJsonDocument::Compact) + '\n';
}

/**
 * @brief 从缓冲区中取出第一条完整消息
 * @param buffer 收发缓冲区，取出的数据会从 buffer 中删除
 * @param frame  输出参数：一条完整的 JSON 文本（不含 '\n'）
 * @return true 表示取到了一条完整消息
 */
inline bool takeLine(QByteArray &buffer, QByteArray &frame)
{
    const int index = buffer.indexOf('\n');
    if (index < 0) {
        // 一直收不到 '\n'：可能对端在灌垃圾数据，防止内存被撑爆
        if (buffer.size() > MAX_FRAME_SIZE)
            buffer.clear();
        return false;
    }
    frame = buffer.left(index).trimmed();
    buffer.remove(0, index + 1);
    return true;
}

/**
 * @brief 解析一条 JSON 文本
 * @return 解析失败时返回空对象（isNull() == true）
 */
inline QJsonObject parse(const QByteArray &frame)
{
    QJsonParseError error;
    const QJsonDocument doc = QJsonDocument::fromJson(frame, &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject())
        return QJsonObject();
    return doc.object();
}

} // namespace ChatProtocol

#endif // CHATPROTOCOL_H