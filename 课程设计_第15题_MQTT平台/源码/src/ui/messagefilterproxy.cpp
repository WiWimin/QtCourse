#include "ui/messagefilterproxy.h"
#include "data/devicetablemodel.h"
#include "data/eventtablemodel.h"
#include "data/messagetablemodel.h"

MessageFilterProxy::MessageFilterProxy(QObject *parent)
    : QSortFilterProxyModel(parent)
{
}

void MessageFilterProxy::setKeyword(const QString &keyword)
{
    m_keyword = keyword.trimmed();
    invalidateFilter();
}

void MessageFilterProxy::setTypeFilter(const QString &type)
{
    m_type = (type == QStringLiteral("全部")) ? QString() : type;
    invalidateFilter();
}

void MessageFilterProxy::setTopicPrefix(const QString &prefix)
{
    m_topicPrefix = prefix.trimmed();
    invalidateFilter();
}

bool MessageFilterProxy::filterAcceptsRow(int sourceRow, const QModelIndex &parent) const
{
    Q_UNUSED(parent)
    const auto *model = qobject_cast<MessageTableModel *>(sourceModel());
    if (!model)
        return true;

    const ParsedMessage &m = model->messageAt(sourceRow);

    if (!m_type.isEmpty() && m.msgType != m_type)
        return false;
    // Topic 树选中的节点：本身要命中，命中它的下级也算
    if (!m_topicPrefix.isEmpty()
        && m.topic != m_topicPrefix
        && !m.topic.startsWith(m_topicPrefix + QLatin1Char('/')))
        return false;
    if (m_keyword.isEmpty())
        return true;

    return m.deviceId.contains(m_keyword, Qt::CaseInsensitive)
        || m.topic.contains(m_keyword, Qt::CaseInsensitive)
        || QString::fromUtf8(m.raw).contains(m_keyword, Qt::CaseInsensitive);
}

// ------------------------------ 设备过滤 -----------------------------------

DeviceFilterProxy::DeviceFilterProxy(QObject *parent)
    : QSortFilterProxyModel(parent)
{
}

void DeviceFilterProxy::setKeyword(const QString &keyword)
{
    m_keyword = keyword.trimmed();
    invalidateFilter();
}

void DeviceFilterProxy::setStatusFilter(const QString &status)
{
    m_status = (status == QStringLiteral("全部")) ? QString()
             : (status == QStringLiteral("在线")) ? QStringLiteral("online")
                                                  : QStringLiteral("offline");
    invalidateFilter();
}

bool DeviceFilterProxy::filterAcceptsRow(int sourceRow, const QModelIndex &parent) const
{
    Q_UNUSED(parent)
    const auto *model = qobject_cast<DeviceTableModel *>(sourceModel());
    if (!model)
        return true;

    const DeviceInfo &d = model->deviceAt(sourceRow);

    if (!m_status.isEmpty() && d.status != m_status)
        return false;
    if (m_keyword.isEmpty())
        return true;

    return d.deviceId.contains(m_keyword, Qt::CaseInsensitive)
        || d.name.contains(m_keyword, Qt::CaseInsensitive)
        || d.groupName.contains(m_keyword, Qt::CaseInsensitive);
}

// ------------------------------ 事件过滤 -----------------------------------

EventFilterProxy::EventFilterProxy(QObject *parent)
    : QSortFilterProxyModel(parent)
{
}

void EventFilterProxy::setLevel(const QString &level)
{
    m_level = (level == QStringLiteral("全部")) ? QString() : level;
    invalidateFilter();
}

void EventFilterProxy::setState(const QString &state)
{
    m_state = (state == QStringLiteral("全部")) ? QString() : state;
    invalidateFilter();
}

bool EventFilterProxy::filterAcceptsRow(int sourceRow, const QModelIndex &parent) const
{
    Q_UNUSED(parent)
    const auto *model = qobject_cast<EventTableModel *>(sourceModel());
    if (!model)
        return true;

    const EventInfo &e = model->eventAt(sourceRow);
    if (!m_level.isEmpty() && e.level != m_level)
        return false;
    if (!m_state.isEmpty() && e.ackState != m_state)
        return false;
    return true;
}
