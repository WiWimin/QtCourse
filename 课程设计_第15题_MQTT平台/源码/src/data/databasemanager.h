#ifndef DATABASEMANAGER_H
#define DATABASEMANAGER_H

#include "core/messagetypes.h"

#include <QObject>
#include <QSqlDatabase>
#include <QString>
#include <QVector>

// 设备档案（devices 表的一行）
struct DeviceInfo
{
    QString deviceId;
    QString name;
    QString groupName;
    QString fwVersion;
    QString status;          // online / offline
    qint64  lastSeen = 0;
};

// 事件记录（events 表的一行）
struct EventInfo
{
    qint64  id = 0;
    QString deviceId;
    QString level;
    QString code;
    QString message;
    QString ackState;        // pending / acked / closed
    qint64  ts = 0;
};

// ---------------------------------------------------------------------------
// 数据层：SQLite 持久化
//  - 首次启动自动建库建表（devices / telemetry / events / commands / messages）
//  - 提供设备登记与状态刷新、消息落库、统计查询
//  - 只在主线程使用（数据量小，避免多连接竞争）；如后续出现卡顿再迁线程
// ---------------------------------------------------------------------------
class DatabaseManager : public QObject
{
    Q_OBJECT

public:
    explicit DatabaseManager(QObject *parent = nullptr);
    ~DatabaseManager() override;

    // 打开（或创建）数据库并建表；失败时返回 false 并给出原因
    bool open(const QString &filePath, QString *errorText = nullptr);

    // 设备登记：不存在则插入，存在则更新最后活跃时间与固件版本
    void upsertDevice(const ParsedMessage &msg);

    // 按消息类型写入对应业务表，并统一写一条 messages 记录
    void saveMessage(const ParsedMessage &msg);

    // 统计
    int deviceCount() const;
    int onlineDeviceCount() const;
    int todayMessageCount() const;
    int pendingEventCount() const;

    // 心跳超时判定：超过秒数没有心跳的设备置为离线，返回受影响设备数
    int markOfflineDevices(int timeoutSec);

    // 列表查询
    QVector<DeviceInfo> devices() const;
    QVector<EventInfo>  events(int limit = 200) const;
    int ackEvent(qint64 eventId, const QString &note);
    int closeEvent(qint64 eventId, const QString &note);

    // 设备档案维护（手工建档 / 改名改分组 / 删除档案）
    bool insertDevice(const QString &deviceId, const QString &name,
                      const QString &group, QString *errorText = nullptr);
    bool updateDevice(const QString &deviceId, const QString &name, const QString &group);
    bool deleteDevice(const QString &deviceId);

    // 历史消息查询：sinceTs 为 0 表示不限时间
    QVector<ParsedMessage> recentMessages(int limit, qint64 sinceTs) const;

    // 命令记录落库（按 seq 覆盖写入，状态变化时反复调用即可）
    void saveCommand(int seq, const QString &deviceId, const QString &command,
                     const QString &paramsJson, const QString &state,
                     qint64 sentAt, qint64 ackAt, int retry, const QString &message);

    // 历史最大 seq：保证重启后 seq 继续递增，不与旧记录撞号
    int maxCommandSeq() const;

signals:
    void databaseError(const QString &text);

private:
    bool createTables(QString *errorText);
    void markDeviceOnline(const QString &deviceId);

    QSqlDatabase m_db;
    QString      m_connectionName;
};

#endif // DATABASEMANAGER_H
