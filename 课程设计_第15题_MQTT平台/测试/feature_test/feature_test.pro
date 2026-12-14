QT += core gui network sql mqtt

TARGET = feature_test
TEMPLATE = app
CONFIG += console c++11
CONFIG -= app_bundle

SRC = ../../mqtt_monitor/src

INCLUDEPATH += $$SRC

HEADERS += \
    $$SRC/core/messagetypes.h \
    $$SRC/core/messageparser.h \
    $$SRC/data/databasemanager.h \
    $$SRC/data/messagetablemodel.h \
    $$SRC/data/devicetablemodel.h \
    $$SRC/data/eventtablemodel.h \
    $$SRC/data/topictreemodel.h \
    $$SRC/ui/messagefilterproxy.h

SOURCES += main.cpp \
    $$SRC/core/messageparser.cpp \
    $$SRC/data/databasemanager.cpp \
    $$SRC/data/messagetablemodel.cpp \
    $$SRC/data/devicetablemodel.cpp \
    $$SRC/data/eventtablemodel.cpp \
    $$SRC/data/topictreemodel.cpp \
    $$SRC/ui/messagefilterproxy.cpp
