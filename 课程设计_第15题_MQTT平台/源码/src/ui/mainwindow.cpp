#include "ui/mainwindow.h"
#include "core/commandmanager.h"
#include "core/messagetypes.h"
#include "core/mqttclientworker.h"
#include "data/databasemanager.h"
#include "data/messagetablemodel.h"
#include "ui/icons.h"
#include "pages.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QFrame>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QLabel>
#include <QListWidget>
#include <QStackedWidget>
#include <QStatusBar>
#include <QThread>
#include <QTimer>
#include <QVBoxLayout>

namespace {
constexpr int kOfflineTimeoutSec = 20;     // 心跳超时判定阈值（与 1.1 说明书一致）
constexpr int kRefreshMs = 2000;           // 看板与状态栏刷新周期
constexpr int kTickMs = 1000;              // 命令超时扫描周期
}

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setWindowTitle(QStringLiteral("MQTT 物联网设备管理与消息监控平台"));
    resize(1240, 780);

    QWidget *root = new QWidget(this);
    root->setObjectName("Root");
    QHBoxLayout *rootLayout = new QHBoxLayout(root);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    buildSidebar();

    // 先建库再建命令管理器：命令 seq 需要接着历史最大号往上走
    initDatabase();
    initCommandManager();

    // 页面栈：顺序必须与导航项一一对应
    m_pages = new QStackedWidget(root);
    m_overview     = new OverviewPage;
    m_devicesPage  = new DevicesPage;
    m_messagesPage = new MessagesPage;
    m_commandsPage = new CommandsPage(m_cmdMgr);
    m_eventsPage   = new EventsPage;
    m_pages->addWidget(m_overview);
    m_pages->addWidget(m_devicesPage);
    m_pages->addWidget(m_messagesPage);
    m_pages->addWidget(m_commandsPage);
    m_pages->addWidget(m_eventsPage);

    QWidget *sidebar = findChild<QWidget *>(QStringLiteral("Sidebar"));
    rootLayout->addWidget(sidebar);
    rootLayout->addWidget(m_pages, 1);
    setCentralWidget(root);

    // 状态栏：常驻显示连接与规模信息
    m_statusDevices  = new QLabel(QStringLiteral("设备 0 / 在线 0"));
    m_statusCommands = new QLabel(QStringLiteral("待应答命令 0"));
    m_statusMessages = new QLabel(QStringLiteral("今日消息 0"));
    m_statusMessages->setContentsMargins(0, 0, 10, 0);   // 避免贴右边缘
    statusBar()->addWidget(m_statusDevices);
    statusBar()->addWidget(m_statusCommands);
    statusBar()->addPermanentWidget(m_statusMessages);
    statusBar()->setSizeGripEnabled(false);

    connect(m_nav, &QListWidget::currentRowChanged, this, &MainWindow::switchPage);
    m_nav->setCurrentRow(0);

    connect(m_eventsPage, &EventsPage::ackRequested,
            this, &MainWindow::onEventAckRequested);
    connect(m_eventsPage, &EventsPage::closeRequested,
            this, &MainWindow::onEventCloseRequested);
    connect(m_messagesPage, &MessagesPage::historyRequested,
            this, &MainWindow::onHistoryRequested);
    connect(m_devicesPage, &DevicesPage::deviceAdded,
            this, &MainWindow::onDeviceAdded);
    connect(m_devicesPage, &DevicesPage::deviceUpdated,
            this, &MainWindow::onDeviceUpdated);
    connect(m_devicesPage, &DevicesPage::deviceDeleted,
            this, &MainWindow::onDeviceDeleted);

    initMqttWorker();

    m_refreshTimer = new QTimer(this);
    m_refreshTimer->setInterval(kRefreshMs);
    connect(m_refreshTimer, &QTimer::timeout, this, &MainWindow::refreshStats);
    m_refreshTimer->start();
    refreshStats();
}

MainWindow::~MainWindow()
{
    if (m_mqttThread && m_mqttThread->isRunning()) {
        QMetaObject::invokeMethod(m_worker, "stop", Qt::BlockingQueuedConnection);
        m_mqttThread->quit();
        m_mqttThread->wait(3000);
    }
}

void MainWindow::setStartPage(int index)
{
    if (index >= 0 && index < m_nav->count())
        m_nav->setCurrentRow(index);
}

void MainWindow::showHistoryRange(int rangeIndex)
{
    if (!m_messagesPage)
        return;
    m_nav->setCurrentRow(2);
    m_messagesPage->selectRange(rangeIndex);
}

void MainWindow::showTopicFilter(const QString &topic)
{
    if (!m_messagesPage)
        return;
    m_nav->setCurrentRow(2);
    if (!m_messagesPage->selectTopic(topic))
        statusBar()->showMessage(QStringLiteral("Topic 树里没有节点 %1").arg(topic), 4000);
}

void MainWindow::demoSendCommands()
{
    // 三条命令覆盖三种结果：成功应答、成功应答、目标不存在（触发 5 秒超时）
    m_commandsPage->sendCommand(QStringLiteral("esp32-01"), QStringLiteral("set_led"),
                                QStringLiteral("{\"on\":true}"));
    m_commandsPage->sendCommand(QStringLiteral("esp32-02"), QStringLiteral("set_interval"),
                                QStringLiteral("{\"seconds\":3}"));
    m_commandsPage->sendCommand(QStringLiteral("ghost-99"), QStringLiteral("reboot"),
                                QStringLiteral("{}"));
}

void MainWindow::demoHandleEvents()
{
    if (!m_db)
        return;
    // 取最早的几条待确认事件，模拟值班人员处理后三种状态并存的效果
    QVector<EventInfo> pending;
    for (const auto &e : m_db->events(200)) {
        if (e.ackState == QStringLiteral("pending"))
            pending.append(e);
    }
    if (pending.isEmpty())
        return;

    // events() 按时间倒序，取最新的三条，处理结果正好落在列表顶部，便于演示观察
    if (pending.size() >= 1)
        m_db->closeEvent(pending.at(0).id, QStringLiteral("设备上报抖动，判定误报已关闭"));
    if (pending.size() >= 2)
        m_db->ackEvent(pending.at(1).id, QStringLiteral("已通知值班，现场确认为环境温度波动"));
    if (pending.size() >= 3)
        m_db->ackEvent(pending.at(2).id, QStringLiteral("已知悉，纳入本周巡检清单"));
    refreshStats();
}

void MainWindow::demoBroadcast()
{
    if (m_commandsPage)
        m_commandsPage->sendBroadcast(QStringLiteral("report_now"), QStringLiteral("{}"));
}

void MainWindow::buildSidebar()
{
    QWidget *sidebar = new QWidget(this);
    sidebar->setObjectName("Sidebar");
    sidebar->setFixedWidth(208);

    QVBoxLayout *lay = new QVBoxLayout(sidebar);
    lay->setContentsMargins(0, 22, 0, 16);
    lay->setSpacing(0);

    QLabel *name = new QLabel(QStringLiteral("IoT-MQTT Monitor"), sidebar);
    name->setObjectName("AppName");
    name->setContentsMargins(18, 0, 18, 0);
    lay->addWidget(name);

    QLabel *sub = new QLabel(QStringLiteral("设备管理与消息监控平台"), sidebar);
    sub->setObjectName("AppSub");
    sub->setContentsMargins(18, 4, 18, 0);
    lay->addWidget(sub);
    lay->addSpacing(22);

    m_nav = new QListWidget(sidebar);
    m_nav->setObjectName("Nav");
    m_nav->setFrameShape(QFrame::NoFrame);
    m_nav->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_nav->setIconSize(QSize(18, 18));

    // 导航项：文字 + Lucide 线性图标（选中态换蓝色版，见 switchPage）
    const QVector<QPair<QString, QString>> navItems = {
        {QStringLiteral("layout-dashboard"), QStringLiteral("总览看板")},
        {QStringLiteral("cpu"),              QStringLiteral("设备管理")},
        {QStringLiteral("messages-square"),  QStringLiteral("消息监控")},
        {QStringLiteral("terminal"),         QStringLiteral("命令与应答")},
        {QStringLiteral("bell-ring"),        QStringLiteral("事件与告警")},
    };
    for (const auto &pair : navItems) {
        QListWidgetItem *item = new QListWidgetItem(pair.second);
        item->setIcon(Icons::gray(pair.first));
        item->setData(Qt::UserRole, pair.first);
        m_nav->addItem(item);
    }
    // 列表按条目数固定高度，避免 5 项被布局压缩后最后一项不可见
    m_nav->setFixedHeight(m_nav->count() * 44 + 12);
    lay->addWidget(m_nav);
    lay->addStretch(1);

    // 底部连接状态块
    QFrame *divider = new QFrame(sidebar);
    divider->setObjectName("Divider");
    divider->setFrameShape(QFrame::HLine);
    lay->addWidget(divider);

    QWidget *statusBox = new QWidget(sidebar);
    QHBoxLayout *sLay = new QHBoxLayout(statusBox);
    sLay->setContentsMargins(18, 10, 18, 0);
    sLay->setSpacing(8);

    m_brokerDot = new QLabel(QStringLiteral("●"), statusBox);
    m_brokerDot->setObjectName("BrokerDot");
    m_brokerState = new QLabel(QStringLiteral("Broker 未连接"), statusBox);
    m_brokerState->setObjectName("BrokerState");

    // 连接状态：插头图标 + 状态点 + 文字
    QLabel *plug = new QLabel(statusBox);
    plug->setPixmap(Icons::gray(QStringLiteral("plug-zap")).pixmap(15, 15));
    plug->setFixedSize(15, 15);

    sLay->addWidget(plug);
    sLay->addWidget(m_brokerDot);
    sLay->addWidget(m_brokerState);
    sLay->addStretch();
    lay->addWidget(statusBox);
}

void MainWindow::initCommandManager()
{
    m_cmdMgr = new CommandManager(this);
    if (m_db)
        m_cmdMgr->setSeqFloor(m_db->maxCommandSeq() + 1);

    // 记录一旦变化就同步落库（命令表既是证据也是刷新后的状态来源）
    connect(m_cmdMgr, &CommandManager::recordChanged,
            this, &MainWindow::onCommandChanged);

    m_timeoutTimer = new QTimer(this);
    m_timeoutTimer->setInterval(kTickMs);
    connect(m_timeoutTimer, &QTimer::timeout, m_cmdMgr, &CommandManager::checkTimeouts);
    m_timeoutTimer->start();
}

void MainWindow::initDatabase()
{
    m_db = new DatabaseManager(this);
    const QString path = QCoreApplication::applicationDirPath()
                       + QStringLiteral("/data/iot_monitor.db");

    QString err;
    if (!m_db->open(path, &err)) {
        statusBar()->showMessage(QStringLiteral("数据库初始化失败：%1").arg(err), 10000);
        return;
    }
    connect(m_db, &DatabaseManager::databaseError, this, [this](const QString &t) {
        statusBar()->showMessage(t, 8000);
    });
    statusBar()->showMessage(QStringLiteral("数据库就绪：%1").arg(path), 5000);
}

void MainWindow::initMqttWorker()
{
    m_mqttThread = new QThread(this);
    m_worker = new MqttClientWorker;
    m_worker->moveToThread(m_mqttThread);

    // 跨线程一律队列连接：worker 只碰自己的 QMqttClient，界面只碰控件
    connect(m_worker, &MqttClientWorker::parsedMessage,
            this, &MainWindow::onParsedMessage, Qt::QueuedConnection);
    connect(m_worker, &MqttClientWorker::stateChanged,
            this, &MainWindow::onBrokerState, Qt::QueuedConnection);
    connect(m_worker, &MqttClientWorker::brokerError, this, [this](const QString &t) {
        statusBar()->showMessage(t, 6000);
    }, Qt::QueuedConnection);
    connect(m_worker, &MqttClientWorker::logLine, this, [this](const QString &t) {
        statusBar()->showMessage(t, 4000);
    }, Qt::QueuedConnection);

    // 命令下发：界面线程 → 工作线程
    connect(m_cmdMgr, &CommandManager::publishRequested,
            m_worker, &MqttClientWorker::publishCommand, Qt::QueuedConnection);

    connect(m_mqttThread, &QThread::started, m_worker, [this]() {
        m_worker->start(QStringLiteral("127.0.0.1"), 1883,
                        QStringLiteral("IotMonitor-%1").arg(QCoreApplication::applicationPid()));
    });
    connect(m_mqttThread, &QThread::finished, m_worker, &QObject::deleteLater);

    m_mqttThread->start();
}

void MainWindow::onBrokerState(int state)
{
    // QMqttClient::ClientState: 0 Disconnected / 1 Connecting / 2 Connected
    if (state == 2) {
        m_brokerDot->setStyleSheet(QStringLiteral("color:#1f9d55;"));
        m_brokerState->setText(QStringLiteral("Broker 已连接"));
    } else if (state == 1) {
        m_brokerDot->setStyleSheet(QStringLiteral("color:#c17a00;"));
        m_brokerState->setText(QStringLiteral("连接中…"));
    } else {
        m_brokerDot->setStyleSheet(QStringLiteral("color:#d93a3a;"));
        m_brokerState->setText(QStringLiteral("Broker 未连接"));
    }
}

void MainWindow::onParsedMessage(const ParsedMessage &msg)
{
    // 1) 落库：非法报文也写 messages 表留档，业务表只收合法报文
    if (m_db)
        m_db->saveMessage(msg);

    // 2) 合法报文刷新设备档案（首次出现即自动登记）
    if (msg.valid && m_db && msg.msgType != QStringLiteral("cmd"))
        m_db->upsertDevice(msg);

    // 3) 上屏（含非法报文，红色标记，便于异常演示）；查历史时不再插入实时流
    if (m_messagesPage) {
        m_messagesPage->appendLive(msg);
        m_messagesPage->trackTopic(msg);      // Topic 树计数与实时/历史档无关，逐条累计
    }

    // 4) 命令应答 → 交给命令管理器按 seq 匹配
    if (msg.valid && msg.msgType == QStringLiteral("cmd_ack") && m_cmdMgr) {
        m_cmdMgr->onAck(msg.seq, msg.deviceId,
                        msg.payload.value(QStringLiteral("status")).toString(),
                        msg.payload.value(QStringLiteral("message")).toString());
    }

    // 5) 事件同步到总览看板
    if (msg.valid && msg.msgType == QStringLiteral("event") && m_overview) {
        m_overview->addRecentEvent(QStringLiteral("%1  %2  [%3] %4")
            .arg(QDateTime::fromMSecsSinceEpoch(msg.timestamp)
                     .toString(QStringLiteral("HH:mm:ss")),
                 msg.deviceId,
                 msg.payload.value(QStringLiteral("level")).toString(),
                 msg.payload.value(QStringLiteral("message")).toString()));
    }
}

void MainWindow::onCommandChanged(int seq)
{
    if (!m_db)
        return;
    for (const CommandRecord &r : m_cmdMgr->records()) {
        if (r.seq != seq)
            continue;
        m_db->saveCommand(r.seq, r.deviceId, r.command,
                          QString::fromUtf8(QJsonDocument(r.params).toJson(QJsonDocument::Compact)),
                          r.state, r.sentAt, r.ackAt, r.retry, r.message);
        break;
    }
}

void MainWindow::onEventAckRequested(qint64 eventId, const QString &note)
{
    if (!m_db)
        return;
    if (m_db->ackEvent(eventId, note) > 0)
        statusBar()->showMessage(QStringLiteral("事件 %1 已确认").arg(eventId), 4000);
    refreshStats();
}

void MainWindow::onEventCloseRequested(qint64 eventId, const QString &note)
{
    if (!m_db)
        return;
    if (m_db->closeEvent(eventId, note) > 0)
        statusBar()->showMessage(QStringLiteral("事件 %1 已关闭").arg(eventId), 4000);
    refreshStats();
}

void MainWindow::onHistoryRequested(qint64 sinceTs, int limit)
{
    if (!m_db || !m_messagesPage)
        return;
    const QVector<ParsedMessage> rows = m_db->recentMessages(limit, sinceTs);
    m_messagesPage->loadHistory(rows);
    statusBar()->showMessage(QStringLiteral("已从数据库载入 %1 条历史消息").arg(rows.size()), 4000);
}

void MainWindow::onDeviceAdded(const QString &deviceId, const QString &name, const QString &group)
{
    if (!m_db)
        return;
    QString err;
    if (m_db->insertDevice(deviceId, name, group, &err))
        statusBar()->showMessage(QStringLiteral("已新增设备 %1").arg(deviceId), 4000);
    else
        statusBar()->showMessage(QStringLiteral("新增失败（可能 ID 已存在）：%1").arg(err), 6000);
    refreshStats();
}

void MainWindow::onDeviceUpdated(const QString &deviceId, const QString &name, const QString &group)
{
    if (!m_db)
        return;
    if (m_db->updateDevice(deviceId, name, group))
        statusBar()->showMessage(QStringLiteral("已更新设备 %1").arg(deviceId), 4000);
    refreshStats();
}

void MainWindow::onDeviceDeleted(const QString &deviceId)
{
    if (!m_db)
        return;
    if (m_db->deleteDevice(deviceId))
        statusBar()->showMessage(QStringLiteral("已删除设备档案 %1").arg(deviceId), 4000);
    refreshStats();
}

void MainWindow::refreshStats()
{
    if (!m_db)
        return;

    // 心跳超时判定：超过阈值未上报的设备置为离线
    m_db->markOfflineDevices(kOfflineTimeoutSec);

    const QVector<DeviceInfo> devices = m_db->devices();
    const int total   = devices.size();
    int online = 0;
    QStringList ids;
    for (const DeviceInfo &d : devices) {
        if (d.status == QStringLiteral("online"))
            ++online;
        ids << d.deviceId;
    }

    const int today   = m_db->todayMessageCount();
    const int pending = m_db->pendingEventCount();

    if (m_overview)
        m_overview->setStats(total, online, today, pending);
    if (m_devicesPage)
        m_devicesPage->setDevices(devices);
    if (m_commandsPage)
        m_commandsPage->setDevices(ids);
    if (m_messagesPage)
        m_messagesPage->seedTopics(ids);
    if (m_eventsPage)
        m_eventsPage->setEvents(m_db->events());

    if (m_statusDevices)
        m_statusDevices->setText(QStringLiteral("设备 %1 / 在线 %2").arg(total).arg(online));
    if (m_statusMessages)
        m_statusMessages->setText(QStringLiteral("今日消息 %1").arg(today));
    if (m_statusCommands)
        m_statusCommands->setText(QStringLiteral("待应答命令 %1").arg(m_cmdMgr->pendingCount()));
}

void MainWindow::switchPage(int index)
{
    if (index < 0 || index >= m_pages->count())
        return;
    m_pages->setCurrentIndex(index);

    // 选中项图标换蓝色，其余回灰色（QListWidget 不会替我们做这件事）
    if (m_nav) {
        for (int i = 0; i < m_nav->count(); ++i) {
            QListWidgetItem *item = m_nav->item(i);
            const QString iconName = item->data(Qt::UserRole).toString();
            if (iconName.isEmpty())
                continue;
            item->setIcon(i == index ? Icons::blue(iconName) : Icons::gray(iconName));
        }
    }
}
