#include "loginwidget.h"

#include "appicons.h"
#include "dbhelper.h"
#include "registerdialog.h"

#include <QFont>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QLinearGradient>
#include <QPaintEvent>
#include <QPainter>
#include <QPushButton>
#include <QVBoxLayout>

LoginWidget::LoginWidget(QWidget *parent)
    : QWidget(parent)
{
    setObjectName("LoginPage");

    // 外层：上下弹簧 + 居中卡片
    QVBoxLayout *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->addStretch(1);

    QFrame *card = new QFrame(this);
    card->setObjectName("Card");
    card->setFixedWidth(400);

    QVBoxLayout *cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(40, 34, 40, 30);
    cardLayout->setSpacing(0);

    // ---------- Logo + 标题 ----------
    QLabel *logo = new QLabel(card);
    logo->setPixmap(AppIcons::badge(AppIcons::Cross, 64, QColor("#2563EB")));
    logo->setFixedSize(64, 64);
    logo->setStyleSheet("background:transparent;");
    cardLayout->addWidget(logo, 0, Qt::AlignHCenter);
    cardLayout->addSpacing(16);

    QLabel *title = new QLabel("欢迎使用诊疗测试系统", card);
    QFont titleFont = title->font();
    titleFont.setPointSize(19);
    titleFont.setBold(true);
    title->setFont(titleFont);
    title->setAlignment(Qt::AlignCenter);
    title->setStyleSheet("color:#0F172A; background:transparent;");
    cardLayout->addWidget(title);
    cardLayout->addSpacing(26);

    // ---------- 用户名（左侧带人像图标，省略“用户名：”文字标签） ----------
    m_editUser = new QLineEdit(card);
    m_editUser->setObjectName("LoginInput");
    m_editUser->setPlaceholderText("请输入用户名");
    m_editUser->setText("admin");                 // 方便课堂演示
    m_editUser->setClearButtonEnabled(true);
    m_editUser->addAction(AppIcons::icon(AppIcons::User, QColor("#64748B"), 17),
                          QLineEdit::LeadingPosition);
    cardLayout->addWidget(m_editUser);
    cardLayout->addSpacing(12);

    // ---------- 密码（左侧带锁图标） ----------
    m_editPwd = new QLineEdit(card);
    m_editPwd->setObjectName("LoginInput");
    m_editPwd->setPlaceholderText("请输入密码");
    m_editPwd->setText("123456");                 // 方便课堂演示
    m_editPwd->setEchoMode(QLineEdit::Password);
    m_editPwd->addAction(AppIcons::icon(AppIcons::Lock, QColor("#64748B"), 17),
                         QLineEdit::LeadingPosition);
    cardLayout->addWidget(m_editPwd);
    cardLayout->addSpacing(8);

    // ---------- 错误 / 成功提示 ----------
    m_lblError = new QLabel("", card);
    m_lblError->setObjectName("ErrorLabel");
    m_lblError->setAlignment(Qt::AlignCenter);
    m_lblError->setMinimumHeight(20);
    m_lblError->setStyleSheet("background:transparent;");
    cardLayout->addWidget(m_lblError);
    cardLayout->addSpacing(12);

    // ---------- 登录按钮（整行宽） ----------
    m_btnLogin = new QPushButton("登  录", card);
    m_btnLogin->setObjectName("LoginButton");
    m_btnLogin->setCursor(Qt::PointingHandCursor);
    m_btnLogin->setDefault(true);                 // 回车触发
    cardLayout->addWidget(m_btnLogin);
    cardLayout->addSpacing(8);

    // ---------- 注册入口（文字按钮） ----------
    QPushButton *btnReg = new QPushButton("注册新账号", card);
    btnReg->setObjectName("LinkButton");
    btnReg->setCursor(Qt::PointingHandCursor);
    cardLayout->addWidget(btnReg, 0, Qt::AlignHCenter);

    outer->addWidget(card, 0, Qt::AlignHCenter);
    outer->addStretch(1);

    // ---------- 信号槽 ----------
    connect(m_btnLogin, &QPushButton::clicked, this, &LoginWidget::onLoginClicked);
    connect(btnReg, &QPushButton::clicked, this, &LoginWidget::onRegisterClicked);
    // 在密码框按回车 = 点登录
    connect(m_editPwd, &QLineEdit::returnPressed, this, &LoginWidget::onLoginClicked);
}

/*
 * 背景：淡蓝渐变色块
 * 卡片是纯白的，背景稍微带点颜色，界面就不会显得“一片死白”。
 */
void LoginWidget::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event)

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    QLinearGradient gradient(rect().topLeft(), rect().bottomRight());
    gradient.setColorAt(0.0, QColor("#E7F0FF"));
    gradient.setColorAt(0.45, QColor("#F5F9FF"));
    gradient.setColorAt(1.0, QColor("#EAF7FF"));
    painter.fillRect(rect(), gradient);
}

void LoginWidget::resetInput()
{
    m_lblError->clear();
    m_editUser->setFocus();
    m_editUser->selectAll();
}

/*
 * 登录：调用 DBHelper::checkLogin()
 * -------------------------------------------------------------
 * 校验顺序：连接是否可用 → 用户名是否存在 → 密码是否匹配，
 * 因此可以给出比“用户名或密码错误”更精确的提示。
 */
void LoginWidget::onLoginClicked()
{
    m_lblError->clear();

    const QString username = m_editUser->text().trimmed();
    const QString password = m_editPwd->text().trimmed();

    // 1. 界面层的基础校验：空输入不发 SQL
    if (username.isEmpty())
    {
        showError("请输入用户名");
        m_editUser->setFocus();
        return;
    }
    if (password.isEmpty())
    {
        showError("请输入密码");
        m_editPwd->setFocus();
        return;
    }

    // 2. 交给 Model 层校验
    QString userId;
    QString fullName;
    QString message;
    if (!DBHelper::getInstance()->checkLogin(username, password, &userId, &fullName, &message))
    {
        showError(message);
        m_editPwd->selectAll();
        m_editPwd->setFocus();
        return;
    }

    // 3. 记录当前用户 + 写操作日志
    DBHelper::getInstance()->setActiveUser(userId, fullName);
    DBHelper::getInstance()->logEvent(QString("登录系统（用户名：%1）").arg(username));

    emit loginSuccess(userId, fullName);
}

void LoginWidget::onRegisterClicked()
{
    RegisterDialog dlg(this);
    if (dlg.exec() == QDialog::Accepted)
    {
        m_lblError->setText(QString("账号 %1 注册成功，请登录").arg(dlg.username()));
        // 动态样式优先级高于全局 QSS，用来把错误红字变成成功绿字
        m_lblError->setStyleSheet("color:#16A34A; background:transparent;");
        m_editUser->setText(dlg.username());
        m_editPwd->setText(dlg.password());
    }
}

void LoginWidget::showError(const QString& text)
{
    m_lblError->setStyleSheet("background:transparent;");   // 恢复全局 QSS 的红色
    m_lblError->setText(text);
}
