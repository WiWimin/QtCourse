#ifndef TOPICTREEMODEL_H
#define TOPICTREEMODEL_H

#include <QHash>
#include <QStandardItemModel>
#include <QStringList>

// ---------------------------------------------------------------------------
// Topic 树模型（拓展功能 E2）
//
// 把台面上的 Topic 按 `iot/{device}/...` 的层级摊开，列的语义：
//   名称 | 方向 | 报文数 | 最近上报
// 方向按 1.1 说明书里的 Topic 规范判定：telemetry/heartbeat/event 为上行，
// cmd 为下行，cmd/ack 为应答。报文数做「本级 + 下级」累计，方便看某个设备
// 或整个 iot 分支的流量规模。
//
// 节点用 QStandardItem 维护，按完整 Topic 路径做索引，重复报文只累加不重建。
// ---------------------------------------------------------------------------
class TopicTreeModel : public QStandardItemModel
{
    Q_OBJECT

public:
    enum Column {
        ColName = 0,
        ColDirection,
        ColCount,
        ColLastSeen,
        ColCount_
    };

    explicit TopicTreeModel(QObject *parent = nullptr);

    // 预先铺好某台设备的节点（还没收到报文时也能看到订阅关系）
    void seedDevice(const QString &deviceId);
    // 统计一条报文：路径上每一级都 +1，并刷新最近时间
    void countMessage(const QString &topic, qint64 ts);
    // 某节点的完整 Topic 路径（非 Topic 节点返回空串）
    QString topicOf(const QModelIndex &index) const;

private:
    QStandardItem *ensureNode(const QString &path, const QString &label,
                              const QString &direction);

    QHash<QString, QStandardItem *> m_nodes;   // 完整路径 -> 名称列 item
};

#endif // TOPICTREEMODEL_H
