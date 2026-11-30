#include "mainwindow.h"

#include "appicons.h"
#include "dbhelper.h"
#include "doctormanagewidget.h"
#include "deptmanagewidget.h"
#include "homewidget.h"
#include "loginwidget.h"
#include "patientmanagewidget.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QMessageBox>
#include <QSize>
#include <QStackedWidget>
#include <QStatusBar>
#include <QToolBar>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWidget>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setWindowTitle("医院诊疗患者信息管理系统");
    resize(1000, 680);
    setMinimumSize(900, 600);

    buildToolBar();

    // 中央区域：页面栈，所有页面叠放在这里，只显示当前页
    m_stack = new QStackedWidget(this);
    m_stack->setObjectName("PageStack");
    setCentralWidget(m_stack);

    buildPages();

    // ---------- 状态栏：左侧学号姓名（实验要求），右侧当前登录用户 ----------
    QWidget *devBox = new QWidget(this);
    QHBoxLayout *devLayout = new QHBoxLayout(devBox);
    devLayout->setContentsMargins(0, 0, 0, 0);
    devLayout->setSpacing(6);

    QLabel *devIcon = new QLabel(devBox);
    devIcon->setPixmap(AppIcons::pixmap(AppIcons::User, 14, QColor("#64748B")));
    devIcon->setFixedSize(14, 14);

    QLabel *devInfo = new QLabel("学号：2024414290102　　姓名：陈福明", devBox);
    devInfo->setObjectName("DevInfo");

    devLayout->addWidget(devIcon);
    devLayout->addWidget(devInfo);
    devLayout->addStretch(1);
    statusBar()->addWidget(devBox);

    m_lblFooterUser = new QLabel("当前用户：未登录", this);
    m_lblFooterUser->setObjectName("DevInfo");
    statusBar()->addPermanentWidget(m_lblFooterUser);

    // 初始停留在登录页
    showPage(m_loginPage, "登录", false);
}

/*
 * 顶部工具栏：Logo + 系统名 + 返回 + 页面标题 + 用户胶囊 + 退出
 * 全部用代码创建控件（实验要求“采用代码化方法添加控件”）
 */
void MainWindow::buildToolBar()
{
    m_toolBar = addToolBar("导航");
    m_toolBar->setObjectName("MainToolBar");
    m_toolBar->setMovable(false);
    m_toolBar->setFloatable(false);
    m_toolBar->setContextMenuPolicy(Qt::PreventContextMenu);
    m_toolBar->setToolButtonStyle(Qt::ToolButtonIconOnly);
    m_toolBar->setIconSize(QSize(18, 18));

    // 用一个水平布局容器铺满整条工具栏，标题才能真正居中
    QWidget *holder = new QWidget(m_toolBar);
    holder->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);

    QHBoxLayout *h = new QHBoxLayout(holder);
    h->setContentsMargins(4, 0, 4, 0);
    h->setSpacing(10);

    // ---- 左：圆形十字 Logo + 系统名 ----
    QLabel *logo = new QLabel(holder);
    logo->setPixmap(AppIcons::badge(AppIcons::Cross, 28, QColor("#2563EB")));
    logo->setFixedSize(28, 28);

    QLabel *appName = new QLabel("诊疗系统", holder);
    appName->setObjectName("AppName");

    // ---- 返回按钮：只用图标，悬停时出现浅蓝底 ----
    m_btnBack = new QToolButton(holder);
    m_btnBack->setObjectName("IconButton");
    m_btnBack->setIcon(AppIcons::icon(AppIcons::Back, QColor("#2563EB")));
    m_btnBack->setIconSize(QSize(18, 18));
    m_btnBack->setToolTip("返回上一页");
    m_btnBack->setCursor(Qt::PointingHandCursor);

    // ---- 中：当前页面标题 ----
    m_lblTitle = new QLabel("登录", holder);
    m_lblTitle->setObjectName("PageTitle");
    m_lblTitle->setAlignment(Qt::AlignCenter);
    m_lblTitle->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);

    // ---- 右：用户胶囊（圆形文字头像 + 姓名） ----
    m_userChip = new QFrame(holder);
    m_userChip->setObjectName("UserChip");
    QHBoxLayout *chipLayout = new QHBoxLayout(m_userChip);
    chipLayout->setContentsMargins(5, 3, 12, 3);
    chipLayout->setSpacing(8);

    m_lblAvatar = new QLabel(m_userChip);
    m_lblAvatar->setFixedSize(26, 26);
    m_lblAvatar->setStyleSheet("background:transparent;");

    m_lblUser = new QLabel("未登录", m_userChip);

    chipLayout->addWidget(m_lblAvatar);
    chipLayout->addWidget(m_lblUser);
    m_userChip->setVisible(false);          // 登录前不显示

    // ---- 右：退出登录（图标按钮） ----
    m_btnLogout = new QToolButton(holder);
    m_btnLogout->setObjectName("IconButton");
    m_btnLogout->setIcon(AppIcons::icon(AppIcons::Logout, QColor("#DC2626")));
    m_btnLogout->setIconSize(QSize(18, 18));
    m_btnLogout->setToolTip("退出登录");
    m_btnLogout->setCursor(Qt::PointingHandCursor);

    h->addWidget(logo);
    h->addWidget(appName);
    h->addSpacing(8);
    h->addWidget(m_btnBack);
    h->addWidget(m_lblTitle, 1);
    h->addWidget(m_userChip);
    h->addWidget(m_btnLogout);

    m_toolBar->addWidget(holder);

    connect(m_btnBack,   &QToolButton::clicked, this, &MainWindow::onBackClicked);
    connect(m_btnLogout, &QToolButton::clicked, this, &MainWindow::onLogoutClicked);
}

/*
 * 创建所有页面并接入信号
 */
void MainWindow::buildPages()
{
    m_loginPage  = new LoginWidget(this);
    m_homePage   = new HomeWidget(this);
    m_patientPage = new PatientManageWidget(this);
    m_deptPage    = new DeptManageWidget(this);
    m_doctorPage  = new DoctorManageWidget(this);

    m_stack->addWidget(m_loginPage);
    m_stack->addWidget(m_homePage);
    m_stack->addWidget(m_patientPage);
    m_stack->addWidget(m_deptPage);
    m_stack->addWidget(m_doctorPage);

    // 登录成功 → 进入主页，并记录当前用户
    connect(m_loginPage, &LoginWidget::loginSuccess, this, &MainWindow::onLoginSuccess);

    // 主页三个入口
    connect(m_homePage, &HomeWidget::openDepartmentManage, this, &MainWindow::showDepartmentPage);
    connect(m_homePage, &HomeWidget::openDoctorManage,     this, &MainWindow::showDoctorPage);
    connect(m_homePage, &HomeWidget::openPatientManage,    this, &MainWindow::showPatientPage);

    // 子页面里也可以放“返回”按钮，统一回主页
    connect(m_patientPage, &PatientManageWidget::goBackHome, this, &MainWindow::showHome);
    connect(m_deptPage,    &DeptManageWidget::goBackHome,    this, &MainWindow::showHome);
    connect(m_doctorPage,  &DoctorManageWidget::goBackHome,  this, &MainWindow::showHome);
}

void MainWindow::showPage(QWidget *page, const QString& title, bool canGoBack)
{
    m_stack->setCurrentWidget(page);
    m_lblTitle->setText(title);
    m_btnBack->setVisible(canGoBack);
    // 登录页上的退出按钮等于“关闭程序”，其它页面才是“退出登录”
    m_btnLogout->setToolTip(page == m_loginPage ? "关闭程序" : "退出登录");
}

void MainWindow::onLoginSuccess(const QString& userId, const QString& fullName)
{
    Q_UNUSED(userId)

    // 顶栏用户胶囊：圆形文字头像 + 姓名
    m_lblUser->setText(fullName);
    m_lblAvatar->setPixmap(AppIcons::letterAvatar(fullName, 26, QColor("#2563EB")));
    m_userChip->setVisible(true);

    m_lblFooterUser->setText(QString("当前用户：%1").arg(fullName));
    m_homePage->setUserName(fullName);
    showPage(m_homePage, "工作台", false);   // 主页不显示返回箭头（它下面的退出图标已经能退出）
}

void MainWindow::showHome()
{
    if (DBHelper::getInstance()->activeUserId().isEmpty())
    {
        // 未登录时不应该进入主页
        showPage(m_loginPage, "登录", false);
        return;
    }
    m_homePage->refreshSummary();      // 回到主页时刷新三个卡片的数量
    showPage(m_homePage, "工作台", false);
}

void MainWindow::showDepartmentPage()
{
    m_deptPage->reload();
    showPage(m_deptPage, "科室管理", true);
}

void MainWindow::showDoctorPage()
{
    m_doctorPage->reload();
    showPage(m_doctorPage, "医生管理", true);
}

void MainWindow::showPatientPage()
{
    // 每次进入都重新读取数据库，保证界面与数据库一致
    m_patientPage->reloadData();
    showPage(m_patientPage, "患者管理", true);
}

/*
 * 返回：子页面回主页；主页返回等于退出登录；登录页不显示返回按钮
 */
void MainWindow::onBackClicked()
{
    QWidget *current = m_stack->currentWidget();
    if (current == m_loginPage)
        return;
    if (current == m_homePage)
    {
        onLogoutClicked();
        return;
    }
    showHome();
}

void MainWindow::onLogoutClicked()
{
    // 登录页上的“退出”= 关闭程序
    if (m_stack->currentWidget() == m_loginPage)
    {
        close();
        return;
    }

    if (QMessageBox::question(this, "退出登录",
                              "确定要退出当前账号吗？",
                              QMessageBox::Yes | QMessageBox::No,
                              QMessageBox::No) != QMessageBox::Yes)
    {
        return;
    }

    DBHelper::getInstance()->logEvent("退出登录");
    DBHelper::getInstance()->setActiveUser(QString(), QString());

    m_lblUser->setText("未登录");
    m_userChip->setVisible(false);
    m_lblFooterUser->setText("当前用户：未登录");
    m_loginPage->resetInput();
    showPage(m_loginPage, "登录", false);
}
