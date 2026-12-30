QT += core gui widgets network testlib
CONFIG += console c++11 testcase
CONFIG -= app_bundle
TEMPLATE = app
TARGET = tst_web
INCLUDEPATH += ../../src/services ../../third_party/qrcodegen
SOURCES += \
    tst_web.cpp \
    ../../src/services/WebMirrorService.cpp \
    ../../src/services/QrCodeGenerator.cpp \
    ../../third_party/qrcodegen/qrcodegen.cpp
HEADERS += \
    ../../src/services/WebMirrorService.h \
    ../../src/services/QrCodeGenerator.h \
    ../../third_party/qrcodegen/qrcodegen.hpp
win32:DEFINES += WINVER=0x0501 _WIN32_WINNT=0x0501
