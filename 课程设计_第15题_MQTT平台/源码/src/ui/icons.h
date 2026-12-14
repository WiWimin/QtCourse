#ifndef ICONS_H
#define ICONS_H

#include <QIcon>
#include <QString>

// ---------------------------------------------------------------------------
// 图标入口：统一走资源文件，颜色由「预先生成的三套变体」决定，
// 不在运行时做染色（Qt 5.12 的 QIcon 没有 tint 能力）。
//
//   gray  #5b6270  常态按钮 / 未选中导航
//   blue  #2f6fed  主色强调 / 选中导航
//   white #ffffff  蓝底主按钮上的图标
//   amber #c17a00  warn 级告警
//   red   #c0392b  error 级告警 / 非法报文
//
// 图标来源：Lucide（ISC 协议），线性风格、2px 描边，见 resources/icons/README.md
// ---------------------------------------------------------------------------
namespace Icons {

inline QIcon get(const QString &name, const QString &tint = QStringLiteral("gray"))
{
    return QIcon(QStringLiteral(":/icons/%1/%2.svg").arg(tint, name));
}

inline QIcon gray(const QString &name)  { return get(name, QStringLiteral("gray")); }
inline QIcon blue(const QString &name)  { return get(name, QStringLiteral("blue")); }
inline QIcon white(const QString &name) { return get(name, QStringLiteral("white")); }
inline QIcon amber(const QString &name) { return get(name, QStringLiteral("amber")); }
inline QIcon red(const QString &name)   { return get(name, QStringLiteral("red")); }

// 按事件级别取图标色：warn 用橙、error 用红，其余保持灰
inline QIcon forLevel(const QString &name, const QString &level)
{
    if (level == QStringLiteral("error"))
        return red(name);
    if (level == QStringLiteral("warn"))
        return amber(name);
    return gray(name);
}

} // namespace Icons

#endif // ICONS_H
