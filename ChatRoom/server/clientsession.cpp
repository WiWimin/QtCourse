#include "clientsession.h"

#include <QAbstractSocket>
#include <QDebug>
#include <QHostAddress>
#include <QMutexLocker>
#include <QTcpSocket>

#include "chatprotocol.h"

namespace {
/// 发送队列上限：某个客户端长时间不读数据时，丢弃最旧的帧，避免服务器内存被拖垮
const int kMaxQueueSize = 512;
}

ClientSession::ClientSession(qintptr socketDescriptor, QObject *parent)
    : QThread(parent)
    , m_descriptor(socketDescriptor)
    , m_stopRequested(0)
{
}

ClientSession::~ClientSession()
{
    // 析构前必须保证线程已经退出，否则 delete 一个运行中的 QThread 会直接崩溃
    requestStop();
    if (isRunning())
        wait(2000);
}

void ClientSession::deliver(const QByteArray &packet)
{
    if (m_stopRequested.loadAcquire() != 0)
        return;

    {
        QMutexLocker locker(&m_sendMutex);
        if (m_sendQueue.size() >= kMaxQueueSize)
            m_sendQueue.removeFirst();   // 丢最旧的，保证新消息还能出去
        m_sendQueue.append(packet);
    }
    // 关键：先入队再 release，消费端只要拿到令牌就一定能取到数据
    m_sendSem.release(1);
}

void ClientSession::requestStop()
{
    m_stopRequested.storeRelease(1);
    m_sendSem.release(1);   // 唤醒可能正在等待令牌的线程
}

bool ClientSession::flushOutgoing(QTcpSocket *socket)
{
    while (m_sendSem.tryAcquire(1)) {
        QByteArray packet;
        {
            QMutexLocker locker(&m_sendMutex);
            if (m_sendQueue.isEmpty())
                break;          // 令牌比数据多（例如丢帧时），直接退出
            packet = m_sendQueue.takeFirst();
        }
        if (socket->state() != QAbstractSocket::ConnectedState)
            return false;
        if (socket->write(packet) != packet.size())
            return false;       // 写失败说明对端已经出问题
    }
    socket->flush();
    return true;
}

void ClientSession::run()
{
    // 注意：socket 在本线程中创建，之后只由本线程访问
    QTcpSocket socket;
    if (!socket.setSocketDescriptor(m_descriptor)) {
        emit sessionClosed(this, QStringLiteral("socket 初始化失败"));
        return;
    }

    const QString peerLabel = QStringLiteral("%1:%2")
                                  .arg(socket.peerAddress().toString())
                                  .arg(socket.peerPort());
    emit sessionStarted(this, peerLabel);

    QByteArray buffer;
    QString reason = QStringLiteral("连接已断开");

    while (m_stopRequested.loadAcquire() == 0) {
        // ① 先尽量把待发送数据写出去（不阻塞）
        if (!flushOutgoing(&socket)) {
            reason = QStringLiteral("发送失败：%1").arg(socket.errorString());
            break;
        }

        // ② 再收数据。有数据要发时用极短超时，保证发送与接收都不饿死
        const int waitMs = (m_sendSem.available() > 0) ? 1 : 30;
        if (socket.waitForReadyRead(waitMs)) {
            buffer += socket.readAll();
            QByteArray frame;
            while (ChatProtocol::takeLine(buffer, frame)) {
                if (!frame.isEmpty())
                    emit frameReceived(this, frame);
            }
        }

        // ③ 连接状态检查：对端异常退出（进程被杀、网线拔掉）会落到这里
        if (socket.state() == QAbstractSocket::UnconnectedState) {
            if (socket.error() == QAbstractSocket::RemoteHostClosedError)
                reason = QStringLiteral("对端关闭了连接");
            else if (socket.error() != QAbstractSocket::UnknownSocketError)
                reason = QStringLiteral("网络异常：%1").arg(socket.errorString());
            break;
        }
    }

    if (m_stopRequested.loadAcquire() != 0)
        reason = QStringLiteral("服务器主动断开");

    // 收尾：把队列里剩下的数据尽力发完再断开，避免“消息丢了”
    flushOutgoing(&socket);
    socket.flush();
    socket.waitForBytesWritten(200);
    socket.disconnectFromHost();
    if (socket.state() != QAbstractSocket::UnconnectedState)
        socket.waitForDisconnected(200);

    emit sessionClosed(this, reason);
}