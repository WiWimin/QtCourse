// ---------------------------------------------------------------------------
// feature_test —— 新增功能的自测程序（命令行，无界面）
//
// 覆盖这一轮补齐的功能点：
//   1. 设备档案 增 / 改 / 删（含重复 ID 应失败）
//   2. 历史消息按时间范围查询（recentMessages(limit, sinceTs)）
//   3. 事件备注 + 确认 / 关闭（ackEvent / closeEvent 带 note）
//   4. 事件代理按「级别 + 处理状态」组合过滤
//   5. 消息模型整体替换（历史查询复用同一模型不串行）
//
// 用法：feature_test.exe   （结果同时打印到 stdout 与 feature_test.log）
// ---------------------------------------------------------------------------

#include "core/messageparser.h"
#include "core/messagetypes.h"
#include "data/databasemanager.h"
#include "data/eventtablemodel.h"
#include "data/messagetablemodel.h"
#include "data/topictreemodel.h"
#include "ui/messagefilterproxy.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDebug>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QTextStream>

static int  g_pass = 0;
static int  g_fail = 0;
static QFile g_log;

static void out(const QString &line)
{
    // 显式指定 UTF-8，避免中文在控制台/日志里变乱码
    static QTextStream so(stdout);
    so.setCodec("UTF-8");
    so << line << "\n";
    so.flush();

    QTextStream fl(&g_log);
    fl.setCodec("UTF-8");
    fl << line << "\n";
    g_log.flush();
}

static void check(bool ok, const QString &name, const QString &detail = QString())
{
    if (ok) {
        ++g_pass;
        out(QStringLiteral("  [PASS] %1 %2").arg(name, detail));
    } else {
        ++g_fail;
        out(QStringLiteral("  [FAIL] %1 %2").arg(name, detail));
    }
}

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    qRegisterMetaType<ParsedMessage>("ParsedMessage");

    g_log.setFileName(QStringLiteral("feature_test.log"));
    g_log.open(QIODevice::WriteOnly | QIODevice::Truncate);

    // 每次用全新库，保证结果可复现
    const QString dbPath = QStringLiteral("feature_test.db");
    QFile::remove(dbPath);

    DatabaseManager db;
    QString err;
    const bool opened = db.open(dbPath, &err);

    out(QStringLiteral("=== 功能自测开始 %1 ===")
            .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"))));

    // ---------------- 1. 设备档案 CRUD ----------------
    out(QStringLiteral("\n[1] 设备档案增删改"));
    check(opened, QStringLiteral("数据库打开"), err);

    check(db.insertDevice(QStringLiteral("sensor-01"), QStringLiteral("一号温湿度"),
                          QStringLiteral("车间A"), &err),
          QStringLiteral("新增设备"));

    err.clear();
    const bool dup = db.insertDevice(QStringLiteral("sensor-01"), QStringLiteral("重复"),
                                     QStringLiteral("车间A"), &err);
    check(!dup, QStringLiteral("重复 ID 拒绝新增"), err);

    check(db.deviceCount() == 1, QStringLiteral("设备计数"), QStringLiteral("=%1").arg(db.deviceCount()));

    check(db.updateDevice(QStringLiteral("sensor-01"), QStringLiteral("一号温湿度(改)"),
                          QStringLiteral("车间B")),
          QStringLiteral("修改名称与分组"));
    {
        const auto list = db.devices();
        check(list.size() == 1
                  && list.first().name == QStringLiteral("一号温湿度(改)")
                  && list.first().groupName == QStringLiteral("车间B"),
              QStringLiteral("修改结果落库"), list.isEmpty() ? QStringLiteral("空") : list.first().name);
    }

    // 设备可以被心跳自描述补全：先 upsert 再把手工改名冲掉是真实行为，这里只验证删除
    check(db.deleteDevice(QStringLiteral("sensor-01")), QStringLiteral("删除设备档案"));
    check(db.deviceCount() == 0, QStringLiteral("删除后计数归零"),
          QStringLiteral("=%1").arg(db.deviceCount()));
    check(!db.deleteDevice(QStringLiteral("not-exist")), QStringLiteral("删除不存在设备返回 false"));

    // ---------------- 2. 历史消息按时间范围查询 ----------------
    out(QStringLiteral("\n[2] 历史消息时间范围查询"));

    auto makeMsg = [](const QString &dev, const QString &type, qint64 ts, int seq) {
        ParsedMessage m;
        m.topic = QStringLiteral("iot/%1/%2").arg(dev, type);
        m.deviceId = dev;
        m.msgType = type;
        m.timestamp = ts;
        m.seq = seq;
        QJsonObject p;
        p.insert(QStringLiteral("temp"), 26.5);
        p.insert(QStringLiteral("seq"), seq);
        m.payload = p;
        m.raw = QJsonDocument(QJsonObject{{QStringLiteral("device_id"), dev},
                                          {QStringLiteral("msg_type"), type}})
                    .toJson(QJsonDocument::Compact);
        m.valid = true;
        return m;
    };

    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    // 三条老消息（2 小时前）+ 两条新消息（刚刚）
    for (int i = 0; i < 3; ++i)
        db.saveMessage(makeMsg(QStringLiteral("sensor-01"), QStringLiteral("telemetry"),
                               now - 2 * 3600 * 1000LL + i * 1000, 100 + i));
    for (int i = 0; i < 2; ++i)
        db.saveMessage(makeMsg(QStringLiteral("sensor-01"), QStringLiteral("heartbeat"),
                               now - i * 1000, 200 + i));

    check(db.recentMessages(100, 0).size() == 5, QStringLiteral("不限时间取全部"),
          QStringLiteral("=%1").arg(db.recentMessages(100, 0).size()));
    check(db.recentMessages(100, now - 60 * 1000LL).size() == 2,
          QStringLiteral("最近 1 分钟只取新消息"),
          QStringLiteral("=%1").arg(db.recentMessages(100, now - 60 * 1000LL).size()));
    check(db.recentMessages(100, now - 3 * 3600 * 1000LL).size() == 5,
          QStringLiteral("最近 3 小时取全部"),
          QStringLiteral("=%1").arg(db.recentMessages(100, now - 3 * 3600 * 1000LL).size()));

    {
        const auto limited = db.recentMessages(2, 0);
        check(limited.size() == 2, QStringLiteral("limit 生效"),
              QStringLiteral("=%1").arg(limited.size()));
        // 必须按时间倒序：最新那条在前
        check(limited.size() == 2 && limited.first().timestamp >= limited.last().timestamp,
              QStringLiteral("结果按时间倒序"));
    }

    // 历史查询结果能整体塞回模型（切换实时/历史不串行）
    {
        MessageTableModel model;
        const auto before = db.recentMessages(100, now - 60 * 1000LL);
        model.setMessages(before);
        const int rows1 = model.rowCount();
        model.setMessages(db.recentMessages(100, 0));
        const int rows2 = model.rowCount();
        check(rows1 == 2 && rows2 == 5, QStringLiteral("模型整体替换"),
              QStringLiteral("%1 -> %2").arg(rows1).arg(rows2));
    }

    // ---------------- 3. 事件备注 / 确认 / 关闭 ----------------
    out(QStringLiteral("\n[3] 事件备注与关闭"));

    for (int i = 0; i < 3; ++i) {
        ParsedMessage ev = makeMsg(QStringLiteral("sensor-01"), QStringLiteral("event"), now - i * 500, 300 + i);
        QJsonObject p;
        p.insert(QStringLiteral("level"), i == 0 ? QStringLiteral("error")
                                                 : QStringLiteral("warn"));
        p.insert(QStringLiteral("code"), QStringLiteral("E%1").arg(i + 1));
        p.insert(QStringLiteral("message"), QStringLiteral("阈值越界 %1").arg(i + 1));
        ev.payload = p;
        db.saveMessage(ev);
    }

    const auto evs = db.events(10);
    check(evs.size() == 3, QStringLiteral("事件入库"), QStringLiteral("=%1").arg(evs.size()));
    check(!evs.isEmpty() && evs.first().ackState == QStringLiteral("pending"),
          QStringLiteral("新事件默认 pending"),
          evs.isEmpty() ? QString() : evs.first().ackState);

    const qint64 id0 = evs.isEmpty() ? 0 : evs.at(0).id;
    check(db.ackEvent(id0, QStringLiteral("已通知值班，现场确认超温")) == 1,
          QStringLiteral("确认事件带备注"));
    check(db.pendingEventCount() == 2, QStringLiteral("待处理计数递减"),
          QStringLiteral("=%1").arg(db.pendingEventCount()));

    const qint64 id1 = evs.size() > 1 ? evs.at(1).id : 0;
    check(db.closeEvent(id1, QStringLiteral("误报，已关闭")) == 1,
          QStringLiteral("关闭事件带备注"));

    {
        const auto after = db.events(10);
        bool ackedOk = false, closedOk = false, noteOk = false;
        for (const auto &e : after) {
            if (e.id == id0 && e.ackState == QStringLiteral("acked")) ackedOk = true;
            if (e.id == id1 && e.ackState == QStringLiteral("closed")) closedOk = true;
        }
        // 备注直接查库确认（DatabaseManager 用的是私有连接名，这里另开一条只读连接）
        QSqlDatabase noteDb = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"),
                                                        QStringLiteral("notecheck"));
        noteDb.setDatabaseName(dbPath);
        if (noteDb.open()) {
            QSqlQuery q(noteDb);
            q.exec(QStringLiteral("SELECT note FROM events WHERE id=%1").arg(id0));
            if (q.next() && q.value(0).toString().contains(QStringLiteral("值班")))
                noteOk = true;
            q.finish();
        }
        noteDb.close();
        noteDb = QSqlDatabase();
        QSqlDatabase::removeDatabase(QStringLiteral("notecheck"));
        check(ackedOk, QStringLiteral("确认状态落库"));
        check(closedOk, QStringLiteral("关闭状态落库"));
        check(noteOk, QStringLiteral("备注写入 events.note"));
    }

    // 重复确认应无效果（只有 pending 才能确认）
    check(db.ackEvent(id0, QStringLiteral("再确认一次")) == 0,
          QStringLiteral("已确认事件不能重复确认"));

    // ---------------- 4. 事件代理组合过滤 ----------------
    out(QStringLiteral("\n[4] 事件代理组合过滤"));
    {
        EventTableModel model;
        model.setEvents(db.events(10));
        EventFilterProxy proxy;
        proxy.setSourceModel(&model);

        const int all = proxy.rowCount();
        proxy.setLevel(QStringLiteral("error"));
        const int errRows = proxy.rowCount();
        proxy.setLevel(QStringLiteral("全部"));
        proxy.setState(QStringLiteral("pending"));
        const int pendRows = proxy.rowCount();
        proxy.setState(QStringLiteral("closed"));
        const int closedRows = proxy.rowCount();

        check(all == 3, QStringLiteral("全部事件"), QStringLiteral("=%1").arg(all));
        check(errRows == 1, QStringLiteral("级别=error"), QStringLiteral("=%1").arg(errRows));
        check(pendRows == 1, QStringLiteral("状态=pending"), QStringLiteral("=%1").arg(pendRows));
        check(closedRows == 1, QStringLiteral("状态=closed"), QStringLiteral("=%1").arg(closedRows));
    }

    // ---------------- 5. Topic 树（E2） ----------------
    out(QStringLiteral("\n[5] Topic 树与节点筛选"));
    {
        TopicTreeModel tree;
        tree.seedDevice(QStringLiteral("sensor-01"));

        // 结构：iot > sensor-01 > {telemetry, heartbeat, event, cmd > ack}
        QStandardItem *iot = tree.item(0, TopicTreeModel::ColName);
        check(iot && iot->text() == QStringLiteral("iot"), QStringLiteral("根节点 iot"));
        const int devCount = iot ? iot->rowCount() : 0;
        check(devCount == 1, QStringLiteral("设备层节点"), QStringLiteral("=%1").arg(devCount));

        QStandardItem *dev = iot ? iot->child(0, TopicTreeModel::ColName) : nullptr;
        check(dev && dev->rowCount() == 4, QStringLiteral("设备下 4 个类型节点"),
              dev ? QStringLiteral("=%1").arg(dev->rowCount()) : QString());
        // cmd 下面还有 ack 子节点
        QStandardItem *cmd = nullptr;
        for (int i = 0; dev && i < dev->rowCount(); ++i) {
            if (dev->child(i, 0)->text() == QStringLiteral("cmd"))
                cmd = dev->child(i, 0);
        }
        check(cmd && cmd->rowCount() == 1, QStringLiteral("cmd 下挂 ack 应答节点"),
              cmd ? QStringLiteral("=%1").arg(cmd->rowCount()) : QString());

        // 计数：本级 + 所有祖先累加
        for (int i = 0; i < 3; ++i)
            tree.countMessage(QStringLiteral("iot/sensor-01/telemetry"), now - i * 100);
        tree.countMessage(QStringLiteral("iot/sensor-01/heartbeat"), now);
        tree.countMessage(QStringLiteral("iot/sensor-01/cmd/ack"), now);

        int telemetryCount = -1, devCount2 = -1, rootCount = -1;
        for (int i = 0; dev && i < dev->rowCount(); ++i) {
            if (dev->child(i, 0)->text() == QStringLiteral("telemetry"))
                telemetryCount = dev->child(i, TopicTreeModel::ColCount)->text().toInt();
        }
        if (iot) devCount2 = iot->child(0, TopicTreeModel::ColCount)->text().toInt();
        if (iot) rootCount = iot->child(0, TopicTreeModel::ColCount)->text().toInt();

        check(telemetryCount == 3, QStringLiteral("叶子节点计数"), QStringLiteral("=%1").arg(telemetryCount));
        check(devCount2 == 5, QStringLiteral("设备层累计 5 条"), QStringLiteral("=%1").arg(devCount2));
        check(rootCount == 5, QStringLiteral("iot 根累计 5 条"), QStringLiteral("=%1").arg(rootCount));

        // 非规范层级也能自动长出来（模拟非法/扩展 Topic）
        tree.countMessage(QStringLiteral("iot/sensor-01/telemetry/raw"), now);
        int telemetryCount2 = -1;
        for (int i = 0; dev && i < dev->rowCount(); ++i) {
            if (dev->child(i, 0)->text() == QStringLiteral("telemetry"))
                telemetryCount2 = dev->child(i, TopicTreeModel::ColCount)->text().toInt();
        }
        check(telemetryCount2 == 4, QStringLiteral("子级报文计入上级"),
              QStringLiteral("=%1").arg(telemetryCount2));

        // topicOf：点选任意列都能拿到完整路径
        const QModelIndex leafIdx = tree.indexFromItem(dev->child(0, TopicTreeModel::ColCount));
        check(tree.topicOf(leafIdx) == QStringLiteral("iot/sensor-01/telemetry"),
              QStringLiteral("topicOf 取完整路径"), tree.topicOf(leafIdx));

        // 代理按节点前缀过滤：命中自身与下级，不命中兄弟分支
        MessageTableModel mm;
        QVector<ParsedMessage> list;
        list << makeMsg(QStringLiteral("sensor-01"), QStringLiteral("telemetry"), now, 1)
             << makeMsg(QStringLiteral("sensor-01"), QStringLiteral("heartbeat"), now, 2)
             << makeMsg(QStringLiteral("sensor-01"), QStringLiteral("event"), now, 3);
        mm.setMessages(list);

        MessageFilterProxy mproxy;
        mproxy.setSourceModel(&mm);
        const int all = mproxy.rowCount();
        mproxy.setTopicPrefix(QStringLiteral("iot/sensor-01/telemetry"));
        const int onlyTel = mproxy.rowCount();
        mproxy.setTopicPrefix(QStringLiteral("iot/sensor-01"));
        const int wholeDev = mproxy.rowCount();
        mproxy.setTopicPrefix(QString());
        const int cleared = mproxy.rowCount();

        check(all == 3, QStringLiteral("未筛选取全部"), QStringLiteral("=%1").arg(all));
        check(onlyTel == 1, QStringLiteral("选 telemetry 只剩 1 条"), QStringLiteral("=%1").arg(onlyTel));
        check(wholeDev == 3, QStringLiteral("选设备层取全部 3 条"), QStringLiteral("=%1").arg(wholeDev));
        check(cleared == 3, QStringLiteral("清除筛选恢复全部"), QStringLiteral("=%1").arg(cleared));
    }

    // ---------------- 收尾 ----------------
    out(QStringLiteral("\n=== 结果：通过 %1，失败 %2 ===").arg(g_pass).arg(g_fail));
    g_log.close();

    QSqlDatabase::removeDatabase(QStringLiteral("main"));
    return g_fail == 0 ? 0 : 1;
}
