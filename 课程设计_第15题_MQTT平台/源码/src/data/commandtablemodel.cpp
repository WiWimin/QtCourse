#include "data/commandtablemodel.h"

#include <QBrush>
#include <QDateTime>

CommandTableModel::CommandTableModel(CommandManager *manager, QObject *parent)
    : QAbstractTableModel(parent)
    , m_manager(manager)
{
}

int CommandTableModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_manager->records().size();
}

int CommandTableModel::columnCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : ColCount;
}

QVariant CommandTableModel::data(const QModelIndex &index, int role) const
{
    const QVector<CommandRecord> &rows = m_manager->records();
    if (!index.isValid() || index.row() >= rows.size())
        return QVariant();

    const CommandRecord &r = rows.at(index.row());

    if (role == Qt::DisplayRole) {
        switch (index.column()) {
        case ColSeq:     return r.seq;
        case ColDevice:  return r.deviceId;
        case ColCommand: return r.command;
        case ColState:
            if (r.state == QStringLiteral("sent"))    return QStringLiteral("等待应答");
            if (r.state == QStringLiteral("acked"))   return QStringLiteral("成功");
            if (r.state == QStringLiteral("failed"))  return QStringLiteral("失败");
            return QStringLiteral("超时");
        case ColLatency:
            return r.ackAt > 0 ? QStringLiteral("%1 ms").arg(r.ackAt - r.sentAt)
                               : QStringLiteral("-");
        case ColRetry:   return r.retry;
        default: break;
        }
    } else if (role == Qt::ForegroundRole && index.column() == ColState) {
        if (r.state == QStringLiteral("acked"))  return QBrush(QColor(0x1f, 0x9d, 0x55));
        if (r.state == QStringLiteral("sent"))   return QBrush(QColor(0xc1, 0x7a, 0x00));
        return QBrush(QColor(0xd9, 0x3a, 0x3a));
    } else if (role == Qt::ToolTipRole) {
        return r.message;
    }
    return QVariant();
}

QVariant CommandTableModel::headerData(int section, Qt::Orientation o, int role) const
{
    if (o != Qt::Horizontal || role != Qt::DisplayRole)
        return QVariant();
    switch (section) {
    case ColSeq:     return QStringLiteral("seq");
    case ColDevice:  return QStringLiteral("目标设备");
    case ColCommand: return QStringLiteral("命令");
    case ColState:   return QStringLiteral("状态");
    case ColLatency: return QStringLiteral("应答耗时");
    case ColRetry:   return QStringLiteral("重试");
    default:         return QVariant();
    }
}

void CommandTableModel::reload()
{
    beginResetModel();
    endResetModel();
}
