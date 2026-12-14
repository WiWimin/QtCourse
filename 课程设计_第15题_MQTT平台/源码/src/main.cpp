#include "ui/mainwindow.h"
#include "ui/theme.h"
#include "core/messagetypes.h"

#include <QApplication>
#include <QFont>
#include <QMetaType>
#include <QTimer>

int main(int argc, char *argv[])
{
    // Qt 5.12 下高 DPI 需要在构造 QApplication 之前设置
    QCoreApplication::setAttribute(Qt::AA_EnableHighDpiScaling, true);
    QCoreApplication::setAttribute(Qt::AA_UseHighDpiPixmaps, true);

    // 跨线程信号携带自定义结构，必须先注册元类型
    qRegisterMetaType<ParsedMessage>("ParsedMessage");

    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("IotMqttMonitor"));
    // 窗口 / 任务栏图标：与侧边栏品牌一致的线性塔形图标
    app.setWindowIcon(QIcon(QStringLiteral(":/icons/blue/radio-tower.svg")));
    app.setStyleSheet(QString::fromUtf8(Theme::kStyleSheet));

    MainWindow w;

    // 可选启动参数：--page N 直接定位到第 N 个页面（0 起），用于截图与演示
    const QStringList args = app.arguments();
    const int idx = args.indexOf(QStringLiteral("--page"));
    if (idx >= 0 && idx + 1 < args.size())
        w.setStartPage(args.at(idx + 1).toInt());

    w.show();

    // 可选启动参数：--history N 打开消息页并回放第 N 个时间窗口（0 实时 / 1 一分钟 / 2 十分钟 / 3 今天）
    const int hidx = args.indexOf(QStringLiteral("--history"));
    if (hidx >= 0 && hidx + 1 < args.size())
        QTimer::singleShot(1200, &w, [&w, hidx, args]() { w.showHistoryRange(args.at(hidx + 1).toInt()); });

    // 可选启动参数：--topic iot/esp32-01/telemetry 启动即在 Topic 树上选中该分支并筛选
    const int tidx = args.indexOf(QStringLiteral("--topic"));
    if (tidx >= 0 && tidx + 1 < args.size()) {
        QTimer::singleShot(2500, &w, [&w, tidx, args]() { w.showTopicFilter(args.at(tidx + 1)); });
    }

    // 演示 / 自动化测试：等连接建立后按固定脚本下发命令
    if (args.contains(QStringLiteral("--demo-cmd"))) {
        QTimer::singleShot(2000, &w, [&w]() { w.demoSendCommands(); });
    }

    // 演示：向全部在线设备批量下发
    if (args.contains(QStringLiteral("--demo-broadcast"))) {
        QTimer::singleShot(2200, &w, [&w]() { w.demoBroadcast(); });
    }

    // 演示：对已入库的待确认事件走一遍备注 + 确认 / 关闭
    if (args.contains(QStringLiteral("--demo-events"))) {
        QTimer::singleShot(2500, &w, [&w]() { w.demoHandleEvents(); });
    }

    return app.exec();
}
