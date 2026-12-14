#ifndef PAGES_H
#define PAGES_H

#include "data/databasemanager.h"

#include <QStringList>
#include <QWidget>

class QLabel;
class QListWidget;
class QTableView;
class QTreeView;
class QPlainTextEdit;
class QLineEdit;
class QComboBox;
class QPushButton;
class QModelIndex;
class MessageTableModel;
class MessageFilterProxy;
class DeviceTableModel;
class DeviceFilterProxy;
class EventTableModel;
class CommandTableModel;
class CommandManager;
class EventFilterProxy;
class TopicTreeModel;

// ---------------------------------------------------------------------------
// 五个功能页面：P3 已全部接上真实数据
// ---------------------------------------------------------------------------

class OverviewPage : public QWidget
{
    Q_OBJECT
public:
    explicit OverviewPage(QWidget *parent = nullptr);

public slots:
    void setStats(int devices, int online, int todayMessages, int pendingEvents);
    void addRecentEvent(const QString &text);      // 插入到顶部，最多保留 10 条

private:
    QLabel *m_vDevices = nullptr;
    QLabel *m_vOnline  = nullptr;
    QLabel *m_vToday   = nullptr;
    QLabel *m_vPending = nullptr;
    QListWidget *m_recentList = nullptr;
};

class DevicesPage : public QWidget
{
    Q_OBJECT
public:
    explicit DevicesPage(QWidget *parent = nullptr);

    DeviceTableModel *model() const { return m_model; }
    void setDevices(const QVector<DeviceInfo> &devices);

signals:
    // 档案变更交给组装层落库，页面只负责交互
    void deviceAdded(const QString &deviceId, const QString &name, const QString &group);
    void deviceUpdated(const QString &deviceId, const QString &name, const QString &group);
    void deviceDeleted(const QString &deviceId);

private slots:
    void onFilterChanged();
    void onSelectionChanged();
    void onAddClicked();
    void onEditClicked();
    void onDeleteClicked();

private:
    QString selectedDeviceId() const;

    DeviceTableModel  *m_model = nullptr;
    DeviceFilterProxy *m_proxy = nullptr;
    QTableView        *m_table = nullptr;
    QLineEdit         *m_keyword = nullptr;
    QComboBox         *m_statusBox = nullptr;
    QPlainTextEdit    *m_detail = nullptr;
    QPushButton       *m_editBtn = nullptr;
    QPushButton       *m_delBtn = nullptr;
};

class MessagesPage : public QWidget
{
    Q_OBJECT
public:
    explicit MessagesPage(QWidget *parent = nullptr);

    MessageTableModel *model() const { return m_model; }

signals:
    // 历史查询请求，由组装层查库后回调 loadHistory
    void historyRequested(qint64 sinceTs, int limit);

public slots:
    void loadHistory(const QVector<ParsedMessage> &messages);
    // 实时档才接收新报文；查历史时丢弃，避免两批数据混在一屏
    void appendLive(const ParsedMessage &msg);
    // Topic 树：预先铺设备节点、累计报文数（不受"实时/历史"档影响）
    void seedTopics(const QStringList &deviceIds);
    void trackTopic(const ParsedMessage &msg);
    // 供启动参数使用：0 实时 / 1 最近 1 分钟 / 2 最近 10 分钟 / 3 今天
    void selectRange(int index);
    // 选中 Topic 树上某条设备 Topic（如 iot/esp32-01/telemetry），用于演示该分支筛选
    bool selectTopic(const QString &topic);

private slots:
    void onFilterChanged();
    void onSelectionChanged();
    void onRangeChanged();
    void onTopicClicked(const QModelIndex &index);
    void onClearTopicFilter();

private:
    MessageTableModel  *m_model = nullptr;
    QTableView         *m_table = nullptr;
    QPlainTextEdit     *m_detail = nullptr;
    QLineEdit          *m_keyword = nullptr;
    QComboBox          *m_typeBox = nullptr;
    QComboBox          *m_rangeBox = nullptr;
    MessageFilterProxy *m_proxy = nullptr;
    QTreeView          *m_topicTree = nullptr;
    TopicTreeModel     *m_topicModel = nullptr;
    QLabel             *m_topicTip = nullptr;
};

class CommandsPage : public QWidget
{
    Q_OBJECT
public:
    explicit CommandsPage(CommandManager *manager, QWidget *parent = nullptr);

    void setDevices(const QStringList &deviceIds);
    CommandTableModel *model() const { return m_model; }

    // 与「下发」按钮完全同一条路径，供演示录制与自动化测试直接调用
    void sendCommand(const QString &deviceId, const QString &command,
                     const QString &paramsJson);
    // 批量下发：给所有在线设备各发一条，每台一个独立 seq
    void sendBroadcast(const QString &command, const QString &paramsJson);

private slots:
    void onSendClicked();
    void onRetryClicked();

private:
    CommandManager    *m_manager = nullptr;
    CommandTableModel *m_model = nullptr;
    QTableView        *m_table = nullptr;
    QComboBox         *m_deviceBox = nullptr;
    QComboBox         *m_commandBox = nullptr;
    QLineEdit         *m_paramEdit = nullptr;
    QLabel            *m_tip = nullptr;
    class QCheckBox   *m_broadcast = nullptr;
    QStringList        m_onlineIds;
};

class EventsPage : public QWidget
{
    Q_OBJECT
public:
    explicit EventsPage(QWidget *parent = nullptr);

    void setEvents(const QVector<EventInfo> &events);
    EventTableModel *model() const { return m_model; }

signals:
    void ackRequested(qint64 eventId, const QString &note);
    void closeRequested(qint64 eventId, const QString &note);

private slots:
    void onAckClicked();
    void onCloseClicked();
    void onFilterChanged();

private:
    EventTableModel *m_model = nullptr;
    QTableView      *m_table = nullptr;
    QComboBox       *m_levelBox = nullptr;
    QComboBox       *m_stateBox = nullptr;
    QLineEdit       *m_noteEdit = nullptr;
    EventFilterProxy *m_proxy = nullptr;
};

#endif // PAGES_H
