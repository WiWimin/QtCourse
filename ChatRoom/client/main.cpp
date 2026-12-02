#include <QApplication>
#include <QStringList>

#include "appstyle.h"
#include "clientwindow.h"

/**
 * 命令行参数（录制演示视频时很方便，可以一次拉起多个客户端）：
 *   client.exe --host 127.0.0.1 --port 8888 --nick wliu
 * 不带参数时就是正常的“填地址 → 填昵称 → 登录”流程。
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
    app.setApplicationName(QStringLiteral("ChatRoomClient"));
    app.setFont(AppStyle::appFont());
    app.setStyleSheet(AppStyle::sheet());

    const QStringList arguments = app.arguments();
    const QString host = argumentValue(arguments, QStringLiteral("--host"));
    const quint16 port = static_cast<quint16>(argumentValue(arguments, QStringLiteral("--port")).toUInt());
    const QString nick = argumentValue(arguments, QStringLiteral("--nick"));

    ClientWindow window(host, port, nick);
    window.show();

    return app.exec();
}