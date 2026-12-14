#ifndef COMMANDMANAGER_H
#define COMMANDMANAGER_H

#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QVector>

// 一条命令的生命周期记录
struct CommandRecord
{
    int         seq = 0;
    QString     deviceId;
    QString     command;
    QJsonObject params;
    QString     state;        // sent / acked / failed / timeout
    qint64      sentAt = 0;
    qint64      ackAt = 0;
    int         retry = 0;
    QString     message;
};

// ---------------------------------------------------------------------------
// 命令管理：seq 自增、下发、按 seq 匹配应答、5 秒超时判定、手动重试
// 只做状态机，不直接碰 MQTT —— 真正发布由 publishRequested 信号交给通信层
// ---------------------------------------------------------------------------
class CommandManager : public QObject
{
    Q_OBJECT

public:
    static constexpr int kTimeoutMs = 5000;

    explicit CommandManager(QObject *parent = nullptr);

    // 下发一条新命令，返回分配的 seq
    int send(const QString &deviceId, const QString &command, const QJsonObject &params);

    // 对超时命令重发（复用原 seq，便于设备侧去重）
    bool retry(int seq);

    // 应答匹配：seq + deviceId 双条件，避免不同设备 seq 碰撞
    void onAck(int seq, const QString &deviceId, const QString &status, const QString &message);

    // 接管历史最大 seq，保证重启后号段不重复
    void setSeqFloor(int nextSeq);

    // 超时扫描，由界面层每秒调用一次
    void checkTimeouts();

    const QVector<CommandRecord> &records() const { return m_records; }
    int pendingCount() const;

signals:
    void publishRequested(const QString &deviceId, int seq,
                          const QString &command, const QJsonObject &params);
    void recordChanged(int seq);          // 新增或状态变化
    void recordsReset();

private:
    int indexOf(int seq) const;
    void emitPublish(const CommandRecord &r);

    QVector<CommandRecord> m_records;
    int m_nextSeq = 1001;
};

#endif // COMMANDMANAGER_H
