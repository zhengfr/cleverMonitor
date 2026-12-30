QT += core gui widgets testlib
CONFIG += console c++11 testcase
CONFIG -= app_bundle
TEMPLATE = app
TARGET = tst_runtime
INCLUDEPATH += ../../src/app ../../src/core ../../src/sensors ../../src/transport
SOURCES += \
    tst_runtime.cpp \
    ../../src/app/AppSettings.cpp \
    ../../src/core/Component.cpp \
    ../../src/core/HardwareSnapshot.cpp \
    ../../src/core/Protocol.cpp \
    ../../src/core/ScreenRenderer.cpp \
    ../../src/core/TemplateDocument.cpp \
    ../../src/sensors/DynamicScreenController.cpp \
    ../../src/transport/SendQueue.cpp
HEADERS += \
    ../../src/app/AppSettings.h \
    ../../src/core/Component.h \
    ../../src/core/HardwareSnapshot.h \
    ../../src/core/Protocol.h \
    ../../src/core/ScreenRenderer.h \
    ../../src/core/TemplateDocument.h \
    ../../src/sensors/DynamicScreenController.h \
    ../../src/transport/ITransport.h \
    ../../src/transport/SendQueue.h
