#ifndef CHATCLIENT_H
#define CHATCLIENT_H

#include <QAbstractSocket>
#include <QByteArray>
#include <QObject>
#include <QStringList>

class QTcpSocket;
class QTimer;
class QJsonObject;

/**
 * @brief 客户端的网络层封装（运行在 UI 线程，但完全不阻塞界面）
 *
 * 为什么客户端不需要单独的线程：
 *   客户端只有一个连接，用 QTcpSocket 的“信号 + 事件驱动”方式收发即可，
 *   connectToHost() / write() 都是非阻塞的，readyRead() 到了才处理数据，
 *   所以界面不会卡死。真正需要多线程的是服务器端（N 个客户端互不影响）。
 *
 * 这一层把 JSON 协议包装成“人类可读”的信号，界面层只关心业务事件。
 */
class ChatClient : public QObject
{
    Q_OBJECT

public:
    explicit ChatClient(QObject *parent = nullptr);
    ~ChatClient() override;

    enum State { Idle, Connecting, Online };

    void connectToServer(const QString &host, quint16 port);
    void disconnectFromServer();

    void login(const QString &nickname);
    void sendMessage(const QString &text);
    void sendPrivateMessage(const QString &to, const QString &text);

    State state() const { return m_state; }
    QString userName() const { return m_userName; }

signals:
    void connectedToServer();
    void connectFailed(const QString &reason);
    void loginAccepted(const QString &userName, const QString &notice);
    void disconnectedFromServer(const QString &reason);
    void userListUpdated(const QStringList &users);
    void messageReceived(const QString &sender, const QString &text);
    void privateMessageReceived(const QString &sender, const QString &text, bool fromSelf);
    void systemNotice(const QString &text);

private slots:
    void onConnected();
    void onReadyRead();
    void onDisconnected();
    void onSocketError(QAbstractSocket::SocketError error);
    void onConnectTimeout();

private:
    void handleObject(const QJsonObject &object);
    void writePacket(const QJsonObject &object);
    void resetState();

private:
    QTcpSocket *m_socket;
    QTimer *m_connectTimer;
    QByteArray m_buffer;
    State m_state;
    QString m_userName;
    QString m_pendingNick;
    bool m_errorNotified;   ///< 防止同一次断线重复弹提示（error 与 disconnected 会先后到达）
};

#endif // CHATCLIENT_H