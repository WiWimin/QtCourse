#ifndef THEME_H
#define THEME_H

// 全局样式表：浅灰背景 + 白卡片 + 淡边框 + 单一蓝色主色
// 只在这里维护配色，界面代码不出现硬编码颜色
namespace Theme {

const char *kStyleSheet = R"(
* {
    font-family: "Microsoft YaHei UI", "Microsoft YaHei", sans-serif;
    font-size: 13px;
    color: #2b2f36;
}
QWidget#Root {
    background: #f5f6f8;
}

/* ---------- 侧边栏 ---------- */
QWidget#Sidebar {
    background: #ffffff;
    border-right: 1px solid #e6e8ec;
}
QLabel#AppName {
    font-size: 17px;
    font-weight: 600;
    color: #1f2430;
}
QLabel#AppSub {
    font-size: 11px;
    color: #9aa1ad;
}
QListWidget#Nav {
    background: transparent;
    border: none;
    outline: none;
}
QListWidget#Nav::item {
    height: 40px;
    padding-left: 14px;
    margin: 2px 10px;
    border-radius: 6px;
    color: #5b6270;
}
QListWidget#Nav::item:hover {
    background: #f2f4f8;
}
QListWidget#Nav::item:selected {
    background: #eaf1fe;
    color: #2f6fed;
    font-weight: 600;
}

/* ---------- 连接状态 ---------- */
QLabel#BrokerDot {
    color: #c0392b;
    font-size: 14px;
}
QLabel#BrokerState {
    color: #5b6270;
    font-size: 12px;
}
QFrame#Divider {
    background: #e6e8ec;
    max-height: 1px;
}

/* ---------- 页面通用 ---------- */
QWidget#PageRoot {
    background: #f5f6f8;
}
QLabel#PageTitle {
    font-size: 20px;
    font-weight: 600;
    color: #1f2430;
}
QLabel#PageHint {
    font-size: 12px;
    color: #9aa1ad;
}
QFrame#Card {
    background: #ffffff;
    border: 1px solid #e6e8ec;
    border-radius: 8px;
}
QLabel#CardTitle {
    font-size: 14px;
    font-weight: 600;
    color: #1f2430;
}
QLabel#CardBody {
    color: #6b7280;
    line-height: 160%;
}
QLabel#TodoTag {
    color: #2f6fed;
    background: #eaf1fe;
    border-radius: 4px;
    padding: 2px 8px;
    font-size: 11px;
}

/* ---------- 状态栏 ---------- */
QStatusBar {
    background: #ffffff;
    border-top: 1px solid #e6e8ec;
    color: #8b93a1;
    font-size: 12px;
}
QStatusBar::item { border: none; }
)";

} // namespace Theme

#endif // THEME_H
