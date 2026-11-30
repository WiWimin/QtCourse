#ifndef STATCHIP_H
#define STATCHIP_H

#include "appicons.h"

#include <QColor>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>

/*
 * StatChip —— 页面顶部的数据胶囊
 * ------------------------------------------------------------------
 * 形态：浅色圆角底 + 彩色小图标 + 加粗数字，例如「▣ 共 4 个科室」。
 * 用来代替原来底部那行灰色小字，把“数量”这种关键信息做成可见的徽标。
 */
class StatChip : public QFrame
{
public:
    StatChip(AppIcons::Glyph glyph, const QColor &accent, QWidget *parent = nullptr)
        : QFrame(parent)
        , m_accent(accent)
    {
        setObjectName("StatChip");
        setFixedHeight(30);

        QHBoxLayout *row = new QHBoxLayout(this);
        row->setContentsMargins(11, 0, 14, 0);
        row->setSpacing(7);

        QLabel *iconLabel = new QLabel(this);
        iconLabel->setPixmap(AppIcons::pixmap(glyph, 15, accent));
        iconLabel->setFixedSize(15, 15);

        m_lblText = new QLabel(this);
        QFont font = m_lblText->font();
        font.setBold(true);
        m_lblText->setFont(font);

        row->addWidget(iconLabel);
        row->addWidget(m_lblText);

        // 同一个 accent 生成底色（低透明度）与描边（中透明度），保证整体协调
        const int r = accent.red();
        const int g = accent.green();
        const int b = accent.blue();
        setStyleSheet(QString(
            "QFrame#StatChip {"
            "  background: rgba(%1,%2,%3,18);"
            "  border: 1px solid rgba(%1,%2,%3,65);"
            "  border-radius: 15px;"
            "}"
            "QLabel { color: %4; background: transparent; }")
            .arg(r).arg(g).arg(b)
            .arg(accent.darker(125).name()));
    }

    void setText(const QString &text) { m_lblText->setText(text); }

private:
    QColor  m_accent;
    QLabel *m_lblText;
};

#endif // STATCHIP_H
