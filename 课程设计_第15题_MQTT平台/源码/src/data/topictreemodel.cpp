#include "data/topictreemodel.h"

#include <QDateTime>
#include <QStandardItem>

namespace {
// 1.1 说明书里的 Topic 规范：上行 telemetry/heartbeat/event，下行 cmd，应答 cmd/ack
QString directionOf(const QString &segment)
{
    if (segment == QStringLiteral("telemetry") || segment == QStringLiteral("heartbeat")
        || segment == QStringLiteral("event"))
        return QStringLiteral("上行");
    if (segment == QStringLiteral("cmd"))
        return QStringLiteral("下行");
    if (segment == QStringLiteral("ack"))
        return QStringLiteral("应答");
    return QString();
}
} // namespace

TopicTreeModel::TopicTreeModel(QObject *parent)
    : QStandardItemModel(parent)
{
    setHorizontalHeaderLabels({QStringLiteral("Topic 节点"), QStringLiteral("方向"),
                               QStringLiteral("报文数"), QStringLiteral("最近上报")});
}

QStandardItem *TopicTreeModel::ensureNode(const QString &path, const QString &label,
                                          const QString &direction)
{
    auto it = m_nodes.find(path);
    if (it != m_nodes.end())
        return it.value();

    QStringList parts = path.split(QLatin1Char('/'), QString::SkipEmptyParts);
    QStandardItem *parentItem = invisibleRootItem();
    QString walk;

    for (int i = 0; i < parts.size(); ++i) {
        walk = walk.isEmpty() ? parts.at(i) : walk + QLatin1Char('/') + parts.at(i);

        auto found = m_nodes.find(walk);
        if (found != m_nodes.end()) {
            parentItem = found.value();
            continue;
        }

        const bool isTarget = (walk == path);
        QString dir = directionOf(parts.at(i));
        if (isTarget && !direction.isEmpty())
            dir = direction;

        QStandardItem *item = new QStandardItem(isTarget ? label : parts.at(i));
        item->setEditable(false);
        item->setData(walk, Qt::UserRole);             // 完整 Topic 路径
        item->setData(0, Qt::UserRole + 1);            // 报文数
        item->setData(QString(), Qt::UserRole + 2);    // 最近上报时间文本

        QStandardItem *dirItem = new QStandardItem(dir);
        dirItem->setEditable(false);
        dirItem->setTextAlignment(Qt::AlignCenter);

        QStandardItem *countItem = new QStandardItem(QStringLiteral("0"));
        countItem->setEditable(false);
        countItem->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);

        QStandardItem *lastItem = new QStandardItem(QString());
        lastItem->setEditable(false);
        lastItem->setTextAlignment(Qt::AlignCenter);

        parentItem->appendRow({item, dirItem, countItem, lastItem});
        m_nodes.insert(walk, item);
        parentItem = item;
    }
    return parentItem;
}

void TopicTreeModel::seedDevice(const QString &deviceId)
{
    if (deviceId.isEmpty())
        return;

    const QString base = QStringLiteral("iot/%1").arg(deviceId);
    ensureNode(QStringLiteral("iot"), QStringLiteral("iot"), QString());
    ensureNode(base, deviceId, QString());
    // 一台设备固定五条订阅：三条上行、一条下行、一条应答
    ensureNode(base + QStringLiteral("/telemetry"), QStringLiteral("telemetry"), QString());
    ensureNode(base + QStringLiteral("/heartbeat"), QStringLiteral("heartbeat"), QString());
    ensureNode(base + QStringLiteral("/event"), QStringLiteral("event"), QString());
    ensureNode(base + QStringLiteral("/cmd"), QStringLiteral("cmd"), QString());
    ensureNode(base + QStringLiteral("/cmd/ack"), QStringLiteral("ack"), QString());
}

void TopicTreeModel::countMessage(const QString &topic, qint64 ts)
{
    if (topic.isEmpty())
        return;

    const QStringList parts = topic.split(QLatin1Char('/'), QString::SkipEmptyParts);
    if (parts.isEmpty())
        return;

    // 逐级补齐路径（真实报文可能带额外层级，例如 iot/dev/telemetry/raw），
    // 记下最深的节点，往上逐级累加
    QString walk;
    QStandardItem *deepest = nullptr;
    for (int i = 0; i < parts.size(); ++i) {
        walk = walk.isEmpty() ? parts.at(i) : walk + QLatin1Char('/') + parts.at(i);
        deepest = ensureNode(walk, parts.at(i), QString());
    }

    const QString lastText = QDateTime::fromMSecsSinceEpoch(ts)
                                 .toString(QStringLiteral("HH:mm:ss"));
    QStandardItem *node = deepest;
    while (node) {
        const int n = node->data(Qt::UserRole + 1).toInt() + 1;
        node->setData(n, Qt::UserRole + 1);
        node->setData(lastText, Qt::UserRole + 2);

        // 计数与时间写在同行的兄弟列；根级节点挂在 invisibleRootItem 下
        QStandardItem *parentItem = node->parent() ? node->parent() : invisibleRootItem();
        parentItem->child(node->row(), ColCount)->setText(QString::number(n));
        parentItem->child(node->row(), ColLastSeen)->setText(lastText);
        parentItem->child(node->row(), ColName)
            ->setToolTip(QStringLiteral("最近上报 %1 · 累计 %2 条").arg(lastText).arg(n));

        node = node->parent();
    }
}

QString TopicTreeModel::topicOf(const QModelIndex &index) const
{
    if (!index.isValid())
        return QString();
    const QStandardItem *item = itemFromIndex(index.sibling(index.row(), ColName));
    return item ? item->data(Qt::UserRole).toString() : QString();
}
