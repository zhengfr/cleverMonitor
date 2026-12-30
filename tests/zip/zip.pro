QT += core testlib
CONFIG += console c++11 testcase
TEMPLATE = app
TARGET = tst_zip
INCLUDEPATH += ../../src/services ../../third_party/miniz

SOURCES += \
    tst_zip.cpp \
    ../../src/services/ZipArchive.cpp \
    ../../third_party/miniz/miniz.c \
    ../../third_party/miniz/miniz_tdef.c \
    ../../third_party/miniz/miniz_tinfl.c \
    ../../third_party/miniz/miniz_zip.c

HEADERS += ../../src/services/ZipArchive.h
