QT += core gui network sql mqtt
greaterThan(QT_MAJOR_VERSION, 4): QT += widgets

TARGET = IotMqttMonitor
TEMPLATE = app
CONFIG += c++11

# 关闭 Qt 5.12 已废弃的 API，逼自己写规范代码
DEFINES += QT_DEPRECATED_WARNINGS

INCLUDEPATH += $$PWD/src \
               $$PWD/src/ui \
               $$PWD/src/core \
               $$PWD/src/data

SOURCES += \
    src/main.cpp \
    src/ui/mainwindow.cpp \
    src/ui/pages.cpp \
    src/ui/messagefilterproxy.cpp \
    src/core/messageparser.cpp \
    src/core/mqttclientworker.cpp \
    src/core/commandmanager.cpp \
    src/data/databasemanager.cpp \
    src/data/messagetablemodel.cpp \
    src/data/devicetablemodel.cpp \
    src/data/eventtablemodel.cpp \
    src/data/commandtablemodel.cpp \
    src/data/topictreemodel.cpp

HEADERS += \
    src/ui/theme.h \
    src/ui/icons.h \
    src/ui/mainwindow.h \
    src/ui/pages.h \
    src/ui/messagefilterproxy.h \
    src/core/messagetypes.h \
    src/core/messageparser.h \
    src/core/mqttclientworker.h \
    src/core/commandmanager.h \
    src/data/databasemanager.h \
    src/data/messagetablemodel.h \
    src/data/devicetablemodel.h \
    src/data/eventtablemodel.h \
    src/data/commandtablemodel.h \
    src/data/topictreemodel.h

# 图标资源：Lucide 线性图标，灰 / 蓝 / 白三套变体（见 resources/icons/README.md）
RESOURCES += mqtt_monitor.qrc
