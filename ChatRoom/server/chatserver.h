#ifndef CHATSERVER_H
#define CHATSERVER_H

#include <QHash>
#include <QList>
#include <QObject>
#include <QSemaphore>
#include <QStringList>
#include <QTcpServer>
#include <QThreadPool>
#include <QJsonObject>

class ClientSession;

/**
 * @brief 只负责“把新连接描述符交出来”的 TCP 服务器
 *
 * 默认的 QTcpServer 会在主线程里创建 QTcpSocket 再发 newConnection 信号。
 * 但我们要把 socket 交给工作线程使用，跨线程使用同一个 socket 对象很容易出问题，
 * 所以这里重写 incomingConnection()，只把原始描述符（qintptr）抛出去，
 * 让会话线程自己用 setSocketDescriptor() 创建属于它的 socket。
 */
class ThreadedTcpServer : public QTcpServer
{
    Q_OBJECT

public:
    explicit ThreadedTcpServer(QObject *parent = nullptr) : QTcpServer(parent) {}

signals:
    void descriptorReady(qintptr socketDescriptor);

protected:
    void incomingConnection(qintptr socketDescriptor) override
    {
        emit descriptorReady(socketDescriptor);
    }
};

/**
 * @brief 聊天室服务器：会话管理 + JSON 协议处理 + 广播
 *
 * 线程模型（报告里要讲清的三件事）：
 *  1. 线程承担的任务：
 *       - 每个 ClientSession（继承 QThread）只做“一个客户端的收与发”；
 *       - 主线程的 ChatServer 做业务：解析 JSON、维护在线用户表、决定广播给谁；
 *       - QThreadPool 线程池负责把广播帧“扇出”到各个会话的发送队列。
 *  2. 对象所属线程：
 *       - ChatServer / ThreadedTcpServer 属于主线程；
 *       - QTcpSocket 属于各自的会话线程；
 *       - ClientSession 对象本身由主线程创建和管理，但它的 run() 运行在自己线程里。
 *  3. 跨线程通信方式：
 *       - 会话线程 -> 主线程：信号槽（自动使用 Qt::QueuedConnection），
 *         参数只有指针和 QByteArray，不共享可变状态；
 *       - 主线程/线程池 -> 会话线程：deliver() + QMutex 保护队列 + QSemaphore 计数。
 */
class ChatServer : public QObject
{
    Q_OBJECT

public:
    explicit ChatServer(QObject *parent = nullptr);
    ~ChatServer() override;

    bool listen(quint16 port, QString *errorString = nullptr);
    void shutdown();

    bool isListening() const;
    int onlineCount() const { return m_onlineCount; }

signals:
    void logLine(const QString &text);
    void listeningChanged(bool listening);
    void onlineCountChanged(int count);

private slots:
    void handleNewDescriptor(qintptr socketDescriptor);
    void handleSessionStarted(ClientSession *session, const QString &peerLabel);
    void handleFrame(ClientSession *session, const QByteArray &frame);
    void handleSessionClosed(ClientSession *session, const QString &reason);

private:
    // ---- 协议处理 ----
    void processLogin(ClientSession *session, const QJsonObject &object);
    void processMessage(ClientSession *session, const QJsonObject &object);
    void processPrivate(ClientSession *session, const QJsonObject &object);

    // ---- 发送与广播 ----
    void sendTo(ClientSession *session, const QJsonObject &object);
    void broadcast(const QJsonObject &object, ClientSession *except = nullptr);
    void dispatchFrame(const QByteArray &packet, ClientSession *except = nullptr);
    void sendUserList(ClientSession *session);
    void sendUserListToAll();

    // ---- 用户表 ----
    QList<ClientSession *> loggedInSessions() const;
    QStringList onlineNames() const;
    ClientSession *sessionByName(const QString &name) const;
    QString makeUniqueName(const QString &requested) const;
    void updateOnlineCount();

    void log(const QString &text);

private:
    ThreadedTcpServer *m_tcpServer;
    QList<ClientSession *> m_sessions;      ///< 当前仍然在线的连接
    QList<ClientSession *> m_allSessions;   ///< 生命周期内创建过的全部会话（统一回收，防止野指针）
    QHash<ClientSession *, QString> m_peerLabels;
    QThreadPool m_pool;                     ///< 广播扇出用的线程池
    int m_onlineCount;
};

#endif // CHATSERVER_H