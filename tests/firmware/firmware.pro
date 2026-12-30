QT += core gui testlib
CONFIG += console c++11 testcase
CONFIG -= app_bundle
TEMPLATE = app
TARGET = tst_firmware
INCLUDEPATH += ../../src/core ../../src/transport ../../src/services
SOURCES += \
    tst_firmware.cpp \
    ../../src/core/Protocol.cpp \
    ../../src/services/FirmwareService.cpp \
    ../../src/services/AutoStart.cpp
HEADERS += \
    ../../src/core/Protocol.h \
    ../../src/transport/ITransport.h \
    ../../src/services/FirmwareService.h \
    ../../src/services/AutoStart.h
