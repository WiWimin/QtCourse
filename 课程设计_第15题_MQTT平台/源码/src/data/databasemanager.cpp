#include "data/databasemanager.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

DatabaseManager::DatabaseManager(QObject *parent)
    : QObject(parent)
    , m_connectionName(QStringLiteral("iot_monitor"))
{
}

DatabaseManager::~DatabaseManager()
{
    if (m_db.isOpen())
        m_db.close();
    m_db = QSqlDatabase();                       // 先释放引用再移除连接
    QSqlDatabase::removeDatabase(m_connectionName);
}

bool DatabaseManager::open(const QString &filePath, QString *errorText)
{
    const QFileInfo fi(filePath);
    QDir().mkpath(fi.absolutePath());            // 目录不存在时自动创建

    if (QSqlDatabase::contains(m_connectionName))
        m_db = QSqlDatabase::database(m_connectionName);
    else
        m_db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connectionName);

    m_db.setDatabaseName(filePath);
    if (!m_db.open()) {
        if (errorText) *errorText = m_db.lastError().text();
        return false;
    }

    // SQLite 并发与性能的常用设置
    QSqlQuery pragma(m_db);
    pragma.exec(QStringLiteral("PRAGMA journal_mode=WAL"));
    pragma.exec(QStringLiteral("PRAGMA synchronous=NORMAL"));

    return createTables(errorText);
}

bool DatabaseManager::createTables(QString *errorText)
{
    const QStringList ddl = {
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS devices ("
            " id INTEGER PRIMARY KEY AUTOINCREMENT,"
            " device_id TEXT UNIQUE NOT NULL,"
            " name TEXT, group_name TEXT, fw_version TEXT,"
            " status TEXT DEFAULT 'offline',"
            " last_seen INTEGER DEFAULT 0,"
            " created_at INTEGER)"),
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS telemetry ("
            " id INTEGER PRIMARY KEY AUTOINCREMENT,"
            " device_id TEXT NOT NULL, ts INTEGER, seq INTEGER,"
            " temp REAL, hum REAL, lux REAL, raw TEXT)"),
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS events ("
            " id INTEGER PRIMARY KEY AUTOINCREMENT,"
            " device_id TEXT NOT NULL, level TEXT, code TEXT, message TEXT,"
            " ts INTEGER, ack_state TEXT DEFAULT 'pending', note TEXT)"),
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS commands ("
            " id INTEGER PRIMARY KEY AUTOINCREMENT,"
            " device_id TEXT NOT NULL, seq INTEGER, command TEXT, params TEXT,"
            " state TEXT DEFAULT 'sent', sent_at INTEGER, ack_at INTEGER,"
            " retry INTEGER DEFAULT 0, error TEXT)"),
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS messages ("
            " id INTEGER PRIMARY KEY AUTOINCREMENT,"
            " topic TEXT, device_id TEXT, msg_type TEXT, raw TEXT,"
            " ts INTEGER, valid INTEGER DEFAULT 1, err_msg TEXT)"),
        QStringLiteral("CREATE INDEX IF NOT EXISTS idx_tel ON telemetry(device_id, ts)"),
        QStringLiteral("CREATE INDEX IF NOT EXISTS idx_msg_ts ON messages(ts)"),
        QStringLiteral("CREATE INDEX IF NOT EXISTS idx_cmd_seq ON commands(seq)")
    };

    QSqlQuery q(m_db);
    for (const QString &sql : ddl) {
        if (!q.exec(sql)) {
            if (errorText) *errorText = q.lastError().text();
            return false;
        }
    }
    return true;
}

void DatabaseManager::markDeviceOnline(const QString &deviceId)
{
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral(
        "UPDATE devices SET status='online', last_seen=? WHERE device_id=?"));
    q.addBindValue(QDateTime::currentMSecsSinceEpoch());
    q.addBindValue(deviceId);
    q.exec();
}

void DatabaseManager::upsertDevice(const ParsedMessage &msg)
{
    // 设备自描述字段：心跳里带了就写入，没带就保留原值
    const QString name  = msg.payload.value(QStringLiteral("name")).toString();
    const QString group = msg.payload.value(QStringLiteral("group")).toString();
    const QString fw    = msg.payload.value(QStringLiteral("fw")).toString();

    QSqlQuery q(m_db);
    q.prepare(QStringLiteral(
        "INSERT INTO devices(device_id, name, group_name, fw_version, status, last_seen, created_at)"
        " VALUES(?, ?, ?, ?, 'online', ?, ?)"
        " ON CONFLICT(device_id) DO UPDATE SET"
        "   status='online', last_seen=excluded.last_seen,"
        "   name=CASE WHEN excluded.name<>'' THEN excluded.name ELSE devices.name END,"
        "   group_name=CASE WHEN excluded.group_name<>'' THEN excluded.group_name"
        "                   ELSE devices.group_name END,"
        "   fw_version=CASE WHEN excluded.fw_version<>'' THEN excluded.fw_version"
        "                   ELSE devices.fw_version END"));
    q.addBindValue(msg.deviceId);
    q.addBindValue(name);
    q.addBindValue(group);
    q.addBindValue(fw);
    q.addBindValue(msg.timestamp);
    q.addBindValue(QDateTime::currentMSecsSinceEpoch());

    if (!q.exec()) {
        emit databaseError(QStringLiteral("设备登记失败：%1").arg(q.lastError().text()));
        return;
    }
    markDeviceOnline(msg.deviceId);
}

void DatabaseManager::saveMessage(const ParsedMessage &msg)
{
    // 1) 原始报文统一入 messages 表（含非法报文，便于异常排查）
    {
        QSqlQuery q(m_db);
        q.prepare(QStringLiteral(
            "INSERT INTO messages(topic, device_id, msg_type, raw, ts, valid, err_msg)"
            " VALUES(?, ?, ?, ?, ?, ?, ?)"));
        q.addBindValue(msg.topic);
        q.addBindValue(msg.deviceId);
        q.addBindValue(msg.msgType);
        q.addBindValue(QString::fromUtf8(msg.raw));
        q.addBindValue(msg.timestamp);
        q.addBindValue(msg.valid ? 1 : 0);
        q.addBindValue(msg.error);
        if (!q.exec())
            emit databaseError(QStringLiteral("消息入库失败：%1").arg(q.lastError().text()));
    }

    if (!msg.valid)
        return;                                          // 非法报文只留档，不进业务表

    // 2) 按类型写业务表
    if (msg.msgType == QStringLiteral("telemetry")) {
        QSqlQuery q(m_db);
        q.prepare(QStringLiteral(
            "INSERT INTO telemetry(device_id, ts, seq, temp, hum, lux, raw)"
            " VALUES(?, ?, ?, ?, ?, ?, ?)"));
        q.addBindValue(msg.deviceId);
        q.addBindValue(msg.timestamp);
        q.addBindValue(msg.seq);
        q.addBindValue(msg.payload.value(QStringLiteral("temp")).toDouble());
        q.addBindValue(msg.payload.value(QStringLiteral("hum")).toDouble());
        q.addBindValue(msg.payload.value(QStringLiteral("lux")).toDouble());
        q.addBindValue(QString::fromUtf8(msg.raw));
        if (!q.exec())
            emit databaseError(QStringLiteral("遥测入库失败：%1").arg(q.lastError().text()));
    } else if (msg.msgType == QStringLiteral("event")) {
        QSqlQuery q(m_db);
        q.prepare(QStringLiteral(
            "INSERT INTO events(device_id, level, code, message, ts, ack_state)"
            " VALUES(?, ?, ?, ?, ?, 'pending')"));
        q.addBindValue(msg.deviceId);
        q.addBindValue(msg.payload.value(QStringLiteral("level")).toString());
        q.addBindValue(msg.payload.value(QStringLiteral("code")).toString());
        q.addBindValue(msg.payload.value(QStringLiteral("message")).toString());
        q.addBindValue(msg.timestamp);
        if (!q.exec())
            emit databaseError(QStringLiteral("事件入库失败：%1").arg(q.lastError().text()));
    } else if (msg.msgType == QStringLiteral("heartbeat")) {
        markDeviceOnline(msg.deviceId);
    } else if (msg.msgType == QStringLiteral("cmd_ack")) {
        QSqlQuery q(m_db);
        q.prepare(QStringLiteral(
            "UPDATE commands SET state=?, ack_at=?, error=? WHERE seq=? AND device_id=?"));
        const QString status = msg.payload.value(QStringLiteral("status")).toString();
        q.addBindValue(status == QStringLiteral("ok") ? QStringLiteral("acked")
                                                      : QStringLiteral("failed"));
        q.addBindValue(QDateTime::currentMSecsSinceEpoch());
        q.addBindValue(msg.payload.value(QStringLiteral("message")).toString());
        q.addBindValue(msg.seq);
        q.addBindValue(msg.deviceId);
        q.exec();
    }
}

int DatabaseManager::deviceCount() const
{
    QSqlQuery q(m_db);
    if (q.exec(QStringLiteral("SELECT COUNT(*) FROM devices")) && q.next())
        return q.value(0).toInt();
    return 0;
}

int DatabaseManager::onlineDeviceCount() const
{
    QSqlQuery q(m_db);
    if (q.exec(QStringLiteral("SELECT COUNT(*) FROM devices WHERE status='online'")) && q.next())
        return q.value(0).toInt();
    return 0;
}

int DatabaseManager::todayMessageCount() const
{
    const qint64 dayStart = QDateTime(QDate::currentDate(), QTime(0, 0)).toMSecsSinceEpoch();
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral("SELECT COUNT(*) FROM messages WHERE ts >= ?"));
    q.addBindValue(dayStart);
    if (q.exec() && q.next())
        return q.value(0).toInt();
    return 0;
}

int DatabaseManager::pendingEventCount() const
{
    QSqlQuery q(m_db);
    if (q.exec(QStringLiteral("SELECT COUNT(*) FROM events WHERE ack_state='pending'")) && q.next())
        return q.value(0).toInt();
    return 0;
}

int DatabaseManager::markOfflineDevices(int timeoutSec)
{
    const qint64 deadline = QDateTime::currentMSecsSinceEpoch() - timeoutSec * 1000LL;
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral(
        "UPDATE devices SET status='offline' WHERE status='online' AND last_seen < ?"));
    q.addBindValue(deadline);
    q.exec();
    return q.numRowsAffected();
}

QVector<DeviceInfo> DatabaseManager::devices() const
{
    QVector<DeviceInfo> list;
    QSqlQuery q(m_db);
    if (!q.exec(QStringLiteral(
            "SELECT device_id, name, group_name, fw_version, status, last_seen"
            " FROM devices ORDER BY device_id")))
        return list;

    while (q.next()) {
        DeviceInfo d;
        d.deviceId   = q.value(0).toString();
        d.name       = q.value(1).toString();
        d.groupName  = q.value(2).toString();
        d.fwVersion  = q.value(3).toString();
        d.status     = q.value(4).toString();
        d.lastSeen   = q.value(5).toLongLong();
        list.append(d);
    }
    return list;
}

QVector<EventInfo> DatabaseManager::events(int limit) const
{
    QVector<EventInfo> list;
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral(
        "SELECT id, device_id, level, code, message, ack_state, ts"
        " FROM events ORDER BY ts DESC LIMIT ?"));
    q.addBindValue(limit);
    if (!q.exec())
        return list;

    while (q.next()) {
        EventInfo e;
        e.id       = q.value(0).toLongLong();
        e.deviceId = q.value(1).toString();
        e.level    = q.value(2).toString();
        e.code     = q.value(3).toString();
        e.message  = q.value(4).toString();
        e.ackState = q.value(5).toString();
        e.ts       = q.value(6).toLongLong();
        list.append(e);
    }
    return list;
}

int DatabaseManager::ackEvent(qint64 eventId, const QString &note)
{
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral(
        "UPDATE events SET ack_state='acked', note=? WHERE id=? AND ack_state='pending'"));
    q.addBindValue(note);
    q.addBindValue(eventId);
    q.exec();
    return q.numRowsAffected();
}

int DatabaseManager::closeEvent(qint64 eventId, const QString &note)
{
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral(
        "UPDATE events SET ack_state='closed', note=? WHERE id=?"));
    q.addBindValue(note);
    q.addBindValue(eventId);
    q.exec();
    return q.numRowsAffected();
}

bool DatabaseManager::insertDevice(const QString &deviceId, const QString &name,
                                   const QString &group, QString *errorText)
{
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral(
        "INSERT INTO devices(device_id, name, group_name, fw_version, status, last_seen, created_at)"
        " VALUES(?, ?, ?, '-', 'offline', 0, ?)"));
    q.addBindValue(deviceId);
    q.addBindValue(name.isEmpty() ? deviceId : name);
    q.addBindValue(group.isEmpty() ? QStringLiteral("默认分组") : group);
    q.addBindValue(QDateTime::currentMSecsSinceEpoch());
    if (!q.exec()) {
        if (errorText) *errorText = q.lastError().text();
        return false;
    }
    return true;
}

bool DatabaseManager::updateDevice(const QString &deviceId, const QString &name,
                                   const QString &group)
{
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral(
        "UPDATE devices SET name=?, group_name=? WHERE device_id=?"));
    q.addBindValue(name);
    q.addBindValue(group);
    q.addBindValue(deviceId);
    return q.exec() && q.numRowsAffected() > 0;
}

bool DatabaseManager::deleteDevice(const QString &deviceId)
{
    // 只删档案，历史报文与事件保留（统计口径不受影响）
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral("DELETE FROM devices WHERE device_id=?"));
    q.addBindValue(deviceId);
    return q.exec() && q.numRowsAffected() > 0;
}

QVector<ParsedMessage> DatabaseManager::recentMessages(int limit, qint64 sinceTs) const
{
    QVector<ParsedMessage> list;
    QSqlQuery q(m_db);
    if (sinceTs > 0) {
        q.prepare(QStringLiteral(
            "SELECT topic, device_id, msg_type, raw, ts, valid, err_msg FROM messages"
            " WHERE ts >= ? ORDER BY ts DESC LIMIT ?"));
        q.addBindValue(sinceTs);
    } else {
        q.prepare(QStringLiteral(
            "SELECT topic, device_id, msg_type, raw, ts, valid, err_msg FROM messages"
            " ORDER BY ts DESC LIMIT ?"));
    }
    q.addBindValue(limit);
    if (!q.exec())
        return list;

    while (q.next()) {
        ParsedMessage m;
        m.topic    = q.value(0).toString();
        m.deviceId = q.value(1).toString();
        m.msgType  = q.value(2).toString();
        m.raw      = q.value(3).toString().toUtf8();
        m.timestamp = q.value(4).toLongLong();
        m.valid    = q.value(5).toInt() != 0;
        m.error    = q.value(6).toString();

        // 载荷从原始报文里还原，保持与实时报文一致的结构
        const QJsonObject obj = QJsonDocument::fromJson(m.raw).object();
        m.seq     = obj.value(QStringLiteral("seq")).toInt();
        m.payload = obj.value(QStringLiteral("payload")).toObject();
        list.append(m);
    }
    return list;
}

int DatabaseManager::maxCommandSeq() const
{
    QSqlQuery q(m_db);
    if (q.exec(QStringLiteral("SELECT IFNULL(MAX(seq), 0) FROM commands")) && q.next())
        return q.value(0).toInt();
    return 0;
}

void DatabaseManager::saveCommand(int seq, const QString &deviceId, const QString &command,
                                  const QString &paramsJson, const QString &state,
                                  qint64 sentAt, qint64 ackAt, int retry, const QString &message)
{
    // seq 在本地单调递增，直接用它做存在性判断，避免重复插入
    QSqlQuery find(m_db);
    find.prepare(QStringLiteral("SELECT COUNT(*) FROM commands WHERE seq=?"));
    find.addBindValue(seq);
    find.exec();
    const bool exists = find.next() && find.value(0).toInt() > 0;

    QSqlQuery q(m_db);
    if (exists) {
        q.prepare(QStringLiteral(
            "UPDATE commands SET state=?, ack_at=?, retry=?, error=? WHERE seq=?"));
        q.addBindValue(state);
        q.addBindValue(ackAt);
        q.addBindValue(retry);
        q.addBindValue(message);
        q.addBindValue(seq);
    } else {
        q.prepare(QStringLiteral(
            "INSERT INTO commands(device_id, seq, command, params, state, sent_at, ack_at, retry, error)"
            " VALUES(?, ?, ?, ?, ?, ?, ?, ?, ?)"));
        q.addBindValue(deviceId);
        q.addBindValue(seq);
        q.addBindValue(command);
        q.addBindValue(paramsJson);
        q.addBindValue(state);
        q.addBindValue(sentAt);
        q.addBindValue(ackAt);
        q.addBindValue(retry);
        q.addBindValue(message);
    }
    if (!q.exec())
        emit databaseError(QStringLiteral("命令入库失败：%1").arg(q.lastError().text()));
}
