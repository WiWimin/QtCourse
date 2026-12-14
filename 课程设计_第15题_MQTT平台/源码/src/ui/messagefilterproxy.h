#ifndef MESSAGEFILTERPROXY_H
#define MESSAGEFILTERPROXY_H

#include <QSortFilterProxyModel>

// ---------------------------------------------------------------------------
// 消息过滤代理：类型精确匹配 + 关键字模糊匹配（设备号 / Topic / 原始报文）
// ---------------------------------------------------------------------------
class MessageFilterProxy : public QSortFilterProxyModel
{
    Q_OBJECT

public:
    explicit MessageFilterProxy(QObject *parent = nullptr);

    void setKeyword(const QString &keyword);
    void setTypeFilter(const QString &type);      // 传"全部"表示不过滤
    // Topic 树点选：只留该节点及其下级 Topic；传空串表示不过滤
    void setTopicPrefix(const QString &prefix);

protected:
    bool filterAcceptsRow(int sourceRow, const QModelIndex &parent) const override;

private:
    QString m_keyword;
    QString m_type;
    QString m_topicPrefix;
};

// ---------------------------------------------------------------------------
// 设备过滤代理：关键字（ID / 名称 / 分组）+ 在线状态
// ---------------------------------------------------------------------------
class DeviceFilterProxy : public QSortFilterProxyModel
{
    Q_OBJECT

public:
    explicit DeviceFilterProxy(QObject *parent = nullptr);

    void setKeyword(const QString &keyword);
    void setStatusFilter(const QString &status);   // 全部 / 在线 / 离线

protected:
    bool filterAcceptsRow(int sourceRow, const QModelIndex &parent) const override;

private:
    QString m_keyword;
    QString m_status;
};

// ---------------------------------------------------------------------------
// 事件过滤代理：级别 + 处理状态（两列组合过滤，比单列 fixed string 更实用）
// ---------------------------------------------------------------------------
class EventFilterProxy : public QSortFilterProxyModel
{
    Q_OBJECT

public:
    explicit EventFilterProxy(QObject *parent = nullptr);

    void setLevel(const QString &level);           // 全部 / info / warn / error
    void setState(const QString &state);           // 全部 / pending / acked / closed

protected:
    bool filterAcceptsRow(int sourceRow, const QModelIndex &parent) const override;

private:
    QString m_level;
    QString m_state;
};

#endif // MESSAGEFILTERPROXY_H
