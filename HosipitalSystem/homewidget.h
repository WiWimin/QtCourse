#ifndef HOMEWIDGET_H
#define HOMEWIDGET_H

#include "appicons.h"

#include <QColor>
#include <QFrame>
#include <QWidget>

class QLabel;
class QEvent;
class QMouseEvent;

/*
 * HomeCard —— 工作台上的一个模块入口卡片
 * ------------------------------------------------------------------
 * 组成：彩色圆形图标 + 模块名 + 数量统计 + 右侧尖角。
 * 整张卡片可点击（mouseReleaseEvent 里发 clicked 信号），
 * 悬停时边框变成该模块的主题色，用来提示“这里可以进去”。
 */
class HomeCard : public QFrame
{
    Q_OBJECT
public:
    HomeCard(const QString &title, const QString &unit,
             AppIcons::Glyph glyph, const QColor &accent,
             QWidget *parent = nullptr);

    void setCount(int count);

signals:
    void clicked();

protected:
    void mouseReleaseEvent(QMouseEvent *event) override;
    void enterEvent(QEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    void applyStyle(bool hovered);

    QString m_unit;
    QColor  m_accent;
    QLabel *m_lblCount;
    QLabel *m_lblChevron;
    QPixmap m_chevronNormal;
    QPixmap m_chevronHover;
};

/*
 * 功能选择主页（View 层）
 * 三个入口：科室管理 / 医生管理 / 患者管理
 */
class HomeWidget : public QWidget
{
    Q_OBJECT
public:
    explicit HomeWidget(QWidget *parent = nullptr);

    // 每次回到主页时刷新三个卡片上的数量
    void refreshSummary();
    // 登录后由主窗口传入姓名，显示“你好，××”
    void setUserName(const QString &fullName);

signals:
    void openDepartmentManage();
    void openDoctorManage();
    void openPatientManage();

private:
    HomeCard *m_cardDept;
    HomeCard *m_cardDoctor;
    HomeCard *m_cardPatient;
    QLabel   *m_lblWelcome;      // 左上角的问候语
};

#endif // HOMEWIDGET_H
