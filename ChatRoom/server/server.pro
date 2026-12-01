QT       += core gui widgets network

TARGET   = server
TEMPLATE = app
CONFIG  += c++11

# 引入公共目录（协议定义 + 界面样式）
INCLUDEPATH += $$PWD/../common

# Windows 程序清单：声明 DPI 感知，避免高 DPI 缩放把界面裁掉
RC_FILE = app.rc

SOURCES += \
    main.cpp \
    serverwindow.cpp \
    chatserver.cpp \
    clientsession.cpp

HEADERS += \
    serverwindow.h \
    chatserver.h \
    clientsession.h \
    ../common/chatprotocol.h \
    ../common/appstyle.h