#ifndef DEVICETABLEMODEL_H
#define DEVICETABLEMODEL_H

#include "data/databasemanager.h"

#include <QAbstractTableModel>
#include <QVector>

// 设备列表模型：数据来自 devices 表，由主窗口定时 reload 后推入
class DeviceTableModel : public QAbstractTableModel
{
    Q_OBJECT

public:
    enum Column { ColId = 0, ColName, ColGroup, ColStatus, ColFw, ColLastSeen, ColCount };

    explicit DeviceTableModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QVariant headerData(int section, Qt::Orientation o, int role) const override;

    void setDevices(const QVector<DeviceInfo> &devices);
    const DeviceInfo &deviceAt(int row) const;

private:
    QVector<DeviceInfo> m_rows;
};

#endif // DEVICETABLEMODEL_H
