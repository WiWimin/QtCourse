#include "pages.h"

#include "core/commandmanager.h"
#include "data/commandtablemodel.h"
#include "data/devicetablemodel.h"
#include "data/eventtablemodel.h"
#include "data/messagetablemodel.h"
#include "ui/messagefilterproxy.h"

#include <QComboBox>
#include <QDateTime>
#include <QFormLayout>
#include <QFrame>
#include <QGridLayout>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSortFilterProxyModel>
#include <QTableView>
#include <QVBoxLayout>

// ---------------------------------------------------------------------------
// 页面统一风格的小工具
// ---------------------------------------------------------------------------
namespace {

const char *kCardStyle =
    "QFrame#Card{background:#ffffff;border:1px solid #e6e8ec;border-radius:8px;}";

QFrame *makeCard(QWidget *parent, QVBoxLayout **inner, int margin = 16)
{
    QFrame *card = new QFrame(parent);
    card->setObjectName("Card");
    card->setStyleSheet(QString::fromUtf8(kCardStyle));
    QVBoxLayout *lay = new QVBoxLayout(card);
    lay->setContentsMargins(margin, margin - 2, margin, margin - 2);
    lay->setSpacing(8);
    *inner = lay;
    return card;
}

QLabel *makeTitle(const QString &text, QWidget *parent)
{
    QLabel *l = new QLabel(text, parent);
    l->setObjectName("PageTitle");
    return l;
}

QLabel *makeHint(const QString &text, QWidget *parent)
{
    QLabel *l = new QLabel(text, parent);
    l->setObjectName("PageHint");
    return l;
}

QLabel *makeCardTitle(const QString &text, QWidget *parent)
{
    QLabel *l = new QLabel(text, parent);
    l->setObjectName("CardTitle");
    return l;
}

void styleTable(QTableView *t)
{
    t->setSelectionBehavior(QAbstractItemView::SelectRows);
    t->setSelectionMode(QAbstractItemView::SingleSelection);
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->setShowGrid(false);
    t->setAlternatingRowColors(true);
    t->verticalHeader()->setVisible(false);
    t->verticalHeader()->setDefaultSectionSize(30);
    t->horizontalHeader()->setStretchLastSection(false);
    t->horizontalHeader()->setHighlightSections(false);
    t->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
}

} // namespace

// ------------------------------- P1 总览看板 -------------------------------
OverviewPage::OverviewPage(QWidget *parent)
    : QWidget(parent)
{
    setObjectName("PageRoot");

    QVBoxLayout *outer = new QVBoxLayout(this);
    outer->setContentsMargins(28, 24, 28, 24);
    outer->setSpacing(6);

    outer->addWidget(makeTitle(QStringLiteral("总览看板"), this));
    outer->addWidget(makeHint(
        QStringLiteral("Broker 连接状态、设备在线概况与最近事件的集中视图"), this));
    outer->addSpacing(16);

    // 四个统计卡片，数值由 MainWindow 定时刷新
    QGridLayout *stats = new QGridLayout;
    stats->setSpacing(14);
    const QStringList names = {QStringLiteral("设备总数"), QStringLiteral("在线设备"),
                               QStringLiteral("今日消息"), QStringLiteral("待处理事件")};
    QLabel **valueSink[4] = {&m_vDevices, &m_vOnline, &m_vToday, &m_vPending};

    for (int i = 0; i < names.size(); ++i) {
        QVBoxLayout *lay = nullptr;
        QFrame *card = makeCard(this, &lay, 18);
        card->setMinimumHeight(96);

        QLabel *name = makeHint(names.at(i), card);
        QLabel *value = new QLabel(QStringLiteral("0"), card);
        value->setStyleSheet(QStringLiteral("font-size:26px; font-weight:700; color:#2f6fed;"));
        *valueSink[i] = value;

        lay->addWidget(name);
        lay->addWidget(value);
        stats->addWidget(card, 0, i);
    }
    outer->addLayout(stats);
    outer->addSpacing(14);

    QVBoxLayout *lay = nullptr;
    QFrame *recent = makeCard(this, &lay, 20);
    lay->addWidget(makeCardTitle(QStringLiteral("最近事件"), recent));

    m_recentList = new QListWidget(recent);
    m_recentList->setFrameShape(QFrame::NoFrame);
    m_recentList->setFocusPolicy(Qt::NoFocus);
    lay->addWidget(m_recentList, 1);
    outer->addWidget(recent, 1);
}

void OverviewPage::setStats(int devices, int online, int todayMessages, int pendingEvents)
{
    if (m_vDevices) m_vDevices->setText(QString::number(devices));
    if (m_vOnline)  m_vOnline->setText(QString::number(online));
    if (m_vToday)   m_vToday->setText(QString::number(todayMessages));
    if (m_vPending) m_vPending->setText(QString::number(pendingEvents));
}

void OverviewPage::addRecentEvent(const QString &text)
{
    if (!m_recentList)
        return;
    m_recentList->insertItem(0, text);
    while (m_recentList->count() > 10)
        delete m_recentList->takeItem(m_recentList->count() - 1);
}

// ------------------------------- P2 设备管理 -------------------------------
DevicesPage::DevicesPage(QWidget *parent)
    : QWidget(parent)
{
    setObjectName("PageRoot");

    QVBoxLayout *outer = new QVBoxLayout(this);
    outer->setContentsMargins(28, 24, 28, 24);
    outer->setSpacing(6);

    outer->addWidget(makeTitle(QStringLiteral("设备管理"), this));
    outer->addWidget(makeHint(
        QStringLiteral("设备档案与在线状态，状态由心跳超时判定自动维护"), this));
    outer->addSpacing(14);

    // 过滤栏
    QFrame *filterCard = new QFrame(this);
    filterCard->setObjectName("Card");
    filterCard->setStyleSheet(QString::fromUtf8(kCardStyle));
    QHBoxLayout *filterLay = new QHBoxLayout(filterCard);
    filterLay->setContentsMargins(16, 12, 16, 12);
    filterLay->setSpacing(10);

    m_keyword = new QLineEdit(filterCard);
    m_keyword->setPlaceholderText(QStringLiteral("按设备 ID / 名称 / 分组过滤…"));
    m_keyword->setClearButtonEnabled(true);
    m_keyword->setMinimumWidth(300);

    m_statusBox = new QComboBox(filterCard);
    m_statusBox->addItems({QStringLiteral("全部"), QStringLiteral("在线"), QStringLiteral("离线")});
    m_statusBox->setMinimumWidth(110);

    filterLay->addWidget(m_keyword, 1);
    filterLay->addWidget(m_statusBox);
    outer->addWidget(filterCard);
    outer->addSpacing(12);

    // 左右分栏：列表 + 详情
    QHBoxLayout *split = new QHBoxLayout;
    split->setSpacing(12);

    QVBoxLayout *tableLay = nullptr;
    QFrame *tableCard = makeCard(this, &tableLay);
    tableLay->addWidget(makeCardTitle(QStringLiteral("设备列表"), tableCard));

    m_model = new DeviceTableModel(this);
    m_proxy = new DeviceFilterProxy(this);
    m_proxy->setSourceModel(m_model);

    m_table = new QTableView(tableCard);
    m_table->setModel(m_proxy);
    styleTable(m_table);
    m_table->setColumnWidth(DeviceTableModel::ColId, 96);
    m_table->setColumnWidth(DeviceTableModel::ColName, 118);
    m_table->setColumnWidth(DeviceTableModel::ColGroup, 84);
    m_table->setColumnWidth(DeviceTableModel::ColStatus, 58);
    m_table->setColumnWidth(DeviceTableModel::ColFw, 62);
    m_table->horizontalHeader()->setSectionResizeMode(DeviceTableModel::ColLastSeen,
                                                      QHeaderView::Stretch);
    tableLay->addWidget(m_table, 1);
    split->addWidget(tableCard, 3);

    QVBoxLayout *detailLay = nullptr;
    QFrame *detailCard = makeCard(this, &detailLay);
    detailLay->addWidget(makeCardTitle(QStringLiteral("设备详情"), detailCard));

    m_detail = new QPlainTextEdit(detailCard);
    m_detail->setReadOnly(true);
    m_detail->setStyleSheet(QStringLiteral(
        "QPlainTextEdit{background:#fbfcfd;border:1px solid #e6e8ec;border-radius:6px;"
        "color:#3a3f4b;padding:8px;}"));
    m_detail->setPlaceholderText(QStringLiteral("选中左侧任一设备查看属性与订阅关系"));
    detailLay->addWidget(m_detail, 1);
    split->addWidget(detailCard, 2);

    outer->addLayout(split, 1);

    connect(m_keyword, &QLineEdit::textChanged, this, &DevicesPage::onFilterChanged);
    connect(m_statusBox, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &DevicesPage::onFilterChanged);
    connect(m_table->selectionModel(), &QItemSelectionModel::selectionChanged,
            this, &DevicesPage::onSelectionChanged);
}

void DevicesPage::setDevices(const QVector<DeviceInfo> &devices)
{
    // 保持选中项：刷新后按设备 ID 重新定位
    const QModelIndexList sel = m_table->selectionModel()->selectedRows();
    QString keepId;
    if (!sel.isEmpty())
        keepId = m_model->deviceAt(m_proxy->mapToSource(sel.first()).row()).deviceId;

    m_model->setDevices(devices);

    if (!keepId.isEmpty()) {
        for (int r = 0; r < m_model->rowCount(); ++r) {
            if (m_model->deviceAt(r).deviceId == keepId) {
                const QModelIndex idx = m_proxy->mapFromSource(m_model->index(r, 0));
                if (idx.isValid())
                    m_table->selectRow(idx.row());
                break;
            }
        }
    } else if (!m_table->selectionModel()->hasSelection() && m_model->rowCount() > 0) {
        m_table->selectRow(0);          // 首次加载默认选中第一台，右下详情不留空
    }
}

void DevicesPage::onFilterChanged()
{
    m_proxy->setKeyword(m_keyword->text());
    m_proxy->setStatusFilter(m_statusBox->currentText());
}

void DevicesPage::onSelectionChanged()
{
    const QModelIndexList rows = m_table->selectionModel()->selectedRows();
    if (rows.isEmpty()) {
        m_detail->clear();
        return;
    }
    const DeviceInfo &d = m_model->deviceAt(m_proxy->mapToSource(rows.first()).row());

    QString text;
    text += QStringLiteral("设备 ID    : %1\n").arg(d.deviceId);
    text += QStringLiteral("名称        : %1\n").arg(d.name);
    text += QStringLiteral("分组        : %1\n").arg(d.groupName);
    text += QStringLiteral("固件版本    : %1\n").arg(d.fwVersion);
    text += QStringLiteral("在线状态    : %1\n")
                .arg(d.status == QStringLiteral("online") ? QStringLiteral("在线")
                                                          : QStringLiteral("离线"));
    text += QStringLiteral("最后活跃    : %1\n")
                .arg(d.lastSeen > 0
                     ? QDateTime::fromMSecsSinceEpoch(d.lastSeen)
                           .toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"))
                     : QStringLiteral("-"));
    text += QStringLiteral("\n—— 订阅关系 ——\n");
    text += QStringLiteral("上行 iot/%1/telemetry\n").arg(d.deviceId);
    text += QStringLiteral("上行 iot/%1/heartbeat\n").arg(d.deviceId);
    text += QStringLiteral("上行 iot/%1/event\n").arg(d.deviceId);
    text += QStringLiteral("下行 iot/%1/cmd\n").arg(d.deviceId);
    text += QStringLiteral("应答 iot/%1/cmd/ack").arg(d.deviceId);
    m_detail->setPlainText(text);
}

// ------------------------------- P3 消息监控 -------------------------------
MessagesPage::MessagesPage(QWidget *parent)
    : QWidget(parent)
{
    setObjectName("PageRoot");

    QVBoxLayout *outer = new QVBoxLayout(this);
    outer->setContentsMargins(28, 24, 28, 24);
    outer->setSpacing(6);

    outer->addWidget(makeTitle(QStringLiteral("消息监控"), this));
    outer->addWidget(makeHint(
        QStringLiteral("实时消息流水，支持按类型与关键字过滤，选中行可查看原始报文"), this));
    outer->addSpacing(14);

    QFrame *filterCard = new QFrame(this);
    filterCard->setObjectName("Card");
    filterCard->setStyleSheet(QString::fromUtf8(kCardStyle));
    QHBoxLayout *filterLay = new QHBoxLayout(filterCard);
    filterLay->setContentsMargins(16, 12, 16, 12);
    filterLay->setSpacing(10);

    m_keyword = new QLineEdit(filterCard);
    m_keyword->setPlaceholderText(QStringLiteral("按设备号 / Topic / 报文内容过滤…"));
    m_keyword->setClearButtonEnabled(true);
    m_keyword->setMinimumWidth(300);

    m_typeBox = new QComboBox(filterCard);
    m_typeBox->addItems({QStringLiteral("全部"), QStringLiteral("telemetry"),
                         QStringLiteral("heartbeat"), QStringLiteral("event"),
                         QStringLiteral("cmd_ack")});
    m_typeBox->setMinimumWidth(130);

    filterLay->addWidget(m_keyword, 1);
    filterLay->addWidget(m_typeBox);
    outer->addWidget(filterCard);
    outer->addSpacing(12);

    QVBoxLayout *tableLay = nullptr;
    QFrame *tableCard = makeCard(this, &tableLay);
    tableLay->addWidget(makeCardTitle(QStringLiteral("消息流水"), tableCard));

    m_model = new MessageTableModel(this);
    m_proxy = new MessageFilterProxy(this);
    m_proxy->setSourceModel(m_model);

    m_table = new QTableView(tableCard);
    m_table->setModel(m_proxy);
    styleTable(m_table);
    m_table->setColumnWidth(MessageTableModel::ColTime, 104);
    m_table->setColumnWidth(MessageTableModel::ColDevice, 142);
    m_table->setColumnWidth(MessageTableModel::ColType, 92);
    m_table->setColumnWidth(MessageTableModel::ColTopic, 208);
    m_table->horizontalHeader()->setSectionResizeMode(MessageTableModel::ColSummary,
                                                      QHeaderView::Stretch);
    tableLay->addWidget(m_table, 1);
    outer->addWidget(tableCard, 3);
    outer->addSpacing(12);

    QVBoxLayout *detailLay = nullptr;
    QFrame *detailCard = makeCard(this, &detailLay);
    detailLay->addWidget(makeCardTitle(QStringLiteral("报文详情"), detailCard));

    m_detail = new QPlainTextEdit(detailCard);
    m_detail->setReadOnly(true);
    m_detail->setMinimumHeight(190);
    m_detail->setStyleSheet(QStringLiteral(
        "QPlainTextEdit{background:#fbfcfd;border:1px solid #e6e8ec;border-radius:6px;"
        "color:#3a3f4b;padding:8px;}"));
    m_detail->setPlaceholderText(QStringLiteral("选中上方任一行，这里显示解析结果与原始 JSON"));
    detailLay->addWidget(m_detail, 1);
    outer->addWidget(detailCard, 2);

    connect(m_keyword, &QLineEdit::textChanged, this, &MessagesPage::onFilterChanged);
    connect(m_typeBox, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &MessagesPage::onFilterChanged);
    connect(m_table->selectionModel(), &QItemSelectionModel::selectionChanged,
            this, &MessagesPage::onSelectionChanged);

    // 首条消息到达时自动选中，让详情区默认有内容；用户一旦手动选择就不再抢焦点
    connect(m_model, &MessageTableModel::rowsInserted, this, [this]() {
        if (!m_table->selectionModel()->hasSelection() && m_table->model()->rowCount() > 0)
            m_table->selectRow(0);
    });
}

void MessagesPage::onFilterChanged()
{
    m_proxy->setKeyword(m_keyword->text());
    m_proxy->setTypeFilter(m_typeBox->currentText());
}

void MessagesPage::onSelectionChanged()
{
    const QModelIndexList rows = m_table->selectionModel()->selectedRows();
    if (rows.isEmpty()) {
        m_detail->clear();
        return;
    }
    const ParsedMessage &m = m_model->messageAt(m_proxy->mapToSource(rows.first()).row());

    QString text;
    text += QStringLiteral("Topic      : %1\n").arg(m.topic);
    text += QStringLiteral("设备        : %1\n").arg(m.deviceId);
    text += QStringLiteral("类型        : %1\n").arg(m.msgType);
    text += QStringLiteral("时间        : %1\n")
                .arg(QDateTime::fromMSecsSinceEpoch(m.timestamp)
                         .toString(QStringLiteral("yyyy-MM-dd HH:mm:ss.zzz")));
    text += QStringLiteral("seq         : %1\n").arg(m.seq);
    text += QStringLiteral("解析状态    : %1\n")
                .arg(m.valid ? QStringLiteral("合法")
                             : QStringLiteral("非法（%1）").arg(m.error));
    text += QStringLiteral("\n—— 原始报文 ——\n");
    text += QString::fromUtf8(QJsonDocument::fromJson(m.raw).toJson(QJsonDocument::Indented));
    m_detail->setPlainText(text);
}

// ----------------------------- P4 命令与应答 ------------------------------
CommandsPage::CommandsPage(CommandManager *manager, QWidget *parent)
    : QWidget(parent)
    , m_manager(manager)
{
    setObjectName("PageRoot");

    QVBoxLayout *outer = new QVBoxLayout(this);
    outer->setContentsMargins(28, 24, 28, 24);
    outer->setSpacing(6);

    outer->addWidget(makeTitle(QStringLiteral("命令与应答"), this));
    outer->addWidget(makeHint(
        QStringLiteral("向设备下发控制命令，按 seq 匹配应答，5 秒未应答自动判超时"), this));
    outer->addSpacing(14);

    // 下发表单
    QVBoxLayout *formLay = nullptr;
    QFrame *formCard = makeCard(this, &formLay);
    formLay->addWidget(makeCardTitle(QStringLiteral("下发命令"), formCard));

    QHBoxLayout *row = new QHBoxLayout;
    row->setSpacing(10);

    m_deviceBox = new QComboBox(formCard);
    m_deviceBox->setMinimumWidth(150);

    m_commandBox = new QComboBox(formCard);
    m_commandBox->addItem(QStringLiteral("set_led"), QStringLiteral("{\"on\":true}"));
    m_commandBox->addItem(QStringLiteral("set_interval"), QStringLiteral("{\"seconds\":3}"));
    m_commandBox->addItem(QStringLiteral("reboot"), QStringLiteral("{}"));
    m_commandBox->setMinimumWidth(150);

    m_paramEdit = new QLineEdit(formCard);
    m_paramEdit->setText(QStringLiteral("{\"on\":true}"));
    m_paramEdit->setPlaceholderText(QStringLiteral("参数 JSON，如 {\"on\":true}"));

    QPushButton *sendBtn = new QPushButton(QStringLiteral("下发"), formCard);
    sendBtn->setObjectName("PrimaryBtn");
    sendBtn->setFixedWidth(88);

    row->addWidget(new QLabel(QStringLiteral("目标设备"), formCard));
    row->addWidget(m_deviceBox);
    row->addSpacing(8);
    row->addWidget(new QLabel(QStringLiteral("命令"), formCard));
    row->addWidget(m_commandBox);
    row->addSpacing(8);
    row->addWidget(new QLabel(QStringLiteral("参数"), formCard));
    row->addWidget(m_paramEdit, 1);
    row->addWidget(sendBtn);
    formLay->addLayout(row);

    m_tip = makeHint(QStringLiteral("提示：超时行可用下方「重试选中」按原 seq 重发"), formCard);
    formLay->addWidget(m_tip);

    outer->addWidget(formCard);
    outer->addSpacing(12);

    // 命令队列
    QVBoxLayout *tableLay = nullptr;
    QFrame *tableCard = makeCard(this, &tableLay);

    QHBoxLayout *head = new QHBoxLayout;
    head->addWidget(makeCardTitle(QStringLiteral("命令队列"), tableCard));
    head->addStretch();
    QPushButton *retryBtn = new QPushButton(QStringLiteral("重试选中"), tableCard);
    retryBtn->setObjectName("GhostBtn");
    head->addWidget(retryBtn);
    tableLay->addLayout(head);

    m_model = new CommandTableModel(m_manager, this);
    m_table = new QTableView(tableCard);
    m_table->setModel(m_model);
    styleTable(m_table);
    m_table->setColumnWidth(CommandTableModel::ColSeq, 70);
    m_table->setColumnWidth(CommandTableModel::ColDevice, 132);
    m_table->setColumnWidth(CommandTableModel::ColCommand, 160);
    m_table->setColumnWidth(CommandTableModel::ColState, 100);
    m_table->setColumnWidth(CommandTableModel::ColLatency, 100);
    m_table->setColumnWidth(CommandTableModel::ColRetry, 64);
    tableLay->addWidget(m_table, 1);
    outer->addWidget(tableCard, 1);

    connect(sendBtn, &QPushButton::clicked, this, &CommandsPage::onSendClicked);
    connect(retryBtn, &QPushButton::clicked, this, &CommandsPage::onRetryClicked);
    connect(m_commandBox, &QComboBox::currentTextChanged, this, [this](const QString &) {
        m_paramEdit->setText(m_commandBox->currentData().toString());
    });
    connect(m_manager, &CommandManager::recordChanged, this, [this](int) { m_model->reload(); });
}

void CommandsPage::setDevices(const QStringList &deviceIds)
{
    const QString current = m_deviceBox->currentText();
    m_deviceBox->clear();
    m_deviceBox->addItems(deviceIds);
    const int i = m_deviceBox->findText(current);
    if (i >= 0)
        m_deviceBox->setCurrentIndex(i);
}

void CommandsPage::sendCommand(const QString &deviceId, const QString &command,
                               const QString &paramsJson)
{
    QJsonParseError err{};
    const QJsonDocument doc = QJsonDocument::fromJson(paramsJson.toUtf8(), &err);
    if (err.error != QJsonParseError::NoError) {
        m_tip->setText(QStringLiteral("参数不是合法 JSON：%1").arg(err.errorString()));
        return;
    }

    const int seq = m_manager->send(deviceId, command,
                                    doc.isObject() ? doc.object() : QJsonObject());
    m_tip->setText(QStringLiteral("已下发 %1 -> %2，seq=%3，等待应答…")
                       .arg(command, deviceId).arg(seq));
}

void CommandsPage::onSendClicked()
{
    if (m_deviceBox->currentText().isEmpty()) {
        m_tip->setText(QStringLiteral("没有可选设备：请先让设备上报一次报文"));
        return;
    }
    sendCommand(m_deviceBox->currentText(), m_commandBox->currentText(),
                m_paramEdit->text());
}

void CommandsPage::onRetryClicked()
{
    const QModelIndexList rows = m_table->selectionModel()->selectedRows();
    if (rows.isEmpty()) {
        m_tip->setText(QStringLiteral("请先在队列中选中一行"));
        return;
    }
    const int seq = m_manager->records().at(rows.first().row()).seq;
    if (m_manager->retry(seq))
        m_tip->setText(QStringLiteral("已按原 seq=%1 重发").arg(seq));
    else
        m_tip->setText(QStringLiteral("seq=%1 已成功应答，无需重试").arg(seq));
}

// ----------------------------- P5 事件与告警 ------------------------------
EventsPage::EventsPage(QWidget *parent)
    : QWidget(parent)
{
    setObjectName("PageRoot");

    QVBoxLayout *outer = new QVBoxLayout(this);
    outer->setContentsMargins(28, 24, 28, 24);
    outer->setSpacing(6);

    outer->addWidget(makeTitle(QStringLiteral("事件与告警"), this));
    outer->addWidget(makeHint(
        QStringLiteral("设备上报的事件与告警，可确认处理并计入待处理数量"), this));
    outer->addSpacing(14);

    QFrame *filterCard = new QFrame(this);
    filterCard->setObjectName("Card");
    filterCard->setStyleSheet(QString::fromUtf8(kCardStyle));
    QHBoxLayout *filterLay = new QHBoxLayout(filterCard);
    filterLay->setContentsMargins(16, 12, 16, 12);
    filterLay->setSpacing(10);

    m_levelBox = new QComboBox(filterCard);
    m_levelBox->addItems({QStringLiteral("全部"), QStringLiteral("info"),
                          QStringLiteral("warn"), QStringLiteral("error")});
    m_levelBox->setMinimumWidth(110);

    QPushButton *ackBtn = new QPushButton(QStringLiteral("确认选中事件"), filterCard);
    ackBtn->setObjectName("PrimaryBtn");

    filterLay->addWidget(new QLabel(QStringLiteral("级别"), filterCard));
    filterLay->addWidget(m_levelBox);
    filterLay->addStretch();
    filterLay->addWidget(ackBtn);
    outer->addWidget(filterCard);
    outer->addSpacing(12);

    QVBoxLayout *tableLay = nullptr;
    QFrame *tableCard = makeCard(this, &tableLay);
    tableLay->addWidget(makeCardTitle(QStringLiteral("事件列表"), tableCard));

    m_model = new EventTableModel(this);
    m_proxy = new QSortFilterProxyModel(this);
    m_proxy->setSourceModel(m_model);
    m_proxy->setFilterKeyColumn(EventTableModel::ColLevel);

    m_table = new QTableView(tableCard);
    m_table->setModel(m_proxy);
    styleTable(m_table);
    m_table->setColumnWidth(EventTableModel::ColTime, 124);
    m_table->setColumnWidth(EventTableModel::ColDevice, 110);
    m_table->setColumnWidth(EventTableModel::ColLevel, 64);
    m_table->setColumnWidth(EventTableModel::ColCode, 112);
    m_table->setColumnWidth(EventTableModel::ColState, 92);
    m_table->horizontalHeader()->setSectionResizeMode(EventTableModel::ColMessage,
                                                      QHeaderView::Stretch);
    tableLay->addWidget(m_table, 1);
    outer->addWidget(tableCard, 1);

    connect(ackBtn, &QPushButton::clicked, this, &EventsPage::onAckClicked);
    connect(m_levelBox, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &EventsPage::onFilterChanged);
}

void EventsPage::setEvents(const QVector<EventInfo> &events)
{
    m_model->setEvents(events);
}

void EventsPage::onFilterChanged()
{
    const QString level = m_levelBox->currentText();
    m_proxy->setFilterFixedString(level == QStringLiteral("全部") ? QString() : level);
}

void EventsPage::onAckClicked()
{
    const QModelIndexList rows = m_table->selectionModel()->selectedRows();
    if (rows.isEmpty())
        return;
    const EventInfo &e = m_model->eventAt(m_proxy->mapToSource(rows.first()).row());
    if (e.ackState != QStringLiteral("pending"))
        return;
    emit ackRequested(e.id);
}
