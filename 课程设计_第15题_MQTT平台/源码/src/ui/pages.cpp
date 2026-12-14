#include "pages.h"

#include "core/commandmanager.h"
#include "data/commandtablemodel.h"
#include "data/devicetablemodel.h"
#include "data/eventtablemodel.h"
#include "data/messagetablemodel.h"
#include "data/topictreemodel.h"
#include "ui/icons.h"
#include "ui/messagefilterproxy.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDateTime>
#include <QDialog>
#include <QDialogButtonBox>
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
#include <QTreeView>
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

// 卡片标题文字
QLabel *makeCardTitle(const QString &text, QWidget *parent)
{
    QLabel *l = new QLabel(text, parent);
    l->setObjectName("CardTitle");
    return l;
}

// 小图标：卡片标题、按钮或统计卡上的线性图标
QLabel *makeIconLabel(const QString &iconName, int size, QWidget *parent,
                      const QString &tint = QStringLiteral("gray"))
{
    QLabel *l = new QLabel(parent);
    l->setPixmap(Icons::get(iconName, tint).pixmap(size, size));
    l->setFixedSize(size, size);
    return l;
}

// 页面标题行：蓝色线性图标 + 标题，给每页一个视觉锚点
QWidget *makeTitleRow(const QString &iconName, const QString &text, QWidget *parent)
{
    QWidget *row = new QWidget(parent);
    QHBoxLayout *lay = new QHBoxLayout(row);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(9);
    lay->addWidget(makeIconLabel(iconName, 20, row, QStringLiteral("blue")));
    lay->addWidget(makeTitle(text, row));
    lay->addStretch();
    return row;
}

// 卡片标题行：小图标 + 文字（用于「消息流水」「Topic 树」这类内容卡）
QWidget *makeCardHead(const QString &iconName, const QString &text, QWidget *parent)
{
    QWidget *row = new QWidget(parent);
    QHBoxLayout *lay = new QHBoxLayout(row);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(7);
    lay->addWidget(makeIconLabel(iconName, 16, row));
    lay->addWidget(makeCardTitle(text, row));
    lay->addStretch();
    return row;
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

// 设备建档 / 编辑对话框：新增时允许填 ID，编辑时 ID 只读
class DeviceEditDialog : public QDialog
{
public:
    explicit DeviceEditDialog(QWidget *parent, bool editing,
                              const QString &id = QString(),
                              const QString &name = QString(),
                              const QString &group = QString())
        : QDialog(parent)
    {
        setWindowTitle(editing ? QStringLiteral("编辑设备") : QStringLiteral("新增设备"));
        setMinimumWidth(360);

        QVBoxLayout *outer = new QVBoxLayout(this);
        QFormLayout *form = new QFormLayout;
        form->setSpacing(10);

        m_id = new QLineEdit(id, this);
        m_id->setPlaceholderText(QStringLiteral("如 esp32-06"));
        m_id->setEnabled(!editing);
        m_name = new QLineEdit(name, this);
        m_name->setPlaceholderText(QStringLiteral("如 会议室温湿度节点"));
        m_group = new QLineEdit(group, this);
        m_group->setPlaceholderText(QStringLiteral("如 会议室"));

        form->addRow(QStringLiteral("设备 ID"), m_id);
        form->addRow(QStringLiteral("名称"), m_name);
        form->addRow(QStringLiteral("分组"), m_group);
        outer->addLayout(form);

        QDialogButtonBox *box = new QDialogButtonBox(
            QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
        box->button(QDialogButtonBox::Ok)->setText(QStringLiteral("确定"));
        box->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("取消"));
        outer->addWidget(box);

        connect(box, &QDialogButtonBox::accepted, this, &QDialog::accept);
        connect(box, &QDialogButtonBox::rejected, this, &QDialog::reject);
    }

    QString deviceId() const { return m_id->text().trimmed(); }
    QString deviceName() const { return m_name->text().trimmed(); }
    QString groupName() const { return m_group->text().trimmed(); }

private:
    QLineEdit *m_id = nullptr;
    QLineEdit *m_name = nullptr;
    QLineEdit *m_group = nullptr;
};

} // namespace

// ------------------------------- P1 总览看板 -------------------------------
OverviewPage::OverviewPage(QWidget *parent)
    : QWidget(parent)
{
    setObjectName("PageRoot");

    QVBoxLayout *outer = new QVBoxLayout(this);
    outer->setContentsMargins(28, 24, 28, 24);
    outer->setSpacing(6);

    outer->addWidget(makeTitleRow(QStringLiteral("layout-dashboard"),
                                  QStringLiteral("总览看板"), this));
    outer->addWidget(makeHint(
        QStringLiteral("Broker 连接状态、设备在线概况与最近事件的集中视图"), this));
    outer->addSpacing(16);

    // 四个统计卡片，数值由 MainWindow 定时刷新
    QGridLayout *stats = new QGridLayout;
    stats->setSpacing(14);
    const QStringList names = {QStringLiteral("设备总数"), QStringLiteral("在线设备"),
                               QStringLiteral("今日消息"), QStringLiteral("待处理事件")};
    const QStringList statIcons = {QStringLiteral("cpu"), QStringLiteral("wifi"),
                                   QStringLiteral("messages-square"), QStringLiteral("bell-ring")};
    QLabel **valueSink[4] = {&m_vDevices, &m_vOnline, &m_vToday, &m_vPending};

    for (int i = 0; i < names.size(); ++i) {
        QVBoxLayout *lay = nullptr;
        QFrame *card = makeCard(this, &lay, 18);
        card->setMinimumHeight(96);

        QHBoxLayout *head = new QHBoxLayout;
        head->setSpacing(7);
        head->addWidget(makeIconLabel(statIcons.at(i), 16, card, QStringLiteral("blue")));
        head->addWidget(makeHint(names.at(i), card));
        head->addStretch();

        QLabel *value = new QLabel(QStringLiteral("0"), card);
        value->setStyleSheet(QStringLiteral("font-size:26px; font-weight:700; color:#2f6fed;"));
        *valueSink[i] = value;

        lay->addLayout(head);
        lay->addWidget(value);
        stats->addWidget(card, 0, i);
    }
    outer->addLayout(stats);
    outer->addSpacing(14);

    QVBoxLayout *lay = nullptr;
    QFrame *recent = makeCard(this, &lay, 20);
    lay->addWidget(makeCardHead(QStringLiteral("bell-ring"), QStringLiteral("最近事件"), recent));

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

    QListWidgetItem *item = new QListWidgetItem(text);
    // 按级别上图标色：warn 橙、error 红，其余灰
    const QString level = text.contains(QStringLiteral("[error]")) ? QStringLiteral("error")
                        : text.contains(QStringLiteral("[warn]"))  ? QStringLiteral("warn")
                                                                   : QStringLiteral("info");
    item->setIcon(Icons::forLevel(QStringLiteral("bell-ring"), level));
    m_recentList->insertItem(0, item);
    m_recentList->setIconSize(QSize(14, 14));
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

    outer->addWidget(makeTitleRow(QStringLiteral("cpu"), QStringLiteral("设备管理"), this));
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

    QPushButton *addBtn = new QPushButton(QStringLiteral("新增"), filterCard);
    addBtn->setObjectName("PrimaryBtn");
    addBtn->setIcon(Icons::white(QStringLiteral("plus")));
    addBtn->setFixedWidth(84);
    m_editBtn = new QPushButton(QStringLiteral("编辑"), filterCard);
    m_editBtn->setObjectName("GhostBtn");
    m_editBtn->setIcon(Icons::gray(QStringLiteral("pencil")));
    m_editBtn->setFixedWidth(84);
    m_delBtn = new QPushButton(QStringLiteral("删除"), filterCard);
    m_delBtn->setObjectName("GhostBtn");
    m_delBtn->setIcon(Icons::gray(QStringLiteral("trash-2")));
    m_delBtn->setFixedWidth(84);
    m_editBtn->setEnabled(false);
    m_delBtn->setEnabled(false);

    filterLay->addWidget(m_keyword, 1);
    filterLay->addWidget(m_statusBox);
    filterLay->addSpacing(6);
    filterLay->addWidget(addBtn);
    filterLay->addWidget(m_editBtn);
    filterLay->addWidget(m_delBtn);
    outer->addWidget(filterCard);
    outer->addSpacing(12);

    // 左右分栏：列表 + 详情
    QHBoxLayout *split = new QHBoxLayout;
    split->setSpacing(12);

    QVBoxLayout *tableLay = nullptr;
    QFrame *tableCard = makeCard(this, &tableLay);
    tableLay->addWidget(makeCardHead(QStringLiteral("cpu"), QStringLiteral("设备列表"), tableCard));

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
    detailLay->addWidget(makeCardHead(QStringLiteral("info"), QStringLiteral("设备详情"), detailCard));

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
    connect(addBtn, &QPushButton::clicked, this, &DevicesPage::onAddClicked);
    connect(m_editBtn, &QPushButton::clicked, this, &DevicesPage::onEditClicked);
    connect(m_delBtn, &QPushButton::clicked, this, &DevicesPage::onDeleteClicked);
}

QString DevicesPage::selectedDeviceId() const
{
    const QModelIndexList rows = m_table->selectionModel()->selectedRows();
    if (rows.isEmpty())
        return QString();
    return m_model->deviceAt(m_proxy->mapToSource(rows.first()).row()).deviceId;
}

void DevicesPage::onAddClicked()
{
    DeviceEditDialog dlg(this, false);
    if (dlg.exec() != QDialog::Accepted)
        return;
    if (dlg.deviceId().isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("新增设备"),
                             QStringLiteral("设备 ID 不能为空"));
        return;
    }
    emit deviceAdded(dlg.deviceId(), dlg.deviceName(), dlg.groupName());
}

void DevicesPage::onEditClicked()
{
    const QString id = selectedDeviceId();
    if (id.isEmpty())
        return;

    const QModelIndexList rows = m_table->selectionModel()->selectedRows();
    const DeviceInfo &d = m_model->deviceAt(m_proxy->mapToSource(rows.first()).row());

    DeviceEditDialog dlg(this, true, d.deviceId, d.name, d.groupName);
    if (dlg.exec() != QDialog::Accepted)
        return;
    emit deviceUpdated(id, dlg.deviceName(), dlg.groupName());
}

void DevicesPage::onDeleteClicked()
{
    const QString id = selectedDeviceId();
    if (id.isEmpty())
        return;

    const auto ret = QMessageBox::question(
        this, QStringLiteral("删除设备"),
        QStringLiteral("确定删除设备档案 %1 吗？\n\n历史报文与事件会保留，仅移除档案。").arg(id),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (ret == QMessageBox::Yes)
        emit deviceDeleted(id);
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
    const bool has = !m_table->selectionModel()->selectedRows().isEmpty();
    if (m_editBtn) m_editBtn->setEnabled(has);
    if (m_delBtn)  m_delBtn->setEnabled(has);

    if (!has) {
        m_detail->clear();
        return;
    }
    const QModelIndexList rows = m_table->selectionModel()->selectedRows();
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

    outer->addWidget(makeTitleRow(QStringLiteral("messages-square"),
                                  QStringLiteral("消息监控"), this));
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

    m_rangeBox = new QComboBox(filterCard);
    m_rangeBox->addItems({QStringLiteral("实时"), QStringLiteral("最近 1 分钟"),
                          QStringLiteral("最近 10 分钟"), QStringLiteral("今天")});
    m_rangeBox->setMinimumWidth(120);

    filterLay->addWidget(m_keyword, 1);
    filterLay->addWidget(m_typeBox);
    filterLay->addWidget(m_rangeBox);
    outer->addWidget(filterCard);
    outer->addSpacing(12);

    // 下方分左右两栏：左边 Topic 树（E2），右边消息流水 + 报文详情
    QHBoxLayout *body = new QHBoxLayout;
    body->setSpacing(12);
    outer->addLayout(body, 1);

    QVBoxLayout *treeLay = nullptr;
    QFrame *treeCard = makeCard(this, &treeLay);
    treeCard->setFixedWidth(340);
    QHBoxLayout *treeHead = new QHBoxLayout;
    treeHead->addWidget(makeCardHead(QStringLiteral("list"), QStringLiteral("Topic 树"), treeCard));
    treeHead->addStretch();
    QPushButton *clearTopicBtn = new QPushButton(QStringLiteral("全部"), treeCard);
    clearTopicBtn->setIcon(Icons::gray(QStringLiteral("list")));
    clearTopicBtn->setFixedWidth(72);
    treeHead->addWidget(clearTopicBtn);
    treeLay->addLayout(treeHead);

    m_topicModel = new TopicTreeModel(this);
    m_topicTree = new QTreeView(treeCard);
    m_topicTree->setModel(m_topicModel);
    m_topicTree->setHeaderHidden(false);
    m_topicTree->setRootIsDecorated(true);
    m_topicTree->setUniformRowHeights(true);
    m_topicTree->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_topicTree->setSelectionMode(QAbstractItemView::SingleSelection);
    m_topicTree->setIndentation(14);
    m_topicTree->setColumnWidth(TopicTreeModel::ColDirection, 46);
    m_topicTree->setColumnWidth(TopicTreeModel::ColCount, 54);
    // 「最近上报」在窄栏里挤不下，收进名称列的悬浮提示
    m_topicTree->setColumnHidden(TopicTreeModel::ColLastSeen, true);
    // 名称列吃掉剩余宽度，避免 "telemetry" 被截成 "tele…"
    m_topicTree->header()->setSectionResizeMode(TopicTreeModel::ColName, QHeaderView::Stretch);
    m_topicTree->header()->setSectionResizeMode(TopicTreeModel::ColDirection, QHeaderView::Fixed);
    m_topicTree->header()->setSectionResizeMode(TopicTreeModel::ColCount, QHeaderView::Fixed);
    m_topicTree->setStyleSheet(QStringLiteral(
        "QTreeView{background:#ffffff;border:none;outline:none;}"
        "QTreeView::item{height:26px;}"
        "QTreeView::item:selected{background:#eaf1fe;color:#1f2430;}"));
    treeLay->addWidget(m_topicTree, 1);

    m_topicTip = new QLabel(QStringLiteral("点选节点可只看该 Topic 分支"), treeCard);
    m_topicTip->setObjectName("PageHint");
    m_topicTip->setWordWrap(true);
    treeLay->addWidget(m_topicTip);
    body->addWidget(treeCard);

    QVBoxLayout *rightLay = new QVBoxLayout;
    rightLay->setSpacing(12);
    body->addLayout(rightLay, 1);

    QVBoxLayout *tableLay = nullptr;
    QFrame *tableCard = makeCard(this, &tableLay);
    tableLay->addWidget(makeCardHead(QStringLiteral("messages-square"),
                                     QStringLiteral("消息流水"), tableCard));

    m_model = new MessageTableModel(this);
    m_proxy = new MessageFilterProxy(this);
    m_proxy->setSourceModel(m_model);

    m_table = new QTableView(tableCard);
    m_table->setModel(m_proxy);
    styleTable(m_table);
    m_table->setColumnWidth(MessageTableModel::ColTime, 96);
    m_table->setColumnWidth(MessageTableModel::ColDevice, 100);
    m_table->setColumnWidth(MessageTableModel::ColType, 76);
    m_table->setColumnWidth(MessageTableModel::ColTopic, 168);
    m_table->horizontalHeader()->setSectionResizeMode(MessageTableModel::ColSummary,
                                                      QHeaderView::Stretch);
    tableLay->addWidget(m_table, 1);
    rightLay->addWidget(tableCard, 3);

    QVBoxLayout *detailLay = nullptr;
    QFrame *detailCard = makeCard(this, &detailLay);
    detailLay->addWidget(makeCardHead(QStringLiteral("info"),
                                      QStringLiteral("报文详情"), detailCard));

    m_detail = new QPlainTextEdit(detailCard);
    m_detail->setReadOnly(true);
    m_detail->setMinimumHeight(150);
    m_detail->setStyleSheet(QStringLiteral(
        "QPlainTextEdit{background:#fbfcfd;border:1px solid #e6e8ec;border-radius:6px;"
        "color:#3a3f4b;padding:8px;}"));
    m_detail->setPlaceholderText(QStringLiteral("选中上方任一行，这里显示解析结果与原始 JSON"));
    detailLay->addWidget(m_detail, 1);
    rightLay->addWidget(detailCard, 2);

    connect(clearTopicBtn, &QPushButton::clicked, this, &MessagesPage::onClearTopicFilter);
    connect(m_topicTree, &QTreeView::clicked, this, &MessagesPage::onTopicClicked);

    connect(m_keyword, &QLineEdit::textChanged, this, &MessagesPage::onFilterChanged);
    connect(m_typeBox, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &MessagesPage::onFilterChanged);
    connect(m_table->selectionModel(), &QItemSelectionModel::selectionChanged,
            this, &MessagesPage::onSelectionChanged);

    // 首条消息到达时自动选中，让详情区默认有内容；停在最新一行时跟随刷新详情，
    // 用户选了别的行就不再抢焦点（否则行号会随新消息前插而错位）
    connect(m_model, &MessageTableModel::rowsInserted, this, [this]() {
        if (m_table->model()->rowCount() == 0)
            return;
        if (!m_table->selectionModel()->hasSelection())
            m_table->selectRow(0);
        else if (m_table->selectionModel()->isRowSelected(0, QModelIndex()))
            onSelectionChanged();
    });
    connect(m_rangeBox, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &MessagesPage::onRangeChanged);
}

void MessagesPage::onRangeChanged()
{
    const int idx = m_rangeBox->currentIndex();
    if (idx == 0) {                       // 实时模式：保留内存里的实时流水
        return;
    }

    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    qint64 since = 0;
    if (idx == 1)
        since = now - 60 * 1000LL;
    else if (idx == 2)
        since = now - 600 * 1000LL;
    else
        since = QDateTime(QDate::currentDate(), QTime(0, 0)).toMSecsSinceEpoch();

    emit historyRequested(since, 500);
}

void MessagesPage::appendLive(const ParsedMessage &msg)
{
    // 只有在「实时」档才把新报文插进表里；查历史时保持这一屏不被新消息冲掉
    if (m_rangeBox->currentIndex() != 0)
        return;
    m_model->addMessage(msg);
}

void MessagesPage::seedTopics(const QStringList &deviceIds)
{
    for (const QString &id : deviceIds)
        m_topicModel->seedDevice(id);
    m_topicTree->expandToDepth(1);
}

void MessagesPage::trackTopic(const ParsedMessage &msg)
{
    m_topicModel->countMessage(msg.topic, msg.timestamp);
}

void MessagesPage::onTopicClicked(const QModelIndex &index)
{
    const QString topic = m_topicModel->topicOf(index);
    m_proxy->setTopicPrefix(topic);
    m_topicTip->setText(topic.isEmpty()
                            ? QStringLiteral("点选节点可只看该 Topic 分支")
                            : QStringLiteral("当前只看 %1 及其下级").arg(topic));
}

void MessagesPage::onClearTopicFilter()
{
    m_topicTree->clearSelection();
    m_topicTree->setCurrentIndex(QModelIndex());
    m_proxy->setTopicPrefix(QString());
    m_topicTip->setText(QStringLiteral("点选节点可只看该 Topic 分支"));
}

void MessagesPage::loadHistory(const QVector<ParsedMessage> &messages)
{
    // 先清选区再重选首行：否则行号不变时视图不会重新发 selectionChanged，
    // 详情区会停留在上一批数据的那一条（实测踩到过）
    m_table->selectionModel()->clearSelection();
    m_model->setMessages(messages);
    if (m_table->model()->rowCount() > 0) {
        m_table->selectRow(0);
        // 兜底：模型整体重置后选区信号不一定再发一次，这里强制刷新详情
        onSelectionChanged();
    } else {
        m_detail->clear();
    }
}

bool MessagesPage::selectTopic(const QString &topic)
{
    // 逐级下钻定位节点，命中后走一遍和鼠标点选完全相同的路径
    QStandardItem *item = m_topicModel->findItems(topic.section(QLatin1Char('/'), 0, 0),
                                                  Qt::MatchExactly, TopicTreeModel::ColName)
                              .value(0);
    if (!item)
        return false;

    const QStringList parts = topic.split(QLatin1Char('/'), QString::SkipEmptyParts);
    for (int i = 1; i < parts.size() && item; ++i) {
        QStandardItem *next = nullptr;
        for (int r = 0; r < item->rowCount(); ++r) {
            if (item->child(r, TopicTreeModel::ColName)->text() == parts.at(i)) {
                next = item->child(r, TopicTreeModel::ColName);
                break;
            }
        }
        item = next;
    }
    if (!item)
        return false;

    const QModelIndex idx = m_topicModel->indexFromItem(item);
    m_topicTree->expand(idx.parent());
    m_topicTree->setCurrentIndex(idx);
    m_topicTree->scrollTo(idx);
    onTopicClicked(idx);
    return true;
}

void MessagesPage::selectRange(int index)
{
    if (index >= 0 && index < m_rangeBox->count())
        m_rangeBox->setCurrentIndex(index);   // 触发 onRangeChanged，走一次历史查询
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

    outer->addWidget(makeTitleRow(QStringLiteral("terminal"),
                                  QStringLiteral("命令与应答"), this));
    outer->addWidget(makeHint(
        QStringLiteral("向设备下发控制命令，按 seq 匹配应答，5 秒未应答自动判超时"), this));
    outer->addSpacing(14);

    // 下发表单
    QVBoxLayout *formLay = nullptr;
    QFrame *formCard = makeCard(this, &formLay);
    formLay->addWidget(makeCardHead(QStringLiteral("radio-tower"),
                                    QStringLiteral("下发命令"), formCard));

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

    m_broadcast = new QCheckBox(QStringLiteral("广播到全部在线设备"), formCard);

    QPushButton *sendBtn = new QPushButton(QStringLiteral("下发"), formCard);
    sendBtn->setObjectName("PrimaryBtn");
    sendBtn->setIcon(Icons::white(QStringLiteral("send")));
    sendBtn->setFixedWidth(92);

    row->addWidget(new QLabel(QStringLiteral("目标设备"), formCard));
    row->addWidget(m_deviceBox);
    row->addSpacing(8);
    row->addWidget(new QLabel(QStringLiteral("命令"), formCard));
    row->addWidget(m_commandBox);
    row->addSpacing(8);
    row->addWidget(new QLabel(QStringLiteral("参数"), formCard));
    row->addWidget(m_paramEdit, 1);
    row->addWidget(m_broadcast);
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
    head->addWidget(makeCardHead(QStringLiteral("terminal"), QStringLiteral("命令队列"), tableCard));
    head->addStretch();
    QPushButton *retryBtn = new QPushButton(QStringLiteral("重试选中"), tableCard);
    retryBtn->setObjectName("GhostBtn");
    retryBtn->setIcon(Icons::gray(QStringLiteral("rotate-ccw")));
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
    m_onlineIds = deviceIds;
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

void CommandsPage::sendBroadcast(const QString &command, const QString &paramsJson)
{
    // 批量下发：每台设备独立 seq，各自匹配自己的应答（应答按 seq + deviceId 双条件）
    const QStringList targets = m_onlineIds.isEmpty()
        ? QStringList{m_deviceBox->currentText()} : m_onlineIds;
    for (const QString &id : targets)
        sendCommand(id, command, paramsJson);
    m_tip->setText(QStringLiteral("已向 %1 台设备批量下发 %2").arg(targets.size()).arg(command));
}

void CommandsPage::onSendClicked()
{
    if (m_deviceBox->currentText().isEmpty() && !m_broadcast->isChecked()) {
        m_tip->setText(QStringLiteral("没有可选设备：请先让设备上报一次报文"));
        return;
    }

    if (m_broadcast->isChecked()) {
        sendBroadcast(m_commandBox->currentText(), m_paramEdit->text());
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

    outer->addWidget(makeTitleRow(QStringLiteral("bell-ring"),
                                  QStringLiteral("事件与告警"), this));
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

    m_stateBox = new QComboBox(filterCard);
    m_stateBox->addItem(QStringLiteral("全部"), QString());
    m_stateBox->addItem(QStringLiteral("待确认"), QStringLiteral("pending"));
    m_stateBox->addItem(QStringLiteral("已确认"), QStringLiteral("acked"));
    m_stateBox->addItem(QStringLiteral("已关闭"), QStringLiteral("closed"));
    m_stateBox->setMinimumWidth(110);

    m_noteEdit = new QLineEdit(filterCard);
    m_noteEdit->setPlaceholderText(QStringLiteral("处理备注（可选）"));
    m_noteEdit->setMinimumWidth(180);

    QPushButton *ackBtn = new QPushButton(QStringLiteral("确认选中"), filterCard);
    ackBtn->setObjectName("PrimaryBtn");
    ackBtn->setIcon(Icons::white(QStringLiteral("check-check")));
    QPushButton *closeBtn = new QPushButton(QStringLiteral("关闭选中"), filterCard);
    closeBtn->setObjectName("GhostBtn");
    closeBtn->setIcon(Icons::gray(QStringLiteral("circle-slash")));

    filterLay->addWidget(new QLabel(QStringLiteral("级别"), filterCard));
    filterLay->addWidget(m_levelBox);
    filterLay->addSpacing(6);
    filterLay->addWidget(new QLabel(QStringLiteral("状态"), filterCard));
    filterLay->addWidget(m_stateBox);
    filterLay->addWidget(m_noteEdit, 1);
    filterLay->addWidget(ackBtn);
    filterLay->addWidget(closeBtn);
    outer->addWidget(filterCard);
    outer->addSpacing(12);

    QVBoxLayout *tableLay = nullptr;
    QFrame *tableCard = makeCard(this, &tableLay);
    tableLay->addWidget(makeCardHead(QStringLiteral("bell-ring"),
                                     QStringLiteral("事件列表"), tableCard));

    m_model = new EventTableModel(this);
    m_proxy = new EventFilterProxy(this);
    m_proxy->setSourceModel(m_model);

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
    connect(closeBtn, &QPushButton::clicked, this, &EventsPage::onCloseClicked);
    connect(m_levelBox, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &EventsPage::onFilterChanged);
    connect(m_stateBox, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &EventsPage::onFilterChanged);
}

void EventsPage::setEvents(const QVector<EventInfo> &events)
{
    m_model->setEvents(events);
}

void EventsPage::onFilterChanged()
{
    m_proxy->setLevel(m_levelBox->currentText());
    m_proxy->setState(m_stateBox->currentData().toString());
}

void EventsPage::onAckClicked()
{
    const QModelIndexList rows = m_table->selectionModel()->selectedRows();
    if (rows.isEmpty())
        return;
    const EventInfo &e = m_model->eventAt(m_proxy->mapToSource(rows.first()).row());
    if (e.ackState != QStringLiteral("pending"))
        return;
    emit ackRequested(e.id, m_noteEdit->text().trimmed());
    m_noteEdit->clear();
}

void EventsPage::onCloseClicked()
{
    const QModelIndexList rows = m_table->selectionModel()->selectedRows();
    if (rows.isEmpty())
        return;
    const EventInfo &e = m_model->eventAt(m_proxy->mapToSource(rows.first()).row());
    emit closeRequested(e.id, m_noteEdit->text().trimmed());
    m_noteEdit->clear();
}
