QT += core gui widgets network serialport
CONFIG += c++17
TEMPLATE = app
TARGET = CleverMonitor
VERSION = 2.0.0
DEFINES += QT_DEPRECATED_WARNINGS WINVER=0x0601 _WIN32_WINNT=0x0601
INCLUDEPATH += src third_party/hidapi third_party/hidapi/hidapi third_party/qrcodegen third_party/miniz
INCLUDEPATH += third_party/presentmon/PresentData

SOURCES += \
    src/app/main.cpp \
    src/app/AppSettings.cpp \
    src/core/Component.cpp \
    src/core/HardwareSnapshot.cpp \
    src/core/Protocol.cpp \
    src/core/ScreenRenderer.cpp \
    src/core/TemplateDocument.cpp \
    src/editor/EditorDialog.cpp \
    src/editor/EditorScene.cpp \
    src/sensors/DynamicScreenController.cpp \
    src/sensors/PresentMonFps.cpp \
    src/sensors/SensorParsers.cpp \
    src/sensors/SensorProvider.cpp \
    src/services/AutoStart.cpp \
    src/services/FirmwareService.cpp \
    src/services/QrCodeGenerator.cpp \
    src/services/UpdateChecker.cpp \
    src/services/WebMirrorService.cpp \
    src/services/WeatherFetcher.cpp \
    src/services/ZipArchive.cpp \
    src/transport/SerialTransport.cpp \
    src/transport/HidTransport.cpp \
    src/transport/TcpTransport.cpp \
    src/transport/SendQueue.cpp \
    src/ui/MainWindow.cpp \
    src/ui/MetricCard.cpp \
    src/ui/ScreenPreview.cpp \
    src/ui/TemplateMarketDialog.cpp \
    src/ui/Theme.cpp \
    src/ui/HealthCheckDialog.cpp \
    src/ui/HardwareInfoDialog.cpp \
    src/ui/BenchmarkDialog.cpp \
    src/ui/DriverCheckDialog.cpp \
    src/ui/DiagnosticReportExporter.cpp \
    third_party/qrcodegen/qrcodegen.cpp \
    third_party/miniz/miniz.c \
    third_party/miniz/miniz_tdef.c \
    third_party/miniz/miniz_tinfl.c \
    third_party/miniz/miniz_zip.c

HEADERS += \
    src/app/AppSettings.h \
    src/core/Component.h \
    src/core/HardwareSnapshot.h \
    src/core/Protocol.h \
    src/core/ScreenRenderer.h \
    src/core/TemplateDocument.h \
    src/editor/EditorDialog.h \
    src/editor/EditorScene.h \
    src/sensors/DynamicScreenController.h \
    src/sensors/NativeSensorBackend.h \
    src/sensors/PresentMonFps.h \
    src/sensors/SensorParsers.h \
    src/sensors/SensorProvider.h \
    src/services/AutoStart.h \
    src/services/FirmwareService.h \
    src/services/QrCodeGenerator.h \
    src/services/UpdateChecker.h \
    src/services/WebMirrorService.h \
    src/services/WeatherFetcher.h \
    src/services/ZipArchive.h \
    src/transport/ITransport.h \
    src/transport/SerialTransport.h \
    src/transport/HidTransport.h \
    src/transport/TcpTransport.h \
    src/transport/SendQueue.h \
    src/ui/MainWindow.h \
    src/ui/MetricCard.h \
    src/ui/ScreenPreview.h \
    src/ui/TemplateMarketDialog.h \
    src/ui/Theme.h \
    src/ui/HealthCheckDialog.h \
    src/ui/HardwareInfoDialog.h \
    src/ui/BenchmarkDialog.h \
    src/ui/DriverCheckDialog.h \
    src/ui/DiagnosticReportExporter.h

win32 {
    # MinGW 8.1 在 SensorParsers.cpp 的 IPA-CP 阶段发生编译器内部崩溃。
    QMAKE_CXXFLAGS_RELEASE += -fno-ipa-cp
    SOURCES += third_party/hidapi/windows/hid.c src/sensors/NativeSensorBackendWindows.cpp
    SOURCES += \
        third_party/presentmon/PresentData/Debug.cpp \
        third_party/presentmon/PresentData/GpuTrace.cpp \
        third_party/presentmon/PresentData/MixedRealityTraceConsumer.cpp \
        third_party/presentmon/PresentData/PresentMonTraceConsumer.cpp \
        third_party/presentmon/PresentData/TraceConsumer.cpp \
        third_party/presentmon/PresentData/TraceSession.cpp
    HEADERS += \
        third_party/presentmon/PresentData/Debug.hpp \
        third_party/presentmon/PresentData/GpuTrace.hpp \
        third_party/presentmon/PresentData/MixedRealityTraceConsumer.hpp \
        third_party/presentmon/PresentData/PresentMonTraceConsumer.hpp \
        third_party/presentmon/PresentData/TraceConsumer.hpp \
        third_party/presentmon/PresentData/TraceSession.hpp \
        third_party/presentmon/PresentData/ETW/EtwCompat.h
    LIBS += -lsetupapi -lcfgmgr32 -liphlpapi -ltdh -ladvapi32 -lshell32 -lole32 -luser32
    SENSOR_BRIDGE_CONFIGURATION = release
    CONFIG(debug, debug|release): SENSOR_BRIDGE_CONFIGURATION = debug
    QMAKE_POST_LINK += $$QMAKE_COPY_DIR \"$$shell_path($$PWD/deploy/sensor-bridge)\" \"$$shell_path($$OUT_PWD/$$SENSOR_BRIDGE_CONFIGURATION/sensor-bridge)\"
    RC_ICONS = resources/logo.ico
}
linux {
    SOURCES += third_party/hidapi/linux/hid.c src/sensors/NativeSensorBackendUnix.cpp
    LIBS += -ludev
}
macx {
    SOURCES += third_party/hidapi/mac/hid.c src/sensors/NativeSensorBackendUnix.cpp
    LIBS += -framework IOKit -framework CoreFoundation
}

RESOURCES += resources/resources.qrc
