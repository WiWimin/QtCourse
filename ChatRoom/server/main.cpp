#include <QApplication>
#include <QStringList>

#include "appstyle.h"
#include "serverwindow.h"

/**
 * 命令行参数（方便录制视频与批量测试，不影响正常双击运行）：
 *   server.exe --port 8899                  启动后直接监听指定端口
 *   server.exe --port 8899 --log server.log  同时把日志写入文件
 */
static QString argumentValue(const QStringList &arguments, const QString &key)
{
    const int index = arguments.indexOf(key);
    if (index >= 0 && index + 1 < arguments.size())
        return arguments.at(index + 1);
    return QString();
}

int main(int argc, char *argv[])
{
    // DPI 感知由 app.rc 里的程序清单声明，这里只需开启 Qt 的高 DPI 缩放
    QApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QApplication::setAttribute(Qt::AA_UseHighDpiPixmaps);

    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("ChatRoomServer"));
    app.setFont(AppStyle::appFont());
    app.setStyleSheet(AppStyle::sheet());

    const QStringList arguments = app.arguments();
    const quint16 autoPort = static_cast<quint16>(argumentValue(arguments, QStringLiteral("--port")).toUInt());
    const QString logFile = argumentValue(arguments, QStringLiteral("--log"));

    ServerWindow window(autoPort, logFile);
    window.show();

    return app.exec();
}