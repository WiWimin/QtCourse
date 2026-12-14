#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include "core/messagetypes.h"

#include <QMainWindow>

class QListWidget;
class QStackedWidget;
class QLabel;
class QThread;
class QTimer;
class DatabaseManager;
class MqttClientWorker;
class CommandManager;
class OverviewPage;
class DevicesPage;
class MessagesPage;
class CommandsPage;
class EventsPage;

// 主窗口：左侧导航 + 右侧页面栈 + 底部状态栏
// 同时作为组装层：数据库、MQTT 工作线程、命令管理、各表格模型在此接线
class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

    // 启动时直接定位到指定页面（截图、演示、调试用；越界自动忽略）
    void setStartPage(int index);
    // 启动即回放指定时间窗口的历史消息，用于演示与截图
    void showHistoryRange(int rangeIndex);
    // 启动即选中 Topic 树上的某个分支并筛选消息，用于演示 E2
    void showTopicFilter(const QString &topic);

    // 演示 / 自动化测试入口：与界面「下发」按钮走完全相同的命令链路
    void demoSendCommands();
    // 演示：对最早的三条待确认事件走一遍「备注 + 确认 / 关闭」，用于截图与答辩演示
    void demoHandleEvents();
    // 演示：向全部在线设备批量下发一次命令，验证广播与逐台应答匹配
    void demoBroadcast();

private slots:
    void switchPage(int index);
    void onParsedMessage(const ParsedMessage &msg);
    void onBrokerState(int state);
    void refreshStats();
    void onCommandChanged(int seq);
    void onEventAckRequested(qint64 eventId, const QString &note);
    void onEventCloseRequested(qint64 eventId, const QString &note);
    void onHistoryRequested(qint64 sinceTs, int limit);
    void onDeviceAdded(const QString &deviceId, const QString &name, const QString &group);
    void onDeviceUpdated(const QString &deviceId, const QString &name, const QString &group);
    void onDeviceDeleted(const QString &deviceId);

private:
    void buildSidebar();
    void initDatabase();
    void initMqttWorker();
    void initCommandManager();

    QListWidget    *m_nav = nullptr;
    QStackedWidget *m_pages = nullptr;
    QLabel         *m_brokerDot = nullptr;
    QLabel         *m_brokerState = nullptr;
    QLabel         *m_statusDevices = nullptr;
    QLabel         *m_statusMessages = nullptr;
    QLabel         *m_statusCommands = nullptr;

    OverviewPage     *m_overview = nullptr;
    DevicesPage      *m_devicesPage = nullptr;
    MessagesPage     *m_messagesPage = nullptr;
    CommandsPage     *m_commandsPage = nullptr;
    EventsPage       *m_eventsPage = nullptr;
    DatabaseManager  *m_db = nullptr;
    QThread          *m_mqttThread = nullptr;
    MqttClientWorker *m_worker = nullptr;
    CommandManager   *m_cmdMgr = nullptr;
    QTimer           *m_refreshTimer = nullptr;
    QTimer           *m_timeoutTimer = nullptr;
};

#endif // MAINWINDOW_H
