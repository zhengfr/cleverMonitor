QT += core gui testlib
CONFIG += console c++11 testcase
CONFIG -= app_bundle
TEMPLATE = app
TARGET = tst_template
INCLUDEPATH += ../../src/core
SOURCES += \
    tst_template.cpp \
    ../../src/core/Component.cpp \
    ../../src/core/HardwareSnapshot.cpp \
    ../../src/core/ScreenRenderer.cpp \
    ../../src/core/TemplateDocument.cpp
HEADERS += \
    ../../src/core/Component.h \
    ../../src/core/HardwareSnapshot.h \
    ../../src/core/ScreenRenderer.h \
    ../../src/core/TemplateDocument.h
