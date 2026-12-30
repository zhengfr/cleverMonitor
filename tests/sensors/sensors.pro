QT += core testlib
CONFIG += console c++17 testcase
CONFIG -= app_bundle
TEMPLATE = app
TARGET = tst_sensors
INCLUDEPATH += ../../src/core ../../src/sensors ../../third_party/presentmon/PresentData
SOURCES += \
    tst_sensors.cpp \
    ../../src/core/HardwareSnapshot.cpp \
    ../../src/sensors/PresentMonFps.cpp \
    ../../src/sensors/SensorParsers.cpp \
    ../../src/sensors/SensorProvider.cpp
HEADERS += \
    ../../src/core/HardwareSnapshot.h \
    ../../src/sensors/NativeSensorBackend.h \
    ../../src/sensors/PresentMonFps.h \
    ../../src/sensors/SensorParsers.h \
    ../../src/sensors/SensorProvider.h
win32 {
    QMAKE_CXXFLAGS_RELEASE += -fno-ipa-cp
    DEFINES += WINVER=0x0601 _WIN32_WINNT=0x0601
    SOURCES += ../../src/sensors/NativeSensorBackendWindows.cpp
    SOURCES += \
        ../../third_party/presentmon/PresentData/Debug.cpp \
        ../../third_party/presentmon/PresentData/GpuTrace.cpp \
        ../../third_party/presentmon/PresentData/MixedRealityTraceConsumer.cpp \
        ../../third_party/presentmon/PresentData/PresentMonTraceConsumer.cpp \
        ../../third_party/presentmon/PresentData/TraceConsumer.cpp \
        ../../third_party/presentmon/PresentData/TraceSession.cpp
    LIBS += -liphlpapi -ltdh -ladvapi32 -lshell32 -lole32 -luser32
} else {
    SOURCES += ../../src/sensors/NativeSensorBackendUnix.cpp
}
