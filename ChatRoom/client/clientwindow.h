#ifndef CLIENTWINDOW_H
#define CLIENTWINDOW_H

#include <QDateTime>
#include <QStringList>
#include <QWidget>

class ChatClient;
class QLabel;
class QLineEdit;
class QListWidget;
class QListWidgetItem;
class QPushButton;
class QSpinBox;
class QStackedWidget;
class QTextEdit;

/**
 * @brief 客户端主界面：登录页 + 聊天页（用 QStackedWidget 切换）
 */
class ClientWindow : public QWidget
{
    Q_OBJECT

public:
    /// 三个参数都非空时，窗口创建后自动登录（录制演示视频 / 批量测试用）
    explicit ClientWindow(const QString &autoHost = QString(), quint16 autoPort = 0,
                          const QString &autoNick = QString(), QWidget *parent = nullptr);
    ~ClientWindow() override;

protected:
    void closeEvent(QCloseEvent *event) override;

private slots:
    void doLogin();
    void onConnected();
    void onConnectFailed(const QString &reason);
    void onLoginAccepted(const QString &userName, const QString &notice);
    void onDisconnected(const QString &reason);
    void onUserList(const QStringList &users);
    void onMessage(const QString &sender, const QString &text);
    void onPrivateMessage(const QString &sender, const QString &text, bool fromSelf);
    void onSystemNotice(const QString &text);
    void sendCurrent();
    void leaveChat();
    void onUserDoubleClicked(QListWidgetItem *item);
    void clearPrivateTarget();

private:
    void buildLoginPage();
    void buildChatPage();
    void enterChatPage(const QString &userName);
    void backToLogin(const QString &hint, bool isError);
    void appendChat(const QString &sender, const QString &text);
    void appendPrivate(const QString &sender, const QString &text, bool fromSelf);
    void appendNotice(const QString &text);
    /// 把一条消息画成气泡：自己发的靠右，别人发的靠左，私聊用紫色区分
    void appendBubble(const QString &name, const QString &text, bool self, bool priv);
    /// 日期/时间分隔条（同一分钟内的消息不再逐条显示时间）
    void appendTimeDivider(const QString &text);
    void scrollToBottom();

    ChatClient *m_client;

    QStackedWidget *m_stack;

    // 登录页
    QWidget *m_loginPage;
    QLineEdit *m_hostEdit;
    QSpinBox *m_portBox;
    QLineEdit *m_nickEdit;
    QPushButton *m_loginButton;
    QLabel *m_loginHint;

    // 聊天页
    QWidget *m_chatPage;
    QLabel *m_userLabel;
    QTextEdit *m_chatView;
    QListWidget *m_userList;
    QLabel *m_onlineLabel;
    QLineEdit *m_input;
    QPushButton *m_sendButton;
    QPushButton *m_quitButton;
    QWidget *m_privateBar;
    QLabel *m_privateLabel;

    QString m_privateTarget;

    // 消息分组用的状态：同一个人 60 秒内连续发的消息合成一组，只显示一次昵称与时间
    QString m_lastGroupSender;
    QDateTime m_lastGroupTime;
    QDate m_lastGroupDate;
    bool m_lastGroupPrivate = false;
};

#endif // CLIENTWINDOW_H