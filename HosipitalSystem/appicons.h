#ifndef APPICONS_H
#define APPICONS_H

#include <QColor>
#include <QFont>
#include <QFontMetrics>
#include <QGuiApplication>
#include <QIcon>
#include <QPainter>
#include <QPainterPath>
#include <QPolygonF>
#include <QPixmap>
#include <QScreen>

/*
 * AppIcons —— 纯代码绘制的矢量图标
 * ------------------------------------------------------------------
 * 系统里没有人提供图标文件，也不想额外引入 png/ico 资源，
 * 所以这里用 QPainter 在 24×24 的坐标纸上画线条图标，
 * 再按需要的像素尺寸缩放输出 QPixmap / QIcon。
 *
 * 好处：
 *   1. 任意尺寸都清晰（矢量缩放，不模糊）；
 *   2. 颜色可以跟随主题（同一图标能画成蓝/灰/白/红）；
 *   3. 不依赖 Qt 内置图标主题，Windows 上也有统一外观。
 */
namespace AppIcons {

// 图标清单
enum Glyph {
    Cross,          // 医疗十字（系统 Logo）
    Home,           // 房子
    Patient,        // 患者（单人剪影）
    Doctor,         // 医生（人 + 十字符号）
    Department,     // 科室（楼房）
    Search,         // 放大镜
    Add,            // 加号
    Edit,           // 铅笔
    Delete,         // 垃圾桶
    Refresh,        // 环形箭头
    Back,           // 左箭头
    ArrowRight,     // 右箭头
    Logout,         // 退出（门 + 箭头）
    User,           // 用户
    Lock,           // 锁
    Save,           // 对勾
    Close,          // 叉
    ChevronRight    // 右尖角
};

/* 在 24×24 的逻辑坐标里绘制一个图标（调用方负责缩放与配色） */
inline void drawGlyph(QPainter &p, Glyph glyph)
{
    const QColor color = p.pen().color();

    QPen pen(color);
    pen.setWidthF(1.9);
    pen.setCapStyle(Qt::RoundCap);
    pen.setJoinStyle(Qt::RoundJoin);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);

    switch (glyph)
    {
    case Cross:
    {
        // 两个圆角矩形直接叠成十字（分别填充，重叠处自然合并）
        p.setPen(Qt::NoPen);
        p.setBrush(color);
        p.drawRoundedRect(QRectF(9.4, 3.2, 5.2, 17.6), 1.0, 1.0);
        p.drawRoundedRect(QRectF(3.2, 9.4, 17.6, 5.2), 1.0, 1.0);
        break;
    }
    case Home:
    {
        QPainterPath roof;
        roof.moveTo(3.6, 11.2);
        roof.lineTo(12.0, 4.2);
        roof.lineTo(20.4, 11.2);
        p.drawPath(roof);

        QPainterPath body;
        body.moveTo(6.2, 9.4);
        body.lineTo(6.2, 20.2);
        body.lineTo(17.8, 20.2);
        body.lineTo(17.8, 9.4);
        p.drawPath(body);
        break;
    }
    case Patient:
    case User:
    {
        p.drawEllipse(QRectF(8.3, 3.8, 7.4, 7.4));
        QPainterPath body;
        body.moveTo(4.6, 20.4);
        body.cubicTo(4.6, 15.6, 7.9, 13.4, 12.0, 13.4);
        body.cubicTo(16.1, 13.4, 19.4, 15.6, 19.4, 20.4);
        p.drawPath(body);
        break;
    }
    case Doctor:
    {
        // 人物略靠左，右下角加一个实心医疗十字做区分
        p.drawEllipse(QRectF(6.9, 3.6, 6.6, 6.6));
        QPainterPath body;
        body.moveTo(3.7, 20.4);
        body.cubicTo(3.7, 16.0, 6.8, 13.9, 10.3, 13.9);
        body.cubicTo(11.9, 13.9, 13.3, 14.4, 14.4, 15.2);
        p.drawPath(body);

        QPainterPath badge;
        badge.addRoundedRect(QRectF(16.6, 15.2, 2.4, 6.5), 1.0, 1.0);
        badge.addRoundedRect(QRectF(14.6, 17.3, 6.4, 2.4), 1.0, 1.0);
        p.setPen(Qt::NoPen);
        p.setBrush(color);
        p.drawPath(badge.simplified());
        break;
    }
    case Department:
    {
        p.drawRoundedRect(QRectF(4.6, 4.2, 14.8, 16.2), 2.0, 2.0);

        // 窗户与门：小块实心矩形
        p.setPen(Qt::NoPen);
        p.setBrush(color);
        p.drawRect(QRectF(7.8, 7.4, 2.4, 2.4));
        p.drawRect(QRectF(13.4, 7.4, 2.4, 2.4));
        p.drawRect(QRectF(7.8, 11.8, 2.4, 2.4));
        p.drawRect(QRectF(13.4, 11.8, 2.4, 2.4));
        p.drawRoundedRect(QRectF(10.4, 16.2, 3.2, 4.2), 0.8, 0.8);
        break;
    }
    case Search:
        p.drawEllipse(QRectF(5.2, 5.2, 9.6, 9.6));
        p.drawLine(QPointF(15.4, 15.4), QPointF(19.4, 19.4));
        break;
    case Add:
        p.drawLine(QPointF(12.0, 5.2), QPointF(12.0, 18.8));
        p.drawLine(QPointF(5.2, 12.0), QPointF(18.8, 12.0));
        break;
    case Edit:
    {
        QPainterPath pencil;
        pencil.moveTo(4.6, 19.4);
        pencil.lineTo(5.5, 15.1);
        pencil.lineTo(15.6, 5.0);
        pencil.lineTo(19.0, 8.4);
        pencil.lineTo(8.9, 18.5);
        pencil.closeSubpath();
        p.drawPath(pencil);
        break;
    }
    case Delete:
    {
        p.drawLine(QPointF(4.6, 7.4), QPointF(19.4, 7.4));

        QPainterPath handle;
        handle.moveTo(9.4, 7.4);
        handle.lineTo(9.4, 5.4);
        handle.cubicTo(9.4, 4.6, 10.0, 4.0, 10.8, 4.0);
        handle.lineTo(13.2, 4.0);
        handle.cubicTo(14.0, 4.0, 14.6, 4.6, 14.6, 5.4);
        handle.lineTo(14.6, 7.4);
        p.drawPath(handle);

        QPainterPath body;
        body.moveTo(6.6, 7.4);
        body.lineTo(7.5, 19.6);
        body.cubicTo(7.56, 20.2, 8.0, 20.6, 8.6, 20.6);
        body.lineTo(15.4, 20.6);
        body.cubicTo(16.0, 20.6, 16.44, 20.2, 16.5, 19.6);
        body.lineTo(17.4, 7.4);
        p.drawPath(body);

        p.drawLine(QPointF(10.4, 10.4), QPointF(10.4, 17.4));
        p.drawLine(QPointF(13.6, 10.4), QPointF(13.6, 17.4));
        break;
    }
    case Refresh:
    {
        // 3/4 圆弧 + 起始处的箭头，表示“重新读取”
        p.drawArc(QRectF(4.6, 4.6, 14.8, 14.8), 40 * 16, 260 * 16);
        QPolygonF head;
        head << QPointF(17.6, 2.6) << QPointF(20.6, 6.3) << QPointF(16.1, 7.2);
        p.setPen(Qt::NoPen);
        p.setBrush(color);
        p.drawPolygon(head);
        break;
    }
    case Back:
    {
        QPainterPath chevron;
        chevron.moveTo(14.6, 4.8);
        chevron.lineTo(7.2, 12.0);
        chevron.lineTo(14.6, 19.2);
        p.drawPath(chevron);
        break;
    }
    case ChevronRight:
    {
        QPainterPath chevron;
        chevron.moveTo(9.2, 4.8);
        chevron.lineTo(16.4, 12.0);
        chevron.lineTo(9.2, 19.2);
        p.drawPath(chevron);
        break;
    }
    case ArrowRight:
    {
        p.drawLine(QPointF(4.6, 12.0), QPointF(18.8, 12.0));
        QPainterPath head;
        head.moveTo(14.8, 7.8);
        head.lineTo(19.0, 12.0);
        head.lineTo(14.8, 16.2);
        p.drawPath(head);
        break;
    }
    case Logout:
    {
        QPainterPath door;
        door.moveTo(13.6, 3.8);
        door.lineTo(5.4, 3.8);
        door.lineTo(5.4, 20.2);
        door.lineTo(13.6, 20.2);
        p.drawPath(door);

        p.drawLine(QPointF(9.6, 12.0), QPointF(20.2, 12.0));
        QPainterPath head;
        head.moveTo(16.6, 8.4);
        head.lineTo(20.2, 12.0);
        head.lineTo(16.6, 15.6);
        p.drawPath(head);
        break;
    }
    case Lock:
    {
        p.drawRoundedRect(QRectF(4.8, 10.6, 14.4, 9.4), 2.4, 2.4);

        QPainterPath shackle;
        shackle.moveTo(8.4, 10.6);
        shackle.lineTo(8.4, 8.4);
        shackle.cubicTo(8.4, 6.0, 10.0, 4.2, 12.0, 4.2);
        shackle.cubicTo(14.0, 4.2, 15.6, 6.0, 15.6, 8.4);
        shackle.lineTo(15.6, 10.6);
        p.drawPath(shackle);

        p.setPen(Qt::NoPen);
        p.setBrush(color);
        p.drawEllipse(QPointF(12.0, 14.7), 1.1, 1.1);
        break;
    }
    case Save:
    {
        QPainterPath check;
        check.moveTo(4.8, 12.6);
        check.lineTo(9.8, 17.4);
        check.lineTo(19.2, 6.9);
        p.drawPath(check);
        break;
    }
    case Close:
        p.drawLine(QPointF(6.4, 6.4), QPointF(17.6, 17.6));
        p.drawLine(QPointF(17.6, 6.4), QPointF(6.4, 17.6));
        break;
    }
}

/* 屏幕缩放比：高分屏下按 2 倍渲染，图标不会发虚 */
inline qreal screenRatio()
{
    if (QGuiApplication::primaryScreen())
        return QGuiApplication::primaryScreen()->devicePixelRatio();
    return 1.0;
}

/* 画一个指定尺寸、指定颜色的图标位图 */
inline QPixmap pixmap(Glyph glyph, int size, const QColor &color)
{
    const qreal ratio = screenRatio();
    QPixmap pm(qRound(size * ratio), qRound(size * ratio));
    pm.setDevicePixelRatio(ratio);
    pm.fill(Qt::transparent);

    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.scale(size / 24.0, size / 24.0);
    QPen pen(color);
    p.setPen(pen);
    drawGlyph(p, glyph);
    p.end();
    return pm;
}

inline QIcon icon(Glyph glyph, const QColor &color, int size = 18)
{
    return QIcon(pixmap(glyph, size, color));
}

/* 圆形徽标：彩色圆底 + 白色图标，用于卡片/登录页的 Logo */
inline QPixmap badge(Glyph glyph, int size, const QColor &background,
                     const QColor &foreground = QColor(Qt::white))
{
    const qreal ratio = screenRatio();
    QPixmap pm(qRound(size * ratio), qRound(size * ratio));
    pm.setDevicePixelRatio(ratio);
    pm.fill(Qt::transparent);

    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.scale(size / 24.0, size / 24.0);

    p.setPen(Qt::NoPen);
    p.setBrush(background);
    p.drawEllipse(QRectF(0.6, 0.6, 22.8, 22.8));

    // 图标缩到 56% 居中摆放
    p.save();
    const qreal inner = 13.5;
    p.translate((24.0 - inner) / 2.0, (24.0 - inner) / 2.0);
    p.scale(inner / 24.0, inner / 24.0);
    QPen pen(foreground);
    pen.setWidthF(2.2);
    p.setPen(pen);
    drawGlyph(p, glyph);
    p.restore();
    p.end();
    return pm;
}

/* 文字头像：圆底 + 姓名首字，用于顶栏的当前用户 */
inline QPixmap letterAvatar(const QString &name, int size, const QColor &background)
{
    const qreal ratio = screenRatio();
    QPixmap pm(qRound(size * ratio), qRound(size * ratio));
    pm.setDevicePixelRatio(ratio);
    pm.fill(Qt::transparent);

    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.scale(size / 24.0, size / 24.0);

    p.setPen(Qt::NoPen);
    p.setBrush(background);
    p.drawEllipse(QRectF(0.6, 0.6, 22.8, 22.8));

    const QString trimmed = name.trimmed();
    const QString letter = trimmed.isEmpty() ? QString("?") : trimmed.left(1).toUpper();

    QFont font("Microsoft YaHei");
    font.setPixelSize(13);          // 在 24 的逻辑坐标里，13px 刚好居中
    font.setBold(true);
    p.setFont(font);
    p.setPen(QColor(Qt::white));
    p.drawText(QRectF(0, 0, 24, 24), Qt::AlignCenter, letter);
    p.end();
    return pm;
}

} // namespace AppIcons

#endif // APPICONS_H
