#ifndef SENDQUEUE_H
#define SENDQUEUE_H

#include <QByteArray>
#include <QObject>
#include <QQueue>
#include <QTimer>

#include "../core/Protocol.h"

class ITransport;

class SendQueue : public QObject
{
    Q_OBJECT
public:
    explicit SendQueue(QObject *parent = 0);
    void setTransport(ITransport *transport);
    ITransport *transport() const;
    void enqueue(const QByteArray &frame, bool priority = false,
                 const QString &coalesceKey = QString(), bool waitAck = false);
    void enqueueBackground(const QImage &image);
    void cancel();
    bool isBusy() const;
    int pendingCount() const;

signals:
    void started(int remaining);
    void progress(int remaining);
    void finished(bool success, const QString &message);
    void rawBytesReceived(const QByteArray &bytes);

private slots:
    void receive(const QByteArray &bytes);
    void timeout();
    void startNext();

private:
    struct Job {
        QByteArray bytes;
        QString key;
        int retries;
        bool priority;
        bool waitAck;
    };
    void fail(const QString &message);
    bool writeCurrent();

    ITransport *m_transport;
    QQueue<Job> m_jobs;
    Job m_current;
    bool m_active;
    bool m_batchStarted;
    int m_total;
    ResponseParser m_parser;
    QTimer m_timer;
};
#endif
