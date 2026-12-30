QT += core gui testlib
CONFIG += console c++11 testcase
CONFIG -= app_bundle
TEMPLATE = app
TARGET = tst_protocol
INCLUDEPATH += ../../src/core
SOURCES += tst_protocol.cpp ../../src/core/Protocol.cpp
HEADERS += ../../src/core/Protocol.h
