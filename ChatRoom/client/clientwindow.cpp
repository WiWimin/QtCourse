#include "clientwindow.h"

#include <QCloseEvent>
#include <QFont>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QScrollBar>
#include <QSpinBox>
#include <QStackedWidget>
#include <QTextBlockFormat>
#include <QTextCharFormat>
#include <QTextCursor>
#include <QTextEdit>
#include <QTime>
#include <QVBoxLayout>

#include "chatclient.h"

namespace {

/// 用户列表里的小圆头像：取昵称首字，自己用实心蓝，别人用浅蓝底
QPixmap avatarPixmap(const QString &name, bool self)
{
    const int size = 26;
    QPixmap pixmap(size * 2, size * 2);          // 2 倍尺寸，高分屏下不糊
    pixmap.setDevicePixelRatio(2.0);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(self ? QStringLiteral("#2563EB") : QStringLiteral("#E8EFFD")));
    painter.drawEllipse(QRectF(0, 0, size, size));

    QFont font = painter.font();
    font.setPixelSize(12);
    font.setBold(true);
    painter.setFont(font);
    painter.setPen(QColor(self ? QStringLiteral("#FFFFFF") : QStringLiteral("#2563EB")));
    painter.drawText(QRectF(0, 0, size, size), Qt::AlignCenter,
                     name.isEmpty() ? QStringLiteral("?") : name.left(1).toUpper());
    return pixmap;
}

} // namespace

ClientWindow::ClientWindow(const QString &autoHost, quint16 autoPort, const QString &autoNick,
                           QWidget *parent)
    : QWidget(parent)
    , m_client(new ChatClient(this))
    , m_stack(nullptr)
    , m_loginPage(nullptr)
    , m_hostEdit(nullptr)
    , m_portBox(nullptr)
    , m_nickEdit(nullptr)
    , m_loginButton(nullptr)
    , m_loginHint(nullptr)
    , m_chatPage(nullptr)
    , m_userLabel(nullptr)
    , m_chatView(nullptr)
    , m_userList(nullptr)
    , m_onlineLabel(nullptr)
    , m_input(nullptr)
    , m_sendButton(nullptr)
    , m_quitButton(nullptr)
    , m_privateBar(nullptr)
    , m_privateLabel(nullptr)
{
    setObjectName(QStringLiteral("root"));
    setWindowTitle(QStringLiteral("多用户聊天室 - 客户端"));
    resize(940, 660);
    setMinimumSize(760, 520);

    QVBoxLayout *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(0, 0, 0, 0);

    m_stack = new QStackedWidget(this);
    rootLayout->addWidget(m_stack);

    buildLoginPage();
    buildChatPage();
    m_stack->setCurrentWidget(m_loginPage);

    connect(m_client, &ChatClient::connectedToServer, this, &ClientWindow::onConnected);
    connect(m_client, &ChatClient::connectFailed, this, &ClientWindow::onConnectFailed);
    connect(m_client, &ChatClient::loginAccepted, this, &ClientWindow::onLoginAccepted);
    connect(m_client, &ChatClient::disconnectedFromServer, this, &ClientWindow::onDisconnected);
    connect(m_client, &ChatClient::userListUpdated, this, &ClientWindow::onUserList);
    connect(m_client, &ChatClient::messageReceived, this, &ClientWindow::onMessage);
    connect(m_client, &ChatClient::privateMessageReceived, this, &ClientWindow::onPrivateMessage);
    connect(m_client, &ChatClient::systemNotice, this, &ClientWindow::onSystemNotice);

    // 命令行带了服务器地址与昵称时自动登录，省去录屏/测试时的手工输入
    if (!autoHost.isEmpty() && !autoNick.isEmpty()) {
        m_hostEdit->setText(autoHost);
        if (autoPort > 0)
            m_portBox->setValue(autoPort);
        m_nickEdit->setText(autoNick);
        QMetaObject::invokeMethod(this, "doLogin", Qt::QueuedConnection);
    }
}

ClientWindow::~ClientWindow() = default;

void ClientWindow::buildLoginPage()
{
    m_loginPage = new QWidget(m_stack);

    QVBoxLayout *pageLayout = new QVBoxLayout(m_loginPage);
    pageLayout->setContentsMargins(32, 48, 32, 32);
    pageLayout->setSpacing(6);

    QLabel *title = new QLabel(QStringLiteral("多用户聊天室"), m_loginPage);
    title->setObjectName(QStringLiteral("pageTitle"));
    title->setAlignment(Qt::AlignCenter);

    pageLayout->addStretch(1);       // 标题 + 卡片整体在窗口里垂直居中
    pageLayout->addWidget(title);
    pageLayout->addSpacing(24);

    // 登录卡片居中显示
    QHBoxLayout *cardRow = new QHBoxLayout;
    cardRow->addStretch(1);

    QWidget *card = new QWidget(m_loginPage);
    card->setObjectName(QStringLiteral("card"));
    card->setFixedWidth(420);

    QVBoxLayout *cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(28, 26, 28, 26);
    cardLayout->setSpacing(14);

    QLabel *cardTitle = new QLabel(QStringLiteral("登录服务器"), card);
    cardTitle->setObjectName(QStringLiteral("banner"));
    cardLayout->addWidget(cardTitle);

    QHBoxLayout *hostRow = new QHBoxLayout;
    QLabel *hostLabel = new QLabel(QStringLiteral("服务器IP"), card);
    hostLabel->setObjectName(QStringLiteral("hint"));
    hostLabel->setFixedWidth(64);
    m_hostEdit = new QLineEdit(QStringLiteral("127.0.0.1"), card);
    hostRow->addWidget(hostLabel);
    hostRow->addWidget(m_hostEdit, 1);
    cardLayout->addLayout(hostRow);

    QHBoxLayout *portRow = new QHBoxLayout;
    QLabel *portLabel = new QLabel(QStringLiteral("端口"), card);
    portLabel->setObjectName(QStringLiteral("hint"));
    portLabel->setFixedWidth(64);
    m_portBox = new QSpinBox(card);
    m_portBox->setRange(1024, 65535);
    m_portBox->setValue(8888);
    m_portBox->setButtonSymbols(QAbstractSpinBox::NoButtons);   // 去掉原生上下箭头，与 IP 输入框保持一致
    portRow->addWidget(portLabel);
    portRow->addWidget(m_portBox, 1);
    cardLayout->addLayout(portRow);

    QHBoxLayout *nickRow = new QHBoxLayout;
    QLabel *nickLabel = new QLabel(QStringLiteral("昵称"), card);
    nickLabel->setObjectName(QStringLiteral("hint"));
    nickLabel->setFixedWidth(64);
    m_nickEdit = new QLineEdit(card);
    m_nickEdit->setMaxLength(16);
    nickRow->addWidget(nickLabel);
    nickRow->addWidget(m_nickEdit, 1);
    cardLayout->addLayout(nickRow);

    m_loginButton = new QPushButton(QStringLiteral("登录聊天室"), card);
    m_loginButton->setObjectName(QStringLiteral("primary"));
    m_loginButton->setMinimumHeight(38);
    m_loginButton->setCursor(Qt::PointingHandCursor);
    connect(m_loginButton, &QPushButton::clicked, this, &ClientWindow::doLogin);
    cardLayout->addWidget(m_loginButton);

    m_loginHint = new QLabel(card);
    m_loginHint->setObjectName(QStringLiteral("hint"));
    m_loginHint->setAlignment(Qt::AlignCenter);
    m_loginHint->setWordWrap(true);
    m_loginHint->setVisible(false);      // 默认不占位置，只有连接失败等需要提示时才出现
    cardLayout->addWidget(m_loginHint);

    cardRow->addWidget(card);
    cardRow->addStretch(1);
    pageLayout->addLayout(cardRow);
    pageLayout->addStretch(1);

    // 回车直接登录
    connect(m_nickEdit, &QLineEdit::returnPressed, this, &ClientWindow::doLogin);
    connect(m_hostEdit, &QLineEdit::returnPressed, this, &ClientWindow::doLogin);

    m_stack->addWidget(m_loginPage);
}

void ClientWindow::buildChatPage()
{
    m_chatPage = new QWidget(m_stack);

    QVBoxLayout *pageLayout = new QVBoxLayout(m_chatPage);
    pageLayout->setContentsMargins(20, 18, 20, 18);
    pageLayout->setSpacing(12);

    // ---------- 顶部标题栏 ----------
    QHBoxLayout *headerLayout = new QHBoxLayout;
    QLabel *title = new QLabel(QStringLiteral("陈福明的聊天室（2024414290102）"), m_chatPage);
    title->setObjectName(QStringLiteral("banner"));

    m_userLabel = new QLabel(QStringLiteral("当前用户：-"), m_chatPage);
    m_userLabel->setObjectName(QStringLiteral("pill"));   // 右上角胶囊标签

    headerLayout->addWidget(title);
    headerLayout->addStretch(1);
    headerLayout->addWidget(m_userLabel);
    pageLayout->addLayout(headerLayout);

    // ---------- 消息区 + 用户列表 ----------
    QHBoxLayout *bodyLayout = new QHBoxLayout;
    bodyLayout->setSpacing(12);

    QWidget *chatCard = new QWidget(m_chatPage);
    chatCard->setObjectName(QStringLiteral("card"));
    QVBoxLayout *chatLayout = new QVBoxLayout(chatCard);
    chatLayout->setContentsMargins(6, 6, 6, 6);

    m_chatView = new QTextEdit(chatCard);
    m_chatView->setObjectName(QStringLiteral("chatView"));
    m_chatView->setReadOnly(true);
    chatLayout->addWidget(m_chatView);

    QWidget *userCard = new QWidget(m_chatPage);
    userCard->setObjectName(QStringLiteral("card"));
    userCard->setFixedWidth(210);
    QVBoxLayout *userLayout = new QVBoxLayout(userCard);
    userLayout->setContentsMargins(14, 12, 14, 12);
    userLayout->setSpacing(8);

    m_onlineLabel = new QLabel(QStringLiteral("在线用户 0"), userCard);
    m_onlineLabel->setObjectName(QStringLiteral("pill"));
    m_onlineLabel->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
    m_userList = new QListWidget(userCard);
    m_userList->setIconSize(QSize(26, 26));
    m_userList->setSpacing(2);
    m_userList->setSelectionMode(QAbstractItemView::SingleSelection);
    connect(m_userList, &QListWidget::itemDoubleClicked, this, &ClientWindow::onUserDoubleClicked);

    userLayout->addWidget(m_onlineLabel);
    userLayout->addWidget(m_userList, 1);

    bodyLayout->addWidget(chatCard, 1);
    bodyLayout->addWidget(userCard);
    pageLayout->addLayout(bodyLayout, 1);

    // ---------- 私聊提示条 ----------
    m_privateBar = new QWidget(m_chatPage);
    QHBoxLayout *privateLayout = new QHBoxLayout(m_privateBar);
    privateLayout->setContentsMargins(0, 0, 0, 0);
    privateLayout->setSpacing(8);

    m_privateLabel = new QLabel(m_privateBar);
    m_privateLabel->setObjectName(QStringLiteral("onlineHint"));
    QPushButton *cancelButton = new QPushButton(QStringLiteral("取消私聊"), m_privateBar);
    cancelButton->setCursor(Qt::PointingHandCursor);
    connect(cancelButton, &QPushButton::clicked, this, &ClientWindow::clearPrivateTarget);

    privateLayout->addWidget(m_privateLabel);
    privateLayout->addWidget(cancelButton);
    privateLayout->addStretch(1);
    m_privateBar->setVisible(false);
    pageLayout->addWidget(m_privateBar);

    // ---------- 输入区（白色卡片包成一条） ----------
    QWidget *composer = new QWidget(m_chatPage);
    composer->setObjectName(QStringLiteral("composer"));
    QHBoxLayout *inputLayout = new QHBoxLayout(composer);
    inputLayout->setContentsMargins(14, 8, 10, 8);
    inputLayout->setSpacing(10);

    m_input = new QLineEdit(composer);
    m_input->setObjectName(QStringLiteral("composerInput"));
    m_input->setPlaceholderText(QStringLiteral("输入消息"));
    m_input->setMinimumHeight(30);
    connect(m_input, &QLineEdit::returnPressed, this, &ClientWindow::sendCurrent);

    m_sendButton = new QPushButton(QStringLiteral("发送"), composer);
    m_sendButton->setObjectName(QStringLiteral("primary"));
    m_sendButton->setMinimumSize(84, 34);
    m_sendButton->setCursor(Qt::PointingHandCursor);
    connect(m_sendButton, &QPushButton::clicked, this, &ClientWindow::sendCurrent);

    m_quitButton = new QPushButton(QStringLiteral("退出"), composer);
    m_quitButton->setObjectName(QStringLiteral("danger"));
    m_quitButton->setMinimumSize(72, 34);
    m_quitButton->setCursor(Qt::PointingHandCursor);
    connect(m_quitButton, &QPushButton::clicked, this, &ClientWindow::leaveChat);

    inputLayout->addWidget(m_input, 1);
    inputLayout->addWidget(m_sendButton);
    inputLayout->addWidget(m_quitButton);
    pageLayout->addWidget(composer);

    m_stack->addWidget(m_chatPage);
}

void ClientWindow::doLogin()
{
    if (m_client->state() != ChatClient::Idle)
        return;

    const QString host = m_hostEdit->text().trimmed();
    const QString nick = m_nickEdit->text().trimmed();
    if (host.isEmpty()) {
        backToLogin(QStringLiteral("请填写服务器 IP 地址"), true);
        return;
    }
    if (nick.isEmpty()) {
        backToLogin(QStringLiteral("请填写昵称"), true);
        return;
    }

    m_loginButton->setEnabled(false);
    m_loginHint->setObjectName(QStringLiteral("hint"));
    m_loginHint->style()->unpolish(m_loginHint);
    m_loginHint->style()->polish(m_loginHint);
    m_loginHint->setText(QStringLiteral("正在连接 %1:%2 ……").arg(host).arg(m_portBox->value()));
    m_loginHint->setVisible(true);

    m_client->connectToServer(host, static_cast<quint16>(m_portBox->value()));
}

void ClientWindow::onConnected()
{
    m_loginHint->setText(QStringLiteral("连接成功，正在登录……"));
    m_client->login(m_nickEdit->text().trimmed());
}

void ClientWindow::onConnectFailed(const QString &reason)
{
    m_loginButton->setEnabled(true);
    backToLogin(QStringLiteral("连接失败：%1").arg(reason), true);
}

void ClientWindow::onLoginAccepted(const QString &userName, const QString &notice)
{
    enterChatPage(userName);
    if (!notice.isEmpty())
        appendNotice(notice);
}

void ClientWindow::onDisconnected(const QString &reason)
{
    m_privateTarget.clear();
    m_privateBar->setVisible(false);
    m_userList->clear();
    m_loginButton->setEnabled(true);
    m_sendButton->setEnabled(true);
    backToLogin(QStringLiteral("连接已断开：%1").arg(reason), true);
}

void ClientWindow::onUserList(const QStringList &users)
{
    m_userList->clear();
    const QString self = m_client->userName();
    for (const QString &name : users) {
        const bool isSelf = (name == self);
        QListWidgetItem *item = new QListWidgetItem(
            isSelf ? QStringLiteral("%1（我）").arg(name) : name, m_userList);
        item->setData(Qt::UserRole, name);
        item->setIcon(QIcon(avatarPixmap(name, isSelf)));   // 首字圆形头像，和顶部胶囊呼应
    }
    m_onlineLabel->setText(QStringLiteral("在线用户 %1").arg(users.size()));

    // 私聊对象在列表里保持选中，一眼能看出当前在跟谁说话
    if (!m_privateTarget.isEmpty()) {
        for (int i = 0; i < m_userList->count(); ++i) {
            if (m_userList->item(i)->data(Qt::UserRole).toString() == m_privateTarget) {
                m_userList->setCurrentRow(i);
                break;
            }
        }
    }

    // 私聊对象已经离线 → 自动取消，避免消息发给不存在的用户
    if (!m_privateTarget.isEmpty() && !users.contains(m_privateTarget)) {
        appendNotice(QStringLiteral("私聊对象 %1 已离线，已退出私聊").arg(m_privateTarget));
        clearPrivateTarget();
    } else if (!m_privateTarget.isEmpty()) {
        m_privateLabel->setText(QStringLiteral("私聊对象：%1").arg(m_privateTarget));
    }
}

void ClientWindow::onMessage(const QString &sender, const QString &text)
{
    appendChat(sender, text);
}

void ClientWindow::onPrivateMessage(const QString &sender, const QString &text, bool fromSelf)
{
    appendPrivate(sender, text, fromSelf);
}

void ClientWindow::onSystemNotice(const QString &text)
{
    appendNotice(text);
}

void ClientWindow::sendCurrent()
{
    const QString text = m_input->text().trimmed();
    if (text.isEmpty())
        return;
    if (m_client->state() != ChatClient::Online) {
        appendNotice(QStringLiteral("当前未连接服务器，消息未发送"));
        return;
    }

    if (!m_privateTarget.isEmpty())
        m_client->sendPrivateMessage(m_privateTarget, text);
    else
        m_client->sendMessage(text);

    m_input->clear();
    m_input->setFocus();
}

void ClientWindow::leaveChat()
{
    m_client->disconnectFromServer();
    m_privateTarget.clear();
    m_privateBar->setVisible(false);
    m_userList->clear();
    m_loginButton->setEnabled(true);
    backToLogin(QStringLiteral("已退出聊天室"), false);
}

void ClientWindow::onUserDoubleClicked(QListWidgetItem *item)
{
    if (!item)
        return;
    const QString name = item->data(Qt::UserRole).toString();
    if (name.isEmpty() || name == m_client->userName())
        return;   // 不能和自己私聊

    m_privateTarget = name;
    m_privateLabel->setText(QStringLiteral("私聊对象：%1").arg(name));
    m_privateBar->setVisible(true);
    m_userList->setCurrentItem(item);   // 选中那一行，和私聊状态对应起来
    m_input->setFocus();
}

void ClientWindow::clearPrivateTarget()
{
    m_privateTarget.clear();
    m_privateBar->setVisible(false);
    m_userList->clearSelection();
    m_userList->setCurrentRow(-1);
}

void ClientWindow::enterChatPage(const QString &userName)
{
    m_userLabel->setText(QStringLiteral("当前用户：%1").arg(userName));
    m_chatView->clear();
    m_lastGroupDate = QDate();          // 清空分组状态，新会话重新计算时间分隔
    m_lastGroupSender.clear();
    m_lastGroupPrivate = false;
    m_userList->clear();
    m_input->clear();
    m_input->setEnabled(true);
    m_sendButton->setEnabled(true);
    m_loginButton->setEnabled(true);
    m_stack->setCurrentWidget(m_chatPage);
    m_input->setFocus();
}

void ClientWindow::backToLogin(const QString &hint, bool isError)
{
    m_stack->setCurrentWidget(m_loginPage);
    m_loginHint->setObjectName(isError ? QStringLiteral("errorHint") : QStringLiteral("hint"));
    m_loginHint->style()->unpolish(m_loginHint);
    m_loginHint->style()->polish(m_loginHint);
    m_loginHint->setText(hint);
    m_loginHint->setVisible(!hint.isEmpty());
}

void ClientWindow::appendChat(const QString &sender, const QString &text)
{
    appendBubble(sender, text, sender == m_client->userName(), false);
}

void ClientWindow::appendPrivate(const QString &sender, const QString &text, bool fromSelf)
{
    appendBubble(sender, text, fromSelf, true);
}

/**
 * 消息气泡：自己发的靠右、蓝底白字，别人发的靠左、浅灰底，私聊统一换成紫色。
 * 气泡用单行表格实现（QTextDocument 不支持 CSS 圆角，用表格单元格的 cellpadding 撑出内边距）。
 */
void ClientWindow::appendBubble(const QString &name, const QString &text, bool self, bool priv)
{
    const QDateTime now = QDateTime::currentDateTime();

    // 同一个人 60 秒内连续发言视为一组：只打一次昵称和时间，气泡贴得更紧
    const bool newDay = !m_lastGroupDate.isValid() || m_lastGroupDate != now.date();
    const bool newGroup = newDay || name != m_lastGroupSender || priv != m_lastGroupPrivate
                          || m_lastGroupTime.secsTo(now) > 60;

    if (newDay) {
        QString dayLabel;
        if (now.date() == QDate::currentDate())
            dayLabel = QStringLiteral("今天");
        else if (now.date() == QDate::currentDate().addDays(-1))
            dayLabel = QStringLiteral("昨天");
        else
            dayLabel = now.date().toString(QStringLiteral("M月d日"));
        appendTimeDivider(dayLabel);
    }

    const QString background = priv ? (self ? QStringLiteral("#7C3AED") : QStringLiteral("#F3EFFF"))
                                    : (self ? QStringLiteral("#2563EB") : QStringLiteral("#F3F4F6"));
    const QString foreground = self ? QStringLiteral("#FFFFFF") : QStringLiteral("#1F2933");
    const QString nameColor = priv ? QStringLiteral("#7C3AED") : QStringLiteral("#6B7280");
    const QString align = self ? QStringLiteral("right") : QStringLiteral("left");

    QString caption;
    if (priv) {
        const QString target = m_privateTarget.isEmpty() ? name : m_privateTarget;
        caption = self ? QStringLiteral("我 → %1").arg(target) : QStringLiteral("私聊 · %1").arg(name);
    } else {
        caption = self ? QStringLiteral("我") : name;
    }

    // 组内续消息：不重复昵称行，气泡上方留 4px；新组留 12px
    const QString margin = newGroup ? QStringLiteral("12") : QStringLiteral("4");
    QString html;
    if (newGroup) {
        html = QStringLiteral(
                   "<table width=\"100%\" cellspacing=\"0\" cellpadding=\"0\" style=\"margin-top:%1;\">"
                   "<tr><td align=\"%2\">"
                   "<span style=\"color:%3;font-size:12px;\">%4&nbsp;&nbsp;%5</span>"
                   "</td></tr>"
                   "<tr><td align=\"%2\">"
                   "<table cellspacing=\"0\" cellpadding=\"9\"><tr>"
                   "<td bgcolor=\"%6\"><span style=\"color:%7;\">%8</span></td>"
                   "</tr></table>"
                   "</td></tr></table>")
                   .arg(margin, align, nameColor, caption.toHtmlEscaped(), now.time().toString(QStringLiteral("hh:mm")),
                        background, foreground, text.toHtmlEscaped());
    } else {
        html = QStringLiteral(
                   "<table width=\"100%\" cellspacing=\"0\" cellpadding=\"0\" style=\"margin-top:%1;\">"
                   "<tr><td align=\"%2\">"
                   "<table cellspacing=\"0\" cellpadding=\"9\"><tr>"
                   "<td bgcolor=\"%3\"><span style=\"color:%4;\">%5</span></td>"
                   "</tr></table>"
                   "</td></tr></table>")
                   .arg(margin, align, background, foreground, text.toHtmlEscaped());
    }

    QTextCursor cursor(m_chatView->document());
    cursor.movePosition(QTextCursor::End);
    if (!m_chatView->document()->isEmpty())
        cursor.insertBlock();          // 每条消息单独成块，避免连续 insertHtml 粘成一行
    QTextBlockFormat blockFormat;      // 气泡块对齐方向跟随发送方
    blockFormat.setAlignment(self ? Qt::AlignRight : Qt::AlignLeft);
    blockFormat.setBottomMargin(0);
    cursor.setBlockFormat(blockFormat);
    cursor.insertHtml(html);

    m_lastGroupSender = name;
    m_lastGroupTime = now;
    m_lastGroupDate = now.date();
    m_lastGroupPrivate = priv;

    scrollToBottom();
}

/// 日期分隔条：一条居中的浅灰小字，只在跨天时插入一次
void ClientWindow::appendTimeDivider(const QString &text)
{
    QTextCursor cursor(m_chatView->document());
    cursor.movePosition(QTextCursor::End);
    if (!m_chatView->document()->isEmpty())
        cursor.insertBlock();

    QTextCharFormat charFormat;
    charFormat.setForeground(QColor(QStringLiteral("#9CA3AF")));
    charFormat.setFontPointSize(9.0);
    cursor.insertText(text, charFormat);

    QTextBlockFormat blockFormat = cursor.blockFormat();
    blockFormat.setAlignment(Qt::AlignHCenter);
    blockFormat.setTopMargin(14);
    blockFormat.setBottomMargin(2);
    cursor.setBlockFormat(blockFormat);
}

void ClientWindow::appendNotice(const QString &text)
{
    // 系统提示用纯文本块 + 块对齐，居中比 HTML 的 p/table 对齐更稳
    QTextCursor cursor(m_chatView->document());
    cursor.movePosition(QTextCursor::End);
    if (!m_chatView->document()->isEmpty())
        cursor.insertBlock();

    QTextCharFormat charFormat;
    charFormat.setForeground(QColor(QStringLiteral("#9CA3AF")));
    charFormat.setFontPointSize(9.0);
    cursor.insertText(text, charFormat);

    QTextBlockFormat blockFormat = cursor.blockFormat();   // 在文字块上设对齐才生效
    blockFormat.setAlignment(Qt::AlignHCenter);
    blockFormat.setTopMargin(9);
    blockFormat.setBottomMargin(9);
    cursor.setBlockFormat(blockFormat);

    scrollToBottom();
}

void ClientWindow::scrollToBottom()
{
    QScrollBar *bar = m_chatView->verticalScrollBar();
    bar->setValue(bar->maximum());
}

void ClientWindow::closeEvent(QCloseEvent *event)
{
    if (m_client->state() != ChatClient::Idle)
        m_client->disconnectFromServer();
    QWidget::closeEvent(event);
}