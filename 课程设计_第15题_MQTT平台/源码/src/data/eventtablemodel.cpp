#include "data/eventtablemodel.h"

#include <QBrush>
#include <QDateTime>

EventTableModel::EventTableModel(QObject *parent)
    : QAbstractTableModel(parent)
{
}

int EventTableModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_rows.size();
}

int EventTableModel::columnCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : ColCount;
}

QVariant EventTableModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_rows.size())
        return QVariant();

    const EventInfo &e = m_rows.at(index.row());

    if (role == Qt::DisplayRole) {
        switch (index.column()) {
        case ColTime:
            return QDateTime::fromMSecsSinceEpoch(e.ts)
                .toString(QStringLiteral("MM-dd HH:mm:ss"));
        case ColDevice:  return e.deviceId;
        case ColLevel:   return e.level;
        case ColCode:    return e.code;
        case ColMessage: return e.message;
        case ColState:
            if (e.ackState == QStringLiteral("pending")) return QStringLiteral("待确认");
            if (e.ackState == QStringLiteral("closed"))  return QStringLiteral("已关闭");
            return QStringLiteral("已确认");
        default: break;
        }
    } else if (role == Qt::ForegroundRole) {
        if (e.level == QStringLiteral("error"))
            return QBrush(QColor(0xd9, 0x3a, 0x3a));
        if (e.level == QStringLiteral("warn"))
            return QBrush(QColor(0xc1, 0x7a, 0x00));
        if (e.ackState != QStringLiteral("pending") && index.column() == ColState)
            return QBrush(QColor(0x1f, 0x9d, 0x55));
    }
    return QVariant();
}

QVariant EventTableModel::headerData(int section, Qt::Orientation o, int role) const
{
    if (o != Qt::Horizontal || role != Qt::DisplayRole)
        return QVariant();
    switch (section) {
    case ColTime:    return QStringLiteral("时间");
    case ColDevice:  return QStringLiteral("设备");
    case ColLevel:   return QStringLiteral("级别");
    case ColCode:    return QStringLiteral("事件码");
    case ColMessage: return QStringLiteral("描述");
    case ColState:   return QStringLiteral("处理状态");
    default:         return QVariant();
    }
}

void EventTableModel::setEvents(const QVector<EventInfo> &events)
{
    beginResetModel();
    m_rows = events;
    endResetModel();
}

const EventInfo &EventTableModel::eventAt(int row) const
{
    static const EventInfo empty;
    if (row < 0 || row >= m_rows.size())
        return empty;
    return m_rows.at(row);
}
