#include "homewidget.h"

#include "dbhelper.h"

#include <QEvent>
#include <QFont>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QVBoxLayout>

// ======================= HomeCard =======================

HomeCard::HomeCard(const QString &title, const QString &unit,
                   AppIcons::Glyph glyph, const QColor &accent, QWidget *parent)
    : QFrame(parent)
    , m_unit(unit)
    , m_accent(accent)
{
    setObjectName("HomeCard");
    setFixedSize(264, 172);
    setCursor(Qt::PointingHandCursor);
    setAttribute(Qt::WA_Hover, true);          // 让 hover 事件稳定触发

    // 箭头图标预先画好两份，悬停时换颜色
    m_chevronNormal = AppIcons::pixmap(AppIcons::ChevronRight, 14, QColor("#C2CFE3"));
    m_chevronHover  = AppIcons::pixmap(AppIcons::ChevronRight, 14, accent);

    QVBoxLayout *v = new QVBoxLayout(this);
    v->setContentsMargins(22, 20, 20, 18);
    v->setSpacing(0);

    // ---- 第一行：彩色图标徽标 + 右侧尖角 ----
    QHBoxLayout *top = new QHBoxLayout();
    top->setSpacing(0);

    QLabel *badge = new QLabel(this);
    badge->setPixmap(AppIcons::badge(glyph, 46, accent));   // 圆底 + 白色图标
    badge->setFixedSize(46, 46);

    m_lblChevron = new QLabel(this);
    m_lblChevron->setPixmap(m_chevronNormal);
    m_lblChevron->setFixedSize(14, 14);

    top->addWidget(badge, 0, Qt::AlignTop);
    top->addStretch(1);
    top->addWidget(m_lblChevron, 0, Qt::AlignTop);
    v->addLayout(top);

    v->addSpacing(18);

    // ---- 模块名称 ----
    QLabel *titleLabel = new QLabel(title, this);
    QFont titleFont = titleLabel->font();
    titleFont.setPointSize(16);
    titleFont.setBold(true);
    titleLabel->setFont(titleFont);
    titleLabel->setStyleSheet("color:#0F172A; background:transparent;");
    v->addWidget(titleLabel);

    v->addSpacing(8);

    // ---- 数量统计：大号数字 + 单位 ----
    QHBoxLayout *bottom = new QHBoxLayout();
    bottom->setSpacing(5);

    m_lblCount = new QLabel("0", this);
    QFont countFont = m_lblCount->font();
    countFont.setPointSize(24);
    countFont.setBold(true);
    m_lblCount->setFont(countFont);
    m_lblCount->setStyleSheet(QString("color:%1; background:transparent;").arg(accent.name()));

    QLabel *unitLabel = new QLabel(m_unit, this);
    unitLabel->setObjectName("UnitLabel");     // 全局 QSS 里颜色是 #64748B
    QFont unitFont = unitLabel->font();
    unitFont.setPointSize(11);
    unitLabel->setFont(unitFont);

    bottom->addWidget(m_lblCount, 0, Qt::AlignBottom);
    bottom->addWidget(unitLabel, 0, Qt::AlignBottom);
    bottom->addStretch(1);
    v->addLayout(bottom);

    applyStyle(false);
}

void HomeCard::setCount(int count)
{
    m_lblCount->setText(QString::number(count));
}

void HomeCard::applyStyle(bool hovered)
{
    // 内联样式只作用于卡片本身（选择器限定 #HomeCard），不影响内部文字
    setStyleSheet(QString(
        "QFrame#HomeCard {"
        "  background: %1;"
        "  border: 1px solid %2;"
        "  border-radius: 16px;"
        "}")
        .arg(hovered ? "#F8FBFF" : "#FFFFFF",
             hovered ? m_accent.name() : "#E6EDF9"));
}

void HomeCard::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton && rect().contains(event->pos()))
        emit clicked();
    QFrame::mouseReleaseEvent(event);
}

void HomeCard::enterEvent(QEvent *event)
{
    applyStyle(true);
    m_lblChevron->setPixmap(m_chevronHover);
    QFrame::enterEvent(event);
}

void HomeCard::leaveEvent(QEvent *event)
{
    applyStyle(false);
    m_lblChevron->setPixmap(m_chevronNormal);
    QFrame::leaveEvent(event);
}

// ======================= HomeWidget =======================

HomeWidget::HomeWidget(QWidget *parent)
    : QWidget(parent)
{
    setObjectName("Page");

    QVBoxLayout *outer = new QVBoxLayout(this);
    outer->setContentsMargins(36, 30, 36, 24);
    outer->setSpacing(0);

    // 左上角问候语（粗体大字，不用灰色说明小字）
    m_lblWelcome = new QLabel("你好", this);
    QFont welcomeFont = m_lblWelcome->font();
    welcomeFont.setPointSize(21);
    welcomeFont.setBold(true);
    m_lblWelcome->setFont(welcomeFont);
    m_lblWelcome->setStyleSheet("color:#0F172A;");
    outer->addWidget(m_lblWelcome);

    outer->addSpacing(26);

    // ---- 三个模块卡片（整体居中显示） ----
    QHBoxLayout *cards = new QHBoxLayout();
    cards->setSpacing(20);

    m_cardDept = new HomeCard("科室管理", "个科室",
                              AppIcons::Department, QColor("#F59E0B"), this);
    m_cardDoctor = new HomeCard("医生管理", "位医生",
                                AppIcons::Doctor, QColor("#0EA5A4"), this);
    m_cardPatient = new HomeCard("患者管理", "位患者",
                                 AppIcons::Patient, QColor("#2563EB"), this);

    // 左右各留一个弹簧，让三张卡片整体居中；上下弹簧让卡片行居中于内容区
    cards->addStretch(1);
    cards->addWidget(m_cardDept);
    cards->addWidget(m_cardDoctor);
    cards->addWidget(m_cardPatient);
    cards->addStretch(1);

    outer->addStretch(1);
    outer->addLayout(cards);
    outer->addStretch(1);

    // 卡片被点击 → 转发成模块信号，由 MainWindow 决定跳转
    connect(m_cardDept,    &HomeCard::clicked, this, &HomeWidget::openDepartmentManage);
    connect(m_cardDoctor,  &HomeCard::clicked, this, &HomeWidget::openDoctorManage);
    connect(m_cardPatient, &HomeCard::clicked, this, &HomeWidget::openPatientManage);

    refreshSummary();
}

void HomeWidget::refreshSummary()
{
    DBHelper *db = DBHelper::getInstance();
    m_cardDept->setCount(db->queryInt("SELECT COUNT(*) FROM Department"));
    m_cardDoctor->setCount(db->queryInt("SELECT COUNT(*) FROM Doctor"));
    m_cardPatient->setCount(db->queryInt("SELECT COUNT(*) FROM Patient"));
}

void HomeWidget::setUserName(const QString &fullName)
{
    m_lblWelcome->setText(QString("你好，%1").arg(fullName));
}
