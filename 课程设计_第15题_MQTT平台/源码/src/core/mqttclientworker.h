#ifndef MQTTCLIENTWORKER_H
#define MQTTCLIENTWORKER_H

#include "core/messagetypes.h"

#include <QObject>
#include <QString>

class QMqttClient;
class QTimer;

// ---------------------------------------------------------------------------
// 通信层：封装 QMqttClient，运行在独立 QThread 中
//  - 连接 / 断开 / 自动重连（断线后 5 秒重试）
//  - 订阅 iot/#
//  - 发布控制命令
//  - 收到报文后在工作线程内解析，向上抛出 ParsedMessage（跨线程队列连接）
// 界面层只连接信号，不直接触碰 QMqttClient，避免在错误的线程操作对象。
// ---------------------------------------------------------------------------
class MqttClientWorker : public QObject
{
    Q_OBJECT

public:
    explicit MqttClientWorker(QObject *parent = nullptr);
    ~MqttClientWorker() override;

public slots:
    void start(const QString &host, quint16 port, const QString &clientId);
    void stop();
    void publishCommand(const QString &deviceId, int seq,
                        const QString &command, const QJsonObject &params);

signals:
    void stateChanged(int state);                 // 0 未连接 / 1 连接中 / 2 已连接
    void brokerError(const QString &text);
    void parsedMessage(const ParsedMessage &msg);
    void logLine(const QString &text);

private slots:
    void onConnected();
    void onDisconnected();
    void onMessageReceived(const QByteArray &payload, const QString &topic);
    void tryReconnect();

private:
    void ensureClient();          // 必须在线程内调用，见实现注释

    QMqttClient *m_client = nullptr;
    QTimer      *m_reconnectTimer = nullptr;
    QString      m_host;
    quint16      m_port = 1883;
    QString      m_clientId;
    bool         m_stopping = false;
};

#endif // MQTTCLIENTWORKER_H
