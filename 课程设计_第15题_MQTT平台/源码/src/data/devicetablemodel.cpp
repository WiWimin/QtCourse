#include "data/devicetablemodel.h"

#include <QBrush>
#include <QDateTime>
#include <QFont>

DeviceTableModel::DeviceTableModel(QObject *parent)
    : QAbstractTableModel(parent)
{
}

int DeviceTableModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_rows.size();
}

int DeviceTableModel::columnCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : ColCount;
}

QVariant DeviceTableModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_rows.size())
        return QVariant();

    const DeviceInfo &d = m_rows.at(index.row());

    if (role == Qt::DisplayRole) {
        switch (index.column()) {
        case ColId:      return d.deviceId;
        case ColName:    return d.name;
        case ColGroup:   return d.groupName;
        case ColStatus:  return d.status == QStringLiteral("online")
                                ? QStringLiteral("在线") : QStringLiteral("离线");
        case ColFw:      return d.fwVersion;
        case ColLastSeen:
            return d.lastSeen > 0
                ? QDateTime::fromMSecsSinceEpoch(d.lastSeen)
                      .toString(QStringLiteral("HH:mm:ss"))
                : QStringLiteral("-");
        default: break;
        }
    } else if (role == Qt::ForegroundRole && index.column() == ColStatus) {
        return QBrush(d.status == QStringLiteral("online")
                          ? QColor(0x1f, 0x9d, 0x55)
                          : QColor(0x9a, 0xa0, 0xac));
    } else if (role == Qt::FontRole && index.column() == ColStatus) {
        QFont f;
        f.setBold(true);
        return f;
    }
    return QVariant();
}

QVariant DeviceTableModel::headerData(int section, Qt::Orientation o, int role) const
{
    if (o != Qt::Horizontal || role != Qt::DisplayRole)
        return QVariant();
    switch (section) {
    case ColId:       return QStringLiteral("设备 ID");
    case ColName:     return QStringLiteral("名称");
    case ColGroup:    return QStringLiteral("分组");
    case ColStatus:   return QStringLiteral("状态");
    case ColFw:       return QStringLiteral("固件");
    case ColLastSeen: return QStringLiteral("最后活跃");
    default:          return QVariant();
    }
}

void DeviceTableModel::setDevices(const QVector<DeviceInfo> &devices)
{
    beginResetModel();
    m_rows = devices;
    endResetModel();
}

const DeviceInfo &DeviceTableModel::deviceAt(int row) const
{
    static const DeviceInfo empty;
    if (row < 0 || row >= m_rows.size())
        return empty;
    return m_rows.at(row);
}
