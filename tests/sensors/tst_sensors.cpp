#include <QtTest>

#include "PresentMonFps.h"
#include "SensorParsers.h"
#include "SensorProvider.h"

class SensorTest : public QObject
{
    Q_OBJECT
private slots:
    void bridgeJsonMergesAvailableValues();
    void amdBridgeProvidesGpuAndFan();
    void presentMonFpsCalculation();
    void nvidiaCsvHandlesUnitsAndMissingValues();
    void memoryChipCsvProvidesModelAndClock();
    void invalidExternalDataIsRejected();
    void dateAndCounterDeltas();
    void nativeProviderSmoke();
};

void SensorTest::bridgeJsonMergesAvailableValues()
{
    HardwareSnapshot snapshot;
    snapshot.set(QStringLiteral("cpu使用率"), 12);
    const QByteArray json = R"json({
        "cpu":{"name":" AMD Ryzen 9 ","temperature":55.5,"power":88.25,"clock":4200},
        "gpu":{"name":"AMD Radeon","temperature":60,"usage":43,"clock":2100,
               "power":150.5,"usedMemory":4096,"freeMemory":4096,"totalMemory":8192,"fanSpeed":101}
    })json";
    QString error;
    QVERIFY2(SensorParsers::applySensorBridgeJson(json, snapshot, &error), qPrintable(error));
    QCOMPARE(snapshot.text(QStringLiteral("cpu名称")), QStringLiteral("AMD Ryzen 9"));
    QCOMPARE(snapshot.number(QStringLiteral("cpu温度")), 55.5);
    QCOMPARE(snapshot.number(QStringLiteral("cpu功耗")), 88.25);
    QCOMPARE(snapshot.number(QStringLiteral("cpu使用率")), 12.0);
    QCOMPARE(snapshot.number(QStringLiteral("gpu.memory.total")), 8192.0);
    QVERIFY(!snapshot.contains(QStringLiteral("显卡风扇转速")));
}

void SensorTest::amdBridgeProvidesGpuAndFan()
{
    HardwareSnapshot snapshot;
    const QByteArray json = R"json({
        "cpu":{"name":"AMD Ryzen 7 7800X3D","temperature":61.5,"power":80.5,"clock":4450},
        "gpu":{"name":"AMD Radeon RX 7900 XTX","temperature":58,"usage":97,"clock":2500,
               "power":320.5,"usedMemory":12000,"totalMemory":24576,"freeMemory":12576,"fanSpeed":55}
    })json";
    QString error;
    QVERIFY2(SensorParsers::applySensorBridgeJson(json, snapshot, &error), qPrintable(error));
    QCOMPARE(snapshot.text(QStringLiteral("cpu名称")), QStringLiteral("AMD Ryzen 7 7800X3D"));
    QCOMPARE(snapshot.number(QStringLiteral("cpu温度")), 61.5);
    QCOMPARE(snapshot.text(QStringLiteral("显卡名称")), QStringLiteral("AMD Radeon RX 7900 XTX"));
    QCOMPARE(snapshot.number(QStringLiteral("显卡使用率")), 97.0);
    QCOMPARE(snapshot.number(QStringLiteral("显卡风扇转速")), 55.0);
    QCOMPARE(snapshot.number(QStringLiteral("显卡功耗")), 320.5);
    QCOMPARE(snapshot.number(QStringLiteral("gpu.memory.free")), 12576.0);
}

void SensorTest::presentMonFpsCalculation()
{
    // 1 秒窗口、1000 tick/秒：3 帧 = 3 FPS。
    QCOMPARE(PresentMonFps::calculateFps(QList<qint64>() << 1000 << 1500 << 2000, 2000, 1000, 1000), 3.0);
    // 窗口外的帧不计入。
    QCOMPARE(PresentMonFps::calculateFps(QList<qint64>() << 500 << 2000, 2000, 1000, 1000), 1.0);
    // 非法窗口与空数据。
    QCOMPARE(PresentMonFps::calculateFps(QList<qint64>(), 2000, 0, 1000), 0.0);
    QCOMPARE(PresentMonFps::calculateFps(QList<qint64>(), 2000, 1000, 1000), 0.0);
    // 2 秒窗口、2000 tick/秒：4 帧 = 2 FPS。
    QCOMPARE(PresentMonFps::calculateFps(QList<qint64>() << 1000 << 2000 << 3000 << 4000, 4000, 4000, 2000), 2.0);
}

void SensorTest::nvidiaCsvHandlesUnitsAndMissingValues()
{
    HardwareSnapshot snapshot;
    snapshot.set(QStringLiteral("显卡温度"), 50);
    const QByteArray csv = "\"NVIDIA, Test GPU\", N/A, 52 %, 1800 MHz, 120.5 W, 62 %, 12288, 0, 12288\r\n";
    QString error;
    QVERIFY2(SensorParsers::applyNvidiaSmiCsv(csv, snapshot, &error), qPrintable(error));
    QCOMPARE(snapshot.text(QStringLiteral("显卡名称")), QStringLiteral("NVIDIA, Test GPU"));
    QCOMPARE(snapshot.number(QStringLiteral("显卡温度")), 50.0);
    QCOMPARE(snapshot.number(QStringLiteral("显卡使用率")), 52.0);
    QCOMPARE(snapshot.number(QStringLiteral("显卡功耗")), 120.5);
    QCOMPARE(snapshot.number(QStringLiteral("显卡风扇转速")), 62.0);
    QCOMPARE(snapshot.number(QStringLiteral("gpu.memory.used")), 12288.0);
}

void SensorTest::memoryChipCsvProvidesModelAndClock()
{
    const QString csv = QStringLiteral(
        "Node,Capacity,ConfiguredClockSpeed,Manufacturer,PartNumber,SMBIOSMemoryType,Speed\r\n"
        "PC,17179869184,3200,Kingston,KF432C16BB/16-SP    ,26,3200\r\n"
        "PC,17179869184,3200,Kingston,KF432C16BB/16-SP    ,26,3200\r\n");
    QByteArray encoded;
    encoded.append(static_cast<char>(0xFF));
    encoded.append(static_cast<char>(0xFE));
    for (int i = 0; i < csv.size(); ++i) {
        const ushort value = csv.at(i).unicode();
        encoded.append(static_cast<char>(value & 0xFF));
        encoded.append(static_cast<char>(value >> 8));
    }

    HardwareSnapshot snapshot;
    QString error;
    QVERIFY2(SensorParsers::applyMemoryChipCsv(encoded, snapshot, &error), qPrintable(error));
    QCOMPARE(snapshot.text(QStringLiteral("内存名称")),
             QStringLiteral("Kingston KF432C16BB/16-SP DDR4 32 GB × 2"));
    QCOMPARE(snapshot.number(QStringLiteral("内存频率")), 3200.0);
}

void SensorTest::invalidExternalDataIsRejected()
{
    HardwareSnapshot snapshot;
    QString error;
    QVERIFY(!SensorParsers::applySensorBridgeJson("{bad", snapshot, &error));
    QVERIFY(!error.isEmpty());
    QVERIFY(!SensorParsers::applyNvidiaSmiCsv("too,few,fields", snapshot, &error));
    QVERIFY(!error.isEmpty());
}

void SensorTest::dateAndCounterDeltas()
{
    HardwareSnapshot snapshot;
    SensorParsers::updateDate(snapshot, QDateTime(QDate(2026, 11, 19), QTime(14, 5, 9)));
    QCOMPARE(snapshot.text(QStringLiteral("年")), QStringLiteral("2026"));
    QCOMPARE(snapshot.text(QStringLiteral("分")), QStringLiteral("05"));
    QCOMPARE(snapshot.text(QStringLiteral("星期")), QStringLiteral("周四"));

    const quint64 modulus = static_cast<quint64>(1) << 32;
    double rate = 0;
    QVERIFY(SensorParsers::counterRate(10, modulus - 20, 1000, modulus, rate));
    QVERIFY(qAbs(rate - 30.0 / 1024.0) < 0.000001);
    const quint64 above32Bits = modulus + 5000;
    QVERIFY(SensorParsers::counterRate(above32Bits + 2048, above32Bits, 1000, 0, rate));
    QVERIFY(qAbs(rate - 2.0) < 0.000001);
    QVERIFY(!SensorParsers::counterRate(1, 10, 1000, 0, rate));
}

void SensorTest::nativeProviderSmoke()
{
    qputenv("CLEVER_MONITOR_DISABLE_EXTERNAL_SENSORS", "1");
    SensorProvider *provider = SensorProvider::create();
    int updates = 0;
    connect(provider, &SensorProvider::updated, this, [&updates](const HardwareSnapshot &) { ++updates; });
    provider->start();
    QTRY_VERIFY_WITH_TIMEOUT(updates >= 2, 5000);
    const HardwareSnapshot snapshot = provider->snapshot();
    QVERIFY(snapshot.contains(QStringLiteral("秒")));
    QVERIFY(snapshot.contains(QStringLiteral("内存使用率")));
    QVERIFY(snapshot.contains(QStringLiteral("cpu使用率")));
    QVERIFY(snapshot.contains(QStringLiteral("cpu使用率.min")));
    QVERIFY(snapshot.contains(QStringLiteral("cpu使用率.max")));
    QVERIFY(snapshot.contains(QStringLiteral("网络上行速度")));
    QVERIFY(snapshot.contains(QStringLiteral("网络下行速度")));
    QVERIFY(snapshot.number(QStringLiteral("网络上行速度")) >= 0.0);
    QVERIFY(snapshot.number(QStringLiteral("网络下行速度")) >= 0.0);
    provider->resetExtrema();
    QVERIFY(!provider->snapshot().contains(QStringLiteral("cpu使用率.min")));
    provider->stop();
    delete provider;
    qunsetenv("CLEVER_MONITOR_DISABLE_EXTERNAL_SENSORS");
}

QTEST_GUILESS_MAIN(SensorTest)
#include "tst_sensors.moc"
