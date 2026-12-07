#include "serverwindow.h"

#include <QCloseEvent>
#include <QFile>
#include <QHBoxLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollBar>
#include <QSpinBox>
#include <QStyle>
#include <QTextCharFormat>
#include <QTextCursor>
#include <QTextStream>
#include <QVBoxLayout>

#include "appstyle.h"
#include "chatserver.h"

ServerWindow::ServerWindow(quint16 autoPort, const QString &logFile, QWidget *parent)
    : QWidget(parent)
    , m_server(new ChatServer(this))
    , m_portBox(nullptr)
    , m_toggleButton(nullptr)
    , m_statusLabel(nullptr)
    , m_onlineLabel(nullptr)
    , m_logView(nullptr)
    , m_clearButton(nullptr)
    , m_logFile(nullptr)
{
    if (!logFile.isEmpty()) {
        m_logFile = new QFile(logFile, this);
        if (m_logFile->open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate))
            m_logFile->close();
        else
            delete m_logFile, m_logFile = nullptr;
    }

    buildUi();

    connect(m_server, &ChatServer::logLine, this, &ServerWindow::appendLog);
    connect(m_server, &ChatServer::listeningChanged, this, &ServerWindow::onListeningChanged);
    connect(m_server, &ChatServer::onlineCountChanged, this, &ServerWindow::onOnlineCountChanged);

    onListeningChanged(false);

    if (autoPort > 0) {
        m_portBox->setValue(autoPort);
        QString error;
        if (!m_server->listen(autoPort, &error))
            appendLog(QStringLiteral("启动失败：%1").arg(error));
    }
}

ServerWindow::~ServerWindow() = default;

void ServerWindow::buildUi()
{
    setObjectName(QStringLiteral("root"));
    setWindowTitle(QStringLiteral("多用户聊天室 - 服务器"));
    resize(860, 620);
    setMinimumSize(720, 480);

    QVBoxLayout *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(24, 20, 24, 20);
    rootLayout->setSpacing(16);

    // ---------- 标题区 ----------
    QHBoxLayout *titleLayout = new QHBoxLayout;
    titleLayout->setSpacing(12);

    QLabel *title = new QLabel(QStringLiteral("多用户聊天室"), this);
    title->setObjectName(QStringLiteral("pageTitle"));

    m_statusLabel = new QLabel(this);
    m_statusLabel->setObjectName(QStringLiteral("pillOff"));

    titleLayout->addWidget(title);
    titleLayout->addStretch(1);
    titleLayout->addWidget(m_statusLabel);
    rootLayout->addLayout(titleLayout);

    // ---------- 工具卡片 ----------
    QWidget *toolCard = new QWidget(this);
    toolCard->setObjectName(QStringLiteral("card"));
    QHBoxLayout *toolLayout = new QHBoxLayout(toolCard);
    toolLayout->setContentsMargins(18, 14, 18, 14);
    toolLayout->setSpacing(12);

    QLabel *portLabel = new QLabel(QStringLiteral("监听端口"), toolCard);
    portLabel->setObjectName(QStringLiteral("hint"));

    m_portBox = new QSpinBox(toolCard);
    m_portBox->setRange(1024, 65535);
    m_portBox->setValue(8888);
    m_portBox->setFixedWidth(110);
    m_portBox->setButtonSymbols(QAbstractSpinBox::NoButtons);    // 去掉原生上下箭头，保持界面干净

    m_toggleButton = new QPushButton(QStringLiteral("启动服务器"), toolCard);
    m_toggleButton->setObjectName(QStringLiteral("primary"));
    m_toggleButton->setMinimumWidth(120);
    m_toggleButton->setCursor(Qt::PointingHandCursor);
    connect(m_toggleButton, &QPushButton::clicked, this, &ServerWindow::onToggleServer);

    m_onlineLabel = new QLabel(QStringLiteral("在线用户 0"), toolCard);
    m_onlineLabel->setObjectName(QStringLiteral("pill"));

    m_clearButton = new QPushButton(QStringLiteral("清空日志"), toolCard);
    m_clearButton->setCursor(Qt::PointingHandCursor);
    connect(m_clearButton, &QPushButton::clicked, this, &ServerWindow::onClearLog);

    toolLayout->addWidget(portLabel);
    toolLayout->addWidget(m_portBox);
    toolLayout->addWidget(m_toggleButton);
    toolLayout->addSpacing(8);
    toolLayout->addWidget(m_onlineLabel);
    toolLayout->addStretch(1);
    toolLayout->addWidget(m_clearButton);
    rootLayout->addWidget(toolCard);

    // ---------- 日志卡片 ----------
    QWidget *logCard = new QWidget(this);
    logCard->setObjectName(QStringLiteral("card"));
    QVBoxLayout *logLayout = new QVBoxLayout(logCard);
    logLayout->setContentsMargins(14, 12, 14, 14);
    logLayout->setSpacing(10);

    QLabel *logTitle = new QLabel(QStringLiteral("服务器日志"), logCard);
    logTitle->setObjectName(QStringLiteral("hint"));

    m_logView = new QPlainTextEdit(logCard);
    m_logView->setObjectName(QStringLiteral("logView"));
    m_logView->setReadOnly(true);
    m_logView->setMaximumBlockCount(5000);   // 日志过多时自动丢弃最旧的，避免界面越用越卡
    m_logView->setLineWrapMode(QPlainTextEdit::NoWrap);

    logLayout->addWidget(logTitle);
    logLayout->addWidget(m_logView, 1);
    rootLayout->addWidget(logCard, 1);
}

void ServerWindow::onToggleServer()
{
    if (m_server->isListening()) {
        m_server->shutdown();
        return;
    }

    QString error;
    const quint16 port = static_cast<quint16>(m_portBox->value());
    if (!m_server->listen(port, &error))
        appendLog(QStringLiteral("启动失败：%1").arg(error));
}

void ServerWindow::onClearLog()
{
    m_logView->clear();
}

void ServerWindow::appendLog(const QString &text)
{
    // 按日志类型着色：收到 JSON 蓝色、广播绿色、点对点发送灰色、断开橙色、报错红色，
    // 一屏日志扫一眼就能分出“谁在发、发给了谁、连接有没有断”。
    QColor color(QStringLiteral("#374151"));
    if (text.contains(QStringLiteral("broadcast received")))
        color = QColor(QStringLiteral("#15803D"));
    else if (text.contains(QStringLiteral("Sending to")))
        color = QColor(QStringLiteral("#6B7280"));
    else if (text.contains(QStringLiteral("JSON received")))
        color = QColor(QStringLiteral("#1D4ED8"));
    else if (text.contains(QStringLiteral("断开")) || text.contains(QStringLiteral("离开")))
        color = QColor(QStringLiteral("#B45309"));
    else if (text.contains(QStringLiteral("失败")))
        color = QColor(QStringLiteral("#DC2626"));

    QTextCharFormat format;
    format.setForeground(color);

    QTextCursor cursor(m_logView->document());
    cursor.movePosition(QTextCursor::End);
    cursor.insertText(text, format);
    cursor.insertBlock();
    m_logView->verticalScrollBar()->setValue(m_logView->verticalScrollBar()->maximum());

    // --log 参数指定了文件时，日志同时落盘，方便整理实验数据
    if (m_logFile && m_logFile->open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
        QTextStream stream(m_logFile);
        stream.setCodec("UTF-8");
        stream << text << "\n";
        m_logFile->close();
    }
}

void ServerWindow::onListeningChanged(bool listening)
{
    if (listening) {
        m_toggleButton->setText(QStringLiteral("停止服务器"));
        m_toggleButton->setObjectName(QStringLiteral("danger"));
        m_statusLabel->setText(QStringLiteral("● 正在监听 %1").arg(m_portBox->value()));
        m_statusLabel->setObjectName(QStringLiteral("pillOn"));
        m_portBox->setEnabled(false);
    } else {
        m_toggleButton->setText(QStringLiteral("启动服务器"));
        m_toggleButton->setObjectName(QStringLiteral("primary"));
        m_statusLabel->setText(QStringLiteral("● 未启动"));
        m_statusLabel->setObjectName(QStringLiteral("pillOff"));
        m_portBox->setEnabled(true);
    }
    // 动态换 objectName 之后必须重新 polish，样式表才会生效
    m_toggleButton->style()->unpolish(m_toggleButton);
    m_toggleButton->style()->polish(m_toggleButton);
    m_statusLabel->style()->unpolish(m_statusLabel);
    m_statusLabel->style()->polish(m_statusLabel);
}

void ServerWindow::onOnlineCountChanged(int count)
{
    m_onlineLabel->setText(QStringLiteral("在线用户：%1").arg(count));
}

void ServerWindow::closeEvent(QCloseEvent *event)
{
    // 关闭窗口前优雅地停掉服务器，避免残留线程
    if (m_server->isListening())
        m_server->shutdown();
    QWidget::closeEvent(event);
}