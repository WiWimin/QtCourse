#include "deptmanagewidget.h"

#include "appicons.h"
#include "dbhelper.h"
#include "statchip.h"

#include <QFont>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QIcon>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSize>
#include <QSqlError>
#include <QSqlTableModel>
#include <QTableView>
#include <QVBoxLayout>

DeptManageWidget::DeptManageWidget(QWidget *parent)
    : QWidget(parent)
{
    setObjectName("Page");

    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(28, 24, 28, 20);
    layout->setSpacing(16);

    // ================= 工具条：数量胶囊 + 右侧图标按钮组 =================
    QFrame *toolbarCard = new QFrame(this);
    toolbarCard->setObjectName("ToolbarCard");

    QHBoxLayout *toolbar = new QHBoxLayout(toolbarCard);
    toolbar->setContentsMargins(14, 10, 14, 10);
    toolbar->setSpacing(10);

    m_chip = new StatChip(AppIcons::Department, QColor("#F59E0B"), toolbarCard);

    auto makeAction = [&](AppIcons::Glyph glyph, const QColor &iconColor,
                          const QString &tip, const QString &objName) -> QPushButton *
    {
        QPushButton *btn = new QPushButton(toolbarCard);
        btn->setObjectName(objName);
        btn->setIcon(QIcon(AppIcons::pixmap(glyph, 18, iconColor)));
        btn->setIconSize(QSize(18, 18));
        btn->setToolTip(tip);
        btn->setCursor(Qt::PointingHandCursor);
        return btn;
    };

    QPushButton *btnAdd     = makeAction(AppIcons::Add,     Qt::white,        "新增科室", "PrimaryAction");
    QPushButton *btnEdit    = makeAction(AppIcons::Edit,    QColor("#2563EB"), "修改科室名称", "ActionButton");
    QPushButton *btnDelete  = makeAction(AppIcons::Delete,  QColor("#DC2626"), "删除科室", "DangerAction");
    QPushButton *btnRefresh = makeAction(AppIcons::Refresh, QColor("#2563EB"), "刷新列表", "ActionButton");

    toolbar->addWidget(m_chip);
    toolbar->addStretch(1);
    toolbar->addWidget(btnAdd);
    toolbar->addWidget(btnEdit);
    toolbar->addWidget(btnDelete);
    toolbar->addWidget(btnRefresh);
    layout->addWidget(toolbarCard);

    m_model = new QSqlTableModel(this, DBHelper::getInstance()->database());
    m_model->setTable("Department");
    m_model->setEditStrategy(QSqlTableModel::OnManualSubmit);

    m_tableView = new QTableView(this);
    m_tableView->setModel(m_model);
    m_tableView->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_tableView->setSelectionMode(QAbstractItemView::SingleSelection);
    m_tableView->setAlternatingRowColors(true);
    m_tableView->setEditTriggers(QAbstractItemView::NoEditTriggers);  // 统一走按钮编辑
    m_tableView->verticalHeader()->setVisible(false);
    m_tableView->verticalHeader()->setDefaultSectionSize(38);
    m_tableView->horizontalHeader()->setStretchLastSection(true);
    m_tableView->horizontalHeader()->setHighlightSections(false);
    m_tableView->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    layout->addWidget(m_tableView, 1);

    connect(btnAdd, &QPushButton::clicked, this, &DeptManageWidget::onAdd);
    connect(btnEdit, &QPushButton::clicked, this, &DeptManageWidget::onEdit);
    connect(btnDelete, &QPushButton::clicked, this, &DeptManageWidget::onDelete);
    connect(btnRefresh, &QPushButton::clicked, this, &DeptManageWidget::onRefresh);

    reload();
}

void DeptManageWidget::reload()
{
    refreshTable();
}

void DeptManageWidget::refreshTable()
{
    const bool selectOk = m_model->select();
    if (!selectOk)
    {
        QMessageBox::warning(this, "读取失败",
                             "读取科室数据失败：" + m_model->lastError().text());
        return;
    }
    m_model->setHeaderData(0, Qt::Horizontal, "科室编号");
    m_model->setHeaderData(1, Qt::Horizontal, "科室名称");
    m_tableView->setColumnWidth(0, 120);
    m_tableView->setColumnWidth(1, 320);
    updateStatus();
}

void DeptManageWidget::updateStatus()
{
    // 科室数量放进页头胶囊里，页面底部不再保留灰色说明文字
    m_chip->setText(QString("%1 个科室").arg(m_model->rowCount()));
}

QString DeptManageWidget::selectedDepartmentId() const
{
    const QModelIndex index = m_tableView->currentIndex();
    if (!index.isValid())
        return QString();
    return m_model->data(m_model->index(index.row(), 0)).toString();
}

QString DeptManageWidget::selectedDepartmentName() const
{
    const QModelIndex index = m_tableView->currentIndex();
    if (!index.isValid())
        return QString();
    return m_model->data(m_model->index(index.row(), 1)).toString();
}

void DeptManageWidget::onAdd()
{
    bool ok = false;
    const QString name = QInputDialog::getText(
                this, "新增科室", "请输入科室名称：",
                QLineEdit::Normal, QString(), &ok).trimmed();
    if (!ok)
        return;

    const QString id = DBHelper::getInstance()->nextDepartmentId();
    QString message;
    if (!DBHelper::getInstance()->insertDepartment(id, name, &message))
    {
        QMessageBox::warning(this, "新增失败", message);
        return;
    }

    DBHelper::getInstance()->logEvent(QString("新增科室 %1（%2）").arg(name, id));
    refreshTable();
    QMessageBox::information(this, "新增成功",
                             QString("科室“%1”已添加，编号 %2").arg(name, id));
}

void DeptManageWidget::onEdit()
{
    const QString id = selectedDepartmentId();
    if (id.isEmpty())
    {
        QMessageBox::information(this, "提示", "请先在表格中选中一个科室");
        return;
    }

    bool ok = false;
    const QString name = QInputDialog::getText(
                this, "修改科室名称", "科室名称：",
                QLineEdit::Normal, selectedDepartmentName(), &ok).trimmed();
    if (!ok)
        return;

    QString message;
    if (!DBHelper::getInstance()->updateDepartment(id, name, &message))
    {
        QMessageBox::warning(this, "修改失败", message);
        return;
    }

    DBHelper::getInstance()->logEvent(QString("修改科室 %1 名称为 %2").arg(id, name));
    refreshTable();
}

void DeptManageWidget::onDelete()
{
    const QString id = selectedDepartmentId();
    if (id.isEmpty())
    {
        QMessageBox::information(this, "提示", "请先在表格中选中要删除的科室");
        return;
    }

    if (QMessageBox::question(this, "删除确认",
                              QString("确定删除科室【%1】吗？").arg(selectedDepartmentName()),
                              QMessageBox::Yes | QMessageBox::No,
                              QMessageBox::No) != QMessageBox::Yes)
    {
        return;
    }

    QString message;
    if (!DBHelper::getInstance()->deleteDepartment(id, &message))
    {
        QMessageBox::warning(this, "删除失败", message);
        return;
    }

    DBHelper::getInstance()->logEvent(QString("删除科室 %1").arg(id));
    refreshTable();
}

void DeptManageWidget::onRefresh()
{
    refreshTable();
}
