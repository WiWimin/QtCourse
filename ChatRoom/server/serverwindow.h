#ifndef SERVERWINDOW_H
#define SERVERWINDOW_H

#include <QWidget>

class ChatServer;
class QFile;
class QLabel;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;

/**
 * @brief 服务器主界面
 *
 * 界面结构：
 *   标题区（多用户聊天室 · 服务器 + 运行状态）
 *   工具卡片（监听端口 / 启动·停止 / 在线人数 / 清空日志）
 *   日志卡片（服务器日志，等宽字体，实时追加）
 */
class ServerWindow : public QWidget
{
    Q_OBJECT

public:
    /// @param autoPort 非 0 时，窗口显示后自动监听该端口（命令行测试用）
    /// @param logFile  非空时，把日志同时写入该文件（便于录制视频/整理测试数据）
    explicit ServerWindow(quint16 autoPort = 0, const QString &logFile = QString(),
                          QWidget *parent = nullptr);
    ~ServerWindow() override;

protected:
    void closeEvent(QCloseEvent *event) override;

private slots:
    void onToggleServer();
    void onClearLog();
    void appendLog(const QString &text);
    void onListeningChanged(bool listening);
    void onOnlineCountChanged(int count);

private:
    void buildUi();

    ChatServer *m_server;

    QSpinBox *m_portBox;
    QPushButton *m_toggleButton;
    QLabel *m_statusLabel;
    QLabel *m_onlineLabel;
    QPlainTextEdit *m_logView;
    QPushButton *m_clearButton;
    QFile *m_logFile;
};

#endif // SERVERWINDOW_H