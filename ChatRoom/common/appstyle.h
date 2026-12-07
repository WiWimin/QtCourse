#ifndef APPSTYLE_H
#define APPSTYLE_H

#include <QFont>
#include <QString>

/**
 * @brief 服务器端与客户端共用的界面样式（QSS）
 *
 * 统一风格：浅灰底 + 白色卡片 + 1px 淡边框 + 单一蓝色主色 + 充足留白。
 * 放在 common 目录里，两个子项目通过 INCLUDEPATH 共同引用，保证两端观感一致。
 */
namespace AppStyle {

inline QString sheet()
{
    return QStringLiteral(R"QSS(
QWidget {
    background: transparent;
    color: #1F2933;
    font-family: "Microsoft YaHei UI", "Microsoft YaHei", "PingFang SC", sans-serif;
    font-size: 14px;
}
QWidget#root        { background: #F4F5F7; }
QWidget#card        { background: #FFFFFF; border: 1px solid #E5E7EB; border-radius: 12px; }

QLabel              { background: transparent; }
QLabel#pageTitle    { font-size: 22px; font-weight: 600; color: #111827; }
QLabel#banner       { font-size: 19px; font-weight: 600; color: #111827; }
QLabel#subtitle     { font-size: 13px; color: #6B7280; }
QLabel#hint         { font-size: 12px; color: #6B7280; }
QLabel#errorHint    { font-size: 12px; color: #DC2626; }
QLabel#onlineHint   { font-size: 12px; color: #2563EB; }
QLabel#statusIdle   { font-size: 13px; color: #6B7280; }
QLabel#statusOn     { font-size: 13px; color: #15803D; font-weight: 600; }

/* 胶囊标签：当前用户、在线人数、监听状态 */
QLabel#pill {
    background: #EFF4FF;
    border: 1px solid #DBE7FE;
    border-radius: 12px;
    padding: 4px 12px;
    color: #2563EB;
    font-size: 12px;
}
QLabel#pillOn {
    background: #ECFDF3;
    border: 1px solid #C7EBD5;
    border-radius: 12px;
    padding: 5px 14px;
    color: #15803D;
    font-size: 13px;
    font-weight: 600;
}
QLabel#pillOff {
    background: #F3F4F6;
    border: 1px solid #E5E7EB;
    border-radius: 12px;
    padding: 5px 14px;
    color: #6B7280;
    font-size: 13px;
}

QLineEdit, QSpinBox, QComboBox {
    background: #FFFFFF;
    border: 1px solid #E5E7EB;
    border-radius: 8px;
    padding: 6px 10px;
    min-height: 22px;
    selection-background-color: #DBEAFE;
    selection-color: #1E3A8A;
}
QLineEdit:focus, QSpinBox:focus, QComboBox:focus { border: 1px solid #2563EB; }
QLineEdit:disabled, QSpinBox:disabled { background: #F9FAFB; color: #9CA3AF; }

QPushButton {
    background: #FFFFFF;
    border: 1px solid #E5E7EB;
    border-radius: 8px;
    padding: 7px 16px;
    color: #374151;
    min-height: 22px;
}
QPushButton:hover   { background: #F3F4F6; }
QPushButton:pressed { background: #E5E7EB; }
QPushButton:disabled { color: #9CA3AF; }

QPushButton#primary {
    background: #2563EB;
    border: 1px solid #2563EB;
    color: #FFFFFF;
    font-weight: 600;
}
QPushButton#primary:hover   { background: #1D4ED8; border-color: #1D4ED8; }
QPushButton#primary:pressed { background: #1E40AF; border-color: #1E40AF; }
QPushButton#primary:disabled { background: #BFD2F8; border-color: #BFD2F8; color: #FFFFFF; }

QPushButton#danger {
    background: #FFFFFF;
    border: 1px solid #F3C6C6;
    color: #B91C1C;
}
QPushButton#danger:hover   { background: #FEF2F2; }

QTextEdit#chatView {
    background: #FFFFFF;
    border: none;
    border-radius: 10px;
    padding: 10px 12px;
    font-size: 14px;
}
QPlainTextEdit#logView {
    background: #FFFFFF;
    border: none;
    border-radius: 10px;
    padding: 8px 10px;
    font-family: Consolas, "Courier New", monospace;
    font-size: 12px;
    color: #374151;
}

QListWidget {
    background: #FFFFFF;
    border: none;
    border-radius: 10px;
    padding: 4px;
    outline: none;
}
QListWidget::item          { padding: 7px 8px; border-radius: 6px; color: #374151; }
QListWidget::item:hover    { background: #F3F4F6; }
QListWidget::item:selected { background: #DBEAFE; color: #1E3A8A; }

/* 聊天页输入区：白色卡片把输入框和按钮包成一条，边界更清楚 */
QWidget#composer { background: #FFFFFF; border: 1px solid #E5E7EB; border-radius: 12px; }
QLineEdit#composerInput {
    background: transparent;
    border: none;
    padding: 0 4px;
    min-height: 24px;
}
QLineEdit#composerInput:focus { border: none; }

QScrollBar:vertical {
    background: transparent;
    width: 10px;
    margin: 2px;
}
QScrollBar::handle:vertical {
    background: #CBD5E1;
    border-radius: 4px;
    min-height: 28px;
}
QScrollBar::handle:vertical:hover { background: #94A3B8; }
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: transparent; }

QSplitter::handle { background: transparent; }
)QSS");
}

/// 统一的应用字体（Windows 下优先微软雅黑 UI）
inline QFont appFont()
{
    QFont font(QStringLiteral("Microsoft YaHei UI"));
    font.setPointSize(10);
    return font;
}

} // namespace AppStyle

#endif // APPSTYLE_H