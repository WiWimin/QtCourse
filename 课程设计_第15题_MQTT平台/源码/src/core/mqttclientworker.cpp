#include "core/mqttclientworker.h"
#include "core/messageparser.h"

#include <QDateTime>
#include <QJsonDocument>
#include <QMqttClient>
#include <QMqttSubscription>
#include <QMqttTopicName>
#include <QTimer>

namespace {
constexpr int kReconnectMs = 5000;      // 断线重连间隔
constexpr int kKeepAliveSec = 30;       // 心跳周期
}

MqttClientWorker::MqttClientWorker(QObject *parent)
    : QObject(parent)
{
    // 注意：这里不能创建 QMqttClient。构造函数在主线程执行，此时创建出的
    // 内部 QMqttConnection 会归属主线程，之后即使 moveToThread 也会出现
    // "Socket notifiers cannot be enabled from another thread"，表现为永远停在
    // 连接中状态。QMqttClient 必须在线程启动后（start() 内）再创建。
    m_reconnectTimer = new QTimer(this);
    m_reconnectTimer->setSingleShot(true);
    m_reconnectTimer->setInterval(kReconnectMs);

    connect(m_reconnectTimer, &QTimer::timeout, this, &MqttClientWorker::tryReconnect);
}

MqttClientWorker::~MqttClientWorker() = default;

void MqttClientWorker::ensureClient()
{
    if (m_client)
        return;

    m_client = new QMqttClient(this);
    m_client->setKeepAlive(kKeepAliveSec);
    m_client->setCleanSession(true);

    connect(m_client, &QMqttClient::connected,    this, &MqttClientWorker::onConnected);
    connect(m_client, &QMqttClient::disconnected, this, &MqttClientWorker::onDisconnected);

    connect(m_client, &QMqttClient::messageReceived, this,
            [this](const QByteArray &payload, const QMqttTopicName &topic) {
                onMessageReceived(payload, topic.name());
            });

    connect(m_client, &QMqttClient::errorChanged, this,
            [this](QMqttClient::ClientError e) {
                if (e != QMqttClient::NoError)
                    emit brokerError(QStringLiteral("MQTT 错误码 %1").arg(static_cast<int>(e)));
            });

    connect(m_client, &QMqttClient::stateChanged, this,
            [this](QMqttClient::ClientState s) {
                emit stateChanged(static_cast<int>(s));
            });
}

void MqttClientWorker::start(const QString &host, quint16 port, const QString &clientId)
{
    m_host = host;
    m_port = port;
    m_clientId = clientId;
    m_stopping = false;

    ensureClient();                       // 此刻已处于工作线程，创建的 socket 归属正确

    m_client->setHostname(host);
    m_client->setPort(port);
    m_client->setClientId(clientId);

    emit logLine(QStringLiteral("连接 Broker %1:%2 (clientId=%3)").arg(host).arg(port).arg(clientId));
    m_client->connectToHost();
}

void MqttClientWorker::stop()
{
    m_stopping = true;
    m_reconnectTimer->stop();
    if (m_client && m_client->state() != QMqttClient::Disconnected)
        m_client->disconnectFromHost();
}

void MqttClientWorker::onConnected()
{
    emit stateChanged(static_cast<int>(QMqttClient::Connected));
    emit logLine(QStringLiteral("已连接，订阅 iot/#"));

    QMqttSubscription *sub = m_client->subscribe(QStringLiteral("iot/#"), 1);
    if (!sub)
        emit brokerError(QStringLiteral("订阅 iot/# 失败"));
}

void MqttClientWorker::onDisconnected()
{
    emit stateChanged(static_cast<int>(QMqttClient::Disconnected));
    if (m_stopping)
        return;

    emit logLine(QStringLiteral("连接断开，%1 秒后重连").arg(kReconnectMs / 1000));
    m_reconnectTimer->start();
}

void MqttClientWorker::tryReconnect()
{
    if (m_stopping || !m_client)
        return;
    emit logLine(QStringLiteral("尝试重连…"));
    m_client->connectToHost();
}

void MqttClientWorker::onMessageReceived(const QByteArray &payload, const QString &topic)
{
    // 解析在工作线程完成，主线程只接收结果
    const ParsedMessage msg = MessageParser::parse(topic, payload);
    emit parsedMessage(msg);
}

void MqttClientWorker::publishCommand(const QString &deviceId, int seq,
                                      const QString &command, const QJsonObject &params)
{
    if (!m_client || m_client->state() != QMqttClient::Connected) {
        emit brokerError(QStringLiteral("命令未发送：Broker 未连接"));
        return;
    }

    QJsonObject payload;
    payload.insert(QStringLiteral("command"), command);
    payload.insert(QStringLiteral("params"), params);

    QJsonObject root;
    root.insert(QStringLiteral("device_id"), deviceId);
    root.insert(QStringLiteral("msg_type"), QStringLiteral("cmd"));
    root.insert(QStringLiteral("seq"), seq);
    root.insert(QStringLiteral("timestamp"), QDateTime::currentMSecsSinceEpoch());
    root.insert(QStringLiteral("payload"), payload);

    const QByteArray body = QJsonDocument(root).toJson(QJsonDocument::Compact);
    const QString topic = QStringLiteral("iot/%1/cmd").arg(deviceId);
    const qint32 id = m_client->publish(topic, body, 1, false);

    if (id < 0)
        emit brokerError(QStringLiteral("命令发布失败：%1").arg(deviceId));
    else
        emit logLine(QStringLiteral("已发布命令 %1 -> %2 (seq=%3)").arg(command, deviceId).arg(seq));
}
