#ifndef MESSAGETABLEMODEL_H
#define MESSAGETABLEMODEL_H

#include "core/messagetypes.h"

#include <QAbstractTableModel>
#include <QVector>

// ---------------------------------------------------------------------------
// 消息监控表格模型：内存中保留最近 N 条（默认 500），新消息插到顶部
// 只负责展示，写库由 MainWindow 统一调用 DatabaseManager 完成
// ---------------------------------------------------------------------------
class MessageTableModel : public QAbstractTableModel
{
    Q_OBJECT

public:
    enum Column { ColTime = 0, ColDevice, ColType, ColTopic, ColSummary, ColCount };

    explicit MessageTableModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QVariant headerData(int section, Qt::Orientation o, int role) const override;

    void addMessage(const ParsedMessage &msg);
    void setMessages(const QVector<ParsedMessage> &msgs);   // 载入历史（整表替换）
    const ParsedMessage &messageAt(int row) const;
    void clear();

private:
    QVector<ParsedMessage> m_rows;
    int m_maxRows = 500;
};

#endif // MESSAGETABLEMODEL_H
