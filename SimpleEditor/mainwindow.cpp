#include "mainwindow.h"
#include "ui_mainwindow.h"
#include <QVBoxLayout>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    // 获取centralwidget上的垂直布局
        QVBoxLayout *layout = qobject_cast<QVBoxLayout*>(ui->centralwidget->layout());
        if (layout)
        {
            layout->setContentsMargins(0, 0, 0, 0); // 左、上、右、下全部清零，贴边铺满
            layout->setSpacing(0); // 控件间距也清零（可选）
        }
}

MainWindow::~MainWindow()
{
    delete ui;
}

