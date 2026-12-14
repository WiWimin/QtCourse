#include "data/messagetablemodel.h"

#include <QBrush>
#include <QDateTime>
#include <QFont>

MessageTableModel::MessageTableModel(QObject *parent)
    : QAbstractTableModel(parent)
{
}

int MessageTableModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_rows.size();
}

int MessageTableModel::columnCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : ColCount;
}

QVariant MessageTableModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_rows.size())
        return QVariant();

    const ParsedMessage &m = m_rows.at(index.row());

    if (role == Qt::DisplayRole) {
        switch (index.column()) {
        case ColTime:
            return QDateTime::fromMSecsSinceEpoch(m.timestamp).toString(QStringLiteral("HH:mm:ss.zzz"));
        case ColDevice:
            return m.deviceId.isEmpty() ? QStringLiteral("(未知)") : m.deviceId;
        case ColType:
            return m.valid ? m.msgType : QStringLiteral("非法报文");
        case ColTopic:
            return m.topic;
        case ColSummary:
            return m.summary();
        default:
            break;
        }
    } else if (role == Qt::ForegroundRole) {
        if (!m.valid)
            return QBrush(QColor(0xd9, 0x3a, 0x3a));            // 非法报文红色
        if (m.msgType == QStringLiteral("event"))
            return QBrush(QColor(0xc1, 0x7a, 0x00));
        return QVariant();
    } else if (role == Qt::FontRole && index.column() == ColType) {
        QFont f;
        f.setBold(m.msgType == QStringLiteral("event") || !m.valid);
        return f;
    } else if (role == Qt::ToolTipRole) {
        return QString::fromUtf8(m.raw);
    }
    return QVariant();
}

QVariant MessageTableModel::headerData(int section, Qt::Orientation o, int role) const
{
    if (o != Qt::Horizontal || role != Qt::DisplayRole)
        return QVariant();
    switch (section) {
    case ColTime:    return QStringLiteral("时间");
    case ColDevice:  return QStringLiteral("设备");
    case ColType:    return QStringLiteral("类型");
    case ColTopic:   return QStringLiteral("Topic");
    case ColSummary: return QStringLiteral("内容摘要");
    default:         return QVariant();
    }
}

void MessageTableModel::addMessage(const ParsedMessage &msg)
{
    beginInsertRows(QModelIndex(), 0, 0);
    m_rows.prepend(msg);
    endInsertRows();

    if (m_rows.size() > m_maxRows) {
        beginRemoveRows(QModelIndex(), m_maxRows, m_rows.size() - 1);
        m_rows.resize(m_maxRows);
        endRemoveRows();
    }
}

void MessageTableModel::setMessages(const QVector<ParsedMessage> &msgs)
{
    beginResetModel();
    m_rows = msgs;
    if (m_rows.size() > m_maxRows)
        m_rows.resize(m_maxRows);
    endResetModel();
}

const ParsedMessage &MessageTableModel::messageAt(int row) const
{
    static const ParsedMessage empty;
    if (row < 0 || row >= m_rows.size())
        return empty;
    return m_rows.at(row);
}

void MessageTableModel::clear()
{
    beginResetModel();
    m_rows.clear();
    endResetModel();
}
