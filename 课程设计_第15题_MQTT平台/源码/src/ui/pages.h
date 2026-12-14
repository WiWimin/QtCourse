#ifndef PAGES_H
#define PAGES_H

#include "data/databasemanager.h"

#include <QStringList>
#include <QWidget>

class QLabel;
class QListWidget;
class QTableView;
class QPlainTextEdit;
class QLineEdit;
class QComboBox;
class QPushButton;
class MessageTableModel;
class MessageFilterProxy;
class DeviceTableModel;
class DeviceFilterProxy;
class EventTableModel;
class CommandTableModel;
class CommandManager;
class QSortFilterProxyModel;

// ---------------------------------------------------------------------------
// 五个功能页面：P3 已全部接上真实数据
// ---------------------------------------------------------------------------

class OverviewPage : public QWidget
{
    Q_OBJECT
public:
    explicit OverviewPage(QWidget *parent = nullptr);

public slots:
    void setStats(int devices, int online, int todayMessages, int pendingEvents);
    void addRecentEvent(const QString &text);      // 插入到顶部，最多保留 10 条

private:
    QLabel *m_vDevices = nullptr;
    QLabel *m_vOnline  = nullptr;
    QLabel *m_vToday   = nullptr;
    QLabel *m_vPending = nullptr;
    QListWidget *m_recentList = nullptr;
};

class DevicesPage : public QWidget
{
    Q_OBJECT
public:
    explicit DevicesPage(QWidget *parent = nullptr);

    DeviceTableModel *model() const { return m_model; }
    void setDevices(const QVector<DeviceInfo> &devices);

private slots:
    void onFilterChanged();
    void onSelectionChanged();

private:
    DeviceTableModel  *m_model = nullptr;
    DeviceFilterProxy *m_proxy = nullptr;
    QTableView        *m_table = nullptr;
    QLineEdit         *m_keyword = nullptr;
    QComboBox         *m_statusBox = nullptr;
    QPlainTextEdit    *m_detail = nullptr;
};

class MessagesPage : public QWidget
{
    Q_OBJECT
public:
    explicit MessagesPage(QWidget *parent = nullptr);

    MessageTableModel *model() const { return m_model; }

private slots:
    void onFilterChanged();
    void onSelectionChanged();

private:
    MessageTableModel  *m_model = nullptr;
    QTableView         *m_table = nullptr;
    QPlainTextEdit     *m_detail = nullptr;
    QLineEdit          *m_keyword = nullptr;
    QComboBox          *m_typeBox = nullptr;
    MessageFilterProxy *m_proxy = nullptr;
};

class CommandsPage : public QWidget
{
    Q_OBJECT
public:
    explicit CommandsPage(CommandManager *manager, QWidget *parent = nullptr);

    void setDevices(const QStringList &deviceIds);
    CommandTableModel *model() const { return m_model; }

    // 与「下发」按钮完全同一条路径，供演示录制与自动化测试直接调用
    void sendCommand(const QString &deviceId, const QString &command,
                     const QString &paramsJson);

private slots:
    void onSendClicked();
    void onRetryClicked();

private:
    CommandManager    *m_manager = nullptr;
    CommandTableModel *m_model = nullptr;
    QTableView        *m_table = nullptr;
    QComboBox         *m_deviceBox = nullptr;
    QComboBox         *m_commandBox = nullptr;
    QLineEdit         *m_paramEdit = nullptr;
    QLabel            *m_tip = nullptr;
};

class EventsPage : public QWidget
{
    Q_OBJECT
public:
    explicit EventsPage(QWidget *parent = nullptr);

    void setEvents(const QVector<EventInfo> &events);
    EventTableModel *model() const { return m_model; }

signals:
    void ackRequested(qint64 eventId);

private slots:
    void onAckClicked();
    void onFilterChanged();

private:
    EventTableModel *m_model = nullptr;
    QTableView      *m_table = nullptr;
    QComboBox       *m_levelBox = nullptr;
    QSortFilterProxyModel *m_proxy = nullptr;
};

#endif // PAGES_H
