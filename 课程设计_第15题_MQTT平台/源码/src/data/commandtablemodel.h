#ifndef COMMANDTABLEMODEL_H
#define COMMANDTABLEMODEL_H

#include "core/commandmanager.h"

#include <QAbstractTableModel>

// 命令队列模型：直接读 CommandManager 的记录，状态变化时整表刷新（行数很少）
class CommandTableModel : public QAbstractTableModel
{
    Q_OBJECT

public:
    enum Column { ColSeq = 0, ColDevice, ColCommand, ColState, ColLatency, ColRetry, ColCount };

    explicit CommandTableModel(CommandManager *manager, QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QVariant headerData(int section, Qt::Orientation o, int role) const override;

public slots:
    void reload();

private:
    CommandManager *m_manager = nullptr;
};

#endif // COMMANDTABLEMODEL_H
