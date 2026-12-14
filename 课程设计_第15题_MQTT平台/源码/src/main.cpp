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
    app.setStyleSheet(QString::fromUtf8(Theme::kStyleSheet));

    MainWindow w;

    // 可选启动参数：--page N 直接定位到第 N 个页面（0 起），用于截图与演示
    const QStringList args = app.arguments();
    const int idx = args.indexOf(QStringLiteral("--page"));
    if (idx >= 0 && idx + 1 < args.size())
        w.setStartPage(args.at(idx + 1).toInt());

    w.show();

    // 演示 / 自动化测试：等连接建立后按固定脚本下发命令
    if (args.contains(QStringLiteral("--demo-cmd"))) {
        QTimer::singleShot(2000, &w, [&w]() { w.demoSendCommands(); });
    }

    return app.exec();
}
