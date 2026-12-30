#include <QtTest>

#include "FirmwareService.h"

namespace {
void setLittleEndian32(QByteArray &bytes, int offset, quint32 value)
{
    bytes[offset] = static_cast<char>(value & 0xff);
    bytes[offset + 1] = static_cast<char>((value >> 8) & 0xff);
    bytes[offset + 2] = static_cast<char>((value >> 16) & 0xff);
    bytes[offset + 3] = static_cast<char>((value >> 24) & 0xff);
}

QByteArray validUf2()
{
    QByteArray bytes(1024, static_cast<char>(0));
    setLittleEndian32(bytes, 0, 0x0A324655U);
    setLittleEndian32(bytes, 4, 0x9E5D5157U);
    setLittleEndian32(bytes, 508, 0x0AB16F30U);
    setLittleEndian32(bytes, 512, 0x0A324655U);
    setLittleEndian32(bytes, 516, 0x9E5D5157U);
    setLittleEndian32(bytes, 1020, 0x0AB16F30U);
    for (int i = 32; i < 508; ++i) bytes[i] = static_cast<char>(i & 0xff);
    return bytes;
}
}

class FirmwareTest : public QObject
{
    Q_OBJECT
private slots:
    void copiesValidFirmware();
    void rejectsInvalidFirmware();
    void missingTransportIsRejected();
};

void FirmwareTest::copiesValidFirmware()
{
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());
    const QString source = temporary.filePath(QStringLiteral("screen.uf2"));
    QFile file(source);
    QVERIFY(file.open(QIODevice::WriteOnly));
    const QByteArray bytes = validUf2();
    QCOMPARE(file.write(bytes), static_cast<qint64>(bytes.size()));
    file.close();
    QVERIFY(QDir(temporary.path()).mkpath(QStringLiteral("boot")));

    QString error;
    QVERIFY2(FirmwareService::copyFirmware(source, temporary.filePath(QStringLiteral("boot")), &error),
             qPrintable(error));
    QFile copied(temporary.filePath(QStringLiteral("boot/screen.uf2")));
    QVERIFY(copied.open(QIODevice::ReadOnly));
    QCOMPARE(copied.readAll(), bytes);
}

void FirmwareTest::rejectsInvalidFirmware()
{
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());
    const QString source = temporary.filePath(QStringLiteral("bad.uf2"));
    QFile file(source);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(QByteArray(512, static_cast<char>(0)));
    file.close();

    QVERIFY(QDir(temporary.path()).mkpath(QStringLiteral("boot")));
    QString error;
    QVERIFY(!FirmwareService::copyFirmware(source, temporary.filePath(QStringLiteral("boot")), &error));
    QVERIFY(!error.isEmpty());
    QVERIFY(!QFile::exists(temporary.filePath(QStringLiteral("boot/bad.uf2"))));
}

void FirmwareTest::missingTransportIsRejected()
{
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());
    const QString source = temporary.filePath(QStringLiteral("screen.uf2"));
    QFile file(source);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(validUf2());
    file.close();

    FirmwareService service;
    QSignalSpy finished(&service, SIGNAL(finished(bool,QString)));
    service.start(0, source);
    QCOMPARE(finished.count(), 1);
    QCOMPARE(finished.first().first().toBool(), false);
    QVERIFY(!service.isRunning());
}

QTEST_GUILESS_MAIN(FirmwareTest)
#include "tst_firmware.moc"
