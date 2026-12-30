#include <QtTest>

#include "Protocol.h"
#include "SendQueue.h"
#include "ITransport.h"

class FakeTransport : public ITransport
{
    Q_OBJECT
public:
    explicit FakeTransport(QObject *parent = 0)
        : ITransport(parent), opened(true), autoAcknowledge(false)
    {
    }

    bool open(QString *)
    {
        opened = true;
        return true;
    }

    void close() { opened = false; }
    bool isOpen() const { return opened; }
    QString description() const { return QStringLiteral("fake"); }

    bool write(const QByteArray &data, QString *error)
    {
        if (!opened) {
            if (error) *error = QStringLiteral("closed");
            return false;
        }
        writes.append(data);
        if (autoAcknowledge)
            QTimer::singleShot(0, this, SLOT(acknowledge()));
        return true;
    }

    void respond(const QByteArray &bytes) { emit bytesReceived(bytes); }

    bool opened;
    bool autoAcknowledge;
    QList<QByteArray> writes;

public slots:
    void acknowledge() { emit bytesReceived(QByteArray("200")); }
};

class SendQueueTest : public QObject
{
    Q_OBJECT
private slots:
    void backgroundPacketsPreserveOrder();
    void ordinaryFramesCoalesceWithoutAck();
    void ackIsIndependentOfCoalesceKey();
    void timeoutContinuesQueue();
};

void SendQueueTest::backgroundPacketsPreserveOrder()
{
    FakeTransport transport;
    transport.autoAcknowledge = true;
    SendQueue queue;
    queue.setTransport(&transport);
    QSignalSpy started(&queue, SIGNAL(started(int)));
    QSignalSpy finished(&queue, SIGNAL(finished(bool,QString)));

    QImage image(480, 320, QImage::Format_RGB32);
    image.fill(Qt::black);
    const QList<QByteArray> expected = Protocol::encodeBackground(image);
    queue.enqueueBackground(image);

    QCOMPARE(expected.size(), 8);
    QCOMPARE(queue.pendingCount(), 8);
    QTRY_COMPARE(finished.count(), 1);
    QCOMPARE(finished.first().first().toBool(), true);
    QCOMPARE(started.count(), 1);
    QCOMPARE(started.first().first().toInt(), 8);
    QCOMPARE(transport.writes.size(), expected.size());
    for (int i = 0; i < expected.size(); ++i)
        QCOMPARE(transport.writes.at(i), expected.at(i));
}

void SendQueueTest::ordinaryFramesCoalesceWithoutAck()
{
    FakeTransport transport;
    SendQueue queue;
    queue.setTransport(&transport);
    QSignalSpy finished(&queue, SIGNAL(finished(bool,QString)));

    queue.enqueue("old-cpu", false, QStringLiteral("cpu"));
    queue.enqueue("new-cpu", false, QStringLiteral("cpu"));
    queue.enqueue("memory", false, QStringLiteral("memory"));

    QCOMPARE(queue.pendingCount(), 2);
    QTRY_COMPARE(finished.count(), 1);
    QCOMPARE(transport.writes.size(), 2);
    QCOMPARE(transport.writes.at(0), QByteArray("new-cpu"));
    QCOMPARE(transport.writes.at(1), QByteArray("memory"));
}

void SendQueueTest::ackIsIndependentOfCoalesceKey()
{
    FakeTransport transport;
    SendQueue queue;
    queue.setTransport(&transport);
    QSignalSpy finished(&queue, SIGNAL(finished(bool,QString)));

    queue.enqueue("ack-frame", true, QStringLiteral("control"), true);
    QTRY_COMPARE(transport.writes.size(), 1);
    QCOMPARE(queue.pendingCount(), 1);
    QCOMPARE(finished.count(), 0);

    transport.respond("400");
    QTRY_COMPARE(transport.writes.size(), 2);
    QCOMPARE(transport.writes.at(1), QByteArray("ack-frame"));
    QCOMPARE(finished.count(), 0);

    transport.respond("200");
    QTRY_COMPARE(finished.count(), 1);
    QCOMPARE(finished.first().first().toBool(), true);
    QCOMPARE(queue.pendingCount(), 0);
}

void SendQueueTest::timeoutContinuesQueue()
{
    FakeTransport transport;
    SendQueue queue;
    queue.setTransport(&transport);
    QSignalSpy finished(&queue, SIGNAL(finished(bool,QString)));

    queue.enqueue("ack-timeout", true, QString(), true);
    queue.enqueue("ordinary");

    QTRY_COMPARE(transport.writes.size(), 1);
    QTRY_COMPARE(finished.count(), 1);
    QCOMPARE(transport.writes.size(), 2);
    QCOMPARE(transport.writes.at(1), QByteArray("ordinary"));
    QCOMPARE(finished.first().first().toBool(), true);
}

QTEST_GUILESS_MAIN(SendQueueTest)
#include "tst_sendqueue.moc"
