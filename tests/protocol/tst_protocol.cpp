#include <QtTest>
#include "Protocol.h"

class ProtocolTest : public QObject
{
    Q_OBJECT
private slots:
    void controlFrame();
    void dataGoldenBytes();
    void animationGoldenBytes();
    void backgroundPartitioning();
    void responseFragmentation();
    void responseStickyPackets();
};

static QByteArray hex(const char *text)
{
    return QByteArray::fromHex(text);
}

void ProtocolTest::controlFrame()
{
    QCOMPARE(Protocol::encodeBrightness(50), hex("ff0c2202322b15ff"));
    QCOMPARE(Protocol::encodeRotation(90), hex("ff0c22085a2b15ff"));
    QCOMPARE(Protocol::encodeQueryInfo(), hex("ff0c22072b15ff"));
    QCOMPARE(Protocol::encodeEnterBootloader(), hex("ff0c22092b15ff"));
    QCOMPARE(Protocol::encodeFont(2), hex("ff0c220a022b15ff"));
}

void ProtocolTest::dataGoldenBytes()
{
    QImage image(2, 1, QImage::Format_ARGB32);
    image.setPixel(0, 0, qRgb(255, 0, 0));
    image.setPixel(1, 0, qRgb(0, 255, 0));
    QCOMPARE(Protocol::encodeData(image, 1, 2),
             hex("ff0c22010002000100010002f80007e02b15ff"));
}

void ProtocolTest::animationGoldenBytes()
{
    QCOMPARE(Protocol::encodeAnimOptions(2, 300, 150, 150, 10, 20),
             hex("ff0c220302012c00960096000a00142b15ff"));
    QImage image(1, 1, QImage::Format_ARGB32);
    image.setPixel(0, 0, qRgb(0, 0, 255));
    QCOMPARE(Protocol::encodeAnimFrame(image, 1), hex("ff0c220401001f2b15ff"));
}

void ProtocolTest::backgroundPartitioning()
{
    QImage legacy(480, 320, QImage::Format_RGB32);
    legacy.fill(Qt::black);
    const QList<QByteArray> parts = Protocol::encodeBackground(legacy);
    QCOMPARE(parts.size(), 8);
    QCOMPARE(parts.first().size(), 38408);
    QCOMPARE(static_cast<unsigned char>(parts.first().at(3)), static_cast<unsigned char>(5));
    QCOMPARE(static_cast<unsigned char>(parts.last().at(4)), static_cast<unsigned char>(8));

    QImage large(1920, 1080, QImage::Format_RGB32);
    large.fill(Qt::white);
    const QList<QByteArray> largeParts = Protocol::encodeBackground(large);
    QCOMPARE(Protocol::backgroundRowsPerPart(1920, 1080), 17);
    QCOMPARE(largeParts.size(), 64);
    QCOMPARE(static_cast<unsigned char>(largeParts.first().at(3)), static_cast<unsigned char>(6));
    QCOMPARE(largeParts.first().mid(4, 8), hex("0780001100000000"));
}

void ProtocolTest::responseFragmentation()
{
    ResponseParser parser;
    QCOMPARE(parser.feed("2").size(), 0);
    QCOMPARE(parser.feed("00200").size(), 2);
    QCOMPARE(parser.feed("4").size(), 0);
    const QList<ResponseParser::Response> retry = parser.feed("00");
    QCOMPARE(retry.size(), 1);
    QCOMPARE(retry.first(), ResponseParser::Retry);
}

void ProtocolTest::responseStickyPackets()
{
    ResponseParser parser;
    const QList<ResponseParser::Response> responses = parser.feed("200400");
    QCOMPARE(responses.size(), 2);
    QCOMPARE(responses.at(0), ResponseParser::Ok);
    QCOMPARE(responses.at(1), ResponseParser::Retry);
}

QTEST_APPLESS_MAIN(ProtocolTest)
#include "tst_protocol.moc"
