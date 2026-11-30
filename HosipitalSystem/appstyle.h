#ifndef APPSTYLE_H
#define APPSTYLE_H

#include <QString>

/*
 * 全局界面样式（QSS）
 * ------------------------------------------------------------------
 * 在 main.cpp 里通过 a.setStyleSheet(appStyleSheet()) 一次性应用。
 *
 * 视觉规范：
 *   背景   #F1F5FB（冷调浅灰蓝，比纯白更有层次）
 *   卡片   #FFFFFF + #E3EAF5 细边框 + 12~14px 圆角
 *   主色   #2563EB（医疗蓝），辅助青 #0EA5A4、琥珀 #F59E0B
 *   文字   #0F172A（主）/ #334155（次）/ #64748B（单位等辅助信息）
 * 所有控件都是代码创建，样式只在这里统一维护，页面里不写内联 QSS。
 */
inline QString appStyleSheet()
{
    return QString::fromUtf8(R"QSS(
/* ---------- 基础 ---------- */
QWidget {
    font-family: "Microsoft YaHei", "微软雅黑";
    font-size: 13px;
    color: #1E293B;
}
QMainWindow, QDialog {
    background: #F1F5FB;
}
QWidget#Page {
    background: #F1F5FB;
}
/* 登录页：淡蓝渐变背景，和内部白色卡片形成层次 */
QWidget#LoginPage {
    background: qlineargradient(x1:0, y1:0, x2:1, y2:1,
                                stop:0 #E7F0FF, stop:0.45 #F5F9FF, stop:1 #E9F6FF);
}

/* ---------- 顶部标题栏 ---------- */
QToolBar#MainToolBar {
    background: #FFFFFF;
    border: none;
    border-bottom: 1px solid #E3EAF5;
    padding: 9px 14px;
    spacing: 8px;
}
/* 顶栏的图标按钮：32×32 圆形悬停底 */
QToolButton#IconButton {
    background: transparent;
    border: 1px solid transparent;
    border-radius: 8px;
    padding: 0px;
    min-width: 32px;
    max-width: 32px;
    min-height: 32px;
    max-height: 32px;
}
QToolButton#IconButton:hover {
    background: #EFF5FF;
    border-color: #CFE0FF;
}
QToolButton#IconButton:pressed {
    background: #DDEAFF;
}
QLabel#AppName {
    font-size: 15px;
    font-weight: bold;
    color: #0F172A;
}
QLabel#PageTitle {
    font-size: 14px;
    font-weight: bold;
    color: #2563EB;
}
QFrame#VDivider {
    background: #E3EAF5;
    min-width: 1px;
    max-width: 1px;
}
/* 当前用户小胶囊 */
QFrame#UserChip {
    background: #F4F8FF;
    border: 1px solid #E3EAF5;
    border-radius: 16px;
}
QFrame#UserChip QLabel {
    background: transparent;
    color: #334155;
    font-weight: bold;
}

/* ---------- 状态栏 ---------- */
QStatusBar {
    background: #FFFFFF;
    border-top: 1px solid #E3EAF5;
    color: #475569;
    padding-left: 10px;
}
QStatusBar::item { border: none; }
QLabel#DevInfo {
    color: #334155;
}

/* ---------- 卡片容器 ---------- */
QFrame#Card {
    background: #FFFFFF;
    border: 1px solid #E6EDF9;
    border-radius: 14px;
}
/* 管理页顶部的操作条容器 */
QFrame#ToolbarCard {
    background: #FFFFFF;
    border: 1px solid #E3EAF5;
    border-radius: 12px;
}

/* ---------- 管理页的图标按钮（38×38） ---------- */
QPushButton#ActionButton {
    background: #FFFFFF;
    border: 1px solid #DDE6F4;
    border-radius: 9px;
    padding: 0px;
    min-width: 38px;
    max-width: 38px;
    min-height: 38px;
    max-height: 38px;
}
QPushButton#ActionButton:hover {
    background: #F2F7FF;
    border-color: #A9C6FF;
}
QPushButton#ActionButton:pressed {
    background: #E4EEFF;
}
QPushButton#PrimaryAction {
    background: #2563EB;
    border: 1px solid #2563EB;
    border-radius: 9px;
    padding: 0px;
    min-width: 38px;
    max-width: 38px;
    min-height: 38px;
    max-height: 38px;
}
QPushButton#PrimaryAction:hover {
    background: #1D4ED8;
    border-color: #1D4ED8;
}
QPushButton#PrimaryAction:pressed {
    background: #1E40AF;
}
QPushButton#DangerAction {
    background: #FFFFFF;
    border: 1px solid #F6D2D2;
    border-radius: 9px;
    padding: 0px;
    min-width: 38px;
    max-width: 38px;
    min-height: 38px;
    max-height: 38px;
}
QPushButton#DangerAction:hover {
    background: #FEF3F3;
    border-color: #EF9A9A;
}

/* ---------- 普通文字按钮（对话框用） ---------- */
QPushButton {
    background: #FFFFFF;
    border: 1px solid #DDE6F4;
    border-radius: 9px;
    padding: 7px 18px;
    min-height: 24px;
    color: #334155;
}
QPushButton:hover {
    border-color: #2563EB;
    color: #2563EB;
    background: #F7FAFF;
}
QPushButton:pressed {
    background: #E9F1FF;
}
QPushButton:disabled {
    color: #94A3B8;
    border-color: #E6EDF9;
    background: #F8FAFD;
}
QPushButton#PrimaryButton {
    background: #2563EB;
    border: 1px solid #2563EB;
    color: #FFFFFF;
    font-weight: bold;
}
QPushButton#PrimaryButton:hover {
    background: #1D4ED8;
    border-color: #1D4ED8;
    color: #FFFFFF;
}
QPushButton#PrimaryButton:pressed {
    background: #1E40AF;
}
QPushButton#DangerButton {
    color: #DC2626;
    border-color: #F3C6C6;
}
QPushButton#DangerButton:hover {
    background: #FEF3F3;
    border-color: #DC2626;
    color: #DC2626;
}

/* ---------- 登录页 ---------- */
QPushButton#LoginButton {
    background: #2563EB;
    border: 1px solid #2563EB;
    border-radius: 10px;
    color: #FFFFFF;
    font-size: 15px;
    font-weight: bold;
    min-height: 44px;
}
QPushButton#LoginButton:hover {
    background: #1D4ED8;
    border-color: #1D4ED8;
}
QPushButton#LoginButton:pressed {
    background: #1E40AF;
}
QPushButton#LinkButton {
    background: transparent;
    border: none;
    padding: 2px 4px;
    color: #2563EB;
    font-size: 13px;
}
QPushButton#LinkButton:hover {
    color: #1D4ED8;
    background: transparent;
}
QLineEdit#LoginInput {
    background: #F8FAFF;
    border: 1px solid #DDE6F4;
    border-radius: 10px;
    padding-left: 34px;
    padding-right: 12px;
    min-height: 42px;
    font-size: 14px;
}
QLineEdit#LoginInput:focus {
    background: #FFFFFF;
    border: 1px solid #2563EB;
}

/* ---------- 输入控件 ---------- */
QLineEdit, QComboBox, QDateEdit, QDoubleSpinBox, QSpinBox {
    background: #FFFFFF;
    border: 1px solid #DDE6F4;
    border-radius: 8px;
    padding: 4px 10px;
    min-height: 26px;
    selection-background-color: #2563EB;
    selection-color: #FFFFFF;
}
QLineEdit:focus, QComboBox:focus, QDateEdit:focus,
QDoubleSpinBox:focus, QSpinBox:focus {
    border: 1px solid #2563EB;
}
QLineEdit:read-only {
    background: #F4F7FC;
    color: #64748B;
    border-color: #E6EDF9;
}
QLineEdit#SearchInput {
    background: #F8FAFF;
    border: 1px solid #E3EAF5;
    border-radius: 19px;
    padding-left: 36px;
    padding-right: 12px;
    min-height: 38px;
}
QLineEdit#SearchInput:focus {
    background: #FFFFFF;
    border: 1px solid #2563EB;
}
QComboBox::drop-down, QDateEdit::drop-down {
    border: none;
    width: 22px;
}

/* ---------- 表格（Model/View） ---------- */
QTableView {
    background: #FFFFFF;
    alternate-background-color: #FAFCFF;
    border: 1px solid #E3EAF5;
    border-radius: 12px;
    gridline-color: #EAF1FB;
    selection-background-color: #E4EFFF;
    selection-color: #13315C;
}
QTableView::item {
    padding: 6px 10px;
    border-bottom: 1px solid #F2F6FC;
}
QTableView::item:selected {
    border-bottom: 1px solid #D3E3FF;
}
QHeaderView::section {
    background: #EEF4FF;
    color: #1E3A5F;
    font-weight: bold;
    border: none;
    border-bottom: 1px solid #DCE7F7;
    padding: 10px 10px;
}
QHeaderView::section:first {
    border-top-left-radius: 11px;
}
QHeaderView::section:last {
    border-top-right-radius: 11px;
}
QTableCornerButton::section {
    background: #EEF4FF;
    border: none;
}

/* ---------- 滚动条 ---------- */
QScrollBar:vertical {
    background: transparent;
    width: 10px;
    margin: 2px 2px 2px 0px;
}
QScrollBar::handle:vertical {
    background: #CBD8EA;
    border-radius: 4px;
    min-height: 24px;
}
QScrollBar::handle:vertical:hover {
    background: #AEC3DE;
}
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical {
    height: 0px;
}
QScrollBar:horizontal {
    background: transparent;
    height: 10px;
    margin: 0px 2px 2px 2px;
}
QScrollBar::handle:horizontal {
    background: #CBD8EA;
    border-radius: 4px;
    min-width: 24px;
}
QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal {
    width: 0px;
}

/* ---------- 文字 ---------- */
QLabel#HintLabel {
    color: #475569;
}
QLabel#UnitLabel {
    color: #64748B;
}
QLabel#ErrorLabel {
    color: #DC2626;
}
QLabel#SuccessLabel {
    color: #16A34A;
}

/* ---------- 提示气泡 ---------- */
QToolTip {
    background: #0F172A;
    color: #FFFFFF;
    border: none;
    padding: 6px 9px;
}
)QSS");
}

#endif // APPSTYLE_H
