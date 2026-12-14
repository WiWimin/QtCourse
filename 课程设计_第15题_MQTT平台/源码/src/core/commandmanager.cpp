#include "core/commandmanager.h"

#include <QDateTime>

CommandManager::CommandManager(QObject *parent)
    : QObject(parent)
{
}

void CommandManager::setSeqFloor(int nextSeq)
{
    if (nextSeq > m_nextSeq)
        m_nextSeq = nextSeq;
}

int CommandManager::indexOf(int seq) const
{
    for (int i = 0; i < m_records.size(); ++i) {
        if (m_records.at(i).seq == seq)
            return i;
    }
    return -1;
}

void CommandManager::emitPublish(const CommandRecord &r)
{
    emit publishRequested(r.deviceId, r.seq, r.command, r.params);
}

int CommandManager::send(const QString &deviceId, const QString &command,
                         const QJsonObject &params)
{
    CommandRecord r;
    r.seq      = m_nextSeq++;
    r.deviceId = deviceId;
    r.command  = command;
    r.params   = params;
    r.state    = QStringLiteral("sent");
    r.sentAt   = QDateTime::currentMSecsSinceEpoch();

    m_records.prepend(r);
    emit recordChanged(r.seq);
    emitPublish(r);
    return r.seq;
}

bool CommandManager::retry(int seq)
{
    const int i = indexOf(seq);
    if (i < 0)
        return false;

    CommandRecord &r = m_records[i];
    if (r.state == QStringLiteral("acked"))
        return false;                       // 已成功的没必要重发

    r.retry  += 1;
    r.state   = QStringLiteral("sent");
    r.sentAt  = QDateTime::currentMSecsSinceEpoch();
    r.ackAt   = 0;
    r.message.clear();

    emit recordChanged(seq);
    emitPublish(r);
    return true;
}

void CommandManager::onAck(int seq, const QString &deviceId,
                           const QString &status, const QString &message)
{
    const int i = indexOf(seq);
    if (i < 0)
        return;

    CommandRecord &r = m_records[i];
    if (r.deviceId != deviceId)
        return;                             // seq 相同但设备不同，不予采信

    r.state   = (status == QStringLiteral("ok")) ? QStringLiteral("acked")
                                                 : QStringLiteral("failed");
    r.ackAt   = QDateTime::currentMSecsSinceEpoch();
    r.message = message;
    emit recordChanged(seq);
}

void CommandManager::checkTimeouts()
{
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    for (int i = 0; i < m_records.size(); ++i) {
        CommandRecord &r = m_records[i];
        if (r.state == QStringLiteral("sent") && now - r.sentAt > kTimeoutMs) {
            r.state = QStringLiteral("timeout");
            emit recordChanged(r.seq);
        }
    }
}

int CommandManager::pendingCount() const
{
    int n = 0;
    for (const CommandRecord &r : m_records) {
        if (r.state == QStringLiteral("sent"))
            ++n;
    }
    return n;
}
