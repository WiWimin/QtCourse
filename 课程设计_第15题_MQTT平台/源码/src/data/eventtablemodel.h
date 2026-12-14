#ifndef EVENTTABLEMODEL_H
#define EVENTTABLEMODEL_H

#include "data/databasemanager.h"

#include <QAbstractTableModel>
#include <QVector>

// 事件列表模型：数据来自 events 表
class EventTableModel : public QAbstractTableModel
{
    Q_OBJECT

public:
    enum Column { ColTime = 0, ColDevice, ColLevel, ColCode, ColMessage, ColState, ColCount };

    explicit EventTableModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QVariant headerData(int section, Qt::Orientation o, int role) const override;

    void setEvents(const QVector<EventInfo> &events);
    const EventInfo &eventAt(int row) const;

private:
    QVector<EventInfo> m_rows;
};

#endif // EVENTTABLEMODEL_H
