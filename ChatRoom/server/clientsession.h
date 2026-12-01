#ifndef CLIENTSESSION_H
#define CLIENTSESSION_H

#include <QAtomicInt>
#include <QByteArray>
#include <QList>
#include <QMutex>
#include <QSemaphore>
#include <QString>
#include <QThread>

class QTcpSocket;

/**
 * @brief 一个客户端连接对应一个会话线程（Qt 多线程实现方法一：继承 QThread）
 *
 * 设计要点（实验报告里可以这样解释“线程承担什么任务 / 对象属于哪个线程”）：
 *  - 每个 ClientSession 继承 QThread，run() 里创建并使用 QTcpSocket，
 *    也就是说 socket 对象只被本线程访问，不存在“跨线程操作同一个 socket”的隐患。
 *  - 线程的任务只有一个：非阻塞地收发字节流。业务逻辑（解析 JSON、用户表、
 *    广播规则）全部通过信号抛回主线程的 ChatServer 处理，共享数据只由主线程读写，
 *    从根上避免了数据竞争。
 *  - 主线程要给它发消息时调用 deliver()，这是唯一跨线程访问的入口：
 *        QMutex 保护发送队列，QSemaphore 作为“待发送条数”的计数信号量。
 *    run() 里用 tryAcquire() 消费令牌，形成典型的生产者—消费者同步。
 */
class ClientSession : public QThread
{
    Q_OBJECT

public:
    explicit ClientSession(qintptr socketDescriptor, QObject *parent = nullptr);
    ~ClientSession() override;

    /// 线程安全：任意线程都可以调用，把一帧数据放进发送队列
    void deliver(const QByteArray &packet);

    /// 请求结束本会话（关闭连接、服务器停止时使用）
    void requestStop();

    /// 已登录昵称（只在主线程读写，因此不需要加锁）
    QString userName() const { return m_userName; }
    void setUserName(const QString &name) { m_userName = name; }

    qintptr descriptor() const { return m_descriptor; }

signals:
    /// 会话线程启动完成（携带对端地址，供服务器写日志）
    void sessionStarted(ClientSession *session, const QString &peerLabel);
    /// 收到一条完整消息帧（跨线程，自动走队列连接）
    void frameReceived(ClientSession *session, const QByteArray &frame);
    /// 会话结束（正常关闭、对端异常断开、发送失败等）
    void sessionClosed(ClientSession *session, const QString &reason);

protected:
    void run() override;

private:
    /// 把发送队列里已有的数据全部写出去；返回 false 表示连接已经不可用
    bool flushOutgoing(QTcpSocket *socket);

private:
    qintptr m_descriptor;

    QString m_userName;

    QMutex m_sendMutex;          ///< 保护 m_sendQueue
    QSemaphore m_sendSem;        ///< 待发送帧计数（生产者—消费者信号量）
    QList<QByteArray> m_sendQueue;
    QAtomicInt m_stopRequested;  ///< 原子标志，避免“停止”与“入队”竞争
};

#endif // CLIENTSESSION_H