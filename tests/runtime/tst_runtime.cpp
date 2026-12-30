#include <QtTest>

#include "AppSettings.h"
#include "DynamicScreenController.h"
#include "ITransport.h"
#include "Protocol.h"
#include "ScreenRenderer.h"
#include "SendQueue.h"

class FakeTransport : public ITransport
{
    Q_OBJECT
public:
    FakeTransport() : opened(true), autoAcknowledge(true) {}
    bool open(QString *) { opened = true; return true; }
    void close() { opened = false; }
    bool isOpen() const { return opened; }
    QString description() const { return QStringLiteral("fake"); }
    bool write(const QByteArray &data, QString *)
    {
        if (!opened) return false;
        writes.append(data);
        if (autoAcknowledge) QTimer::singleShot(0, this, [this]() { emit bytesReceived("200"); });
        return true;
    }
    bool opened;
    bool autoAcknowledge;
    QList<QByteArray> writes;
};

class RuntimeTest : public QObject
{
    Q_OBJECT
private slots:
    void regionMatchesFullFrame();
    void previewUsesRealSnapshot();
    void preferencesRoundTrip();
    void animationUploadOrder();
    void onlyChangedDynamicRegionsAreSent();

private:
    TemplateDocument makeDocument(const QString &directory);
};

TemplateDocument RuntimeTest::makeDocument(const QString &directory)
{
    TemplateDocument document;
    document.name = QStringLiteral("runtime");
    document.width = 64;
    document.height = 64;
    QImage background(64, 64, QImage::Format_ARGB32);
    background.fill(QColor(20, 30, 40));
    document.setBackground(background);
    Component data;
    data.id = QStringLiteral("cpu-data");
    data.type = Component::Data;
    data.name = QStringLiteral("cpu使用率");
    data.x = 4;
    data.y = 20;
    data.fontSize = 16;
    document.components.append(data);
    Component bar;
    bar.id = QStringLiteral("cpu-bar");
    bar.type = Component::Bar;
    bar.name = QStringLiteral("cpu使用率");
    bar.x = 4;
    bar.y = 30;
    bar.width = 50;
    bar.height = 8;
    document.components.append(bar);
    QString error;
    if (!document.save(directory, &error)) return TemplateDocument();
    TemplateDocument loaded;
    if (!loaded.load(directory, &error)) return TemplateDocument();
    return loaded;
}

void RuntimeTest::regionMatchesFullFrame()
{
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());
    const TemplateDocument document = makeDocument(temporary.path());
    HardwareSnapshot snapshot;
    snapshot.set(QStringLiteral("cpu使用率"), 37);
    const QRect region(0, 0, 60, 45);
    const QImage full = ScreenRenderer::render(document, snapshot, false, 0);
    const QImage part = ScreenRenderer::renderRegion(document, snapshot, region, false, 0);
    QCOMPARE(part, full.copy(region));
}

void RuntimeTest::previewUsesRealSnapshot()
{
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());
    const TemplateDocument document = makeDocument(temporary.path());
    HardwareSnapshot snapshot;
    snapshot.set(QStringLiteral("cpu使用率"), 73);
    const QImage realImage = ScreenRenderer::render(document, snapshot, false, 0);
    const QImage mockImage = ScreenRenderer::render(document, HardwareSnapshot::mock(), true, 0);
    QVERIFY(realImage != mockImage);

    const HardwareSnapshot emptySnapshot;
    QCOMPARE(document.components.first().displayText(emptySnapshot), QStringLiteral("--"));
    const QImage missingImage = ScreenRenderer::render(document, emptySnapshot, false, 0);
    QVERIFY(missingImage != mockImage);
}

void RuntimeTest::preferencesRoundTrip()
{
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());
    const QString filePath = temporary.filePath(QStringLiteral("config/settings.json"));
    AppSettings settings;
    QVERIFY(settings.load(filePath));
    settings.setValue(QStringLiteral("systemTray"), true);
    settings.setValue(QStringLiteral("autoStart"), true);
    settings.setValue(QStringLiteral("weatherKey"), QStringLiteral("test-key"));
    settings.setValue(QStringLiteral("cityName"), QStringLiteral("深圳"));
    QString error;
    QVERIFY2(settings.save(&error), qPrintable(error));

    AppSettings restored;
    QVERIFY2(restored.load(filePath, &error), qPrintable(error));
    QCOMPARE(restored.value(QStringLiteral("systemTray")).toBool(), true);
    QCOMPARE(restored.value(QStringLiteral("autoStart")).toBool(), true);
    QCOMPARE(restored.value(QStringLiteral("weatherKey")).toString(), QStringLiteral("test-key"));
    QCOMPARE(restored.value(QStringLiteral("cityName")).toString(), QStringLiteral("深圳"));
}

void RuntimeTest::animationUploadOrder()
{
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());
    QVERIFY(QDir(temporary.path()).mkpath(QStringLiteral("anim")));
    QImage first(8, 6, QImage::Format_ARGB32);
    first.fill(Qt::red);
    QImage second(8, 6, QImage::Format_ARGB32);
    second.fill(Qt::blue);
    QVERIFY(first.save(temporary.filePath(QStringLiteral("anim/one.png"))));
    QVERIFY(second.save(temporary.filePath(QStringLiteral("anim/two.png"))));

    TemplateDocument document = makeDocument(temporary.path());
    Component animation;
    animation.id = QStringLiteral("animation");
    animation.type = Component::Anim;
    animation.x = 4;
    animation.y = 45;
    animation.width = 8;
    animation.height = 6;
    animation.interval = 120;
    animation.frames = QStringList() << QStringLiteral("anim/one.png") << QStringLiteral("anim/two.png");
    document.components.append(animation);
    QString error;
    QVERIFY(document.save(temporary.path(), &error));
    QVERIFY(document.load(temporary.path(), &error));

    FakeTransport transport;
    SendQueue queue;
    queue.setTransport(&transport);
    DynamicScreenController controller(&queue);
    HardwareSnapshot snapshot;
    snapshot.set(QStringLiteral("cpu使用率"), 10);
    controller.synchronize(document, snapshot);
    QTRY_VERIFY_WITH_TIMEOUT(controller.isReady(), 5000);
    QCOMPARE(transport.writes.size(), 5);
    QCOMPARE(static_cast<unsigned char>(transport.writes.at(0).at(3)), static_cast<unsigned char>(Protocol::AnimOptions));
    QCOMPARE(transport.writes.at(0).size(), 18);
    QCOMPARE(static_cast<unsigned char>(transport.writes.at(1).at(3)), static_cast<unsigned char>(Protocol::AnimFrame));
    QCOMPARE(static_cast<unsigned char>(transport.writes.at(1).at(4)), static_cast<unsigned char>(1));
    QCOMPARE(static_cast<unsigned char>(transport.writes.at(2).at(4)), static_cast<unsigned char>(2));
    QCOMPARE(static_cast<unsigned char>(transport.writes.at(3).at(3)), static_cast<unsigned char>(Protocol::BackgroundRegion));
    QCOMPARE(static_cast<unsigned char>(transport.writes.at(4).at(3)), static_cast<unsigned char>(Protocol::BackgroundRegion));
}

void RuntimeTest::onlyChangedDynamicRegionsAreSent()
{
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());
    const TemplateDocument document = makeDocument(temporary.path());
    FakeTransport transport;
    SendQueue queue;
    queue.setTransport(&transport);
    DynamicScreenController controller(&queue);
    HardwareSnapshot snapshot;
    snapshot.set(QStringLiteral("cpu使用率"), 10);
    controller.synchronize(document, snapshot);
    QTRY_VERIFY_WITH_TIMEOUT(controller.isReady(), 5000);
    const int synchronizedWrites = transport.writes.size();
    QCOMPARE(synchronizedWrites, 3);

    controller.update(document, snapshot);
    QTest::qWait(30);
    QCOMPARE(transport.writes.size(), synchronizedWrites);

    snapshot.set(QStringLiteral("cpu使用率"), 20);
    controller.update(document, snapshot);
    QTRY_COMPARE_WITH_TIMEOUT(transport.writes.size(), synchronizedWrites + 2, 1000);
    for (int i = synchronizedWrites; i < transport.writes.size(); ++i) {
        const QByteArray &packet = transport.writes.at(i);
        QCOMPARE(static_cast<unsigned char>(packet.at(3)), static_cast<unsigned char>(Protocol::Data));
        const int width = static_cast<unsigned char>(packet.at(4)) * 256 + static_cast<unsigned char>(packet.at(5));
        const int height = static_cast<unsigned char>(packet.at(6)) * 256 + static_cast<unsigned char>(packet.at(7));
        const int x = static_cast<unsigned char>(packet.at(8)) * 256 + static_cast<unsigned char>(packet.at(9));
        const int y = static_cast<unsigned char>(packet.at(10)) * 256 + static_cast<unsigned char>(packet.at(11));
        QVERIFY(width > 0 && height > 0);
        QVERIFY(x >= 0 && y >= 0 && x + width <= 64 && y + height <= 64);
        QCOMPARE(packet.size(), 4 + 8 + width * height * 2 + 3);
    }

    snapshot.set(QStringLiteral("内存名称"), QStringLiteral("unchanged dynamic components"));
    controller.update(document, snapshot);
    QTest::qWait(30);
    QCOMPARE(transport.writes.size(), synchronizedWrites + 2);
}

QTEST_MAIN(RuntimeTest)
#include "tst_runtime.moc"
