#include "chatserver.h"

#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QMetaType>
#include <QTime>

#include "chatprotocol.h"
#include "clientsession.h"

namespace {

/// 线程池任务：一次广播的“扇出”
///
/// 主线程只负责算清楚这条消息要发给谁，真正的“逐条塞进各会话发送队列”
/// 交给线程池线程去做。好处是：广播给 N 个人不会占用主线程 N 次，
/// 界面/事件循环始终能及时响应新连接与日志刷新。
class BroadcastTask : public QRunnable
{
public:
    BroadcastTask(const QList<ClientSession *> &targets, const QByteArray &packet)
        : m_targets(targets), m_packet(packet)
    {
        setAutoDelete(true);
    }

    void run() override
    {
        for (ClientSession *session : m_targets)
            session->deliver(m_packet);   // deliver 内部由互斥量+信号量保护，线程安全
    }

private:
    QList<ClientSession *> m_targets;
    QByteArray m_packet;
};

/// 生成给界面显示的系统提示消息
QJsonObject systemMessage(const QString &text)
{
    QJsonObject object;
    object.insert(QStringLiteral("type"), QString::fromLatin1(ChatProtocol::TYPE_SYSTEM));
    object.insert(QStringLiteral("text"), text);
    return object;
}

} // namespace

ChatServer::ChatServer(QObject *parent)
    : QObject(parent)
    , m_tcpServer(new ThreadedTcpServer(this))
    , m_onlineCount(0)
{
    // 跨线程信号槽传递自定义类型指针时需要注册
    qRegisterMetaType<ClientSession *>("ClientSession *");

    m_pool.setMaxThreadCount(8);        // 线程池：最多 8 个发送任务并行
    m_pool.setExpiryTimeout(30000);     // 空闲线程 30 秒后回收

    connect(m_tcpServer, &ThreadedTcpServer::descriptorReady,
            this, &ChatServer::handleNewDescriptor);
}

ChatServer::~ChatServer()
{
    shutdown();
}

bool ChatServer::listen(quint16 port, QString *errorString)
{
    if (m_tcpServer->isListening())
        return true;

    if (!m_tcpServer->listen(QHostAddress::Any, port)) {
        if (errorString)
            *errorString = m_tcpServer->errorString();
        log(QStringLiteral("服务器启动失败：%1").arg(m_tcpServer->errorString()));
        return false;
    }

    log(QStringLiteral("服务器已启动，监听端口 %1，等待客户端连接……")
            .arg(m_tcpServer->serverPort()));
    emit listeningChanged(true);
    return true;
}

void ChatServer::shutdown()
{
    if (m_tcpServer->isListening()) {
        m_tcpServer->close();
        log(QStringLiteral("服务器已停止监听"));
    }

    // 1. 先请求所有会话线程退出
    const QList<ClientSession *> sessions = m_sessions;
    for (ClientSession *session : sessions)
        session->requestStop();

    // 2. 等线程真正结束（超时也继续，避免界面卡死在停止按钮上）
    for (ClientSession *session : sessions)
        session->wait(1500);

    m_sessions.clear();
    m_peerLabels.clear();

    // 3. 等线程池里的发送任务全部结束，再回收对象
    //    顺序很关键：先 waitForDone 再 delete，否则任务可能访问已销毁的会话
    m_pool.waitForDone(3000);
    for (ClientSession *session : m_allSessions) {
        session->requestStop();
        session->wait(500);
        delete session;
    }
    m_allSessions.clear();

    updateOnlineCount();
    emit listeningChanged(false);
}

bool ChatServer::isListening() const
{
    return m_tcpServer->isListening();
}

void ChatServer::handleNewDescriptor(qintptr socketDescriptor)
{
    // 连接建立在主线程，收发在会话线程；对象创建后立刻 start()
    ClientSession *session = new ClientSession(socketDescriptor);
    connect(session, &ClientSession::sessionStarted, this, &ChatServer::handleSessionStarted);
    connect(session, &ClientSession::frameReceived, this, &ChatServer::handleFrame);
    connect(session, &ClientSession::sessionClosed, this, &ChatServer::handleSessionClosed);

    m_sessions.append(session);
    m_allSessions.append(session);
    session->start();
}

void ChatServer::handleSessionStarted(ClientSession *session, const QString &peerLabel)
{
    m_peerLabels.insert(session, peerLabel);
    log(QStringLiteral("新的用户连接上了 %1").arg(peerLabel));
}

void ChatServer::handleFrame(ClientSession *session, const QByteArray &frame)
{
    const QJsonObject object = ChatProtocol::parse(frame);
    if (object.isEmpty()) {
        log(QStringLiteral("JSON 解析失败，已忽略：%1").arg(QString::fromUtf8(frame)));
        sendTo(session, systemMessage(QStringLiteral("消息格式错误，已被服务器忽略")));
        return;
    }

    // 与实验指导书的日志格式保持一致：先打印"收到的 JSON"
    log(QStringLiteral("JSON received %1")
            .arg(QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Indented)).trimmed()));

    const QString type = object.value(QStringLiteral("type")).toString();
    if (type == QLatin1String(ChatProtocol::TYPE_LOGIN)) {
        processLogin(session, object);
    } else if (type == QLatin1String(ChatProtocol::TYPE_MESSAGE)) {
        processMessage(session, object);
    } else if (type == QLatin1String(ChatProtocol::TYPE_PRIVATE)) {
        processPrivate(session, object);
    } else if (type == QLatin1String(ChatProtocol::TYPE_LOGOUT)) {
        log(QStringLiteral("用户 %1 请求退出").arg(session->userName()));
        session->requestStop();
    } else {
        log(QStringLiteral("未知消息类型：%1").arg(type));
        sendTo(session, systemMessage(QStringLiteral("未知的消息类型：%1").arg(type)));
    }
}

void ChatServer::processLogin(ClientSession *session, const QJsonObject &object)
{
    if (!session->userName().isEmpty()) {
        sendTo(session, systemMessage(
                           QStringLiteral("你已经在聊天室中，昵称为 %1").arg(session->userName())));
        return;
    }

    QString requested = object.value(QStringLiteral("text")).toString().trimmed();
    if (requested.isEmpty())
        requested = QStringLiteral("游客");
    requested = requested.left(16);                 // 限制长度，避免超长昵称破坏界面

    const QString name = makeUniqueName(requested);
    session->setUserName(name);

    QJsonObject accepted;
    accepted.insert(QStringLiteral("type"), QString::fromLatin1(ChatProtocol::TYPE_LOGIN_OK));
    accepted.insert(QStringLiteral("username"), name);
    accepted.insert(QStringLiteral("text"),
                    (name == requested)
                        ? QStringLiteral("欢迎 %1 进入聊天室").arg(name)
                        : QStringLiteral("昵称 %1 已被占用，服务器分配为 %2").arg(requested, name));
    sendTo(session, accepted);

    log(QStringLiteral("用户 %1 登录成功（请求昵称：%2）").arg(name, requested));

    QJsonObject newUser;
    newUser.insert(QStringLiteral("type"), QString::fromLatin1(ChatProtocol::TYPE_NEW_USER));
    newUser.insert(QStringLiteral("username"), name);
    broadcast(newUser);

    sendUserListToAll();
    updateOnlineCount();
}

void ChatServer::processMessage(ClientSession *session, const QJsonObject &object)
{
    if (session->userName().isEmpty()) {
        sendTo(session, systemMessage(QStringLiteral("请先登录再发言")));
        return;
    }

    QString text = object.value(QStringLiteral("text")).toString().trimmed();
    if (text.isEmpty())
        return;
    if (text.size() > 500)
        text = text.left(500);

    QJsonObject message;
    message.insert(QStringLiteral("type"), QString::fromLatin1(ChatProtocol::TYPE_MESSAGE));
    message.insert(QStringLiteral("sender"), session->userName());
    message.insert(QStringLiteral("text"), text);
    broadcast(message);
}

void ChatServer::processPrivate(ClientSession *session, const QJsonObject &object)
{
    if (session->userName().isEmpty()) {
        sendTo(session, systemMessage(QStringLiteral("请先登录再发言")));
        return;
    }

    QString to = object.value(QStringLiteral("to")).toString().trimmed();
    QString text = object.value(QStringLiteral("text")).toString().trimmed();
    if (text.isEmpty())
        return;
    if (text.size() > 500)
        text = text.left(500);

    // 私聊对象为空时退化成广播，容错处理
    ClientSession *target = to.isEmpty() ? nullptr : sessionByName(to);
    if (to.isEmpty()) {
        processMessage(session, object);
        return;
    }
    if (!target) {
        log(QStringLiteral("私聊失败：%1 不在线").arg(to));
        sendTo(session, systemMessage(QStringLiteral("用户 %1 不在线，消息未发送").arg(to)));
        return;
    }

    QJsonObject message;
    message.insert(QStringLiteral("type"), QString::fromLatin1(ChatProtocol::TYPE_PRIVATE));
    message.insert(QStringLiteral("sender"), session->userName());
    message.insert(QStringLiteral("to"), to);
    message.insert(QStringLiteral("text"), text);

    // 只发给目标与自己，服务器中转（选做功能）
    log(QStringLiteral("私聊转发：%1 -> %2").arg(session->userName(), to));
    sendTo(target, message);
    if (target != session)
        sendTo(session, message);
}

void ChatServer::sendTo(ClientSession *session, const QJsonObject &object)
{
    if (!session)
        return;
    const QByteArray packet = ChatProtocol::encode(object);
    const QString name = session->userName().isEmpty()
                             ? m_peerLabels.value(session, QStringLiteral("(未登录)"))
                             : session->userName();
    log(QStringLiteral("Sending to %1 - %2").arg(name, QString::fromUtf8(packet).trimmed()));
    session->deliver(packet);
}

void ChatServer::broadcast(const QJsonObject &object, ClientSession *except)
{
    const QByteArray packet = ChatProtocol::encode(object);
    log(QStringLiteral("broadcast received %1")
            .arg(QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Compact))));
    dispatchFrame(packet, except);
}

void ChatServer::dispatchFrame(const QByteArray &packet, ClientSession *except)
{
    // 先做一次快照：遍历过程中列表可能因为断线被修改
    const QList<ClientSession *> snapshot = m_sessions;
    QList<ClientSession *> targets;
    targets.reserve(snapshot.size());

    for (ClientSession *session : snapshot) {
        if (session == except)
            continue;
        if (session->userName().isEmpty())
            continue;                       // 未登录的连接不推送聊天数据

        log(QStringLiteral("Sending to %1 - %2")
                .arg(session->userName(), QString::fromUtf8(packet).trimmed()));
        targets.append(session);
    }

    if (targets.isEmpty())
        return;

    // 线程池负责扇出，主线程立即返回，不因客户端多而卡住
    m_pool.start(new BroadcastTask(targets, packet));
}

void ChatServer::sendUserList(ClientSession *session)
{
    QJsonObject object;
    object.insert(QStringLiteral("type"), QString::fromLatin1(ChatProtocol::TYPE_USER_LIST));
    object.insert(QStringLiteral("userlist"), QJsonArray::fromStringList(onlineNames()));
    sendTo(session, object);
}

void ChatServer::sendUserListToAll()
{
    // 全量下发的用户列表：每个客户端收到同一份，避免增量同步出错导致列表不一致
    QJsonObject object;
    object.insert(QStringLiteral("type"), QString::fromLatin1(ChatProtocol::TYPE_USER_LIST));
    object.insert(QStringLiteral("userlist"), QJsonArray::fromStringList(onlineNames()));
    broadcast(object);
}

void ChatServer::handleSessionClosed(ClientSession *session, const QString &reason)
{
    if (!m_sessions.contains(session))
        return;
    m_sessions.removeAll(session);

    const QString name = session->userName();
    const QString peer = m_peerLabels.value(session, QStringLiteral("未知地址"));

    if (name.isEmpty()) {
        log(QStringLiteral("客户端断开：%1（%2）").arg(peer, reason));
    } else {
        log(QStringLiteral("客户端断开：%1 %2（%3）").arg(name, peer, reason));

        QJsonObject leave;
        leave.insert(QStringLiteral("type"), QString::fromLatin1(ChatProtocol::TYPE_LEAVE));
        leave.insert(QStringLiteral("username"), name);
        broadcast(leave);

        sendUserListToAll();       // 退出后立刻全量刷新，保证各端列表一致
    }

    updateOnlineCount();
    // 会话对象不在这里 delete：线程池里可能还有正在执行的任务持有它的指针，
    // 统一留到 shutdown() 里 waitForDone() 之后再回收，避免野指针崩溃。
}

QList<ClientSession *> ChatServer::loggedInSessions() const
{
    QList<ClientSession *> result;
    for (ClientSession *session : m_sessions) {
        if (!session->userName().isEmpty())
            result.append(session);
    }
    return result;
}

QStringList ChatServer::onlineNames() const
{
    QStringList names;
    for (ClientSession *session : m_sessions) {
        if (!session->userName().isEmpty())
            names.append(session->userName());
    }
    return names;
}

ClientSession *ChatServer::sessionByName(const QString &name) const
{
    for (ClientSession *session : m_sessions) {
        if (session->userName() == name)
            return session;
    }
    return nullptr;
}

QString ChatServer::makeUniqueName(const QString &requested) const
{
    const QStringList names = onlineNames();
    if (!names.contains(requested))
        return requested;

    // 与实验指导书的示例一致：重名时服务器自动加 '*'
    QString candidate = requested + QLatin1Char('*');
    while (names.contains(candidate) && candidate.size() < 20)
        candidate += QLatin1Char('*');

    int index = 1;
    while (names.contains(candidate)) {
        ++index;
        candidate = QStringLiteral("%1*%2").arg(requested).arg(index);
    }
    return candidate;
}

void ChatServer::updateOnlineCount()
{
    const int count = loggedInSessions().size();
    if (count == m_onlineCount)
        return;
    m_onlineCount = count;
    emit onlineCountChanged(count);
}

void ChatServer::log(const QString &text)
{
    emit logLine(QStringLiteral("[%1] %2")
                     .arg(QTime::currentTime().toString(QStringLiteral("HH:mm:ss")), text));
}