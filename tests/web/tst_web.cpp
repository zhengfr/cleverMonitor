#include <QtTest>

#include <QHostAddress>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QUrl>

#include "QrCodeGenerator.h"
#include "WebMirrorService.h"

namespace {
struct HttpResponse {
    int statusCode;
    QHash<QByteArray, QByteArray> headers;
    QByteArray body;
    QByteArray raw;
};

bool request(quint16 port, const QByteArray &requestData,
             HttpResponse *response, QString *error)
{
    QTcpSocket socket;
    socket.connectToHost(QHostAddress::LocalHost, port);
    if (!socket.waitForConnected(3000)) {
        *error = socket.errorString();
        return false;
    }
    if (socket.write(requestData) != requestData.size()) {
        *error = QStringLiteral("无法写入完整请求");
        return false;
    }

    QElapsedTimer elapsed;
    elapsed.start();
    QByteArray raw;
    while (socket.state() != QAbstractSocket::UnconnectedState && elapsed.elapsed() < 5000) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
        socket.waitForReadyRead(25);
        raw.append(socket.readAll());
    }
    raw.append(socket.readAll());
    if (socket.state() != QAbstractSocket::UnconnectedState) {
        socket.abort();
        *error = QStringLiteral("服务端未及时断开连接");
        return false;
    }

    const int headerEnd = raw.indexOf("\r\n\r\n");
    if (headerEnd < 0) {
        *error = QStringLiteral("响应缺少 HTTP 头结束标记");
        return false;
    }
    const QList<QByteArray> lines = raw.left(headerEnd).split('\n');
    const QList<QByteArray> status = lines.value(0).trimmed().split(' ');
    if (status.size() < 2) {
        *error = QStringLiteral("响应状态行无效");
        return false;
    }
    response->statusCode = status.at(1).toInt();
    response->headers.clear();
    for (int i = 1; i < lines.size(); ++i) {
        const int colon = lines.at(i).indexOf(':');
        if (colon > 0) {
            response->headers.insert(lines.at(i).left(colon).toLower(),
                                     lines.at(i).mid(colon + 1).trimmed());
        }
    }
    response->body = raw.mid(headerEnd + 4);
    response->raw = raw;
    if (response->headers.value("content-length").toInt() != response->body.size()) {
        *error = QStringLiteral("Content-Length 与响应体不一致");
        return false;
    }
    return true;
}

QByteArray getRequest(const QByteArray &path = QByteArray("/"))
{
    return "GET " + path + " HTTP/1.1\r\nHost: 127.0.0.1\r\nConnection: close\r\n\r\n";
}

struct PatchRect {
    int x;
    int y;
    int width;
    int height;
    QByteArray png;
};

bool parsePatches(const QByteArray &body, quint32 *frameId, QList<PatchRect> *rects)
{
    int offset = 0;
    while (offset + 6 <= body.size()) {
        const uchar *data = reinterpret_cast<const uchar *>(body.constData());
        *frameId = quint32(data[offset]) | (quint32(data[offset + 1]) << 8)
                | (quint32(data[offset + 2]) << 16) | (quint32(data[offset + 3]) << 24);
        offset += 4;
        const int count = int(data[offset]) | (int(data[offset + 1]) << 8);
        offset += 2;
        for (int i = 0; i < count; ++i) {
            if (offset + 12 > body.size()) return false;
            PatchRect rect;
            rect.x = int(data[offset]) | (int(data[offset + 1]) << 8);
            rect.y = int(data[offset + 2]) | (int(data[offset + 3]) << 8);
            rect.width = int(data[offset + 4]) | (int(data[offset + 5]) << 8);
            rect.height = int(data[offset + 6]) | (int(data[offset + 7]) << 8);
            const quint32 length = quint32(data[offset + 8])
                    | (quint32(data[offset + 9]) << 8)
                    | (quint32(data[offset + 10]) << 16)
                    | (quint32(data[offset + 11]) << 24);
            offset += 12;
            if (offset + int(length) > body.size()) return false;
            rect.png = body.mid(offset, int(length));
            offset += int(length);
            rects->append(rect);
        }
    }
    return offset == body.size();
}
}

class WebTest : public QObject
{
    Q_OBJECT
private slots:
    void servesAdaptiveHomePage();
    void servesCurrentPngAndUpdates();
    void servesIncrementalPatches();
    void servesAnimationFrames();
    void rejectsUnsupportedMethods();
    void rejectsOversizedHeaders();
    void qrCodeIsNonEmptyAndHasQuietZone();
};

void WebTest::servesAdaptiveHomePage()
{
    WebMirrorService service;
    QString error;
    QVERIFY2(service.start(0, &error), qPrintable(error));
    QVERIFY(service.isRunning());
    QVERIFY(service.port() != 0);
    const QUrl accessUrl(service.accessUrl());
    QVERIFY(accessUrl.isValid());
    QCOMPARE(accessUrl.scheme(), QStringLiteral("http"));
    QCOMPARE(accessUrl.port(), static_cast<int>(service.port()));
    QVERIFY(!accessUrl.host().isEmpty());

    HttpResponse response;
    QVERIFY2(request(service.port(), getRequest(), &response, &error), qPrintable(error));
    QCOMPARE(response.statusCode, 200);
    QVERIFY(response.headers.value("content-type").startsWith("text/html"));
    QVERIFY(response.headers.value("cache-control").contains("no-store"));
    QVERIFY(response.body.contains("width=device-width"));
    QVERIFY(response.body.contains("/screen.png"));
    QVERIFY(response.body.contains("/patch?since="));
    QVERIFY(response.body.contains("/anim"));
    QVERIFY(response.body.contains("createImageBitmap"));
    QVERIFY(response.body.contains("deviceorientation"));
    service.stop();
    QVERIFY(!service.isRunning());
    QCOMPARE(service.port(), static_cast<quint16>(0));
}

void WebTest::servesCurrentPngAndUpdates()
{
    WebMirrorService service;
    QImage first(8, 6, QImage::Format_ARGB32);
    first.fill(Qt::red);
    first.setPixel(2, 3, qRgba(1, 2, 3, 255));
    service.setImage(first);
    QString error;
    QVERIFY2(service.start(0, &error), qPrintable(error));

    HttpResponse response;
    QVERIFY2(request(service.port(), getRequest("/screen.png?t=1"), &response, &error),
             qPrintable(error));
    QCOMPARE(response.statusCode, 200);
    QCOMPARE(response.headers.value("content-type"), QByteArray("image/png"));
    QVERIFY(response.headers.value("cache-control").contains("no-store"));
    QCOMPARE(response.headers.value("pragma"), QByteArray("no-cache"));
    const QImage decodedFirst = QImage::fromData(response.body, "PNG");
    QVERIFY(!decodedFirst.isNull());
    QCOMPARE(decodedFirst.size(), first.size());
    QVERIFY(decodedFirst.convertToFormat(QImage::Format_ARGB32) == first);
    const QByteArray firstPng = response.body;
    QVERIFY2(request(service.port(), getRequest("/screen.png?t=1-same-frame"), &response, &error),
             qPrintable(error));
    QCOMPARE(response.statusCode, 200);
    QCOMPARE(response.body, firstPng);

    QImage second(5, 4, QImage::Format_RGB32);
    second.fill(Qt::green);
    service.setImage(second);
    QVERIFY2(request(service.port(), getRequest("/screen.png?t=2"), &response, &error),
             qPrintable(error));
    QCOMPARE(response.statusCode, 200);
    const QImage decodedSecond = QImage::fromData(response.body, "PNG");
    QVERIFY(!decodedSecond.isNull());
    QCOMPARE(decodedSecond.size(), second.size());
    QVERIFY(decodedSecond.convertToFormat(QImage::Format_ARGB32)
            == second.convertToFormat(QImage::Format_ARGB32));
    QVERIFY(response.body != firstPng);
}

void WebTest::servesIncrementalPatches()
{
    WebMirrorService service;
    QImage first(64, 64, QImage::Format_ARGB32);
    first.fill(Qt::blue);
    service.setImage(first);
    QString error;
    QVERIFY2(service.start(0, &error), qPrintable(error));

    HttpResponse response;
    QVERIFY2(request(service.port(), getRequest("/screen.png"), &response, &error),
             qPrintable(error));
    QCOMPARE(response.statusCode, 200);
    QVERIFY(response.headers.contains("x-frame-id"));
    bool ok = false;
    const quint32 base = response.headers.value("x-frame-id").toUInt(&ok);
    QVERIFY(ok);
    const QImage decodedFull = QImage::fromData(response.body, "PNG");
    QVERIFY(!decodedFull.isNull());
    QCOMPARE(decodedFull.size(), first.size());

    QImage second = first;
    second.setPixel(5, 5, qRgba(255, 0, 0, 255));
    service.setImage(second);
    QTest::qWait(200);

    QVERIFY2(request(service.port(),
                     getRequest("/patch?since=" + QByteArray::number(base)),
                     &response, &error), qPrintable(error));
    QCOMPARE(response.statusCode, 200);
    QVERIFY(!response.body.isEmpty());

    quint32 frameId = 0;
    QList<PatchRect> rects;
    QVERIFY(parsePatches(response.body, &frameId, &rects));
    QVERIFY(frameId > base);
    QCOMPARE(rects.size(), 1);
    QCOMPARE(rects.at(0).x, 0);
    QCOMPARE(rects.at(0).y, 0);
    QCOMPARE(rects.at(0).width, 16);
    QCOMPARE(rects.at(0).height, 16);
    const QImage patch = QImage::fromData(rects.at(0).png, "PNG");
    QVERIFY(!patch.isNull());
    QCOMPARE(patch.size(), QSize(16, 16));
    QCOMPARE(patch.convertToFormat(QImage::Format_ARGB32).pixel(5, 5),
             qRgba(255, 0, 0, 255));
}

void WebTest::servesAnimationFrames()
{
    WebMirrorService service;
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString firstPath = directory.filePath(QStringLiteral("0.png"));
    const QString secondPath = directory.filePath(QStringLiteral("1.png"));
    QImage first(4, 4, QImage::Format_ARGB32);
    first.fill(Qt::red);
    QImage second(4, 4, QImage::Format_ARGB32);
    second.fill(Qt::blue);
    QVERIFY(first.save(firstPath));
    QVERIFY(second.save(secondPath));
    service.setAnimation(QRect(1, 2, 4, 4), 50, QStringList() << firstPath << secondPath);
    QVERIFY(service.hasAnimation());

    QString error;
    QVERIFY2(service.start(0, &error), qPrintable(error));

    HttpResponse response;
    QVERIFY2(request(service.port(), getRequest("/anim"), &response, &error),
             qPrintable(error));
    QCOMPARE(response.statusCode, 200);
    QVERIFY(response.body.contains("\"x\":1"));
    QVERIFY(response.body.contains("\"interval\":50"));
    QVERIFY(response.body.contains("\"/anim/1\""));

    QVERIFY2(request(service.port(), getRequest("/anim/1"), &response, &error),
             qPrintable(error));
    QCOMPARE(response.statusCode, 200);
    const QImage frame = QImage::fromData(response.body, "PNG");
    QVERIFY(!frame.isNull());
    QCOMPARE(frame.convertToFormat(QImage::Format_ARGB32).pixel(0, 0),
             qRgba(0, 0, 255, 255));
}

void WebTest::rejectsUnsupportedMethods()
{
    WebMirrorService service;
    QString error;
    QVERIFY2(service.start(0, &error), qPrintable(error));
    HttpResponse response;
    const QByteArray post = "POST /screen.png HTTP/1.1\r\nHost: localhost\r\n"
                            "Content-Length: 0\r\nConnection: close\r\n\r\n";
    QVERIFY2(request(service.port(), post, &response, &error), qPrintable(error));
    QCOMPARE(response.statusCode, 405);
    QCOMPARE(response.headers.value("allow"), QByteArray("GET"));
}

void WebTest::rejectsOversizedHeaders()
{
    WebMirrorService service;
    QString error;
    QVERIFY2(service.start(0, &error), qPrintable(error));
    QByteArray oversized = "GET / HTTP/1.1\r\nHost: localhost\r\nX-Fill: ";
    oversized.append(QByteArray(17 * 1024, 'a'));
    oversized.append("\r\n\r\n");
    HttpResponse response;
    QVERIFY2(request(service.port(), oversized, &response, &error), qPrintable(error));
    QCOMPARE(response.statusCode, 431);
}

void WebTest::qrCodeIsNonEmptyAndHasQuietZone()
{
    const QImage qr = QrCodeGenerator::generate(QStringLiteral("http://192.168.1.20:8080/"));
    QVERIFY(!qr.isNull());
    QCOMPARE(qr.width(), qr.height());
    QCOMPARE(qr.format(), QImage::Format_Mono);
    QVERIFY(qr.width() >= (21 + 8) * 4);
    QCOMPARE(qGray(qr.pixel(0, 0)), 255);
    QCOMPARE(qGray(qr.pixel(4 * 4 - 1, 4 * 4 - 1)), 255);
    QCOMPARE(qGray(qr.pixel(4 * 4, 4 * 4)), 0);
    QCOMPARE(qGray(qr.pixel(7 * 4, 7 * 4)), 0);
}

QTEST_MAIN(WebTest)
#include "tst_web.moc"
