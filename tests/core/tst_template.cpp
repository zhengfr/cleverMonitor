#include <QtTest>
#include <QImageReader>
#include <QSet>

#include "TemplateDocument.h"
#include "ScreenRenderer.h"

class TemplateTest : public QObject
{
    Q_OBJECT
private slots:
    void jsonRoundTrip();
    void resourcePathsStayInsideTemplate();
    void invalidDocumentIsRejected();
    void sizeMetadataMatchesResolution();
    void weatherMergeSurvivesSensorUpdates();
    void openSourceNamesRenderAndMigrate();
    void shapeFillMatchesType();
    void convertedTemplatesLoad();
    void staticImageTemplatesRender();
};

void TemplateTest::jsonRoundTrip()
{
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());
    const QString directory = temporary.filePath(QStringLiteral("template"));

    TemplateDocument document = TemplateDocument::createDefault(QStringLiteral("测试模板"));
    Component animation;
    animation.id = QStringLiteral("animation-id");
    animation.type = Component::Anim;
    animation.x = 30;
    animation.y = 40;
    animation.width = 120;
    animation.height = 80;
    animation.frames = QStringList() << QStringLiteral("anim/one.png")
                                     << QStringLiteral("anim/two.png");
    animation.interval = 250;
    document.components.append(animation);

    QString error;
    QVERIFY2(document.save(directory, &error), qPrintable(error));
    QVERIFY(QFile::exists(QDir(directory).absoluteFilePath(QStringLiteral("template.json"))));
    QVERIFY(QFile::exists(QDir(directory).absoluteFilePath(QStringLiteral("back.png"))));

    TemplateDocument loaded;
    QVERIFY2(loaded.load(directory, &error), qPrintable(error));
    QCOMPARE(loaded.name, QStringLiteral("测试模板"));
    QCOMPARE(loaded.width, 480);
    QCOMPARE(loaded.height, 320);
    QCOMPARE(loaded.components.size(), 4);
    QCOMPARE(loaded.components.at(0).content, QStringLiteral("CLEVER MONITOR"));
    QCOMPARE(loaded.components.at(1).z, 1);
    QCOMPARE(loaded.components.at(1).name, QStringLiteral("cpu使用率"));
    QCOMPARE(loaded.components.at(2).z, 2);
    QCOMPARE(loaded.components.at(2).name, QStringLiteral("cpu使用率"));
    QCOMPARE(loaded.components.at(3).id, QStringLiteral("animation-id"));
    QCOMPARE(loaded.components.at(3).type, Component::Anim);
    QCOMPARE(loaded.components.at(3).frames, animation.frames);
    QCOMPARE(loaded.components.at(3).interval, 250);
    QCOMPARE(loaded.background().size(), QSize(480, 320));
}

void TemplateTest::resourcePathsStayInsideTemplate()
{
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());
    TemplateDocument document;
    QString error;
    QVERIFY2(document.save(temporary.path(), &error), qPrintable(error));

    TemplateDocument loaded;
    QVERIFY2(loaded.load(temporary.path(), &error), qPrintable(error));
    QVERIFY(!loaded.resolvedPath(QStringLiteral("images/picture.png")).isEmpty());
    QVERIFY(!loaded.resolvedPath(QStringLiteral("anim/frame.png")).isEmpty());
    QVERIFY(loaded.resolvedPath(QStringLiteral("../outside.png")).isEmpty());
    QVERIFY(loaded.resolvedPath(QDir(temporary.path()).absoluteFilePath(QStringLiteral("absolute.png"))).isEmpty());
}

void TemplateTest::invalidDocumentIsRejected()
{
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());
    QFile file(temporary.filePath(QStringLiteral("template.json")));
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("{\"name\":\"bad\",\"width\":0,\"height\":320,\"components\":[]}");
    file.close();

    TemplateDocument document;
    QString error;
    QVERIFY(!document.load(temporary.path(), &error));
    QVERIFY(!error.isEmpty());
}

void TemplateTest::sizeMetadataMatchesResolution()
{
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());
    QFile file(temporary.filePath(QStringLiteral("template.json")));
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("{\"name\":\"1080p\",\"width\":1920,\"height\":1080,\"components\":[]}");
    file.close();

    QCOMPARE(TemplateDocument::readSize(temporary.path()), QSize(1920, 1080));
    QVERIFY(TemplateDocument::readSize(temporary.filePath(QStringLiteral("missing"))).isEmpty());
}

void TemplateTest::weatherMergeSurvivesSensorUpdates()
{
    HardwareSnapshot weather;
    weather.set(QStringLiteral("城市温度"), 26);
    weather.set(QStringLiteral("城市名称"), QStringLiteral("深圳"));
    HardwareSnapshot snapshot;
    snapshot.set(QStringLiteral("cpu使用率"), 10);
    snapshot.merge(weather);
    QCOMPARE(snapshot.number(QStringLiteral("城市温度")), 26.0);
    QCOMPARE(snapshot.text(QStringLiteral("城市名称")), QStringLiteral("深圳"));

    HardwareSnapshot nextSensorPoll;
    nextSensorPoll.set(QStringLiteral("cpu使用率"), 20);
    snapshot = nextSensorPoll;
    snapshot.merge(weather);
    QCOMPARE(snapshot.number(QStringLiteral("cpu使用率")), 20.0);
    QCOMPARE(snapshot.number(QStringLiteral("城市温度")), 26.0);
}

void TemplateTest::openSourceNamesRenderAndMigrate()
{
    const HardwareSnapshot snapshot = HardwareSnapshot::mock();
    Component data;
    data.type = Component::Data;
    data.name = QStringLiteral("cpu温度");
    QCOMPARE(data.displayText(snapshot), QStringLiteral("52 ℃"));
    data.unit = false;
    QCOMPARE(data.displayText(snapshot), QStringLiteral("52"));
    data.unit = true;
    data.name = QStringLiteral("cpu使用率");
    QCOMPARE(data.displayText(snapshot), QStringLiteral("37 %"));
    data.name = QStringLiteral("内存频率");
    QCOMPARE(data.displayText(snapshot), QStringLiteral("2400 MHz"));
    data.name = QStringLiteral("网络上行速度");
    QCOMPARE(data.displayText(snapshot), QStringLiteral("1.2 M/s"));
    data.name = QStringLiteral("空气指数");
    QCOMPARE(data.displayText(snapshot), QStringLiteral("优"));
    data.name = QStringLiteral("城市湿度");
    QCOMPARE(data.displayText(snapshot), QStringLiteral("55 %"));
    data.name = QStringLiteral("显卡温度");
    QCOMPARE(data.displayText(HardwareSnapshot()), QStringLiteral("--"));

    QJsonObject legacyData;
    legacyData.insert(QStringLiteral("type"), QStringLiteral("data"));
    legacyData.insert(QStringLiteral("name"), QStringLiteral("cpu.usage"));
    Component migratedData;
    QVERIFY(migratedData.fromJson(legacyData));
    QCOMPARE(migratedData.name, QStringLiteral("cpu使用率"));
    QCOMPARE(migratedData.displayText(snapshot), QStringLiteral("37 %"));
    legacyData.insert(QStringLiteral("name"), QStringLiteral("weather.temp"));
    QVERIFY(migratedData.fromJson(legacyData));
    QCOMPARE(migratedData.name, QStringLiteral("城市温度"));
    QCOMPARE(migratedData.displayText(snapshot), QStringLiteral("26 ℃"));
    legacyData.insert(QStringLiteral("name"), QStringLiteral("cpu.usage.min"));
    QVERIFY(migratedData.fromJson(legacyData));
    QCOMPARE(migratedData.name, QStringLiteral("cpu.usage.min"));

    QJsonObject legacyBar;
    legacyBar.insert(QStringLiteral("type"), QStringLiteral("bar"));
    legacyBar.insert(QStringLiteral("name"), QStringLiteral("bar.weather.temp"));
    Component migratedBar;
    QVERIFY(migratedBar.fromJson(legacyBar));
    QCOMPARE(migratedBar.name, QStringLiteral("地区温度"));
    bool ok = false;
    QCOMPARE(migratedBar.barPercent(snapshot, &ok), 72.0);
    QVERIFY(ok);
    legacyBar.insert(QStringLiteral("name"), QStringLiteral("weather.humidity"));
    QVERIFY(migratedBar.fromJson(legacyBar));
    QCOMPARE(migratedBar.name, QStringLiteral("地区湿度"));
    QCOMPARE(migratedBar.barPercent(snapshot, &ok), 55.0);
    QVERIFY(ok);
    QCOMPARE(migratedBar.barPercent(HardwareSnapshot(), &ok), 0.0);
    QVERIFY(!ok);

    legacyData.insert(QStringLiteral("name"), QStringLiteral("weather.temp"));
    QVERIFY(migratedData.fromJson(legacyData));
    migratedData.id = QStringLiteral("weather-data");
    migratedBar.id = QStringLiteral("weather-bar");
    TemplateDocument document = TemplateDocument::createDefault();
    document.components.append(migratedData);
    document.components.append(migratedBar);
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());
    QString error;
    const QString firstDirectory = temporary.filePath(QStringLiteral("first"));
    QVERIFY2(document.save(firstDirectory, &error), qPrintable(error));
    TemplateDocument loaded;
    QVERIFY2(loaded.load(firstDirectory, &error), qPrintable(error));
    QCOMPARE(loaded.components.at(3).name, QStringLiteral("城市温度"));
    QCOMPARE(loaded.components.at(4).name, QStringLiteral("地区湿度"));
    const QString secondDirectory = temporary.filePath(QStringLiteral("second"));
    QVERIFY2(loaded.save(secondDirectory, &error), qPrintable(error));
    TemplateDocument reloaded;
    QVERIFY2(reloaded.load(secondDirectory, &error), qPrintable(error));
    QCOMPARE(reloaded.components.at(3).name, QStringLiteral("城市温度"));
    QCOMPARE(reloaded.components.at(4).name, QStringLiteral("地区湿度"));
}

void TemplateTest::shapeFillMatchesType()
{
    TemplateDocument document;
    document.width = 120;
    document.height = 120;

    Component shape;
    shape.type = Component::Shape;
    shape.width = 50;
    shape.height = 50;
    shape.arc = 8;
    shape.lineWidth = 1;
    shape.color = Qt::white;

    shape.shapeType = QStringLiteral("strokeRect");
    shape.x = 5;
    shape.y = 5;
    document.components.append(shape);
    shape.shapeType = QStringLiteral("fillRect");
    shape.x = 65;
    document.components.append(shape);
    shape.shapeType = QStringLiteral("strokeOval");
    shape.x = 5;
    shape.y = 65;
    document.components.append(shape);
    shape.shapeType = QStringLiteral("fillOval");
    shape.x = 65;
    document.components.append(shape);

    const QImage rendered = ScreenRenderer::render(document, HardwareSnapshot());
    QCOMPARE(rendered.pixelColor(30, 30), QColor(Qt::black));
    QCOMPARE(rendered.pixelColor(90, 30), QColor(Qt::white));
    QCOMPARE(rendered.pixelColor(30, 90), QColor(Qt::black));
    QCOMPARE(rendered.pixelColor(90, 90), QColor(Qt::white));
}

void TemplateTest::convertedTemplatesLoad()
{
    const QString rootPath = QString::fromLocal8Bit(qgetenv("CLEVER_MONITOR_TEMPLATE_ROOT"));
    if (rootPath.isEmpty())
        QSKIP("Set CLEVER_MONITOR_TEMPLATE_ROOT to validate converted templates");

    const QDir root(rootPath);
    const QFileInfoList directories = root.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot);
    QVERIFY(directories.size() >= 9);
    int resourceCount = 0;
    for (int i = 0; i < directories.size(); ++i) {
        const QString directory = directories.at(i).absoluteFilePath();
        TemplateDocument document;
        QString error;
        QVERIFY2(document.load(directory, &error), qPrintable(directory + ": " + error));
        const QString backgroundPath = document.resolvedPath(QStringLiteral("back.png"));
        QVERIFY2(QFileInfo::exists(backgroundPath), qPrintable(backgroundPath));
        const QImage background(backgroundPath);
        QVERIFY2(!background.isNull(), qPrintable(backgroundPath));
        QCOMPARE(background.size(), QSize(document.width, document.height));

        for (int j = 0; j < document.components.size(); ++j) {
            const Component &component = document.components.at(j);
            QStringList resources;
            if (component.type == Component::Image)
                resources.append(component.resource);
            else if (component.type == Component::Anim)
                resources = component.frames;
            for (int k = 0; k < resources.size(); ++k) {
                const QString path = document.resolvedPath(resources.at(k));
                QVERIFY2(!path.isEmpty(), qPrintable(resources.at(k)));
                QVERIFY2(QFileInfo(path).isFile(), qPrintable(path));
                QImageReader reader(path);
                QVERIFY2(reader.canRead(), qPrintable(path + ": " + reader.errorString()));
                ++resourceCount;
            }
        }
    }
    QVERIFY(resourceCount > 0);
}

void TemplateTest::staticImageTemplatesRender()
{
    const QString rootPath = QString::fromLocal8Bit(qgetenv("CLEVER_MONITOR_TEMPLATE_ROOT"));
    if (rootPath.isEmpty())
        QSKIP("Set CLEVER_MONITOR_TEMPLATE_ROOT to validate converted templates");

    const QDir root(rootPath);
    const QFileInfoList directories = root.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot);
    int renderedCount = 0;
    int componentBasedCount = 0;
    for (int i = 0; i < directories.size(); ++i) {
        const QString directory = directories.at(i).absoluteFilePath();
        TemplateDocument document;
        QString error;
        QVERIFY2(document.load(directory, &error), qPrintable(directory + ": " + error));
        // 带组件的模板绘制文字需要 QGuiApplication，由 convertedTemplatesLoad 负责校验其资源
        if (!document.components.isEmpty()) {
            ++componentBasedCount;
            continue;
        }

        const QImage background = document.background();
        QCOMPARE(background.size(), QSize(document.width, document.height));

        const QImage withData = ScreenRenderer::render(document, HardwareSnapshot::mock(), false, 0);
        const QImage withoutData = ScreenRenderer::render(document, HardwareSnapshot(), false, 0);
        QVERIFY2(!withData.isNull(), qPrintable(directory));
        QCOMPARE(withData.size(), QSize(document.width, document.height));
        QCOMPARE(withoutData.size(), withData.size());

        // 无组件时应整屏还原背景图：抽样像素必须与背景一致，且两种快照结果相同
        const QPoint samples[] = {
            QPoint(0, 0),
            QPoint(document.width - 1, 0),
            QPoint(0, document.height - 1),
            QPoint(document.width - 1, document.height - 1),
            QPoint(document.width / 2, document.height / 2)
        };
        for (size_t s = 0; s < sizeof(samples) / sizeof(samples[0]); ++s) {
            QCOMPARE(withData.pixelColor(samples[s]), background.pixelColor(samples[s]));
            QCOMPARE(withoutData.pixelColor(samples[s]), background.pixelColor(samples[s]));
        }

        // 背景里必须真的画着内容：40×40 网格抽样至少出现 16 种颜色，且不等于纯黑画布
        TemplateDocument blank;
        blank.width = document.width;
        blank.height = document.height;
        QImage blankBackground(document.width, document.height, QImage::Format_ARGB32);
        blankBackground.fill(Qt::black);
        blank.setBackground(blankBackground);
        const QImage blankRendered = ScreenRenderer::render(blank, HardwareSnapshot(), false, 0);
        QVERIFY2(withData != blankRendered, qPrintable(directory + QStringLiteral(": 背景未被绘制")));

        QSet<QRgb> colors;
        for (int gy = 0; gy < 40; ++gy) {
            for (int gx = 0; gx < 40; ++gx) {
                const int x = qBound(0, document.width * gx / 40 + document.width / 80, document.width - 1);
                const int y = qBound(0, document.height * gy / 40 + document.height / 80, document.height - 1);
                colors.insert(withData.pixel(x, y));
            }
        }
        QVERIFY2(colors.size() >= 16, qPrintable(directory + QStringLiteral(": 背景缺少内容")));
        ++renderedCount;
    }
    qInfo("静态整图模板渲染通过：%d 套（另有 %d 套组件型模板）", renderedCount, componentBasedCount);
    QVERIFY2(renderedCount >= 60, qPrintable(QStringLiteral("静态整图模板不足 60 套，实际 %1").arg(renderedCount)));
}

QTEST_GUILESS_MAIN(TemplateTest)
#include "tst_template.moc"
