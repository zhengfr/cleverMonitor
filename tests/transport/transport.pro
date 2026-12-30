QT += core gui testlib
CONFIG += console c++11 testcase
CONFIG -= app_bundle
TEMPLATE = app
TARGET = tst_sendqueue
INCLUDEPATH += ../../src/core ../../src/transport
SOURCES += \
    tst_sendqueue.cpp \
    ../../src/core/Protocol.cpp \
    ../../src/transport/SendQueue.cpp
HEADERS += \
    ../../src/core/Protocol.h \
    ../../src/transport/ITransport.h \
    ../../src/transport/SendQueue.h
