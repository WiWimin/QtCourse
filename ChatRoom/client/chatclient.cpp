#include "chatclient.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QTcpSocket>
#include <QTimer>

#include "chatprotocol.h"

ChatClient::ChatClient(QObject *parent)
    : QObject(parent)
    , m_socket(new QTcpSocket(this))
    , m_connectTimer(new QTimer(this))
    , m_state(Idle)
    , m_errorNotified(false)
{
    m_socket->setSocketOption(QAbstractSocket::LowDelayOption, 1);  // 聊天消息不要 Nagle 攒包

    connect(m_socket, &QTcpSocket::connected, this, &ChatClient::onConnected);
    connect(m_socket, &QTcpSocket::readyRead, this, &ChatClient::onReadyRead);
    connect(m_socket, &QTcpSocket::disconnected, this, &ChatClient::onDisconnected);
    connect(m_socket, QOverload<QAbstractSocket::SocketError>::of(&QTcpSocket::error),
            this, &ChatClient::onSocketError);

    m_connectTimer->setSingleShot(true);
    connect(m_connectTimer, &QTimer::timeout, this, &ChatClient::onConnectTimeout);
}

ChatClient::~ChatClient()
{
    // 析构时不再发信号，直接断开
    m_socket->abort();
}

void ChatClient::connectToServer(const QString &host, quint16 port)
{
    if (m_state != Idle) {
        m_socket->abort();
        resetState();
    }

    m_buffer.clear();
    m_errorNotified = false;
    m_state = Connecting;
    m_socket->connectToHost(host, port);

    // 非阻塞连接：不等待，但要有超时提示，否则用户会以为界面卡死
    m_connectTimer->start(5000);
}

void ChatClient::disconnectFromServer()
{
    if (m_state == Online) {
        QJsonObject logout;
        logout.insert(QStringLiteral("type"), QString::fromLatin1(ChatProtocol::TYPE_LOGOUT));
        writePacket(logout);
        m_socket->flush();
        m_socket->waitForBytesWritten(200);   // 只等 200ms，不影响界面流畅度
    }
    m_socket->disconnectFromHost();
    resetState();
}

void ChatClient::login(const QString &nickname)
{
    m_pendingNick = nickname;
    QJsonObject object;
    object.insert(QStringLiteral("type"), QString::fromLatin1(ChatProtocol::TYPE_LOGIN));
    object.insert(QStringLiteral("text"), nickname);
    writePacket(object);
}

void ChatClient::sendMessage(const QString &text)
{
    if (m_state != Online || text.trimmed().isEmpty())
        return;
    QJsonObject object;
    object.insert(QStringLiteral("type"), QString::fromLatin1(ChatProtocol::TYPE_MESSAGE));
    object.insert(QStringLiteral("text"), text.trimmed());
    writePacket(object);
}

void ChatClient::sendPrivateMessage(const QString &to, const QString &text)
{
    if (m_state != Online || to.isEmpty() || text.trimmed().isEmpty())
        return;
    QJsonObject object;
    object.insert(QStringLiteral("type"), QString::fromLatin1(ChatProtocol::TYPE_PRIVATE));
    object.insert(QStringLiteral("to"), to);
    object.insert(QStringLiteral("text"), text.trimmed());
    writePacket(object);
}

void ChatClient::onConnected()
{
    m_connectTimer->stop();
    emit connectedToServer();
}

void ChatClient::onReadyRead()
{
    m_buffer += m_socket->readAll();

    QByteArray frame;
    while (ChatProtocol::takeLine(m_buffer, frame)) {
        if (frame.isEmpty())
            continue;
        const QJsonObject object = ChatProtocol::parse(frame);
        if (object.isEmpty()) {
            emit systemNotice(QStringLiteral("收到一条无法解析的消息，已忽略"));
            continue;
        }
        handleObject(object);
    }
}

void ChatClient::onDisconnected()
{
    m_connectTimer->stop();
    const bool wasOnline = (m_state == Online);
    resetState();
    // 主动退出时 disconnectFromServer() 已把状态复位，这里不会重复提示
    if (wasOnline && !m_errorNotified)
        emit disconnectedFromServer(QStringLiteral("与服务器的连接已断开"));
    m_errorNotified = false;
}

void ChatClient::onSocketError(QAbstractSocket::SocketError error)
{
    Q_UNUSED(error)
    if (m_errorNotified)
        return;

    if (m_state == Connecting) {
        m_errorNotified = true;
        m_connectTimer->stop();
        resetState();
        emit connectFailed(m_socket->errorString());
    } else if (m_state == Online) {
        m_errorNotified = true;
        emit disconnectedFromServer(QStringLiteral("网络异常：%1").arg(m_socket->errorString()));
        resetState();
    }
}

void ChatClient::onConnectTimeout()
{
    if (m_state != Connecting)
        return;
    m_errorNotified = true;
    m_socket->abort();
    resetState();
    emit connectFailed(QStringLiteral("连接超时，请检查服务器地址与端口"));
}

void ChatClient::handleObject(const QJsonObject &object)
{
    const QString type = object.value(QStringLiteral("type")).toString();

    if (type == QLatin1String(ChatProtocol::TYPE_LOGIN_OK)) {
        m_userName = object.value(QStringLiteral("username")).toString();
        m_state = Online;
        emit loginAccepted(m_userName, object.value(QStringLiteral("text")).toString());
    } else if (type == QLatin1String(ChatProtocol::TYPE_USER_LIST)) {
        QStringList users;
        const QJsonArray array = object.value(QStringLiteral("userlist")).toArray();
        for (const QJsonValue &value : array) {
            if (value.isString())
                users.append(value.toString());
        }
        emit userListUpdated(users);
    } else if (type == QLatin1String(ChatProtocol::TYPE_MESSAGE)) {
        emit messageReceived(object.value(QStringLiteral("sender")).toString(),
                             object.value(QStringLiteral("text")).toString());
    } else if (type == QLatin1String(ChatProtocol::TYPE_PRIVATE)) {
        const QString sender = object.value(QStringLiteral("sender")).toString();
        emit privateMessageReceived(sender,
                                    object.value(QStringLiteral("text")).toString(),
                                    sender == m_userName);
    } else if (type == QLatin1String(ChatProtocol::TYPE_SYSTEM)) {
        emit systemNotice(object.value(QStringLiteral("text")).toString());
    } else if (type == QLatin1String(ChatProtocol::TYPE_NEW_USER)) {
        emit systemNotice(QStringLiteral("%1 加入了聊天室")
                              .arg(object.value(QStringLiteral("username")).toString()));
    } else if (type == QLatin1String(ChatProtocol::TYPE_LEAVE)) {
        emit systemNotice(QStringLiteral("%1 离开了聊天室")
                              .arg(object.value(QStringLiteral("username")).toString()));
    }
}

void ChatClient::writePacket(const QJsonObject &object)
{
    if (m_socket->state() != QAbstractSocket::ConnectedState)
        return;
    m_socket->write(ChatProtocol::encode(object));
}

void ChatClient::resetState()
{
    m_state = Idle;
    m_userName.clear();
    m_buffer.clear();
}